#pragma once
#include "../../Data/Include/File.h"
#include "../../Data/Include/Session.h"

namespace FileService{
    class ServiceData{
        public:
            using Ptr = std::shared_ptr<ServiceData>;
            ServiceData(
                MicroSeedODB::MysqlSettings& Mysqlsettings,
                MicroSeedRedispp::RedisSettings& Redissettings,
                const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
            );
            std::optional<std::string> GetSessionUser(const std::string& sessionid);
            bool NewFileMeta(FoxVisionData::FileInfo& fileinfo);
            bool RemoveFileMeta(const std::string& fileid);
            FoxVisionData::FileInfo::Ptr SelectFileMeta(const std::string& fileid);
        private:
            std::unique_ptr<odb::mysql::database> _MysqlHandle;
            std::shared_ptr<sw::redis::Redis> _RedisHandle;
            FoxVisionData::RemoveCache::Ptr _CacheSync;
    };
}