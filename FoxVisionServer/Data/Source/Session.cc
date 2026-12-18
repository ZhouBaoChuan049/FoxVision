#include "Session.h"

#include <chrono>
#include <iterator>
#include <unordered_map>

namespace FoxVisionData{

    const std::string SessionData::_CachePrefix = "FoxVisionSession_";
    const std::string SessionData::_FieldSessionId = "sessionId";
    const std::string SessionData::_FieldUserId = "userId";
    const std::string SessionData::_FieldPrimaryKey = "id";
    const int SessionData::_CacheExpire;
    //业务接口
    //这种方式实例化的对象只能进行新增和获取
    SessionData::SessionData(
        odb::transaction& mtx,
        sw::redis::Transaction& rtx
    ): _Database(mtx.database())
     , _Redis(std::make_shared<sw::redis::Redis>(rtx.redis())){}
    //复用外部已有的缓存同步对象,避免每个实例重复订阅消息队列
    SessionData::SessionData(
        odb::transaction& mtx,
        sw::redis::Transaction& rtx,
        const RemoveCache::Ptr& removesync
    ): _Database(mtx.database())
     , _Redis(std::make_shared<sw::redis::Redis>(rtx.redis()))
     , _removehandle(removesync){}
    //自己创建缓存同步对象
    SessionData::SessionData(
        odb::transaction& mtx,
        sw::redis::Transaction& rtx,
        const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
    ): _Database(mtx.database())
     , _Redis(std::make_shared<sw::redis::Redis>(rtx.redis()))
     , _removehandle(std::make_shared<RemoveCache>(_Redis, MqClient)){}
    void SessionData::Insert(SessionInfo& session){
        InternalInsertIntoDb(session);
    }
    void SessionData::Update(SessionInfo& session){
        auto ss = InternalSelectSessionFromDbBySid(session.GetSessionId());
        if(!ss){
            InternalInsertIntoDb(session);
            return;
        }
        //双写策略
        InternalUpdateSessionFromDb(session);
        InternalRemoveSessionFromRedisBySid(session.GetSessionId());
        if(_removehandle)
            _removehandle->Sync({InternalGetCacheKey(session.GetSessionId())});
    }
    void SessionData::RemoveBySid(const std::string& sessionid){
        InternalRemoveSessionFromDbBySid(sessionid);
        InternalRemoveSessionFromRedisBySid(sessionid);
        if(_removehandle)
            _removehandle->Sync({InternalGetCacheKey(sessionid)});
    }
    void SessionData::RemoveByUid(const std::string& userid){
        std::vector<SessionInfo::Ptr> sessions = InternalSelectSessionFromDbByUid(userid);
        if(sessions.empty())
            return;
        std::vector<std::string> cacheKeys;
        for (const auto& session : sessions) {
            DBG("删除用户{}原有的会话{}", userid, session->GetSessionId());
            cacheKeys.push_back(InternalGetCacheKey(session->GetSessionId()));
            InternalRemoveSessionFromRedisBySid(session->GetSessionId());
        }
        if(_removehandle)
            _removehandle->Sync(cacheKeys);
        InternalRemoveSessionFromDbByUid(userid);
    }
    SessionInfo::Ptr SessionData::SelectBySid(const std::string& sessionid){
        auto session = InternalSelectSessionFromRedisBySid(sessionid);
        if (session) {
            return session;
        }
        session = InternalSelectSessionFromDbBySid(sessionid);
        if (session) {
            InternalInsertSessionIntoRedis(*session);
        }
        return session;
    }

    //内部接口
    std::string SessionData::InternalGetCacheKey(const std::string &sessionid){
        return _CachePrefix + sessionid;
    }
    void SessionData::InternalInsertIntoDb(SessionInfo& session){
        _Database.persist(session);
    }
    SessionInfo::Ptr SessionData::InternalSelectSessionFromDbBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        SessionInfo::Ptr session(_Database.query_one<SessionInfo>(Query::SessionId == sessionid));
        return session;
    }
    std::vector<SessionInfo::Ptr> SessionData::InternalSelectSessionFromDbByUid(const std::string& userid){
        typedef odb::query<SessionInfo> Query;
        typedef odb::result<SessionInfo> Result;
        Result result = _Database.query<SessionInfo>(Query::UserId == userid);
        std::vector<SessionInfo::Ptr> sessions;
        for (auto& session : result){
            sessions.push_back(std::make_shared<SessionInfo>(session));
        }
        return sessions;
    }
    void SessionData::InternalUpdateSessionFromDb(SessionInfo& session){
        _Database.update(session);
    }
    void SessionData::InternalRemoveSessionFromDbBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::SessionId == sessionid);
    }
    void SessionData::InternalRemoveSessionFromDbByUid(const std::string& userid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::UserId == userid);
        //我这个uid能匹配多条记录会一并删除
    }
    void SessionData::InternalInsertSessionIntoRedis(SessionInfo& session){
        //会话缓存存放两个字段:一个是用户id一个是会话id
        std::string key = InternalGetCacheKey(session.GetSessionId());
        std::unordered_map<std::string, std::string> sessionData;
        sessionData[_FieldSessionId] = session.GetSessionId();
        sessionData[_FieldPrimaryKey] = std::to_string(session.GetId());
        if (session.GetUserId()){
            sessionData[_FieldUserId] = session.GetUserId().get();
        }
        _Redis->hmset(key, sessionData.begin(), sessionData.end());
        _Redis->expire(key,std::chrono::seconds(_CacheExpire));
    }
    SessionInfo::Ptr SessionData::InternalSelectSessionFromRedisBySid(const std::string& sessionid){
        std::string key = InternalGetCacheKey(sessionid);
        std::unordered_map<std::string, std::string> sessionData;
        _Redis->hgetall(key, std::inserter(sessionData, sessionData.begin()));
        if (sessionData.empty())
            return nullptr;
        SessionInfo::Ptr session = std::make_shared<SessionInfo>();
        if(sessionData.find(_FieldSessionId) != sessionData.end()){
            session->SetSessionId(sessionData[_FieldSessionId]);
        }
        if(sessionData.find(_FieldUserId) != sessionData.end()){
            session->SetUserId(sessionData[_FieldUserId]);
        }
        if(sessionData.find(_FieldPrimaryKey) != sessionData.end()){
            session->SetId(std::stoull(sessionData[_FieldPrimaryKey]));
        }
        return session;
    }
    void SessionData::InternalRemoveSessionFromRedisBySid(const std::string& sessionid){
        std::string key = InternalGetCacheKey(sessionid);
        _Redis->del(key);
    }

}
