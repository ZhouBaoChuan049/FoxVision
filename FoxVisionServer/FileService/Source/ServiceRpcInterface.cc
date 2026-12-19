#include "../Include/ServiceRpcInterface.h"

namespace FileService{
    FileRpcServiceImpl::FileRpcServiceImpl(const ServiceData::Ptr& ServiceDataHandle)
        : _ServiceDataHandle(ServiceDataHandle){}
    void FileRpcServiceImpl::UploadPhoto(
        google::protobuf::RpcController* controller,
        const ::APIMessage::UploadImageReq* request,
        ::APIMessage::UploadImageRsp* response,
        ::google::protobuf::Closure* done){
    }
    void FileRpcServiceImpl::DownloadPhoto(
        google::protobuf::RpcController* controller,
        const ::APIMessage::DownloadImageReq* request,
        ::APIMessage::DownloadImageRsp* response,
        ::google::protobuf::Closure* done){
    }
    void FileRpcServiceImpl::UploadVideo(
        google::protobuf::RpcController* controller,
        const ::APIMessage::HttpUploadVideoReq* request,
        ::APIMessage::HttpUploadVideoRsp* response,
        ::google::protobuf::Closure* done){
    }
    void FileRpcServiceImpl::DownloadVideo(
        google::protobuf::RpcController* controller,
        const ::APIMessage::DownloadVideoReq* request,
        ::APIMessage::DownloadVideoRsp* response,
        ::google::protobuf::Closure* done){
    }
}
