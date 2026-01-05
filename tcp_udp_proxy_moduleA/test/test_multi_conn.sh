#!/bin/bash
# 终极简化版：无锁+文件记录+汇总统计，解决flock和计数错误
COUNT=10         # 总客户端数
PORT=8080
IP="127.0.0.1"
INTERVAL=0     # 每个客户端启动间隔
TIMEOUT=10        # nc超时时间
# 创建临时目录存储每个客户端的执行结果
RESULT_DIR=$(mktemp -d)

# 批量创建客户端（无后台锁，结果写入文件）
for i in $(seq 1 $COUNT); do
    (
        msg="Client $i: connect test"
        # 连接后不立即退出，保持10秒连接
        echo "$msg" | nc -w $TIMEOUT -q 10 $IP $PORT
        # 原成功/失败判断逻辑不变
        if [ $? -eq 0 ]; then
            echo "$msg" > $RESULT_DIR/client_$i.success
        else
            echo "$msg" > $RESULT_DIR/client_$i.fail
        fi
    ) &
    # 缩短间隔，让更多客户端同时连接
    sleep $INTERVAL  # 从0.1秒改为0.01秒
done

# 等待所有子进程完成
wait

# 统计结果（直接数文件数量）
SUCCESS_NUM=$(ls $RESULT_DIR/*.success 2>/dev/null | wc -l)
FAIL_NUM=$(ls $RESULT_DIR/*.fail 2>/dev/null | wc -l)

# 输出汇总（无并发，直接echo即可）
echo "===== 多客户端连接测试结果 ====="
echo "📈 总客户端数：$COUNT"
echo "✅ 成功数：$SUCCESS_NUM"
echo "❌ 失败数：$FAIL_NUM"
echo "--------------------------------"
echo "成功列表："
ls $RESULT_DIR/*.success 2>/dev/null | xargs -I {} cat {}
echo "--------------------------------"
echo "失败列表（若无则为空）："
ls $RESULT_DIR/*.fail 2>/dev/null | xargs -I {} cat {}

# 清理临时目录
rm -rf $RESULT_DIR
