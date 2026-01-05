cmake_minimum_required(VERSION 3.10)
project(tcp_udp_proxy_moduleA)

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 编译选项（关闭无关警告，优化编译）
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -Wall -Wextra -pthread -Wno-stringop-truncation")

# ========== 核心：定位并链接liburing ==========
# 1. 查找liburing库（优先源码安装路径）
find_library(LIBURING_LIB 
    NAMES uring liburing
    PATHS /usr/local/lib /usr/lib /usr/lib/x86_64-linux-gnu
    REQUIRED
)

find_library(LIBMICROHTTPD
    NAMES microhttpd
    PATHS /usr/local/lib /usr/lib /usr/lib/x86_64-linux-gnu
    REQUIRED
)

# 2. 指定头文件路径（使用绝对路径）
get_filename_component(PARENT_DIR "${CMAKE_SOURCE_DIR}/.." ABSOLUTE)
include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/include/io_engine
    ${CMAKE_SOURCE_DIR}/include/connection
    ${CMAKE_SOURCE_DIR}/include/memory
    ${CMAKE_SOURCE_DIR}/include/common
    ${CMAKE_SOURCE_DIR}/include/monitor
    ${PARENT_DIR}/moduleD
    ${PARENT_DIR}/moduleBC/include
    ${PARENT_DIR}/moduleBC/src/include
    ${PARENT_DIR}/moduleBC/src/moduleC
    /usr/local/include
    /usr/include
)

# 3. 指定库路径
link_directories(
    /usr/local/lib      # 源码安装的liburing库
    /usr/lib
    /usr/lib/x86_64-linux-gnu
    ${PARENT_DIR}/moduleBC/build  # 模块BC的静态库路径
)

# ========== 收集所有源文件 ==========
file(GLOB SRC_FILES 
    src/*.cpp 
    src/io_engine/*.cpp 
    src/connection/*.cpp 
    src/memory/*.cpp 
    src/common/*.cpp
)

list(APPEND SRC_FILES
    src/monitor/monitor_bridge.c
    ../moduleD/4module_d.c
    ../moduleBC/src/moduleC/moduleC.cpp
)

# ========== 生成可执行文件 ==========
add_executable(proxy_server ${SRC_FILES})

# ========== 链接所有依赖库（关键） ==========
target_link_libraries(proxy_server 
    ${LIBURING_LIB}  # 显式链接liburing
    ${LIBMICROHTTPD}
    rt               # 实时库
    pthread          # 线程库
    stdc++           # C++标准库
    moduleB          # 模块B的静态库
)

# ========== 测试目标 ==========
add_executable(performance_test test/performance_test.cpp src/common/utils.cpp src/common/log.cpp)
target_link_libraries(performance_test rt pthread)
