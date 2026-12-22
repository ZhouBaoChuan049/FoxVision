#pragma once
#include <exception>
#include <string>

namespace FoxVisionError {

enum class FoxVisionError {
    Success = 0,
    InvalidSession,
    UploadFileToFdfsFailed,
    DatabaseOpFailed,
    UnknownError,
    FileNotFound,
    DownloadFileFromFdfsFailed
};

inline const char *FoxVisionErrorToString(FoxVisionError Err) {
    switch (Err) {
        case FoxVisionError::Success: return "处理成功";
        case FoxVisionError::InvalidSession: return "会话无效";
        case FoxVisionError::UploadFileToFdfsFailed: return "文件上传失败";
        case FoxVisionError::DatabaseOpFailed: return "数据操作失败";
        case FoxVisionError::UnknownError: return "未知错误";
        case FoxVisionError::FileNotFound: return "文件不存在";
        case FoxVisionError::DownloadFileFromFdfsFailed: return "文件下载失败";
    }
    return "未知错误";
}

class FoxVisionException : public std::exception {
    public:
        FoxVisionException(FoxVisionError Err) : _Err(Err) {}
        const char *what() const noexcept override {
            return FoxVisionErrorToString(_Err);
        }
        FoxVisionError ErrCode() const noexcept {
            return _Err;
        }
    private:
        FoxVisionError _Err;
};

}