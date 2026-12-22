#include <brpc/channel.h>
#include <etcd/Client.hpp>
#include <gflags/gflags.h>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include "../../../CppMicroSeed/Include/Log.h"
#include "../../../CppMicroSeed/Include/Odb.h"
#include "../../../CppMicroSeed/Include/Redispp.h"
#include "../../../CppMicroSeed/Include/MessageQueue.h"
#include "../../../CppMicroSeed/Include/Util.h"
#include "../../Data/Include/Session.h"
#include "../../Data/Include/File.h"
#include "../build/File.pb.h"
#include "../build/Message.pb.h"

//服务发现相关
DEFINE_string(registry_center_addr, "http://dev-etcd:2379", "注册中心地址");
DEFINE_string(service_name, "file", "服务名称,etcd中按 /服务名 查询实例");

//消息队列
DEFINE_string(mq_url, "amqp://admin:123456@dev-rabbitmq:5672", "消息队列地址");

//rpc调用
DEFINE_int32(rpc_timeout_ms, 5000, "rpc调用超时时间,单位毫秒");
DEFINE_int32(rpc_max_retry, 2, "rpc调用失败后的最大重试次数");

//mysql
DEFINE_string(mysql_host, "dev-mysql", "mysql服务器地址");
DEFINE_int32(mysql_port, 3306, "mysql端口");
DEFINE_string(mysql_user, "root", "mysql用户名");
DEFINE_string(mysql_passwd, "123456", "mysql密码");
DEFINE_string(mysql_db, "FoxVisionTest", "mysql数据库名");
DEFINE_int32(mysql_connection_pool_size, 3, "mysql连接池大小");

//redis
DEFINE_int32(redis_db, 0, "redis数据库编号");
DEFINE_int32(redis_port, 6379, "redis端口");
DEFINE_string(redis_host, "dev-redis", "redis服务器地址");
DEFINE_string(redis_passwd, "123456", "redis密码");
DEFINE_int32(redis_connection_pool_size, 3, "redis连接池大小");

//测试数据
DEFINE_string(test_session_id, "SessionId-filetest", "测试用会话id");
DEFINE_string(test_user_id, "Userid-filetest", "测试用用户id");
DEFINE_int32(delete_wait_seconds, 3, "发布删除消息后等待异步消费的秒数");
DEFINE_string(test_file_path, "../TestFile.txt", "测试用普通文件的路径");
DEFINE_string(test_file_mime, "text/plain", "测试用普通文件的mime类型");
DEFINE_string(test_video_path, "../TestVideo.mp4", "测试用视频文件的路径");
DEFINE_string(test_video_mime, "video/mp4", "测试用视频文件的mime类型");

