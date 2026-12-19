# 最低版本
cmake_minimum_required(VERSION 3.1.3)
# 设置工程项目名称
project(FileService VERSION 1.0)
# 编译选项设置
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -std=c++17")
# 源文件目录
set(Datadir ${CMAKE_CURRENT_SOURCE_DIR}/../Data)
set(Protodir ${CMAKE_CURRENT_SOURCE_DIR}/../Proto)
# 配置阶段立刻生成代码:
#   protoc -> Base.pb.cc/h、File.pb.cc/h
#   odb    -> BaseData-odb.cxx/hxx/ixx、BaseData.sql
execute_process(
    COMMAND protoc -I ${Protodir} --experimental_allow_proto3_optional
            --cpp_out=${CMAKE_CURRENT_BINARY_DIR}
            ${Protodir}/Base.proto ${Protodir}/File.proto
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
execute_process(
    COMMAND odb -d mysql --std c++11 --generate-query --generate-schema
            --profile boost/date-time ${Datadir}/Include/BaseData.h
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

