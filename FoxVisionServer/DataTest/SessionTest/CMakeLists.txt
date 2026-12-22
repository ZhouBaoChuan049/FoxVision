# 最低版本
cmake_minimum_required(VERSION 3.1.3)
# 设置工程项目名称
project(SessionTest VERSION 1.0)
# 编译选项设置
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -std=c++17")
# 创建一些变量:
set(Datadir ${CMAKE_CURRENT_SOURCE_DIR}/../../Data)
set(Protodir ${CMAKE_CURRENT_SOURCE_DIR}/../../Proto)
set(Odbfiles ${Datadir}/Include/BaseData.h)
# 递归查找到所有的proto文件
file(GLOB_RECURSE Protofiles ${Protodir}/*.proto)
# execute_process在配置时立刻执行拿结果；
# add_custom_command在编译时按规则执行
# 执行外部的一些命令:
execute_process(
    COMMAND odb -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time ${Odbfiles}
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
execute_process(
    COMMAND protoc -I ${Protodir} --experimental_allow_proto3_optional --cpp_out=${CMAKE_CURRENT_BINARY_DIR} ${Protofiles}
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

file(GLOB_RECURSE Datafiles ${Datadir}/Source/*.cc)
file(GLOB_RECURSE Tempfiles ${CMAKE_CURRENT_BINARY_DIR}/*.cc ${CMAKE_CURRENT_BINARY_DIR}/*.cxx)
set(Seeddir ${CMAKE_CURRENT_SOURCE_DIR}/../../../CppMicroSeed)
set(Seedfiles
    ${Seeddir}/Source/Log.cc
    ${Seeddir}/Source/Odb.cc
    ${Seeddir}/Source/Redispp.cc
    ${Seeddir}/Source/MessageQueue.cc
)
set(Mainfile ${CMAKE_CURRENT_SOURCE_DIR}/SessionTest.cc)
add_executable(${PROJECT_NAME} ${Datafiles} ${Seedfiles} ${Mainfile} ${Tempfiles})
# 把 Data/Include 添加到头文件搜索路径中
target_include_directories(${PROJECT_NAME} PRIVATE ${Datadir}/Include)
# 5. 头文件路径设置
include_directories(${CMAKE_CURRENT_BINARY_DIR})
# # 6. 依赖检查 我们目前是源码集成,不需要静态库依赖
# find_package(MicroSeed REQUIRED)
# 7. 设置链接库
target_link_libraries(${PROJECT_NAME} PRIVATE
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
    pthread
)
