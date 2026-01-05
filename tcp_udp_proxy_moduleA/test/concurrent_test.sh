#!/bin/bash

# 并发连接数
CONCURRENT=110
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
