#pragma once

#include "BaseData.h"
#include "BaseData-odb.hxx"
#include "../../../CppMicroSeed/Include/Odb.h"

namespace FoxVisionData{
    class FileData{
        public:
            using Ptr = std::shared_ptr<FileData>;
            FileData(odb::transaction &trans);
            void Insert(FileInfo& file);
            void Update(FileInfo& file);
            void Remove(const std::string& fileid);
            FileInfo::Ptr SelectById(const std::string& fileid);
        private:
            odb::database& _db;
    };
}
