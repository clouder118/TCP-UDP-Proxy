# TCP服务器监控集成测试指南

## 一、编译与构建

### 1.1 环境准备

确保系统已安装以下依赖：

```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install -y build-essential cmake libmicrohttpd-dev liburing-dev

# 验证安装
dpkg -l | grep -E "libmicrohttpd|liburing"
```

### 1.2 编译项目

```bash
cd tcp_udp_proxy_moduleA
rm -rf build
mkdir build && cd build
cmake ..
make -j$(nproc)
```

**编译正常输出应包含：**
- 编译 monitor_bridge.c（无错误）
- 编译 4module_d.c（无错误）
- 生成 proxy_server 可执行文件

### 1.3 验证编译结果

```bash
# 检查生成的可执行文件
ls -lh proxy_server

# 检查依赖库
ldd proxy_server | grep -E "microhttpd|uring"
```

**预期输出示例：**
```
libmicrohttpd.so.104 => /usr/lib/x86_64-linux-gnu/libmicrohttpd.so.104
liburing.so.2 => /usr/lib/x86_64-linux-gnu/libing.so.2
```

## 二、功能测试

### 2.1 启动服务器测试

**步骤1：启动代理服务器**
```bash
# 前台启动（观察日志）
./proxy_server

# 或后台启动
nohup ./proxy_server > server.log 2>&1 &
```

**预期日志输出：**
```
[INFO] Memory pool init success
[INFO] Create socket success, listen_fd=3
[INFO] Bind port 8080 success
[INFO] Listen on port 8080 success
[INFO] IO engine (io_uring) init success
[INFO] Monitor module init success
[INFO] Monitor dashboard available at http://localhost:8081
[INFO] Proxy server start (io_uring mode), port: 8080
```

**验证方法：**
```bash
# 检查进程是否运行
ps aux | grep proxy_server

# 检查端口监听
netstat -tlnp | grep -E "8080|8081"
```

**预期结果：**
```
tcp    0      0 0.0.0.0:8080    0.0.0.0:*    LISTEN    1234/proxy_server
tcp    0      0 0.0.0.0:8081    0.0.0.0:*    LISTEN    1234/proxy_server
```

### 2.2 监控仪表盘访问测试

**步骤1：打开浏览器访问**
```
http://localhost:8081
```

**预期结果：**
- 显示监控仪表盘页面
- 包含资源使用率图表（CPU、内存）
- 包含核心指标卡片（当前连接数、错误率、P50延迟、P99延迟）
- 包含实时更新的数据

**步骤2：验证API接口**
```bash
# 获取监控数据JSON
curl http://localhost:8081/api/metrics

# 查看访问日志
curl http://localhost:8081/api/logs/access

# 查看安全日志
curl http://localhost:8081/api/logs/security
```

**预期JSON输出示例：**
```json
{
  "curr_connections": 5,
  "cpu_usage": 15.2,
  "mem_usage": 42.8,
  "total_requests": 100,
  "error_requests": 2,
  "error_rate": 2.0,
  "p50_latency": 1.5,
  "p99_latency": 5.2
}
```

### 2.3 代理功能测试

**步骤1：使用telnet测试**
```bash
telnet localhost 8080
```

**输入测试命令：**
```
Hello Server
```

**预期响应：**
```
Hello Server
```

**步骤2：使用curl测试HTTP代理**
```bash
# 发送测试请求
for i in {1..10}; do
    echo "Test request $i" | nc localhost 8080 &
done
wait

# 观察监控数据变化
sleep 2
curl http://localhost:8081/api/metrics | jq .
```

**预期监控数据变化：**
- curr_connections：连接数增加
- total_requests：请求数增加
- http_throughput：吞吐量提升

### 2.4 高并发测试

**步骤1：创建并发测试脚本**
```bash
cat > concurrent_test.sh << 'EOF'
#!/bin/bash

# 并发连接数
CONCURRENT=100
REQUESTS_PER_CLIENT=10

for i in $(seq 1 $CONCURRENT); do
    (
        for j in $(seq 1 $REQUESTS_PER_CLIENT); do
            echo "Client $i Request $j" | nc -w 1 localhost 8080 > /dev/null 2>&1
        done
    ) &
done

wait
echo "All clients finished"
EOF

chmod +x concurrent_test.sh
```

**步骤2：执行高并发测试**
```bash
./concurrent_test.sh

# 测试期间观察监控仪表盘
sleep 3
curl http://localhost:8081/api/metrics | jq .
```

