TCP/UDP代理服务器项目README

一、项目概述

本项目是一款基于Linux的高性能TCP/UDP代理服务器，核心支持epoll、select/poll、io_uring三种IO模型，可动态切换模型以适配不同并发场景。服务器具备多客户端并发连接、数据实时回显、长连接保持、大文件传输等核心能力，经过并发压力测试、稳定性测试验证，可作为基础代理模块与其他业务模块集成。

### 核心特性

- IO模型可配置：支持epoll（高并发首选）、select/poll（兼容性强）、io_uring（高性能新特性）

- 并发能力：支持100+客户端同时连接，无连接丢失或数据截断

- 数据处理：支持小数据包高频传输、MB级大文件完整传输，数据回显无丢失

- 稳定性：支持长连接保持（持续5分钟以上），无内存泄漏、无崩溃

- 可扩展性：模块化设计，IO引擎与业务逻辑解耦，便于集成其他代理业务

二、环境依赖

2.1 系统环境

- 操作系统：Linux（Ubuntu/Debian/CentOS 7+）

- 内核版本：≥3.9（io_uring模型需内核≥5.1）

- 网络：支持TCP协议，默认监听8080端口

2.2 编译依赖

- CMake ≥3.10（构建工具）

- GCC/G++ ≥7.0（C++11及以上标准）

- 基础工具包：util-linux（含nc、ulimit等命令）

2.3 依赖安装命令

# Ubuntu/Debian
sudo apt update && sudo apt install -y cmake gcc g++ util-linux net-tools

# CentOS/RHEL
sudo yum install -y cmake gcc gcc-c++ util-linux net-tools

三、项目结构

tcp_udp_proxy_moduleA/
├── include/                  # 头文件目录
│   ├── io_engine/            # IO引擎头文件
│   │   ├── io_engine.h       # IO引擎基类
│   │   ├── epoll_io.h        # epoll模型实现头文件
│   │   ├── select_poll_io.h  # select/poll模型实现头文件
│   │   └── io_uring_io.h     # io_uring模型实现头文件
│   ├── common/               # 公共头文件
│   │   └── log.h             # 日志模块头文件
│   └── memory/               # 内存池头文件
│       └── memory_pool.h
├── src/                      # 源码目录
│   ├── io_engine/            # IO引擎实现
│   │   ├── io_engine.cpp     # IO引擎工厂（创建具体IO模型）
│   │   ├── epoll_io.cpp      # epoll模型核心实现
│   │   ├── select_poll_io.cpp# select/poll模型核心实现
│   │   └── io_uring_io.cpp   # io_uring模型核心实现
│   ├── common/               # 公共模块实现
│   │   └── log.cpp           # 日志模块实现
│   ├── memory/               # 内存池实现
│   │   └── memory_pool.cpp
│   └── main.cpp              # 服务器入口（初始化+事件循环）
├── test/                     # 测试脚本目录（含3个核心测试脚本）
│   ├── test_multi_conn.sh    # 多客户端并发连接测试
│   ├── test_high_concurrency.sh # 高并发小数据传输测试
│   └── test_big_file.sh      # 大文件传输测试
├── build/                    # 编译输出目录（需手动创建）
└── README.md                 # 项目说明文档（本文档）

四、编译与启动步骤

4.1 编译流程

# 1. 进入项目根目录
cd tcp_udp_proxy_moduleA

# 2. 创建build目录（编译产物输出目录）
mkdir -p build && cd build

# 3. 临时提升系统资源限制（避免并发连接时文件描述符不足）
ulimit -n 10240  # 临时提升当前终端的文件描述符上限
sudo sysctl -w net.core.somaxconn=2048  # 提升TCP监听队列上限

# 4. 生成Makefile
cmake ..

# 5. 编译（-j4表示4线程编译，可根据CPU核心数调整）
make -j4

4.2 启动服务器

# 编译完成后，在build目录下执行
./proxy_server

# 启动成功日志示例：
[INFO] Memory pool init success
[INFO] Create socket success, listen_fd=3
[INFO] Bind port 8080 success
[INFO] Listen on port 8080 success
[INFO] epoll engine init success
[INFO] Proxy server start (epoll mode), port: 8080

4.3 IO模型切换

服务器默认使用epoll模型，可通过修改src/main.cpp中的g_selected_model变量切换模型：

// src/main.cpp 中修改以下代码（约第20行）
g_selected_model = IO_MODEL_EPOLL;      // 1. epoll模型（高并发首选）
// g_selected_model = IO_MODEL_SELECT_POLL; // 2. select/poll模型（兼容性强）
// g_selected_model = IO_MODEL_IO_URING;   // 3. io_uring模型（需内核≥5.1）

修改后需重新执行make -j4编译生效。

五、核心功能测试

测试前需确保服务器已启动（运行./proxy_server），并在项目根目录的test/目录下执行测试脚本。

5.1 多客户端并发连接测试

### 功能：验证服务器同时处理N个客户端连接的能力（默认30个）

# 进入测试脚本目录
cd test

# 加执行权限
chmod +x test_multi_conn.sh

# 执行测试（可修改脚本中COUNT变量调整客户端数量，支持100+）
./test_multi_conn.sh

# 测试成功输出示例：
===== 多客户端连接测试结果 =====
📈 总客户端数：30
✅ 成功数：30
❌ 失败数：0
--------------------------------
成功列表：
Client 1: connect test
Client 2: connect test
...
Client 30: connect test

5.2 高并发小数据传输测试

