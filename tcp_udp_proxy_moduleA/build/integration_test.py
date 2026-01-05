#!/usr/bin/env python3
"""
ModuleA + BC 集成测试脚本
功能：
1. 启动可配置数量的后端服务器
2. 启动代理服务器（8080端口）
3. 运行测试验证集成
"""

import socket
import subprocess
import time
import sys
import os

PROXY_PORT = 8080
BACKEND_START_PORT = 9001
BACKEND_COUNT = 5
PROXY_PATH = "../build/proxy_server"

def start_backend(port, name):
    """启动后端服务器"""
    script = f'''
import socket
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(('127.0.0.1', {port}))
s.listen(5)
print(f"[{name}] 启动在端口 {port}")
while True:
    conn, addr = s.accept()
    data = conn.recv(4096)
    if data:
        response = "Hello from {name} (port {port})"
        conn.send(response.encode())
    conn.close()
'''
    with open(f"backend_{port}.py", "w") as f:
        f.write(script)
    return subprocess.Popen([sys.executable, f"backend_{port}.py"])

def start_proxy():
    """启动代理服务器"""
    proxy_path = os.path.join(os.path.dirname(__file__) or ".", PROXY_PATH)
    if not os.path.exists(proxy_path):
        proxy_path = os.path.join(os.path.dirname(__file__) or ".", "../proxy_server")
    if not os.path.exists(proxy_path):
        print(f"[X] 代理服务器不存在: {PROXY_PATH}")
        return None
    return subprocess.Popen(["./proxy_server"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

def test_proxy():
    """测试代理转发功能"""
    print("=" * 50)
    print("测试1: 代理转发功能")
    print("=" * 50)
    try:
        client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        client.connect(("127.0.0.1", PROXY_PORT))
        client.send(b"Test request")
        time.sleep(0.5)
        response = client.recv(4096)
        client.close()
        if response:
            print(f"[OK] 响应: {response.decode()}")
            print("[OK] 测试1通过")
            return True
        print("[X] 未收到响应")
        return False
    except Exception as e:
        print(f"[X] 测试失败: {e}")
        return False

def test_load_balancing():
    """测试负载均衡"""
    print("\n" + "=" * 50)
    print("测试2: 负载均衡")
    print("=" * 50)
    results = []
    backend_stats = {}

    for i in range(100):
        try:
            client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            client.connect(("127.0.0.1", PROXY_PORT))
            client.send(f"Request {i+1}".encode())
            time.sleep(0.2)
            response = client.recv(4096)
            client.close()
            if response:
                resp_str = response.decode()
                print(f"[->] 请求{i+1}: {resp_str}")
                results.append(True)

                for port in range(BACKEND_START_PORT, BACKEND_START_PORT + BACKEND_COUNT):
                    if f"port {port}" in resp_str:
                        backend_stats[f"Backend{port - BACKEND_START_PORT + 1}"] = \
                            backend_stats.get(f"Backend{port - BACKEND_START_PORT + 1}", 0) + 1
            else:
                results.append(False)
        except Exception as e:
            print(f"[X] 请求{i+1}失败: {e}")
            results.append(False)

    success = sum(results)
    print(f"\n结果: {success}/100 成功")

    if backend_stats:
        print("\n负载分布:")
        for name, count in sorted(backend_stats.items()):
            percentage = count / success * 100 if success > 0 else 0
            print(f"  {name}: {count} 次 ({percentage:.1f}%)")

    return success == 100

def cleanup(processes):
    """清理进程"""
    for p in processes:
        if p:
            p.terminate()
    for i in range(BACKEND_COUNT):
        port = BACKEND_START_PORT + i
        f = f"backend_{port}.py"
        if os.path.exists(f):
            os.remove(f)

def main():
    print("=" * 50)
    print("ModuleA + BC 集成测试")
    print(f"后端服务器数量: {BACKEND_COUNT}")
    print("=" * 50)

    processes = []

    try:
        print(f"\n[1/3] 启动后端服务器...")
        for i in range(BACKEND_COUNT):
            port = BACKEND_START_PORT + i
            name = f"Backend{i + 1}"
            processes.append(start_backend(port, name))
            print(f"  - {name}: 端口 {port}")
        time.sleep(1)
        print("[OK] 后端服务器已启动")

        print("\n[2/3] 启动代理服务器...")
        proxy_proc = start_proxy()
        if not proxy_proc:
            print("[X] 代理服务器启动失败")
            return 1
        processes.append(proxy_proc)
        time.sleep(2)
        print("[OK] 代理服务器已启动")

        print("\n[3/3] 运行测试...")
        results = []
        results.append(("代理转发", test_proxy()))
        results.append(("负载均衡", test_load_balancing()))

        print("\n" + "=" * 50)
        print("测试总结")
        print("=" * 50)
        for name, passed in results:
            status = "OK 通过" if passed else "X 失败"
            print(f"{name}: {status}")
        print("=" * 50)

        if all(r[1] for r in results):
            return 0
        else:
            print("X 部分测试失败")
            return 1

    except KeyboardInterrupt:
        print("\n[INFO] 用户中断测试")
        return 1
    finally:
        cleanup(processes)

if __name__ == "__main__":
    sys.exit(main())
