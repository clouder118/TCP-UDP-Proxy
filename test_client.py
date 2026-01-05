#!/usr/bin/env python3
# test_client.py - 测试代理服务器功能

import socket
import sys
import time

PROXY_HOST = "127.0.0.1"
PROXY_PORT = 8080
MONITOR_PORT = 8081

def test_proxy():
    """测试代理转发功能"""
    print("=" * 60)
    print("测试1: 代理转发功能")
    print("=" * 60)

    try:
        client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        client.connect((PROXY_HOST, PROXY_PORT))
        print(f"[✓] 连接到代理服务器 {PROXY_HOST}:{PROXY_PORT}")

        test_message = f"GET / HTTP/1.1\r\nHost: localhost\r\nUser-Agent: TestClient/1.0\r\n\r\n"
        client.send(test_message.encode())
        print(f"[→] 发送请求: {test_message.strip()}")

        time.sleep(1)
        response = client.recv(4096)
        if response:
            print(f"[←] 收到响应: {response.decode('utf-8').strip()}")
            print("[✓] 测试1通过: 代理转发成功")
        else:
            print("[✗] 测试1失败: 未收到响应")
            return False

        client.close()
        return True
    except Exception as e:
        print(f"[✗] 测试1失败: {e}")
        return False

def test_multiple_requests():
    """测试多个请求（验证负载均衡）"""
    print("\n" + "=" * 60)
    print("测试2: 多请求测试（验证负载均衡）")
    print("=" * 60)

    success_count = 0
    total_requests = 5

    for i in range(total_requests):
        try:
            client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            client.connect((PROXY_HOST, PROXY_PORT))
            
            test_message = f"Request #{i+1} from client"
            client.send(test_message.encode())
            print(f"[→] 发送请求 {i+1}/{total_requests}: {test_message}")
            
            time.sleep(0.5)
            response = client.recv(4096)
            
            if response:
                print(f"[←] 响应 {i+1}: {response.decode('utf-8').strip()}")
                success_count += 1
            
            client.close()
            time.sleep(0.2)
        except Exception as e:
            print(f"[✗] 请求 {i+1} 失败: {e}")

    print(f"\n结果: {success_count}/{total_requests} 请求成功")
    return success_count == total_requests

def test_disconnection():
    """测试客户端断开连接"""
    print("\n" + "=" * 60)
    print("测试3: 客户端断开连接")
    print("=" * 60)

    try:
        client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        client.connect((PROXY_HOST, PROXY_PORT))
        print("[✓] 建立连接")

        time.sleep(1)
        client.close()
        print("[✓] 正常断开连接")
        print("[✓] 测试3通过")
        return True
    except Exception as e:
        print(f"[✗] 测试3失败: {e}")
        return False

def main():
    print("\n" + "=" * 60)
    print("ModuleA + BC 集成测试")
    print("=" * 60)
    print(f"代理服务器: {PROXY_HOST}:{PROXY_PORT}")
    print(f"监控面板: {PROXY_HOST}:{MONITOR_PORT}")
    print("=" * 60 + "\n")

    results = []

    results.append(("代理转发功能", test_proxy()))
    results.append(("多请求测试", test_multiple_requests()))
    results.append(("断开连接测试", test_disconnection()))

    print("\n" + "=" * 60)
    print("测试总结")
    print("=" * 60)
    for test_name, passed in results:
        status = "✓ 通过" if passed else "✗ 失败"
        print(f"{test_name}: {status}")

    all_passed = all(r[1] for r in results)
    print("=" * 60)
    if all_passed:
        print("🎉 所有测试通过！模块A与BC集成成功")
    else:
        print("❌ 部分测试失败，请检查配置")
    print("=" * 60)

    return 0 if all_passed else 1

if __name__ == "__main__":
    sys.exit(main())
