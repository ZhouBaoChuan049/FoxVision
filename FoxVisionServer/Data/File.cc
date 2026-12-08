#include "File.h"

namespace FoxVisionData{
    FileData::FileData(odb::transaction &tnx)
        :_db(tnx.database()){}
    void FileData::Insert(FileInfo& file){ _db.persist(file);}
    void FileData::Update(FileInfo& file){_db.update(stu);}
    void FileData::Remove(const std::string& fileid){
        typedef odb::query<FileData> Query;//WHERE字句构造器
        _db.erase_query<FileData>(Query::_FileId == fileid);
    }
    FileInfo::Ptr FileData::SelectById(const std::string& fileid){
        typedef odb::query<FileData> QueryFile;
        //理解为 Student 对象对应的 WHERE 子句构造器
        auto file = db.query_one<FileData>(QueryFile::_FileId == fileid);
        FileInfo::Ptr ret(file);
        return ret;
    }
}