#!/bin/bash
# backend_test_server.sh - 模拟后端服务器

PORT=$1
SERVER_NAME=$2

if [ -z "$PORT" ] || [ -z "$SERVER_NAME" ]; then
    echo "Usage: $0 <port> <server_name>"
    echo "Example: $0 9001 Server1"
    exit 1
fi

echo "[$SERVER_NAME] Starting on port $PORT..."
echo "[$SERVER_NAME] Hello from backend server $SERVER_NAME!" | nc -l -p $PORT
