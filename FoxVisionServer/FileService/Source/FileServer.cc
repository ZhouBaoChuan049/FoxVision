#include "../Include/FileServer.h"

namespace FileService{
    //FileServer
    void FileServer::Start(){ _Server->RunUntilAskedToQuit();}
    FileServer::FileServer(
        MicroSeedEtcd::EtcdServiceProvider::EtcdServiceProviderPtr& EtcdHandle,
        std::shared_ptr<brpc::Server>& Server,
        FileRemoveMQ::Ptr& RemoveMQ
    ):_EtcdHandle(EtcdHandle),
      _Server(Server),
      _RemoveMQ(RemoveMQ){}

    //FileServerBuilder
    FileServerBuilder::FileServerBuilder() = default;
    FileServerBuilder& FileServerBuilder::WithListeningPort(const unsigned int& ListeningPort){
        _ListeningPort = ListeningPort;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithMqUrl(const std::string& MqUrl){
        _MqUrl = MqUrl;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithRegistrySettings(
        const RegistrySettings& RegSettings){
        _RegistrySettings = RegSettings;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithMysqlSettings(
        const MicroSeedODB::MysqlSettings& MysqlSettings){
        _MysqlSettings = MysqlSettings;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithRedisSettings(
        const MicroSeedRedispp::RedisSettings& RedisSettings){
        _RedisSettings = RedisSettings;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithMqSettings(
        const MicroSeedMessageQueue::DeclareSetting& MqSettings){
        _MqSettings = MqSettings;
        return *this;
    }
    FileServerBuilder& FileServerBuilder::WithFdfsSettings(
        const MicroSeedFastDFS::FastDFSSetting& FdfsSettings){
        _FdfsSettings = FdfsSettings;
        return *this;
    }
    FileServer::Ptr FileServerBuilder::Build(){
        //1. FastDFS客户端全局配置
        MicroSeedFastDFS::FastDFSClient::Init(_FdfsSettings);
        //2. 消息队列客户端,发布和订阅共用同一个连接
        auto MqClient =
            MicroSeedMessageQueue::
                MessageQueueFactory::
                    Create<MicroSeedMessageQueue::MessageQueueClient>(_MqUrl);
        //3. 业务数据处理对象
        auto ServiceDataHandle = std::make_shared<ServiceData>(
            _MysqlSettings,
            _RedisSettings,
            MqClient
        );
        //4. 文件删除消息处理对象,必须一直存活,否则订阅会失效
        auto RemoveMQ = std::make_shared<FileRemoveMQ>(
            ServiceDataHandle,
            MqClient,
            _MqSettings
        );
        //5. RPC服务实现对象,交给服务器管理生命周期
        auto FileServiceImpl = new FileRpcServiceImpl(ServiceDataHandle);
        auto Server = std::make_shared<brpc::Server>();
        int Ret = Server->AddService(FileServiceImpl,brpc::SERVER_OWNS_SERVICE);
        if(Ret < 0){
            ERR("添加FileRpcServiceImpl失败!");
            return nullptr;
        }
        brpc::ServerOptions Options;
        Options.idle_timeout_sec = -1;
        Ret = Server->Start(_ListeningPort,&Options);
        if(Ret < 0){
            ERR("启动Brpc::Server失败!端口号:{}",_ListeningPort);
            return nullptr;
        }
        //6. 服务注册到Etcd,key为 /服务名/实例地址
        auto Provider = std::make_shared<MicroSeedEtcd::EtcdServiceProvider>(
            _RegistrySettings.RegistryCenterAddr,
            _RegistrySettings.ServiceAddr,
            _RegistrySettings.ServiceName,
            _RegistrySettings.ServiceAddr
        );
        if(Provider->Register() == false){
            ERR("服务注册失败!注册中心:{}",_RegistrySettings.RegistryCenterAddr);
            return nullptr;
        }
        return FileServer::Ptr(new FileServer(Provider,Server,RemoveMQ));
    }
}
