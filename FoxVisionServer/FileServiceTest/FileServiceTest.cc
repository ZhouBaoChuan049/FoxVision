#include <brpc/channel.h>
#include <etcd/Client.hpp>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include "../../CppMicroSeed/Include/Log.h"
#include "../../CppMicroSeed/Include/Odb.h"
#include "../../CppMicroSeed/Include/Redispp.h"
#include "../../CppMicroSeed/Include/MessageQueue.h"
#include "../../Data/Include/Session.h"
#include "../../Data/Include/File.h"
#include "../build/File.pb.h"
#include "../build/Message.pb.h"

int main(){
    //0. 初始化日志
    MicroSeedLog::MicroSeedLogInit();
    //1. 实例化消息队列客户端对象(扮演上游子服务,发布文件删除消息)
    const std::string MqUrl = "amqp://admin:123456@dev-rabbitmq:5672";
    auto MqClient = MicroSeedMessageQueue::MessageQueueFactory::Create<MicroSeedMessageQueue::MessageQueueClient>(MqUrl);
    //2. 实例化数据库操作对象(准备会话,校验删除结果)
    MicroSeedODB::MysqlSettings Mysqlsettings{ .db = "FoxVisionTest" };
    std::unique_ptr<odb::mysql::database> MysqlHandler = MicroSeedODB::ODBFactory::CreateOdbMysqlObject(Mysqlsettings);
    //3. 实例化缓存操作对象
    MicroSeedRedispp::RedisSettings Redissettings = {
        .host = "dev-redis",
        .passwd = "123456",
        .connection_pool_size = 3
    };
    std::shared_ptr<sw::redis::Redis> RedisHandler = MicroSeedRedispp::RedisFactory::create(Redissettings);
    try{
        //4. 准备测试会话,上传接口会校验会话是否存在
        //这里用不带消息队列的构造函数,测试客户端不需要延迟删除缓存
        {
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx);
            SessionHandler.RemoveBySid("SessionId-filetest");
            FoxVisionData::SessionInfo info("SessionId-filetest", odb::nullable<std::string>("Userid-filetest"));
            SessionHandler.Insert(info);
            MysqlTx.commit();
            std::cout<<"测试会话准备完成"<<std::endl;
        }
        //5. 服务发现:从etcd查询file服务当前在线的实例地址
        std::string ServiceAddr = "127.0.0.1:9001";
        {
            try{
                etcd::Client EtcdClient("http://dev-etcd:2379");
                auto Resp = EtcdClient.ls("/file").get();
                if(Resp.is_ok() && Resp.values().empty() == false){
                    ServiceAddr = Resp.values().front().as_string();
                    std::cout<<"服务发现成功,文件服务地址:"<<ServiceAddr<<std::endl;
                }else{
                    std::cout<<"服务发现没有查到实例,改用默认地址:"<<ServiceAddr<<std::endl;
                }
            }catch(std::exception& e){
                std::cout<<"服务发现失败,改用默认地址:"<<ServiceAddr<<" 原因:"<<e.what()<<std::endl;
            }
        }
        //6. 建立RPC通道,拿到服务管理对象
        brpc::Channel Channel;
        brpc::ChannelOptions Options;
        Options.timeout_ms = 5000;
        Options.max_retry = 2;
        if(Channel.Init(ServiceAddr.c_str(), &Options) != 0){
            throw std::runtime_error("RPC通道初始化失败:" + ServiceAddr);
        }
        APIMessage::FileService_Stub Stub(&Channel);
        //7. 图片上传请求
        const std::string ImageData = "this is a fake image content, used to test upload and download";
        std::string ImageId;
        {
            brpc::Controller Controller;
            APIMessage::UploadImageReq Req;
            APIMessage::UploadImageRsp Rsp;
            Req.set_requestid("req-upload-image");
            Req.set_sessionid("SessionId-filetest");
            Req.mutable_fileinfo()->set_uploader("Userid-filetest");
            Req.mutable_fileinfo()->set_filemime("image/png");
            Req.mutable_fileinfo()->set_filesize(static_cast<int>(ImageData.size()));
            Req.mutable_fileinfo()->set_filedata(ImageData);
            Stub.UploadPhoto(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::runtime_error("图片上传RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::runtime_error("图片上传失败:" + Rsp.errormessage());
            }
            ImageId = Rsp.result().fileid();
            std::cout<<"图片上传成功,文件id:"<<ImageId<<std::endl;
        }
        //8. 图片下载请求,下载回来的内容和上传的内容逐字节对比
        {
            brpc::Controller Controller;
            APIMessage::DownloadImageReq Req;
            APIMessage::DownloadImageRsp Rsp;
            Req.set_requestid("req-download-image");
            Req.set_sessionid("SessionId-filetest");
            Req.set_fileid(ImageId);
            Stub.DownloadPhoto(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::runtime_error("图片下载RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::runtime_error("图片下载失败:" + Rsp.errormessage());
            }
            if(Rsp.result().filedata() != ImageData){
                throw std::runtime_error("图片下载内容与上传内容不一致");
            }
            std::cout<<"图片下载成功,内容校验一致,大小:"<<Rsp.result().filesize()<<std::endl;
        }
        //9. 视频上传请求
        const std::string VideoData = "this is a fake video content, used to test upload and download";
        std::string VideoId;
        {
            brpc::Controller Controller;
            APIMessage::UploadVideoReq Req;
            APIMessage::UploadVideoRsp Rsp;
            Req.set_requestid("req-upload-video");
            Req.set_sessionid("SessionId-filetest");
            Req.mutable_fileinfo()->set_uploader("Userid-filetest");
            Req.mutable_fileinfo()->set_filemime("video/mp4");
            Req.mutable_fileinfo()->set_filesize(static_cast<int>(VideoData.size()));
            Req.mutable_fileinfo()->set_filedata(VideoData);
            Stub.UploadVideo(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::runtime_error("视频上传RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::runtime_error("视频上传失败:" + Rsp.errormessage());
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
            Req.set_sessionid("SessionId-filetest");
            Req.set_fileid(VideoId);
            Stub.DownloadVideo(&Controller,&Req,&Rsp,nullptr);
            if(Controller.Failed()){
                throw std::runtime_error("视频下载RPC失败:" + Controller.ErrorText());
            }
            if(Rsp.errorcode() != 0){
                throw std::runtime_error("视频下载失败:" + Rsp.errormessage());
            }
            if(Rsp.result().filedata() != VideoData){
                throw std::runtime_error("视频下载内容与上传内容不一致");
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
            Msg.add_fileids(ImageId);
            Msg.add_fileids(VideoId);
            Publisher.publish(Msg.SerializeAsString());
            std::cout<<"文件删除消息已发布,文件数量:"<<Msg.fileids_size()<<std::endl;
        }
        //12. 等待异步消费完成,再查数据库确认元信息已被删除
        std::this_thread::sleep_for(std::chrono::seconds(3));
        {
            odb::transaction MysqlTx(MysqlHandler->begin());
            FoxVisionData::FileData FileHandler(MysqlTx);
            if(FileHandler.SelectById(ImageId)){
                std::cout<<"图片元信息仍然存在,删除失败"<<std::endl;
            }else{
                std::cout<<"图片元信息已删除"<<std::endl;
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
            SessionHandler.RemoveBySid("SessionId-filetest");
            MysqlTx.commit();
        }
    }catch(std::exception& e){
        std::cout<<"测试失败:"<<e.what()<<std::endl;
    }
    return 0;
}
