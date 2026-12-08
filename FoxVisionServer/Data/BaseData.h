#pragma once
#include <string>
#include <cstddef> 
#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/nullable.hxx>
#include <odb/core.hxx>

namespace FoxVisionData{
#pragma db object table("SessionMetaTable")
    class SessionInfo{
    public:
        using Ptr = std::shared_ptr<SessionInfo>;
        SessionInfo();
        SessionInfo(
            unsigned long long id,
            std::string sessionid,
            odb::nullable<std::string> userid
        );
        void SetSessionId(const std::string& sessionid);
        void SetUserId(const odb::nullable<std::string>& userid);
        unsigned long long GetId() const;
        const std::string& GetSessionId() const;
        const odb::nullable<std::string>& GetUserId() const;
    private:
        friend class odb::access;
        #pragma db id auto
        unsigned long long _Id ; 
        #pragma db unique
        #pragma db type("VARCHAR(64)")
        std::string _SessionId ;
        #pragma db unique
        #pragma db type("VARCHAR(64)")
        odb::nullable<std::string> _UserId ;
    };
#pragma db object table("FileMetaTable")
    class FileInfo{
    public:
        using Ptr = std::shared_ptr<FileInfo>;
        FileInfo();
        FileInfo(unsigned long long id,
            std::string fileid,
            std::string uploaduid,
            std::string path,
            unsigned int size,
            std::string mime
        );
        unsigned long long GetId() const;
        unsigned int GetFileSize() const;
        const std::string& GetFileId() const;
        const std::string& GetUploadUid() const;
        const std::string& GetStoragePath() const;
        const std::string& GetFileMime() const;
        
        void SetFileId(const std::string& FileId);
        void SetUploadUid(const std::string& UploadUid);
        void SetStoragePath(const std::string& StoragePath);
        void SetFileSize(unsigned int FileSize);
        void SetFileMime(const std::string& FileMime);
    private:
        friend class odb::access;
        #pragma db id auto
        unsigned long long _Id ; 
        #pragma db unique
        #pragma db type("VARCHAR(64)")
        std::string _FileId ;
        #pragma db index 
        #pragma db type("VARCHAR(64)")
        std::string _UpLoadUid ;
        #pragma db type("VARCHAR(128)")
        std::string _StoragePath ;
        unsigned int _FileSize ;
        #pragma db type("VARCHAR(16)")
        std::string _FileMime ;
    };

#pragma db view object(SessionInfo) \
                        query((?))
    struct SessionPtr{
        using Ptr = std::shared_ptr<SessionPtr>;
        std::shared_ptr<SessionInfo> session;
    };
}
