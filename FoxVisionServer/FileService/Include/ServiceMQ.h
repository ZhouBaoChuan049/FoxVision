#pragma once
#include "../../../CppMicroSeed/Include/FastDFS.h"
#include "../../../CppMicroSeed/Include/MessageQueue.h"
#include "ServiceData.h"
namespace FileService{
    class FileRemoveMQ{
    public:
        using Ptr = std::shared_ptr<FileRemoveMQ>;
        FileRemoveMQ(
            //在实例化_subscriber的时候需要先构造对象,声明交换机和队列,订阅队列消息
            const ServiceData::Ptr& ServiceDataHandle,
            const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MQClient,
            const MicroSeedMessageQueue::DeclareSetting& MQSettings
        );
    private:
        void InternalCallBack(const char* body,size_t len);
    private:
        //业务层数据操作对象：获取/删除/新增文件元数据
        ServiceData::Ptr _ServiceDataHandle;
        //消息队列订阅者对象：对文件删除消息进行处理
        MicroSeedMessageQueue::Subscriber::Ptr _MQSubscriber;
    };
}