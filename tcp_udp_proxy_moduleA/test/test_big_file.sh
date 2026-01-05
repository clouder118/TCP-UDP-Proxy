#!/bin/bash
# 大文件传输测试：生成10MB随机文件，发送并验证回显完整性
PORT=8080
IP="127.0.0.1"
FILE_SIZE="10"  # 文件大小（MB）
TEST_FILE="test_big_file.bin"
ECHO_FILE="test_big_file_echo.bin"
NC_TIMEOUT=30   # nc超时时间（秒）
NC_QUIT_DELAY=1 # 发送完数据后延迟1秒关闭连接

# 函数：清理临时文件
cleanup() {
    rm -f $TEST_FILE $ECHO_FILE
    echo "✅ 临时文件清理完成"
}

# 1. 生成指定大小的随机测试文件
echo "📁 正在生成${FILE_SIZE}MB测试文件..."
dd if=/dev/urandom of=$TEST_FILE bs=1024 count=$((FILE_SIZE * 1024)) > /dev/null 2>&1
if [ ! -f $TEST_FILE ]; then
    echo "❌ 测试文件生成失败"
    exit 1
fi
echo "✅ 测试文件生成成功：$TEST_FILE（${FILE_SIZE}MB）"

# 2. 发送文件到服务器并接收回显（关键：加 -w 超时 + -q 延迟关闭）
echo -e "\n🚀 正在发送文件到服务器（端口$PORT）..."
cat $TEST_FILE | nc -w $NC_TIMEOUT -q $NC_QUIT_DELAY $IP $PORT > $ECHO_FILE
if [ $? -ne 0 ]; then
    echo "❌ 文件发送失败（超时/连接异常）"
    cleanup
    exit 1
fi
echo "✅ 文件发送完成，回显文件已保存为：$ECHO_FILE"

# 3. 验证文件完整性（MD5校验）
echo -e "\n🔍 正在验证文件完整性（MD5校验）..."
MD5_TEST=$(md5sum $TEST_FILE | awk '{print $1}')
MD5_ECHO=$(md5sum $ECHO_FILE | awk '{print $1}')

if [ "$MD5_TEST" == "$MD5_ECHO" ]; then
    echo "✅ 原文件与回显文件MD5一致，数据无丢失、无截断！"
else
    echo "❌ 文件完整性校验失败！MD5不匹配"
    echo "   原文件MD5：$MD5_TEST"
    echo "   回显文件MD5：$MD5_ECHO"
    cleanup
    exit 1
fi

# 4. 输出测试结果
echo -e "\n===== 大文件传输测试完成 ======"
echo "📊 测试详情："
echo "   - 文件大小：${FILE_SIZE}MB"
echo "   - 传输方式：TCP $PORT端口"
echo "   - 校验结果：通过（数据完整）"
echo "==============================="

# 清理临时文件
cleanup
