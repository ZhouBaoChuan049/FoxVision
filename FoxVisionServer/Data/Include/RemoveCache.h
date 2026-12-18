#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "BaseData.h"
#include "BaseData-odb.hxx"
#include "../../../CppMicroSeed/Include/Odb.h"
#include "../../../CppMicroSeed/Include/Redispp.h"
#include "../../../CppMicroSeed/Include/MessageQueue.h"
#include "../../../CppMicroSeed/Include/Log.h"

namespace FoxVisionData{
    class RemoveCache{
        public:
            using Ptr = std::shared_ptr<RemoveCache>;
            RemoveCache(
                const std::shared_ptr<sw::redis::Redis>& redis,
                const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MqClient
            );
            void Sync(const std::vector<std::string>& keys);
        private:
            void InternalCallBack(const char* body, size_t len);
        private:
            std::shared_ptr<sw::redis::Redis> _Redis;
            MicroSeedMessageQueue::Publisher::Ptr _Publisher;
            MicroSeedMessageQueue::Subscriber::Ptr _Subscriber;
    };
    class RemoveCacheFactory{
    public:
        template<typename ... Args>
        static RemoveCache::Ptr Create(Args&& ... args){
            return std::make_shared<RemoveCache>(std::forward<Args>(args)...);
            //后面三个.是参数包展开
            //相当于:  std::forward<int>(arg1),
            //        std::forward<const char*>(arg2),
            //        std::forward<double>(arg3)
        }
    };
}
