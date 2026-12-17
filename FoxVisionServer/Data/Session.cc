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
    SessionData::SessionData(
        odb::transaction& mtx,
        sw::redis::Transaction& rtx,
        const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
    ): _Database(mtx.database())
     , _Redis(std::make_shared<sw::redis::Redis>(rtx.redis()))
     , _removehandle(_Redis, MqClient){}
    void SessionData::Insert(SessionInfo& session){
        InsertIntoDb(session);
    }
    void SessionData::Update(SessionInfo& session){
        auto ss = SelectSessionFromDbBySid(session.GetSessionId());
        if(!ss){
            InsertIntoDb(session);
            return;
        }
        //双写策略
        UpdateSessionFromDb(session);
        RemoveSessionFromRedisBySid(session.GetSessionId());
        _removehandle.Sync({getCacheKey(session.GetSessionId())});
    }
    void SessionData::RemoveBySid(const std::string& sessionid){
        RemoveSessionFromDbBySid(sessionid);
        RemoveSessionFromRedisBySid(sessionid);
        _removehandle.Sync({getCacheKey(sessionid)});
    }
    void SessionData::RemoveByUid(const std::string& userid){
        std::vector<SessionInfo::Ptr> sessions = SelectSessionFromDbByUid(userid);
        if(sessions.empty())
            return;
        std::vector<std::string> cacheKeys;
        for (const auto& session : sessions) {
            DBG("删除用户{}原有的会话{}", userid, session->GetSessionId());
            cacheKeys.push_back(getCacheKey(session->GetSessionId()));
            RemoveSessionFromRedisBySid(session->GetSessionId());
        }
        _removehandle.Sync(cacheKeys);
        RemoveSessionFromDbByUid(userid);
    }
    SessionInfo::Ptr SessionData::SelectBySid(const std::string& sessionid){
        auto session = SelectSessionFromRedisBySid(sessionid);
        if (session) {
            return session;
        }
        session = SelectSessionFromDbBySid(sessionid);
        if (session) {
            InsertSessionIntoRedis(*session);
        }
        return session;
    }

    //内部接口
    std::string SessionData::getCacheKey(const std::string &sessionid){
        return _CachePrefix + sessionid;
    }
    void SessionData::InsertIntoDb(SessionInfo& session){
        _Database.persist(session);
    }
    SessionInfo::Ptr SessionData::SelectSessionFromDbBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        SessionInfo::Ptr session(_Database.query_one<SessionInfo>(Query::SessionId == sessionid));
        return session;
    }
    std::vector<SessionInfo::Ptr> SessionData::SelectSessionFromDbByUid(const std::string& userid){
        typedef odb::query<SessionInfo> Query;
        typedef odb::result<SessionInfo> Result;
        Result result = _Database.query<SessionInfo>(Query::UserId == userid);
        std::vector<SessionInfo::Ptr> sessions;
        for (auto& session : result){
            sessions.push_back(std::make_shared<SessionInfo>(session));
        }
        return sessions;
    }
    void SessionData::UpdateSessionFromDb(SessionInfo& session){
        _Database.update(session);
    }
    void SessionData::RemoveSessionFromDbBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::SessionId == sessionid);
    }
    void SessionData::RemoveSessionFromDbByUid(const std::string& userid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::UserId == userid);
        //我这个uid能匹配多条记录会一并删除
    }
    void SessionData::InsertSessionIntoRedis(SessionInfo& session){
        //会话缓存存放两个字段:一个是用户id一个是会话id
        std::string key = getCacheKey(session.GetSessionId());
        std::unordered_map<std::string, std::string> sessionData;
        sessionData[_FieldSessionId] = session.GetSessionId();
        sessionData[_FieldPrimaryKey] = std::to_string(session.GetId());
        if (session.GetUserId()){
            sessionData[_FieldUserId] = session.GetUserId().get();
        }
        _Redis->hmset(key, sessionData.begin(), sessionData.end());
        _Redis->expire(key,std::chrono::seconds(_CacheExpire));
    }
    SessionInfo::Ptr SessionData::SelectSessionFromRedisBySid(const std::string& sessionid){
        std::string key = getCacheKey(sessionid);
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
    void SessionData::RemoveSessionFromRedisBySid(const std::string& sessionid){
        std::string key = getCacheKey(sessionid);
        _Redis->del(key);
    }

}
