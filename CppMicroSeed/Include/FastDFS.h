#pragma once
//fastcommon/common_define.h 里有 #define byte signed char,
//会污染标准库里的 std::byte 等符号,导致 cstddef/functional/fmt/amqpcpp 全部编译失败.
//处理办法:先让标准库头文件包含并解析完,再包含 fastdfs 相关头,最后取消这个宏.
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>
extern "C" {
    #include <fastdfs/fdfs_client.h>
    #include <fastcommon/logger.h>
}
#undef byte
//common_define.h 还定义了 likely/unlikely 宏,会破坏 boost::date_time 里的同名函数
#ifdef likely
#undef likely
#endif
#ifdef unlikely
#undef unlikely
#endif
namespace MicroSeedFastDFS{
    struct FastDFSSetting{
        std::vector<std::string> TrackerServers;
        //我们可以定义多个Tracker服务的地址
        int ConnectTimeout = 30;
        int NetworkTimeout = 60;
        bool IsUsingConnectionPool = true;
        int ConnectionPoolMaxIdleTime = 3600;
        //连接池中空闲连接的最长存活时间
    };
    class FastDFSClient{
    public:
        using Ptr = std::shared_ptr<FastDFSClient>;
        static void Init(const FastDFSSetting& settings);
        static void Destroy();
        static std::optional<std::string> UploadFromBuff(const std::string& buff);
        static std::optional<std::string> UploadFromFile(const std::string& path);
        static bool DownloadToBuff(const std::string& fileid, std::string& buff);
        static bool DownloadToFile(const std::string& fileid, const std::string& path);
        static bool Remove(const std::string& fileid);
    };
}
