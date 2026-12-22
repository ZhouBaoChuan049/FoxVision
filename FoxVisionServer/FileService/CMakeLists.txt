# 最低版本
cmake_minimum_required(VERSION 3.1.3)
# 设置工程项目名称
project(FileService VERSION 1.0)
# 编译选项设置
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -std=c++17")
# 创建一些变量:
set(Datadir ${CMAKE_CURRENT_SOURCE_DIR}/../Data)
set(Protodir ${CMAKE_CURRENT_SOURCE_DIR}/../Proto)
set(Seeddir ${CMAKE_CURRENT_SOURCE_DIR}/../../CppMicroSeed)
# 1. 生成proto代码,配置阶段执行
execute_process(
    COMMAND protoc -I ${Protodir} --experimental_allow_proto3_optional
            --cpp_out=${CMAKE_CURRENT_BINARY_DIR}
            ${Protodir}/Base.proto ${Protodir}/File.proto ${Protodir}/Message.proto
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
# 2. 生成ODB代码,配置阶段执行
execute_process(
    COMMAND odb -d mysql --std c++11 --generate-query --generate-schema
            --profile boost/date-time ${Datadir}/Include/BaseData.h
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
# 3. 收集源文件
file(GLOB Datafiles ${Datadir}/Source/*.cc)
file(GLOB Servicefiles ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cc)
set(Generatedfiles
    ${CMAKE_CURRENT_BINARY_DIR}/Base.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/File.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/Message.pb.cc
    ${CMAKE_CURRENT_BINARY_DIR}/BaseData-odb.cxx
)
set(Seedfiles
    ${Seeddir}/Source/Log.cc
    ${Seeddir}/Source/Odb.cc
    ${Seeddir}/Source/Redispp.cc
    ${Seeddir}/Source/MessageQueue.cc
    ${Seeddir}/Source/FastDFS.cc
    ${Seeddir}/Source/Etcd.cc
    ${Seeddir}/Source/Brpc.cc
    ${Seeddir}/Source/Util.cc
)
# 4. 可执行目标
add_executable(${PROJECT_NAME}
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cc
    ${Servicefiles}
    ${Datafiles}
    ${Seedfiles}
    ${Generatedfiles}
)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${Datadir}/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/Include
)
# 5. 设置链接库
find_package(Threads REQUIRED)
find_package(etcd-cpp-api REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE
    brpc
    leveldb
    ssl
    crypto
    z
    dl
    protobuf
    redis++
    hiredis
    amqpcpp
    ev
    odb
    odb-mysql
    odb-boost
    boost_date_time
    mysqlclient
    spdlog
    fmt
    gflags
    jsoncpp
    fdfsclient
    fastcommon
    etcd-cpp-api
    Threads::Threads
)
