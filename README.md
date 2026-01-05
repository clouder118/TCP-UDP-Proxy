# TCP/UDP Proxy Server Project README

## 1. Project Overview

This project is a high-performance TCP/UDP proxy server based on Linux. It supports three I/O models: epoll, select/poll, and io_uring, and can dynamically switch models to adapt to different concurrency scenarios. The server has core capabilities such as multi-client concurrent connections, real-time data echo, long connection maintenance, and large file transmission. It has been validated through concurrent stress testing and stability testing, and can serve as a basic proxy module integrated with other business modules.

### Core Features

- Configurable I/O Model: Supports epoll (high concurrency preferred), select/poll (strong compatibility), io_uring (high-performance new feature)

- Concurrency Capability: Supports 100+ clients connecting simultaneously, with no connection loss or data truncation

- Data Processing: Supports high-frequency transmission of small data packets, complete transmission of MB-level large files, and data echo without loss

- Stability: Supports long connection maintenance (over 5 minutes), no memory leaks, no crashes

- Extensibility: Modular design, I/O engine decoupled from business logic, easy to integrate other proxy services

## 2. Environment Dependencies

### 2.1 System Environment

- Operating System: Linux (Ubuntu/Debian/CentOS 7+)

- Kernel Version: ≥3.9 (io_uring model requires kernel ≥5.1)

- Network: Supports TCP protocol, listens on port 8080 by default

### 2.2 Build Dependencies

- CMake ≥3.10 (build tool)

- GCC/G++ ≥7.0 (C++11 or higher standard)

- Basic tool package: util-linux (includes commands like nc, ulimit)

### 2.3 Dependency Installation Commands

```bash
# Ubuntu/Debian
sudo apt update && sudo apt install -y cmake gcc g++ util-linux net-tools

# CentOS/RHEL
sudo yum install -y cmake gcc gcc-c++ util-linux net-tools
```

## 3. Project Structure

```
tcp_udp_proxy_moduleA/
├── include/                  # Header files directory
│   ├── io_engine/            # I/O engine header files
│   │   ├── io_engine.h       # I/O engine base class
│   │   ├── epoll_io.h        # Epoll model implementation header file
│   │   ├── select_poll_io.h  # Select/poll model implementation header file
│   │   └── io_uring_io.h     # Io_uring model implementation header file
│   ├── common/               # Common header files
│   │   └── log.h             # Log module header file
│   └── memory/               # Memory pool header files
│       └── memory_pool.h
├── src/                      # Source code directory
│   ├── io_engine/            # I/O engine implementation
│   │   ├── io_engine.cpp     # I/O engine factory (create specific I/O model)
│   │   ├── epoll_io.cpp      # Epoll model core implementation
│   │   ├── select_poll_io.cpp# Select/poll model core implementation
│   │   └── io_uring_io.cpp   # Io_uring model core implementation
│   ├── common/               # Common module implementation
│   │   └── log.cpp           # Log module implementation
│   ├── memory/               # Memory pool implementation
│   │   └── memory_pool.cpp
│   └── main.cpp              # Server entry (initialization + event loop)
├── test/                     # Test script directory (contains 3 core test scripts)
│   ├── test_multi_conn.sh    # Multi-client concurrent connection test
│   ├── test_high_concurrency.sh # High concurrency small data transmission test
│   └── test_big_file.sh      # Large file transmission test
├── build/                    # Build output directory (needs to be created manually)
└── README.md                 # Project documentation (this document)
```

## 4. Build and Startup Steps

### 4.1 Build Process

```bash
# 1. Enter project root directory
cd tcp_udp_proxy_moduleA

# 2. Create build directory (build output directory)
mkdir -p build && cd build

# 3. Temporarily increase system resource limits (to avoid file descriptor shortage during concurrent connections)
ulimit -n 10240  # Temporarily increase file descriptor limit for current terminal
sudo sysctl -w net.core.somaxconn=2048  # Increase TCP listen queue limit

# 4. Generate Makefile
cmake ..

# 5. Build (-j4 means 4-thread compilation, can be adjusted according to CPU cores)
make -j4
```

