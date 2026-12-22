#pragma once
#include "../../../CppMicroSeed/Include/Brpc.h"
#include "../../../CppMicroSeed/Include/Etcd.h"
#include "ServiceData.h"
#include "ServiceMQ.h"
#include "ServiceRpcInterface.h"

namespace FileService{
    class FileServerBuilder;
    class FileServer{
        public:
            using Ptr = std::shared_ptr<FileServer>;
            void Start();
        private:
            FileServer(
                MicroSeedEtcd::EtcdServiceProvider::EtcdServiceProviderPtr& EtcdHandle,
                std::shared_ptr<brpc::Server>& Server,
                FileRemoveMQ::Ptr& RemoveMQ
            );
        private:
            friend class FileServerBuilder;
            // 1. 服务注册对象（需要一直保存，需要进行服务信息保活）
            MicroSeedEtcd::EtcdServiceProvider::EtcdServiceProviderPtr _EtcdHandle;
            // 2. brpc::Server 对象（需要一直保存，需要接收客户端 RPC 请求进行处理）
            std::shared_ptr<brpc::Server> _Server;
            // 3. 消息处理对象 FileRemoveMQ 对象（需要一直保存，需要接收消息队列消息进行处理）
            FileRemoveMQ::Ptr _RemoveMQ;
    };
    struct RegistrySettings {
        std::string RegistryCenterAddr;  // 注册中心地址
        std::string ServiceName;         // 服务名称
        std::string ServiceAddr;         // 服务地址
    };
    class FileServerBuilder{
        public:
            FileServerBuilder();
            FileServerBuilder& WithListeningPort(const unsigned int& ListeningPort);
            FileServerBuilder& WithMqUrl(const std::string& MqUrl);
            FileServerBuilder& WithRegistrySettings(const RegistrySettings& RegSettings);
            FileServerBuilder& WithMysqlSettings(const MicroSeedODB::MysqlSettings& MysqlSettings);
            FileServerBuilder& WithRedisSettings(const MicroSeedRedispp::RedisSettings& RedisSettings);
            FileServerBuilder& WithMqSettings(const MicroSeedMessageQueue::DeclareSetting& MqSettings);
            FileServerBuilder& WithFdfsSettings(const MicroSeedFastDFS::FastDFSSetting& FdfsSettings);
            FileServer::Ptr Build();
        private:
            unsigned int _ListeningPort = 0;
            std::string _MqUrl;
            RegistrySettings _RegistrySettings;
            MicroSeedODB::MysqlSettings _MysqlSettings;
            MicroSeedRedispp::RedisSettings _RedisSettings;
            MicroSeedMessageQueue::DeclareSetting _MqSettings;
            MicroSeedFastDFS::FastDFSSetting _FdfsSettings;
    };
}
