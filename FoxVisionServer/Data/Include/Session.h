#pragma once

#include <memory>
#include <string>
#include <vector>

#include "BaseData.h"
#include "BaseData-odb.hxx"
#include "../../../CppMicroSeed/Include/Odb.h"
#include "../../../CppMicroSeed/Include/Redispp.h"
#include "../../../CppMicroSeed/Include/MessageQueue.h"
#include "../../../CppMicroSeed/Include/Log.h"
#include "RemoveCache.h"

namespace FoxVisionData{
    class SessionData{
        public:
            using Ptr = std::shared_ptr<SessionData>;
            SessionData(
                odb::transaction& mtx,
                sw::redis::Transaction& rtx
            );
            SessionData(
                odb::transaction& mtx,
                sw::redis::Transaction& rtx,
                const RemoveCache::Ptr& removesync
            );
            SessionData(
                odb::transaction& mtx,
                sw::redis::Transaction& rtx,
                const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
            );
            //添加会话到数据库
            void Insert(SessionInfo& session);
            //更新数据库中这个会话
            void Update(SessionInfo& session);
            //删除数据库中这个会话通过会话id
            void RemoveBySid(const std::string& sessionid);
            //删除数据库中这堆会话通过用户id
            void RemoveByUid(const std::string& userid);
            //获取数据库中这个会话通过会话id
            SessionInfo::Ptr SelectBySid(const std::string& sessionid);
        private:
            //向数据库添加会话信息
            void InternalInsertIntoDb(SessionInfo& session);
            //从数据库获取会话信息通过会话id或者是用户id
            SessionInfo::Ptr InternalSelectSessionFromDbBySid(const std::string& sessionid);
            std::vector<SessionInfo::Ptr> InternalSelectSessionFromDbByUid(const std::string& userid);
            //修改数据库会话信息
            void InternalUpdateSessionFromDb(SessionInfo& session);
            //通过会话id删除数据库会话
            void InternalRemoveSessionFromDbBySid(const std::string& sessionid);
            //通过用户id删除数据库会话
            void InternalRemoveSessionFromDbByUid(const std::string& userid);
            //向redis添加会话缓存
            void InternalInsertSessionIntoRedis(SessionInfo& session);
            //从redis获取会话缓存
            SessionInfo::Ptr InternalSelectSessionFromRedisBySid(const std::string& sessionid);
            //通过会话id删除缓存信息
            void InternalRemoveSessionFromRedisBySid(const std::string& sessionid);
            //通过会话ID获取缓存key
            std::string InternalGetCacheKey(const std::string &sessionid);
        private:
            static const std::string _CachePrefix;
            static const int _CacheExpire = 3600; //缓存过期时间
            static const std::string _FieldSessionId;
            static const std::string _FieldUserId;
            static const std::string _FieldPrimaryKey;
            //缓存中保存会话自己的主键(数据库Id),命中缓存后Update才能按Id更新
            odb::database& _Database;
            std::shared_ptr<sw::redis::Redis> _Redis;
            std::shared_ptr<RemoveCache> _removehandle;//为空表示不做延迟删除缓存同步
    };
}
