#include "../Include/ServiceRpcInterface.h"
#include "../../Common/Error.h"
#include "../../../CppMicroSeed/Include/Util.h"
#include "../../../CppMicroSeed/Include/FastDFS.h"
#include <brpc/closure_guard.h>
namespace FileService{
    using ErrorCode = FoxVisionError::FoxVisionError;
    using FoxVisionError::FoxVisionException;
    FileRpcServiceImpl::FileRpcServiceImpl(const ServiceData::Ptr& ServiceDataHandle)
        : _ServiceDataHandle(ServiceDataHandle){}
    void FileRpcServiceImpl::UploadPhoto(
        google::protobuf::RpcController* controller,
        const ::APIMessage::UploadImageReq* request,
        ::APIMessage::UploadImageRsp* response,
        ::google::protobuf::Closure* done){
            brpc::ClosureGuard DoneGuard(done);
            //请求id先取出来,catch里也要用它填充响应
            const std::string& reqid = request->requestid();
            try{
                //从请求中获取请求元素,上传请求里的FileId是空值,不使用
                const std::string& sesid = request->sessionid();
                const ::APIMessage::FileInfo& finfo = request->fileinfo();
                const std::string& fmime = finfo.filemime();
                const std::string& fdata = finfo.filedata();
                //查询获得上传者的用户id
                std::optional<std::string> uid = _ServiceDataHandle->GetSessionUser(sesid);
                if(!uid)
                    throw FoxVisionException(ErrorCode::InvalidSession);
                //上传Fdfs存储
                size_t filesize = fdata.size();
                std::optional<std::string> filepath = MicroSeedFastDFS::FastDFSClient::UploadFromBuff(fdata);
                if(!filepath)
                    throw FoxVisionException(ErrorCode::UploadFileToFdfsFailed);
                //生成文件id并向数据库新增文件元信息
                std::string fileid = MicroSeedUtil::RandomUtil::RandomCode(UuidLength, MicroSeedUtil::CodeType::MIX);
                FoxVisionData::FileInfo file;
                file.SetFileId(fileid);
                file.SetFileMime(fmime);
                file.SetFileSize(filesize);
                file.SetStoragePath(*filepath);
                file.SetUploadUid(*uid);
                if(_ServiceDataHandle->NewFileMeta(file) == false)
                    throw FoxVisionException(ErrorCode::DatabaseOpFailed);
                //设置响应
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::Success));
                response->set_errormessage(FoxVisionError::FoxVisionErrorToString(ErrorCode::Success));
                response->mutable_result()->set_fileid(fileid);
            }catch(FoxVisionException& e){
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(e.ErrCode()));
                response->set_errormessage(e.what());
            }catch(std::exception& e){
                //未预期的异常,统一返回未知错误
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::UnknownError));
                response->set_errormessage(e.what());
            }
    }
    void FileRpcServiceImpl::DownloadPhoto(
        google::protobuf::RpcController* controller,
        const ::APIMessage::DownloadImageReq* request,
        ::APIMessage::DownloadImageRsp* response,
        ::google::protobuf::Closure* done){
            brpc::ClosureGuard DoneGuard(done);
            //请求id先取出来,catch里也要用它填充响应
            const std::string& reqid = request->requestid();
            try{
                //从请求中获取请求元素
                const std::string& sesid = request->sessionid();
                const std::string& fileid = request->fileid();
                //查询获得请求者的用户id
                std::optional<std::string> uid = _ServiceDataHandle->GetSessionUser(sesid);
                if(!uid)
                    throw FoxVisionException(ErrorCode::InvalidSession);
                //从数据库通过文件id查询文件信息
                FoxVisionData::FileInfo::Ptr finfo = _ServiceDataHandle->SelectFileMeta(fileid);
                if(!finfo)
                    throw FoxVisionException(ErrorCode::FileNotFound);
                //通过文件信息中的存储路径,从Fdfs下载文件数据到内存
                std::string fdata;
                if(MicroSeedFastDFS::FastDFSClient::DownloadToBuff(finfo->GetStoragePath(), fdata) == false)
                    throw FoxVisionException(ErrorCode::DownloadFileFromFdfsFailed);
                //设置响应
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::Success));
                response->set_errormessage(FoxVisionError::FoxVisionErrorToString(ErrorCode::Success));
                auto *result = response->mutable_result();
                result->set_fileid(finfo->GetFileId());
                result->set_uploader(finfo->GetUploadUid());
                result->set_filemime(finfo->GetFileMime());
                result->set_filesize(static_cast<int>(finfo->GetFileSize()));
                result->set_filedata(fdata);
            }catch(FoxVisionException& e){
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(e.ErrCode()));
                response->set_errormessage(e.what());
            }catch(std::exception& e){
                //未预期的异常,统一返回未知错误
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::UnknownError));
                response->set_errormessage(e.what());
            }
    }
    void FileRpcServiceImpl::UploadVideo(
        google::protobuf::RpcController* controller,
        const ::APIMessage::UploadVideoReq* request,
        ::APIMessage::UploadVideoRsp* response,
        ::google::protobuf::Closure* done){
            brpc::ClosureGuard DoneGuard(done);
            //请求id先取出来,catch里也要用它填充响应
            const std::string& reqid = request->requestid();
            try{
                //从请求中获取请求元素
                const std::string& sesid = request->sessionid();
                const ::APIMessage::FileInfo& finfo = request->fileinfo();
                const std::string& fmime = finfo.filemime();
                const std::string& fdata = finfo.filedata();
                //查询获得上传者的用户id
                std::optional<std::string> uid = _ServiceDataHandle->GetSessionUser(sesid);
                if(!uid)
                    throw FoxVisionException(ErrorCode::InvalidSession);
                //上传Fdfs存储
                size_t filesize = fdata.size();
                std::optional<std::string> filepath = MicroSeedFastDFS::FastDFSClient::UploadFromBuff(fdata);
                if(!filepath)
                    throw FoxVisionException(ErrorCode::UploadFileToFdfsFailed);
                //生成文件id并向数据库新增文件元信息
                std::string fileid = MicroSeedUtil::RandomUtil::RandomCode(UuidLength, MicroSeedUtil::CodeType::MIX);
                FoxVisionData::FileInfo file;
                file.SetFileId(fileid);
                file.SetFileMime(fmime);
                file.SetFileSize(filesize);
                file.SetStoragePath(*filepath);
                file.SetUploadUid(*uid);
                if(_ServiceDataHandle->NewFileMeta(file) == false)
                    throw FoxVisionException(ErrorCode::DatabaseOpFailed);
                //设置响应
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::Success));
                response->set_errormessage(FoxVisionError::FoxVisionErrorToString(ErrorCode::Success));
                response->mutable_result()->set_fileid(fileid);
            }catch(FoxVisionException& e){
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(e.ErrCode()));
                response->set_errormessage(e.what());
            }catch(std::exception& e){
                //未预期的异常,统一返回未知错误
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::UnknownError));
                response->set_errormessage(e.what());
            }
    }
    void FileRpcServiceImpl::DownloadVideo(
        google::protobuf::RpcController* controller,
        const ::APIMessage::DownloadVideoReq* request,
        ::APIMessage::DownloadVideoRsp* response,
        ::google::protobuf::Closure* done){
            brpc::ClosureGuard DoneGuard(done);
            //请求id先取出来,catch里也要用它填充响应
            const std::string& reqid = request->requestid();
            try{
                //从请求中获取请求元素
                const std::string& sesid = request->sessionid();
                const std::string& fileid = request->fileid();
                //查询获得请求者的用户id
                std::optional<std::string> uid = _ServiceDataHandle->GetSessionUser(sesid);
                if(!uid)
                    throw FoxVisionException(ErrorCode::InvalidSession);
                //从数据库通过文件id查询文件信息
                FoxVisionData::FileInfo::Ptr finfo = _ServiceDataHandle->SelectFileMeta(fileid);
                if(!finfo)
                    throw FoxVisionException(ErrorCode::FileNotFound);
                //通过文件信息中的存储路径,从Fdfs下载文件数据到内存
                std::string fdata;
                if(MicroSeedFastDFS::FastDFSClient::DownloadToBuff(finfo->GetStoragePath(), fdata) == false)
                    throw FoxVisionException(ErrorCode::DownloadFileFromFdfsFailed);
                //设置响应
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::Success));
                response->set_errormessage(FoxVisionError::FoxVisionErrorToString(ErrorCode::Success));
                auto *result = response->mutable_result();
                result->set_fileid(finfo->GetFileId());
                result->set_uploader(finfo->GetUploadUid());
                result->set_filemime(finfo->GetFileMime());
                result->set_filesize(static_cast<int>(finfo->GetFileSize()));
                result->set_filedata(fdata);
            }catch(FoxVisionException& e){
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(e.ErrCode()));
                response->set_errormessage(e.what());
            }catch(std::exception& e){
                //未预期的异常,统一返回未知错误
                response->set_requestid(reqid);
                response->set_errorcode(static_cast<int>(ErrorCode::UnknownError));
                response->set_errormessage(e.what());
            }
    }
}
