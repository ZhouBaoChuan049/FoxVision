#include "../Include/ServiceMQ.h"
namespace FileService{
    FileRemoveMQ::FileRemoveMQ(
    //在实例化_subscriber的时候需要先构造对象,声明交换机和队列,订阅队列消息
        const ServiceData::Ptr& ServiceData,
        const MicroSeedMessageQueue::MessageQueueClient::MQPtr& MQClient,
        const MicroSeedMessageQueue::DeclareSetting& MQSettings
    ):_ServiceDataHandle(ServiceData),
      _MQSubscriber(
        MicroSeedMessageQueue::
            MessageQueueFactory::
                Create<MicroSeedMessageQueue::Subscriber>
                    (MQClient,MQSettings)){
                        _MQSubscriber->consume(
                            std::bind(
                                &FileRemoveMQ::InternalCallBack,
                                this,
                                std::placeholders::_1,
                                std::placeholders::_2
                            )
                        );
                    }
    void FileRemoveMQ::InternalCallBack(const char* body,size_t len){
        APIMessage::DeleteFileMsg Msg;
        bool Ret = Msg.ParseFromArray(body,len);
        if(Ret == false){
            ERR("文件删除消息反序列化失败!");
            return;
        }
        //我们定义repeated string FileIds = 1;是repeated,所以一条消息就是数组
        for(int i = 0 ; i < Msg.FileIds_size(); i ++){
            FoxVisionData::FileInfo::Ptr file = _ServiceDataHandle->SelectFileMeta(Msg.FileIds(i));
            if(file.get() == nullptr){
                ERR("文件id:{}对应的文件元信息不存在",Msg.FileIds(i));
                continue;
            } 
            MicroSeedFastDFS::FastDFSClient::Remove(file->GetFileId());
            _ServiceDataHandle->RemoveFileMeta(file->GetFileId());
            DBG("文件删除完毕[{}]",file->GetFileId());
        }
    }
}