#include "../Include/ServiceData.h"

namespace FileService{
    ServiceData::ServiceData(
        MicroSeedODB::MysqlSettings& Mysqlsettings,
        MicroSeedRedispp::RedisSettings& Redissettings,
        MicroSeedMessageQueue::MessageQueueClient& MqClient){
            _MysqlHandle = MicroSeedODB::ODBFactory::CreateOdbMysqlObject(Mysqlsettings);
            _RedisHandle = MicroSeedRedispp::RedisFactory::create(Redissettings);
            _CacheSync   = FoxVisionData::RemoveCacheFactory::Create(_RedisHandle,MqClient);
    }
    std::optional<std::string> ServiceData::GetSessionUser(const std::string& sessionid){
        try{
            odb::transaction MysqlTx(_MysqlHandle->begin());
            auto RedisTx = _RedisHandle->transaction();
            FoxVisionData::SessionData SessionHandle(MysqlTx,RedisTx,_CacheSync);
            FoxVisionData::SessionInfo::Ptr session = SessionHandle.SelectBySid(sessionid);
            MysqlTx.commit();
            if(!session){
                INF("获取会话{}的用户名称成功",sessionid);
                return session->GetUserId();
            }
        }catch(std::exception& e){
            ERR("获取会话{}的用户名称失败:{}",sessionid,e.what());
        }
        return std::optional<std::string>();
    }
    bool ServiceData::NewFileMeta(FoxVisionData::FileInfo& fileinfo){
        try{
            odb::transaction MysqlTx(_MysqlHandle->begin());
            FoxVisionData::FileData FileHandle(MysqlTx);
            FileHandle.Insert(fileinfo);
            MysqlTx.commit();
            return true;
        }catch(std::exception& e){
            ERR("新增文件元信息失败:{}",e.what());
        }
        return false;
    }
    bool ServiceData::RemoveFileMeta(const std::string& fileid){
        try{
            odb::transaction MysqlTx(_MysqlHandle->begin());
            FoxVisionData::FileData FileHandle(MysqlTx);
            FileHandle.Remove(fileid);
            MysqlTx.commit();
            return true;
        }catch(std::exception& e){
            ERR("删除文件元信息失败:{}",e.what());
        }
        return false;
    }
    FoxVisionData::FileInfo::Ptr ServiceData::SelectFileMeta(const std::string& fileid){
        try{
            odb::transaction MysqlTx(_MysqlHandle->begin());
            FoxVisionData::FileData FileHandle(MysqlTx);
            FoxVisionData::FileInfo::Ptr file = FileHandle.SelectById(fileid);
            MysqlTx.commit();
            if(!file){
                INFO("获取文件元信息成功");
                return file;
            }
        }catch(std::exception& e){
            ERR("获取文件元信息失败:{}",e.what());
        }
        return nullptr;
    }
}