#include "BaseData.h"

#include <utility>

namespace FoxVisionData{
    //SessionInfo###########################################################################
    SessionInfo::SessionInfo() = default;
    SessionInfo::SessionInfo(
        std::string sessionid,
        odb::nullable<std::string> userid
    ):_SessionId(std::move(sessionid))
     ,_UserId(std::move(userid)){}

    void SessionInfo::SetSessionId(const std::string& sessionid){ _SessionId = sessionid; }
    void SessionInfo::SetUserId(const odb::nullable<std::string>& userid){ _UserId = userid; }
    unsigned long long SessionInfo::GetId() const{ return _Id; }
    void SessionInfo::SetId(unsigned long long id){ _Id = id; }
    const std::string& SessionInfo::GetSessionId() const{ return _SessionId; }
    const odb::nullable<std::string>& SessionInfo::GetUserId() const{ return _UserId; }
    //SessionInfo End###########################################################################

    //FileInfo###########################################################################
    FileInfo::FileInfo() = default;
    FileInfo::FileInfo(std::string fileid,
        std::string uploaduid,
        std::string path,
        unsigned int size,
        std::string mime
    ): FileInfo(0,
        std::move(fileid),
        std::move(uploaduid),
        std::move(path),
        size,
        std::move(mime)){}
    FileInfo::FileInfo(unsigned long long id,
        std::string fileid,
        std::string uploaduid,
        std::string path,
        unsigned int size,
        std::string mime
    ): _Id(id)
     , _FileId(std::move(fileid))
     , _UpLoadUid(std::move(uploaduid))
     , _StoragePath(std::move(path))
     , _FileSize(size)
     , _FileMime(std::move(mime)){}

    unsigned long long FileInfo::GetId() const{ return _Id; }
    unsigned int FileInfo::GetFileSize() const{ return _FileSize; }
    const std::string& FileInfo::GetFileId() const{ return _FileId; }
    const std::string& FileInfo::GetUploadUid() const{ return _UpLoadUid; }
    const std::string& FileInfo::GetStoragePath() const{ return _StoragePath; }
    const std::string& FileInfo::GetFileMime() const{ return _FileMime; }
    void FileInfo::SetFileId(const std::string& FileId){ _FileId = FileId; }
    void FileInfo::SetUploadUid(const std::string& UploadUid){ _UpLoadUid = UploadUid; }
    void FileInfo::SetStoragePath(const std::string& StoragePath){ _StoragePath = StoragePath; }
    void FileInfo::SetFileSize(unsigned int FileSize){ _FileSize = FileSize; }
    void FileInfo::SetFileMime(const std::string& FileMime){ _FileMime = FileMime; }
    //FileInfo###########################################################################
}
