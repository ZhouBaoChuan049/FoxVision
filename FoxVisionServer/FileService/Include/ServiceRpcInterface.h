#include "../build/File.pb.h"
#include "../build/Base.pb.h"
#include "ServiceData.h"
namespace FileService{
    class FileRpcServiceImpl : public APIMessage::FileService {
    public:
        FileRpcServiceImpl(const ServiceData::Ptr& _ServiceDataHandle);
        void UploadPhoto(
            google::protobuf::RpcController* controller,
            const ::APIMessage::UploadImageReq* request,
            ::APIMessage::UploadImageRsp* response,
            ::google::protobuf::Closure* done);
        void DownloadPhoto(
            google::protobuf::RpcController* controller,
            const ::APIMessage::DownloadImageReq* request,
            ::APIMessage::DownloadImageRsp* response,
            ::google::protobuf::Closure* done);
        void UploadVideo(
            google::protobuf::RpcController* controller,
            const ::APIMessage::UploadVideoReq* request,
            ::APIMessage::UploadVideoRsp* response,
            ::google::protobuf::Closure* done);
        void DownloadVideo(
            google::protobuf::RpcController* controller,
            const ::APIMessage::DownloadVideoReq* request,
            ::APIMessage::DownloadVideoRsp* response,
            ::google::protobuf::Closure* done);
    private:
        static constexpr size_t UuidLength = 16;//生成对外文件id的长度
        ServiceData::Ptr _ServiceDataHandle;
    };
}