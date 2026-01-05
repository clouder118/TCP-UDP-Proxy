#!/bin/bash
# 高并发小数据发送：10个客户端，每个发100条消息
CLIENT_NUM=10
MSG_NUM=100
PORT=8080
IP="127.0.0.1"

# 每个客户端循环发送消息
for client_id in $(seq 1 $CLIENT_NUM); do
    (
        # 循环发送MSG_NUM条消息
        for msg_id in $(seq 1 $MSG_NUM); do
            msg="Client $client_id, Msg $msg_id: Hello Proxy!"
            # 发送消息并验证回显
            echo $msg | nc $IP $PORT | grep -q "$msg"
            if [ $? -eq 0 ]; then
                echo "Client $client_id: Msg $msg_id ✅"
            else
                echo "Client $client_id: Msg $msg_id ❌ (回显丢失)"
            fi
            # 模拟高频发送（间隔10ms）：替换usleep为sleep（兼容所有系统）
            sleep 0.01
        done
    ) &
done

wait
echo "===== 高并发测试完成：$CLIENT_NUM 客户端 × $MSG_NUM 消息 ====="