### 功能：验证10个客户端同时高频发送小数据包（每个客户端100条）

# 进入测试脚本目录
cd test

# 加执行权限
chmod +x test_high_concurrency.sh

# 执行测试
./test_high_concurrency.sh

# 测试成功输出示例（无❌回显丢失）：
Client 1: Msg 1 ✅
Client 2: Msg 1 ✅
...
Client 10: Msg 100 ✅
===== 高并发测试完成：10 客户端 × 100 消息 =====

5.3 大文件传输测试

### 功能：验证单个客户端发送MB级大文件的完整性（默认10MB）

# 进入测试脚本目录
cd test

# 加执行权限
chmod +x test_big_file.sh

# 执行测试（脚本会自动生成10MB测试文件并验证回显）
./test_big_file.sh

# 测试成功输出示例：
✅ 大文件生成成功（10MB）
✅ 文件发送完成，开始验证回显...
✅ 原文件与回显文件MD5一致，数据无丢失！
===== 大文件传输测试完成 =====

5.4 测试辅助监控命令

# 1. 实时监控服务器连接数（替换8080为实际端口）
watch -n 1 "netstat -anp | grep :8080 | grep ESTABLISHED | wc -l"

# 2. 实时监控服务器CPU/内存占用（替换PID为服务器进程ID）
ps -ef | grep proxy_server | grep -v grep  # 查看PID
top -p PID

# 3. 实时过滤服务器日志（若日志输出到文件）
tail -f 日志文件路径 | grep -E "New client|send:|disconnected"

六、常见问题与解决方案

错误现象

核心原因

解决方案

编译报错：‘LOG_DEBUG’ was not declared in this scope

日志模块无LOG_DEBUG宏，此前优化时引入未定义宏

将所有LOG_DEBUG替换为LOG_INFO（参考epoll_io.cpp优化）

编译报错：‘fcntl’ was not declared in this scope

缺少fcntl函数头文件<fcntl.h>

在main.cpp中添加#include <fcntl.h>

脚本报错：usleep：未找到命令

usleep在部分系统中被废弃，兼容性差

将usleep 10000替换为sleep 0.01（10毫秒等价）

脚本报错：flock: 错误的文件描述符

临时锁文件跨进程访问失效

改用“独立文件记录结果+汇总统计”（参考test_multi_conn.sh优化）

多客户端测试未输出完，无报错

并发输出抢占stdout，或系统资源限制

1. 执行ulimit -n 10240提升文件描述符；2. 用优化后的测试脚本

服务器启动报错：Too many open files

文件描述符上限不足

启动前执行ulimit -n 10240（临时），或修改/etc/security/limits.conf永久提升

七、模块对接说明

7.1 对外接口

本代理模块核心对外接口为IO引擎工厂函数，其他模块可通过以下接口创建IO引擎：

// 头文件：#include "io_engine/io_engine.h"
IOEngine* create_io_engine(IOModelType model);
// 参数：IO_MODEL_EPOLL/IO_MODEL_SELECT_POLL/IO_MODEL_IO_URING
// 返回值：IOEngine指针（需手动销毁）

7.2 回调函数定义

数据读写回调函数类型（其他模块可自定义回调逻辑）：

// 头文件：#include "io_engine/io_engine.h"
typedef std::function<void(int fd, EventType_ event)> EventCallback;
// 参数1：客户端文件描述符；参数2：事件类型（EVENT_READ/EVENT_WRITE）

7.3 集成建议

- 其他模块如需集成代理功能，可直接调用create_io_engine创建IO引擎，注册自定义回调函数；

- 默认监听8080端口，可在main.cpp中修改htons(8080)调整端口；

- 日志模块支持LOG_INFO/LOG_ERROR/LOG_FATAL，可在common/log.h中扩展日志级别。

八、注意事项

1. 系统资源限制（ulimit/sysctl）为临时生效，重启终端后需重新执行；如需永久生效，可修改/etc/security/limits.conf和/etc/sysctl.conf；

2. io_uring模型需Linux内核≥5.1，低版本内核建议使用epoll模型；

3. 测试脚本仅用于功能验证，实际部署时可删除test目录；

4. 服务器默认前台运行，部署时可通过nohup ./proxy_server &改为后台运行。



- 支持UDP协议代理（当前仅支持TCP）；

- 添加日志持久化功能（当前仅输出到终端）；

- 支持配置文件（动态调整端口、IO模型、并发上限等）；

- 添加监控面板（实时显示连接数、吞吐量等指标）。

# 补充：分步源码编译安装 liburing
# 克隆源码（国内可加镜像加速，默认仓库也可）
git clone https://github.com/axboe/liburing.git
cd liburing  # 进入源码目录
步骤 3：编译 + 安装（系统级部署）
bash
运行
# 初始化构建配置（生成Makefile）
./configure

# 编译（-j4：用4线程加速，根据CPU核心数调整）
make -j4

# 安装到系统目录（默认/usr/local，包含头文件+库文件）
sudo make install
步骤 4：配置系统动态库路径（关键）
源码安装的 liburing 库在 /usr/local/lib，系统默认不识别，需手动配置：
bash
运行
# 写入库路径到系统配置文件
sudo sh -c 'echo "/usr/local/lib" > /etc/ld.so.conf.d/liburing.conf'

# 刷新动态库缓存（让系统识别新安装的liburing）
sudo ldconfig
步骤 5：验证安装成功
bash
运行
# 检查liburing版本（输出版本号如2.5即成功）
pkg-config --modversion liburing