**预期结果：**
- 连接数：达到预期并发数（如100）
- 错误率：保持在合理范围（<1%）
- 延迟：P99延迟仍在可接受范围（如<100ms）

**步骤3：持续压测（可选）**
```bash
# 使用wrk进行压力测试
wrk -t10 -c100 -d30s http://localhost:8080
```

### 2.5 告警功能测试

**步骤1：触发高CPU告警**
```bash
# 创建CPU密集型任务触发告警
stress-ng --cpu 8 --timeout 60s &

# 等待告警触发
sleep 5
tail -20 logs/security.log
```

**预期输出：**
```
[ALERT] CPU使用率超限: 85.2% (阈值: 80.0%)
```

**步骤2：查看告警日志**
```bash
cat logs/security.log
```

**预期内容：**
```
[2024-01-15 10:30:25] [WARNING] CPU使用率超限: 85.2% (阈值: 80.0%)
```

## 三、集成功能验证

### 3.1 连接管理集成测试

**测试场景：模拟连接建立和断开**

**步骤1：建立多个连接**
```bash
# 创建5个并发连接
for i in {1..5}; do
    nc localhost 8080 &
    sleep 0.1
done
```

**步骤2：验证连接计数**
```bash
sleep 1
curl http://localhost:8081/api/metrics | jq '.curr_connections'
```

**预期结果：** 显示5个活跃连接

**步骤3：断开连接**
```bash
# 杀掉所有nc进程
pkill nc

# 验证连接数归零
sleep 1
curl http://localhost:8081/api/metrics | jq '.curr_connections'
```

**预期结果：** 连接数正确

### 3.2 延迟统计减少测试

**测试场景：验证P50/P99延迟计算**

**步骤1：生成不同延迟的请求**
```bash
# 创建带延迟的测试脚本
cat > latency_test.sh << 'EOF'
#!/bin/bash

for i in {1..100}; do
    # 随机延迟
    delay=$((RANDOM % 10 + 1))
    (sleep 0.00$delay; echo "test" | nc -w 1 localhost 8080) &
done
wait
EOF

chmod +x latency_test.sh
./latency_test.sh
```

**步骤2：检查延迟统计**
```bash
sleep 2
curl http://localhost:8081/api/metrics | jq '.p50_latency, .p99_latency'
```

**预期结果：**
- P50延迟：小于10ms
- P99延迟：小于20ms

### 3.3 流量统计测试

**测试场景：验证流量统计功能**

**步骤1：发送大文件测试**
```bash
# 生成10MB测试数据
dd if=/dev/zero bs=1M count=10 | nc localhost 8080 &
sleep 2
pkill nc
```

**步骤2：检查流量统计**
```bash
sleep 1
curl http://localhost:8081/api/metrics | jq '.total_http_traffic'
```

**预期结果：** total_http_traffic显示正确（约10MB = 10485760 bytes）

## 四、监控告警测试

### 4.1 CPU告警测试

**步骤1：触发CPU高负载**
```bash
# 模拟高CPU使用
for i in {1..16}; do
    yes > /dev/null &
done
```

**步骤2：检查告警**
```bash
sleep 5
cat logs/security.log | grep "CPU使用率"
```

**预期输出：**
```
[2024-01-15 10:45:30] [WARNING] CPU使用率超限: 85.5% (阈值: 80.0%)
```

**步骤3：清理测试进程**
```bash
pkill yes
```

### 4.2 内存告警测试

**步骤1：触发内存压力**
```bash
# 分配大量内存
python3 -c "x = [' ' * 1000000 for _ in range(100)]" &
```

**步骤2：检查告警**
```bash
sleep 3
cat logs/security.log | grep "内存使用率"
```

**预期输出：**
```
[2024-01-15 10:50:15] [CRITICAL] 内存使用率超限: 92.3% (阈值: 90.0%)
```

### 4.3 错误率告警测试

**步骤1：触发错误请求**
```bash
# 向服务器发送无效请求
for i in {1..50}; do
    echo "INVALID_REQUEST_$i" | nc localhost 8080 &
done
wait
```

**步骤2：检查告警**
```bash
sleep 3
cat logs/security.log | grep "服务错误率"
```

## 五、性能测试

### 5.1 吞吐量测试

**测试工具：wrk**
```bash
# 安装wrk
sudo apt-get install wrk

# 执行测试
wrk -t4 -c100 -d60s http://localhost:8080
```

