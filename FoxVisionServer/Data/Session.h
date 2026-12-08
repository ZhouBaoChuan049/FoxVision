#include "BaseData.h"
#include "BaseData-odb.hxx"
#include "../../CppMicroSeed/Include/Odb.h"
#include "../../CppMicroSeed/Include/Redispp.h"
#include "../../CppMicroSeed/Include/MessageQueue.h"
#include "../../CppMicroSeed/Include/Log.h"
namespace FoxVisionData{
    class SessionData{
        public:
            using Ptr = std::shared_ptr<SessionData>;
            SessionData(odb::transaction& mtx, sw::redis::Transaction& rtx);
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
            void InsertIntoDb(SessionInfo& session);
            //从数据库获取会话信息通过会话id或者是用户id
            SessionInfo::Ptr SelectFromDbBySid(const std::string& sessionid);
            std::vector<SessionInfo::Ptr> SelectFromDbByUid(const std::string& userid);
            //修改数据库会话信息
            void UpdateSessionFromDb(SessionInfo& session);
            //通过会话id删除数据库会话
            void RemoveSessionBySid(const std::string& sessionid);
            //通过用户id删除数据库会话
            void RemoveSessionByUid(const std::string& userid);
            //向redis添加会话缓存
            void InsertSessionIntoRedis(SessionInfo& session);
            //从redis获取会话缓存   
            SessionInfo::Ptr SelectSessionFromRedis(const std::string& sessionid);
            //通过会话id删除缓存信息
            void RemoveFromRedisBySid(const std::string& sessionid);
            //通过会话ID获取缓存key
            std::string getCacheKey(const std::string &sessionid);
            //发布会话延迟删除消息
            void PublishSessionDeleteMessage(const std::vector<std::string>& sessionids);
        private:
            static const std::string _CachePrefix;
            static const int _CacheExpire = 3600; //缓存过期时间
            static const std::string _FieldSessionId;
            static const std::string _FieldUserId;
            odb::database& _Database;
            const sw::redis::Redis& _Redis;
            MicroSeedMessageQueue::Publisher::Ptr _MessageQueue;
    };
}