#ifndef LOG_H
#define LOG_H

// 新增：引入可变参数头文件（必须）
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cstdlib>  // 用于exit()

class Log {
public:
    static void init() {
        // 简单初始化：清空日志文件
        FILE* fp = fopen("log.txt", "w");
        if (fp) fclose(fp);
    }

    static void log(const char* level, const char* fmt, ...) {
        char buf[1024];
        va_list args;
        va_start(args, fmt);          // 现在能识别了
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);                 // 现在能识别了

        // 输出到日志文件+控制台
        FILE* fp = fopen("log.txt", "a");
        if (fp) {
            fprintf(fp, "[%s] %s\n", level, buf);
            fclose(fp);
        }
        printf("[%s] %s\n", level, buf);
    }
};

// 定义日志宏
#define LOG_ERROR(fmt, ...) Log::log("ERROR", fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...)  Log::log("WARN", fmt, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...)  Log::log("INFO", fmt, ##__VA_ARGS__)
#define LOG_FATAL(fmt, ...) { Log::log("FATAL", fmt, ##__VA_ARGS__); exit(1); }

#endif // LOG_H