int main(int argc, char* argv[]){
    google::ParseCommandLineFlags(&argc, &argv, true);
    //0. 初始化日志
    MicroSeedLog::MicroSeedLogInit();
    //1. 实例化消息队列客户端对象(扮演上游子服务,发布文件删除消息)
    auto MqClient = MicroSeedMessageQueue::MessageQueueFactory::Create<MicroSeedMessageQueue::MessageQueueClient>(FLAGS_mq_url);
    //2. 实例化数据库操作对象(准备会话,校验删除结果)
    MicroSeedODB::MysqlSettings Mysqlsettings{
        .host = FLAGS_mysql_host,
        .user = FLAGS_mysql_user,
        .passwd = FLAGS_mysql_passwd,
        .db = FLAGS_mysql_db,
        .port = static_cast<unsigned int>(FLAGS_mysql_port),
        .connection_pool_size = static_cast<unsigned int>(FLAGS_mysql_connection_pool_size)
    };
    std::unique_ptr<odb::mysql::database> MysqlHandler = MicroSeedODB::ODBFactory::CreateOdbMysqlObject(Mysqlsettings);
    //3. 实例化缓存操作对象
    MicroSeedRedispp::RedisSettings Redissettings = {
        .db = FLAGS_redis_db,
        .port = FLAGS_redis_port,
        .host = FLAGS_redis_host,
        .passwd = FLAGS_redis_passwd,
        .connection_pool_size = static_cast<size_t>(FLAGS_redis_connection_pool_size)
    };
    std::shared_ptr<sw::redis::Redis> RedisHandler = MicroSeedRedispp::RedisFactory::create(Redissettings);
    try{
        //4. 准备测试会话,上传接口会校验会话是否存在
        //这里用不带消息队列的构造函数,测试客户端不需要延迟删除缓存
        {
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx);
            SessionHandler.RemoveBySid(FLAGS_test_session_id);
            FoxVisionData::SessionInfo info(FLAGS_test_session_id, odb::nullable<std::string>(FLAGS_test_user_id));
            SessionHandler.Insert(info);
            MysqlTx.commit();
            std::cout<<"测试会话准备完成"<<std::endl;
        }
        //5. 服务发现:从etcd查询file服务当前在线的实例地址,查不到就直接报错退出
        std::string ServiceAddr;
        {
            etcd::Client EtcdClient(FLAGS_registry_center_addr);
            auto Resp = EtcdClient.ls("/" + FLAGS_service_name).get();
            if(Resp.is_ok() == false){
                throw std::string("服务发现失败:" + Resp.error_message());
            }
            if(Resp.values().empty() == true){
                throw std::string(
                    "服务发现失败,etcd中没有服务 " + FLAGS_service_name + " 的在线实例");
            }
            ServiceAddr = Resp.values().front().as_string();
            std::cout<<"服务发现成功,文件服务地址:"<<ServiceAddr<<std::endl;
        }
        //6. 建立RPC通道,拿到服务管理对象
        brpc::Channel Channel;
        brpc::ChannelOptions Options;
        Options.timeout_ms = FLAGS_rpc_timeout_ms;
        Options.max_retry = FLAGS_rpc_max_retry;
        if(Channel.Init(ServiceAddr.c_str(), &Options) != 0){
            throw std::string("RPC通道初始化失败:" + ServiceAddr);
        }
        APIMessage::FileService_Stub Stub(&Channel);
        //7. 普通文件上传请求,上传内容取自磁盘上的真实文件
        std::string TestFileData;
        if(MicroSeedUtil::FileUtil::ReadFile(FLAGS_test_file_path, TestFileData) == false){
            throw std::string("读取测试文件失败:" + FLAGS_test_file_path);
        }
        if(TestFileData.empty() == true){
            throw std::string("测试文件内容为空:" + FLAGS_test_file_path);
        }
        std::cout<<"测试文件读取完成,路径:"<<FLAGS_test_file_path
                 <<" 大小:"<<TestFileData.size()<<std::endl;
        std::string FileId;
        {
            brpc::Controller Controller;
            APIMessage::UploadImageReq Req;
            APIMessage::UploadImageRsp Rsp;
            Req.set_requestid("req-upload-file");
            Req.set_sessionid(FLAGS_test_session_id);
            Req.mutable_fileinfo()->set_uploader(FLAGS_test_user_id);
            Req.mutable_fileinfo()->set_filemime(FLAGS_test_file_mime);
            Req.mutable_fileinfo()->set_filesize(static_cast<int>(TestFileData.size()));
            Req.mutable_fileinfo()->set_filedata(TestFileData);
            Stub.UploadPhoto(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::string("文件上传RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::string("文件上传失败:" + Rsp.errormessage());
            }
            FileId = Rsp.result().fileid();
            std::cout<<"文件上传成功,文件id:"<<FileId<<std::endl;
        }
        //8. 普通文件下载请求,下载回来的内容和上传的内容逐字节对比
        {
            brpc::Controller Controller;
            APIMessage::DownloadImageReq Req;
            APIMessage::DownloadImageRsp Rsp;
            Req.set_requestid("req-download-file");
            Req.set_sessionid(FLAGS_test_session_id);
            Req.set_fileid(FileId);
            Stub.DownloadPhoto(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::string("文件下载RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::string("文件下载失败:" + Rsp.errormessage());
            }
            if(Rsp.result().filedata() != TestFileData){
                throw std::string("文件下载内容与上传内容不一致");
            }
            std::cout<<"文件下载成功,内容校验一致,大小:"<<Rsp.result().filesize()<<std::endl;
        }
        //9. 视频上传请求,上传内容取自磁盘上的真实视频文件
        std::string TestVideoData;
        if(MicroSeedUtil::FileUtil::ReadFile(FLAGS_test_video_path, TestVideoData) == false){
            throw std::string("读取测试视频失败:" + FLAGS_test_video_path);
        }
        if(TestVideoData.empty() == true){
            throw std::string("测试视频内容为空:" + FLAGS_test_video_path);
        }
        std::cout<<"测试视频读取完成,路径:"<<FLAGS_test_video_path
                 <<" 大小:"<<TestVideoData.size()<<std::endl;
        std::string VideoId;
        {
            brpc::Controller Controller;
            APIMessage::UploadVideoReq Req;
            APIMessage::UploadVideoRsp Rsp;
            Req.set_requestid("req-upload-video");
            Req.set_sessionid(FLAGS_test_session_id);
            Req.mutable_fileinfo()->set_uploader(FLAGS_test_user_id);
            Req.mutable_fileinfo()->set_filemime(FLAGS_test_video_mime);
            Req.mutable_fileinfo()->set_filesize(static_cast<int>(TestVideoData.size()));
            Req.mutable_fileinfo()->set_filedata(TestVideoData);
            Stub.UploadVideo(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::string("视频上传RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::string("视频上传失败:" + Rsp.errormessage());
            }
            VideoId = Rsp.result().fileid();
            std::cout<<"视频上传成功,文件id:"<<VideoId<<std::endl;
        }
        //10. 视频下载请求,同样对比内容
        {
            brpc::Controller Controller;
            APIMessage::DownloadVideoReq Req;
            APIMessage::DownloadVideoRsp Rsp;
            Req.set_requestid("req-download-video");
            Req.set_sessionid(FLAGS_test_session_id);
            Req.set_fileid(VideoId);
            Stub.DownloadVideo(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::string("视频下载RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::string("视频下载失败:" + Rsp.errormessage());
            }
            if(Rsp.result().filedata() != TestVideoData){
                throw std::string("视频下载内容与上传内容不一致");
            }
            std::cout<<"视频下载成功,内容校验一致,大小:"<<Rsp.result().filesize()<<std::endl;
        }
        //11. 发布文件删除消息(扮演视频服务/用户服务,通知文件服务清理存储)
        {
            MicroSeedMessageQueue::DeclareSetting MqSetting{
                "DeleteFileExchange",
                "direct",
                "DeleteFileQueue",
                "DeleteFileKey",
                0
            };
            MicroSeedMessageQueue::Publisher Publisher(MqClient,MqSetting);
            APIMessage::DeleteFileMsg Msg;
            Msg.add_fileids(FileId);
            Msg.add_fileids(VideoId);
            Publisher.publish(Msg.SerializeAsString());
            std::cout<<"文件删除消息已发布,文件数量:"<<Msg.fileids_size()<<std::endl;
        }
        //12. 等待异步消费完成,再查数据库确认元信息已被删除
        std::this_thread::sleep_for(std::chrono::seconds(FLAGS_delete_wait_seconds));
        {
            odb::transaction MysqlTx(MysqlHandler->begin());
            FoxVisionData::FileData FileHandler(MysqlTx);
            if(FileHandler.SelectById(FileId)){
                std::cout<<"文件元信息仍然存在,删除失败"<<std::endl;
            }else{
                std::cout<<"文件元信息已删除"<<std::endl;
            }
            if(FileHandler.SelectById(VideoId)){
                std::cout<<"视频元信息仍然存在,删除失败"<<std::endl;
            }else{
                std::cout<<"视频元信息已删除"<<std::endl;
            }
            MysqlTx.commit();
        }
        //13. 清理测试会话
        {
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx);
            SessionHandler.RemoveBySid(FLAGS_test_session_id);
            MysqlTx.commit();
        }
    }catch(std::string& e){
        std::cout<<"测试失败:"<<e<<std::endl;
        return 1;
    }catch(std::exception& e){
        std::cout<<"测试失败:"<<e.what()<<std::endl;
        return 1;
    }
    return 0;
}
