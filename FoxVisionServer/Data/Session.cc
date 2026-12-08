#include "Session.h"

namespace FoxVisionData{

    static const std::string _CachePrefix = "FoxVisionSession_";
    static const std::string _FieldSessionId = "sessionId";
    static const std::string _FieldUserId = "userId";
    //业务接口
    SessionData::SessionData(odb::transaction& mtx, sw::redis::Transaction& rtx)
        : _Database(mtx.database()),
          _Redis(rtx.redis())
    {}
    void SessionData::Insert(SessionInfo& session){
        InsertIntoDb(session);
    }
    void SessionData::Update(SessionInfo& session){
        //双写策略
        UpdateSessionFromDb(session);
        RemoveFromRedisBySid(session.GetSessionId());
        PublishSessionDeleteMessage({session.GetSessionId()});
    }
    void SessionData::RemoveBySid(const std::string& sessionid){
        RemoveSessionBySid(sessionid);
        RemoveFromRedisBySid(sessionid);
        PublishSessionDeleteMessage({sessionid});
    }
    void SessionData::RemoveByUid(const std::string& userid){
        std::vector<SessionInfo::Ptr> sessions = SelectFromDbByUid(userid);
        if(sessions.empty())
            return;
        std::vector<std::string> sessionids;
        for (const auto& session : sessions) {
            LOG_DEBUG("删除用户{}原有的会话{}", userid, session->GetSessionId());
            sessionids.push_back(session->GetSessionId());
            RemoveFromRedisBySid(session->GetSessionId());
        }
        PublishSessionDeleteMessage(sessionids);
        RemoveSessionByUid(userid);
    }
    SessionInfo::Ptr SessionData::SelectBySid(const std::string& sessionid){
        auto session = SelectSessionFromRedis(sessionid);
        if (session) {
            return session;
        }
        session = SelectFromDbBySid(sessionid);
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
    SessionInfo::Ptr SessionData::SelectFromDbBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        auto session = _Database.query_one<SessionInfo>(Query::SessionId == sessionid);
        return session;
    }
    std::vector<SessionInfo::Ptr> SessionData::SelectFromDbByUid(const std::string& userid){
        typedef odb::query<SessionPtr> Query;
        typeddef odb::result<SessionPtr> Result;
        Result result = _Database.query<SessionInfo>(Query::UserId == userid);
        std::vector<SessionPtr> sessions;
        for (auto& session : result){
            sessions.push_back(std::make_shared<SessionInfo>(session));
        }
        return sessions;
    }
    void SessionData::UpdateSessionFromDb(SessionInfo& session){
        _Database.update(session);
    }
    void SessionData::RemoveSessionBySid(const std::string& sessionid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::SessionId == sessionid);
    }
    void SessionData::RemoveSessionByUid(const std::string& userid){
        typedef odb::query<SessionInfo> Query;
        _Database.erase_query<SessionInfo>(Query::UserId == userid);
        //我这个uid能匹配多条记录会一并删除
    }
    void SessionData::InsertSessionIntoRedis(SessionInfo& session){
        //会话缓存存放两个字段:一个是用户id一个是会话id
        std::string key = getCacheKey(session.GetSessionId());
        std::unordered_map<std::string, std::string> sessionData;
        sessionData[_FieldSessionId] = session.GetSessionId();
        if (session.GetUserId()){
            sessionData[_FieldUserId] = session.GetUserId().value();
        }
        _Redis.hmset(key, sessionData);
        _Redis.expire(key,std::chrono::seconds(_CacheExpire));
    }
    SessionInfo::Ptr SessionData::SelectSessionFromRedis(const std::string& sessionid){
        std::string key = getCacheKey(sessionid);
        std::unordered_map<std::string, std::string> sessionData;
        _Redis.hgetall(key, std::inserter(sessionData, sessionData.begin()));
        if (sessionData.empty())
            return nullptr;
        SessionInfo::Ptr session = std::make_shared<SessionInfo>();
        if(SessionData.find(_FieldSessionId) != sessionData.end()){
            session->SetSessionId(sessionData[_FieldSessionId]);
        }
        if(SessionData.find(_FieldUserId) != sessionData.end()){
            session->SetUserId(sessionData[_FieldUserId]);
        }
        return session;
    }
    void SessionData::RemoveFromRedisBySid(const std::string& sessionid){
        std::string key = getCacheKey(sessionid);
        _Redis.del(key);
    }
    void SessionData::PublishSessionDeleteMessage(const std::vector<std::string>& sessionids){
        if(sessionids.empty()){
            return;
        }
        APIMessage::DeleteCacheMsg msg;
        for (const auto& sessionid : sessionids) {
            msg.add_keys(sessionid);
        }
        std::string serializedMsg = msg.SerializeAsString();
        _MessageQueue->Publish(serializedMsg);
    }

}