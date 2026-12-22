#include <gflags/gflags.h>

#include "Include/FileServer.h"
#include "../../CppMicroSeed/Include/Log.h"

//--flagfile=main.conf
//环境相关的参数不在这里写默认值,只保留类型和说明,统一由 main.conf 提供;

DEFINE_int32(log_level, 1, "日志等级: 1-debug;2-info;3-warn;4-error;5-critical;6-off");
DEFINE_bool(log_async, false, "日志是否异步");
DEFINE_string(log_format, "[%H:%M:%S][%-8l]:%v", "日志格式");
DEFINE_string(log_path, "stdout", "日志输出目标");

DEFINE_int32(listen_port, 0, "文件子服务监听端口");

DEFINE_string(mq_url, "", "消息队列地址");

DEFINE_string(registry_center_addr, "", "注册中心地址");
DEFINE_string(service_name, "file", "服务名称");
DEFINE_string(service_addr, "", "服务地址");

DEFINE_string(mysql_host, "", "mysql服务器地址");
DEFINE_int32(mysql_port, 0, "mysql端口");
DEFINE_string(mysql_user, "", "mysql用户名");
DEFINE_string(mysql_passwd, "", "mysql密码");
DEFINE_string(mysql_db, "", "mysql数据库名");
DEFINE_int32(mysql_connection_pool_size, 0, "mysql连接池大小");

DEFINE_string(redis_host, "", "redis服务器地址");
DEFINE_int32(redis_port, 0, "redis端口");
DEFINE_string(redis_user, "", "redis用户名");
DEFINE_string(redis_passwd, "", "redis密码");
DEFINE_int32(redis_connection_pool_size, 0, "redis连接池大小");

DEFINE_string(fdfs_tracker_host, "", "fdfs tracker地址");

int main(int argc, char *argv[]){
    google::ParseCommandLineFlags(&argc, &argv, true);
    //1. 初始化全局日志
    MicroSeedLog::SetInfo LogSettings{
        .async = FLAGS_log_async,
        .level = FLAGS_log_level,
        .format = FLAGS_log_format,
        .path = FLAGS_log_path
    };
    MicroSeedLog::MicroSeedLogInit(LogSettings);
    //2. 构造各组件的连接参数
    MicroSeedODB::MysqlSettings MysqlSettings{
        .host = FLAGS_mysql_host,
        .user = FLAGS_mysql_user,
        .passwd = FLAGS_mysql_passwd,
        .db = FLAGS_mysql_db,
        .port = static_cast<unsigned int>(FLAGS_mysql_port),
        .connection_pool_size = static_cast<unsigned int>(FLAGS_mysql_connection_pool_size)
    };
    MicroSeedRedispp::RedisSettings RedisSettings{
        .port = FLAGS_redis_port,
        .host = FLAGS_redis_host,
        .user = FLAGS_redis_user,
        .passwd = FLAGS_redis_passwd,
        .connection_pool_size = static_cast<size_t>(FLAGS_redis_connection_pool_size)
    };
    MicroSeedFastDFS::FastDFSSetting FdfsSettings{
        .TrackerServers = {FLAGS_fdfs_tracker_host}
    };
    FileService::RegistrySettings RegSettings{
        .RegistryCenterAddr = FLAGS_registry_center_addr,
        .ServiceName = FLAGS_service_name,
        .ServiceAddr = FLAGS_service_addr
    };
    //删除文件队列:上游删除文件时投递消息,本服务消费后删除存储文件和文件元信息
    MicroSeedMessageQueue::DeclareSetting MqSettings{
        .ExchangeName = "DeleteFileExchange",
        .ExchangeType = MicroSeedMessageQueue::EXCHANGETYPE_DIRECT,
        .QueueName = "DeleteFileQueue",
        .BindAndRouteKey = "DeleteFileKey"
    };
    //3. 构建并启动服务
    FileService::FileServer::Ptr Server =
        FileService::FileServerBuilder()
        .WithListeningPort(static_cast<unsigned int>(FLAGS_listen_port))
        .WithMqUrl(FLAGS_mq_url)
        .WithRegistrySettings(RegSettings)
        .WithMysqlSettings(MysqlSettings)
        .WithRedisSettings(RedisSettings)
        .WithMqSettings(MqSettings)
        .WithFdfsSettings(FdfsSettings)
        .Build();
    if(!Server){
        ERR("文件服务启动失败,检查 main.conf 中的连接参数");
        return -1;
    }
    Server->Start();
    return 0;
}
