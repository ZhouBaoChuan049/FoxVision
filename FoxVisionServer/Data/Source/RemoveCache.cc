#include "RemoveCache.h"
#include <utility>
#include "Message.pb.h"
namespace FoxVisionData{
    RemoveCache::RemoveCache(
        const std::shared_ptr<sw::redis::Redis>& redis,
        const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
    ):_Redis(redis){
        MicroSeedMessageQueue::DeclareSetting settings{
            "DeleteCacheExchange",
            "delayed",
            "DeleteCacheQueue",
            "DeleteCacheKey",
            5000
        };
        _Publisher = std::make_shared<MicroSeedMessageQueue::Publisher>(MqClient, settings);
        _Subscriber = std::make_shared<MicroSeedMessageQueue::Subscriber>(MqClient, settings);
        _Subscriber->subscribe(std::bind(
            &RemoveCache::InternalCallBack,
            this,
            std::placeholders::_1,
            std::placeholders::_2
        ));
    }
    void RemoveCache::Sync(const std::vector<std::string>& keys){
        if(keys.empty())
            return;
        APIMessage::DeleteCacheMsg msg;
        for(const auto& key : keys){
            _Redis->del(key);
            msg.add_keys(key);
        }
        //先删除掉所有缓存中的相关的key的缓存
        //然后发布消息等待延迟缓存删除
        _Publisher->publish(msg.SerializeAsString());
    }
    void RemoveCache::InternalCallBack(const char* body, size_t len){
        APIMessage::DeleteCacheMsg msg;
        bool ret = msg.ParseFromArray(body, static_cast<int>(len));
        if(ret == false){
            ERR("收到缓存同步消息,但是消息的反序列化失败!");
            return;
        }
        for(int i = 0 ; i < msg.keys_size();i ++){
            try{
                _Redis->del(msg.keys(i));
            }catch(std::exception& e){
                ERR("删除缓存[{}]失败:{}",msg.keys(i),e.what());
            }
        }
    }

}
