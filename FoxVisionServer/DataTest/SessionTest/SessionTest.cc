#include "../../Data/Include/Session.h"
int main(){
    //0.初始化日志
    MicroSeedLog::MicroSeedLogInit();
    //1. 实例化消息队列客户端对象
    const std::string Url = "amqp://admin:123456@dev-rabbitmq:5672";
    MicroSeedMessageQueue::DeclareSetting Setting = {
        .ExchangeName = "TestFoxVisionExchange",
        .ExchangeType = "delayed",
        .QueueName = "TestSimpleQueue",
        .BindAndRouteKey = "TestBindKey"
    };
    auto MqClient = MicroSeedMessageQueue::MessageQueueFactory::Create<MicroSeedMessageQueue::MessageQueueClient>(Url);
    //2. 实例化数据库操作对象
    MicroSeedODB::MysqlSettings Mysqlsettings{ .db = "FoxVisionTest"};
    std::unique_ptr<odb::mysql::database>  MysqlHandler = MicroSeedODB::ODBFactory::CreateOdbMysqlObject(Mysqlsettings);
    //3. 实例化缓存操作对象
    MicroSeedRedispp::RedisSettings Redissettings = {
        .host = "dev-redis",
        .passwd = "123456",
        .connection_pool_size = 3
    };
    std::shared_ptr<sw::redis::Redis> RedisHandler = MicroSeedRedispp::RedisFactory::create(Redissettings);
    try{
        //4. 进行功能测试
        //队列参数在RabbitMQ里不能原地修改,先删掉上次运行残留的队列,
        //后面构造SessionData时会按当前参数重新声明。
        //必须放在构造SessionData之前,否则会把刚建好的订阅一起删掉。
        MqClient->RemoveQueue("DeleteCacheQueue");
        MqClient->RemoveQueue("DlxDeleteCacheQueue");
        {
            // 清理上次运行残留的数据,避免唯一索引冲突
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx,MqClient);
            SessionHandler.RemoveBySid("SessionId-1");
            MysqlTx.commit();
        }
        {
            // 新增会话数据（看看数据库中数据是否新增正常）
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx,MqClient);
            FoxVisionData::SessionInfo info("SessionId-1", odb::nullable<std::string>("Userid-1"));
            SessionHandler.Insert(info);
            std::cout<<"插入数据成功"<<std::endl;
            MysqlTx.commit();
        }
        {
            // 获取会话数据（先看获取的数据是否正确，再看缓存中是否已有数据）
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx,MqClient);
            FoxVisionData::SessionInfo::Ptr session = SessionHandler.SelectBySid("SessionId-1");
            if(session){
                std::cout<< session->GetSessionId() <<std::endl;
                std::cout<< session->GetId() <<std::endl;
                if(session->GetUserId()){
                    std::cout<< session->GetUserId().get() <<std::endl;
                }
            }else {
                std::cout<< "没有查找到数据" <<std::endl;
            }
            MysqlTx.commit();
        }
        {
            // 更新会话数据（设置会话用户ID，清空会话用户ID；看看缓冲中的数据是否被删除，以及是否会收到延迟删除消息）
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx,MqClient);
            FoxVisionData::SessionInfo::Ptr session = SessionHandler.SelectBySid("SessionId-1");
            if(!session){
                std::cout<<"没有查找到数据" <<std::endl;
                return 0;
            }
            session->SetUserId(odb::nullable<std::string>("User-2"));
            SessionHandler.Update(*session);
            std::cout<<"更新数据成功"<<std::endl;
            MysqlTx.commit();
        }
        {
            // 删除会话数据
            //（通过会话ID删除，看看缓冲中的数据是否被删除，以及是否会收到延迟删除消息）
            odb::transaction MysqlTx(MysqlHandler->begin());
            auto RedisTx = RedisHandler->transaction();
            FoxVisionData::SessionData SessionHandler(MysqlTx,RedisTx,MqClient);
            SessionHandler.RemoveBySid("SessionId-1");
            std::cout<<"删除数据成功"<<std::endl;
            MysqlTx.commit();
        }
    }catch(std::exception& e){
        std::cout<<e.what()<<std::endl;
    }

    
    return 0;
}