**预期结果参考：**
```
Running 1m test @ http://localhost:8080
  4 threads and 100 connections
  25421 requests in 1.00s, 2.54MB read
  Requests/sec:    25421.00
  Transfer/sec:      2.54MB
```

### 5.2 监控性能影响测试

**测试方法：比较开启/关闭监控的性能差异**

**步骤1：记录基线性能**
```bash
# 关闭监控（注释main.cpp中的监控初始化代码）
# 重新编译
wrk -t4 -c100 -d30s http://localhost:8080
```

**步骤2：开启监控性能测试**
```bash
# 开启监控
./proxy_server
wrk -t4 -c100 -d30s http://localhost:8080
```

**步骤3：对比分析**
- 性能下降应在5%以内
- 监控资源消耗应小于总资源的2%

## 六、日志系统测试

### 6.1 访问日志测试

**步骤1：生成访问记录**
```bash
curl http://localhost:8081/api/metrics
```

**步骤2：查看访问日志**
```bash
cat logs/access.log
```

**预期输出：**
```
[2024-01-15 11:00:00] client_ip=127.0.0.1 api_key=NULL status=ALLOW
```

### 6.2 安全日志测试

**步骤1：触发安全事件**
```bash
# 发送大量请求触发限流
for i in {1..100}; do
    curl http://localhost:8081/api/metrics &
done
wait
```

**步骤2：检查安全日志**
```bash
cat logs/security.log
```

## 七、故障排查

### 7.1 常见问题

**问题1：编译失败 - 找不到microhttpd**
```bash
# 解决方案：安装开发库
sudo apt-get install libmicrohttpd-dev

# 或手动指定路径
cmake -DMICROHTTPD_INCLUDE_DIR=/usr/include ..
```

**问题2：监控仪表盘无法访问**
```bash
# 检查端口是否监听
netstat -tlnp | grep 8081

# 检查防火墙设置
sudo ufw allow 8081

# 检查日志
cat server.log | grep -i monitor
```

**问题3：连接数统计不准确**
```bash
# 检查连接是否正确关闭
netstat -an | grep 8080 | grep ESTABLISHED | wc -l

# 检查是否有TIME_WAIT连接
netstat -an | grep 8080 | grep TIME_WAIT | wc -l
```

### 7.2 调试模式

**启用详细日志：**
```bash
# 修改日志级别
# 在main.cpp中：Log::set_level(LOG_DEBUG);

# 重新编译运行
./proxy_server --verbose
```

**监控模块调试：**
```bash
# 设置环境变量
export MODULE_D_DEBUG=1

# 运行测试
./proxy_server
```

## 八、测试总结

### 8.1 测试清单

| 测试项 | 状态 | 备注 |
|--------|------|------|
| 编译构建 | ☐ | |
| 服务器启动 | ☐ | |
| 监控仪表盘访问 | ☐ | |
| API接口调用 | ☐ | |
| 代理功能验证 | ☐ | |
| 高并发测试 | ☐ | |
| 告警功能测试 | ☐ | |
| 性能基准测试 | ☐ | |
| 日志记录测试 | ☐ | |

### 8.2 测试数据记录模板

```
测试日期：___________
测试环境：___________

测试1：基础功能
- 测试时间：___________
- 测试方法：___________
- 预期结果：___________
- 实际结果：___________
- 通过/失败：___________
- 备注：___________

测试2：性能测试
- 测试时间：___________
- 并发数：___________
- 持续时间：___________
- 请求总数：___________
- 吞吐量：___________
- 平均延迟：___________
- P99延迟：___________
- 备注：___________
```

## 九、验收标准

### 9.1 功能验收

- [ ] 监控模块能正确初始化
- [ ] HTTP仪表盘可正常访问
- [ ] API接口返回正确数据
- [ ] 连接数统计准确
- [ ] 延迟统计正确计算P50/P99
- [ ] 告警功能正常触发
- [ ] 日志正确记录

### 9.2 性能验收

- [ ] 开启监控后性能下降<5%
- [ ] 单服务器支持1000+并发连接
- [ ] 监控数据采集间隔<1秒
- [ ] HTTP仪表盘刷新<1秒

### 9.3 稳定性验收

- [ ] 72小时持续运行无崩溃
- [ ] 内存使用稳定
- [ ] 无内存泄漏
- [ ] 告警准确率>99%