### 4.2 Start Server

```bash
# After compilation, execute in build directory
./proxy_server
```

Startup success log example:
```
[INFO] Memory pool init success
[INFO] Create socket success, listen_fd=3
[INFO] Bind port 8080 success
[INFO] Listen on port 8080 success
[INFO] epoll engine init success
[INFO] Proxy server start (epoll mode), port: 8080
```

### 4.3 I/O Model Switching

The server uses epoll model by default. You can switch models by modifying the `g_selected_model` variable in `src/main.cpp`:

```cpp
// Modify the following code in src/main.cpp (around line 20)
g_selected_model = IO_MODEL_EPOLL;      // 1. Epoll model (high concurrency preferred)
// g_selected_model = IO_MODEL_SELECT_POLL; // 2. Select/poll model (strong compatibility)
// g_selected_model = IO_MODEL_IO_URING;   // 3. Io_uring model (requires kernel ≥5.1)
```

After modification, re-execute `make -j4` to compile.

## 5. Core Functionality Tests

Before testing, ensure the server is started (run `./proxy_server`) and execute test scripts in the `test/` directory under the project root.

### 5.1 Multi-Client Concurrent Connection Test

Function: Verify the server's ability to handle N client connections simultaneously (default 30)

```bash
# Enter test script directory
cd test

# Add execute permission
chmod +x test_multi_conn.sh

# Execute test (can modify COUNT variable in script to adjust number of clients, supports 100+)
./test_multi_conn.sh
```

Test success output example:
```
===== Multi-client Connection Test Results =====
📈 Total clients: 30
✅ Success: 30
❌ Failure: 0
--------------------------------
Success list:
Client 1: connect test
Client 2: connect test
...
Client 30: connect test
```

### 5.2 High-Concurrency Small Data Transmission Test

Function: Verify 10 clients simultaneously sending small data packets at high frequency (100 per client)

```bash
# Enter test script directory
cd test

# Add execute permission
chmod +x test_high_concurrency.sh

# Execute test
./test_high_concurrency.sh
```

Test success output example (no ❌ echo loss):
```
Client 1: Msg 1 ✅
Client 2: Msg 1 ✅
...
Client 10: Msg 100 ✅
===== High concurrency test complete: 10 clients × 100 messages =====
```

### 5.3 Large File Transmission Test

Function: Verify integrity of MB-level large file transmission by a single client (default 10MB)

```bash
# Enter test script directory
cd test

# Add execute permission
chmod +x test_big_file.sh

# Execute test (script will automatically generate 10MB test file and verify echo)
./test_big_file.sh
```

Test success output example:
```
✅ Large file generated successfully (10MB)
✅ File transmission complete, starting echo verification...
✅ Original file and echoed file MD5 match, no data loss!
===== Large file transmission test complete =====
```

### 5.4 Test Auxiliary Monitoring Commands

```bash
# 1. Real-time monitor server connections (replace 8080 with actual port)
watch -n 1 "netstat -anp | grep :8080 | grep ESTABLISHED | wc -l"

# 2. Real-time monitor server CPU/memory usage (replace PID with server process ID)
ps -ef | grep proxy_server | grep -v grep  # Check PID
top -p PID

# 3. Real-time filter server logs (if logs output to file)
tail -f log_file_path | grep -E "New client|send:|disconnected"
```

## 6. Common Issues and Solutions

