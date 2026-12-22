#include "../../Data/Include/File.h"
int main(){
    MicroSeedODB::MysqlSettings settings = {
        .host = "dev-mysql",
        .passwd = "123456",
        .db = "FoxVisionTest",
        .connection_pool_size = 5
    };
    auto handler = MicroSeedODB::ODBFactory::CreateOdbMysqlObject(settings);
    {
        try{
            odb::transaction tx(handler->begin());
            FoxVisionData::FileData FileHandle(tx);
            //先清理旧数据，避免唯一索引冲突，保证测试可重复执行
            FileHandle.Remove("fileid-1");
            FoxVisionData::FileInfo file("fileid-1","uid-1","path-1",2048,"mime-1");
            FileHandle.Insert(file);
            std::cout<<"数据新增成功"<<std::endl;
            FoxVisionData::FileInfo::Ptr fileptr = FileHandle.SelectById("fileid-1");
            if(fileptr){
                std::cout << "查找数据成功" << std::endl;
                std::cout << "主键ID: "       << fileptr->GetId()          << std::endl;
                std::cout << "文件ID: "       << fileptr->GetFileId()      << std::endl;
                std::cout << "上传用户ID: "   << fileptr->GetUploadUid()   << std::endl;
                std::cout << "存储路径: "     << fileptr->GetStoragePath() << std::endl;
                std::cout << "文件大小: "     << fileptr->GetFileSize()    << std::endl;
                std::cout << "文件MIME: "     << fileptr->GetFileMime()    << std::endl;
            }
            if(fileptr){
                fileptr->SetUploadUid("uid-2");
                fileptr->SetStoragePath("path-2");
                fileptr->SetFileMime("mime-2");
                FileHandle.Update(*fileptr);
                std::cout << "数据更新成功" << std::endl;
            }
            FileHandle.Remove("fileid-1");
            tx.commit();
        }catch(std::exception& e){
            std::cout<<e.what()<<std::endl;
        }
    }
    return 0;
}