| Error Phenomenon | Core Cause | Solution |
|------------------|------------|----------|
| Build error: 'LOG_DEBUG' was not declared in this scope | Log module has no LOG_DEBUG macro, undefined macro introduced during previous optimization | Replace all LOG_DEBUG with LOG_INFO (refer to epoll_io.cpp optimization) |
| Build error: 'fcntl' was not declared in this scope | Missing fcntl function header file `<fcntl.h>` | Add `#include <fcntl.h>` in main.cpp |
| Script error: usleep: command not found | usleep deprecated in some systems, poor compatibility | Replace `usleep 10000` with `sleep 0.01` (equivalent to 10ms) |
| Script error: flock: bad file descriptor | Temporary lock file cross-process access failure | Use "independent file recording results + summary statistics" (refer to test_multi_conn.sh optimization) |
| Multi-client test does not finish output, no error | Concurrent output competing for stdout, or system resource limits | 1. Execute `ulimit -n 10240` to increase file descriptors; 2. Use optimized test script |
| Server startup error: Too many open files | File descriptor limit insufficient | Execute `ulimit -n 10240` before startup (temporary), or modify `/etc/security/limits.conf` for permanent increase |

## 7. Module Integration Instructions

### 7.1 External Interface

The core external interface of this proxy module is the I/O engine factory function. Other modules can create I/O engines through the following interface:

```cpp
// Header file: #include "io_engine/io_engine.h"
IOEngine* create_io_engine(IOModelType model);
// Parameter: IO_MODEL_EPOLL/IO_MODEL_SELECT_POLL/IO_MODEL_IO_URING
// Return value: IOEngine pointer (needs manual destruction)
```

### 7.2 Callback Function Definition

Data read/write callback function type (other modules can customize callback logic):

```cpp
// Header file: #include "io_engine/io_engine.h"
typedef std::function<void(int fd, EventType_ event)> EventCallback;
// Parameter 1: Client file descriptor; Parameter 2: Event type (EVENT_READ/EVENT_WRITE)
```

### 7.3 Integration Suggestions

- If other modules need to integrate proxy functionality, they can directly call `create_io_engine` to create an I/O engine and register custom callback functions;

- Listens on port 8080 by default, can modify `htons(8080)` in main.cpp to adjust port;

- Log module supports `LOG_INFO/LOG_ERROR/LOG_FATAL`, can extend log levels in `common/log.h`.

## 8. Notes

1. System resource limits (ulimit/sysctl) are temporary, need to be re-executed after terminal restart; for permanent effect, modify `/etc/security/limits.conf` and `/etc/sysctl.conf`;

2. The io_uring model requires Linux kernel ≥5.1, low kernel versions should use epoll model;

3. Test scripts are only for functional verification, can delete test directory in actual deployment;

4. Server runs in foreground by default, can change to background running with `nohup ./proxy_server &` during deployment.

## Future Enhancements

- Support UDP protocol proxy (currently only supports TCP);

- Add log persistence functionality (currently only outputs to terminal);

- Support configuration files (dynamically adjust port, I/O model, concurrency limits, etc.);

- Add monitoring panel (real-time display of connections, throughput, etc.).

## Additional: Step-by-step Source Build Installation of liburing

```bash
# Clone source (can add mirror acceleration for domestic access, default repo also works)
git clone https://github.com/axboe/liburing.git
cd liburing  # Enter source directory

# Step 3: Compile + Install (system-level deployment)
# Initialize build configuration (generate Makefile)
./configure

# Compile (-j4: accelerate with 4 threads, adjust according to CPU cores)
make -j4

# Install to system directory (default /usr/local, includes header files + library files)
sudo make install
```

# Step 4: Configure system dynamic library path (critical)
```bash
# The source-installed liburing library is in /usr/local/lib, system does not recognize by default, need manual configuration:
# Write library path to system configuration file
sudo sh -c 'echo "/usr/local/lib" > /etc/ld.so.conf.d/liburing.conf'

# Refresh dynamic library cache (make system recognize newly installed liburing)
sudo ldconfig

# Step 5: Verify installation success
```bash
# Check liburing version (output version number like 2.5 means success) 
pkg-config --modversion liburing
```