#pragma once
#include <cstdio>
#include <cstdarg>
#include <mutex>
#include <cstring>

// 日志等级
enum class LogLevel { DEBUG = 0, INFO, WARN, ERROR, FATAL };

class Logger {
public:
    // 输出到文件+控制台；传 nullptr 则只控制台
    static void init(const char* logFile = nullptr) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (logFile) {
            fp_ = std::fopen(logFile, "a");
            if (!fp_) std::fprintf(stderr, "[Logger] fopen %s failed\n", logFile);
        }
    }

    // 核心打印函数
    static void log(LogLevel level,
                    const char* cls,
                    const char* func,
                    int line,
                    const char* fmt, ...) {
        std::lock_guard<std::mutex> lk(mtx_);

        const char* levelStr[] = { "DEBUG", "INFO ", "WARN ", "ERROR", "FATAL" };

        // 时间戳
        time_t     now = time(nullptr);
        struct tm  tmbuf{};
        localtime_r(&now, &tmbuf);
        char timeStr[32];
        std::strftime(timeStr, sizeof(timeStr), "%m-%d %H:%M:%S", &tmbuf);

        // 前缀：时间 + 等级 + 类名 + 函数 + 行号
        std::printf("[%s][%s][%s::%s:%d] ", timeStr, levelStr[static_cast<int>(level)], cls, func, line);
        if (fp_) std::fprintf(fp_, "[%s][%s][%s::%s:%d] ", timeStr, levelStr[static_cast<int>(level)], cls, func, line);

        // 可变参数正文
        va_list args;
        va_start(args, fmt);
        std::vprintf(fmt, args);
        if (fp_) std::vfprintf(fp_, fmt, args);
        va_end(args);

        std::putchar('\n');
        if (fp_) std::putc('\n', fp_);
        std::fflush(stdout);
        if (fp_) std::fflush(fp_);
    }

    static void close() {
        std::lock_guard<std::mutex> lk(mtx_);
        if (fp_) { std::fclose(fp_); fp_ = nullptr; }
    }

private:
    static FILE*    fp_;
    static std::mutex mtx_;
};

#define LOG_DEBUG(...)  Logger::log(LogLevel::DEBUG, __FUNCTION__, __func__, __LINE__, __VA_ARGS__)
#define LOG_INFO(...)   Logger::log(LogLevel::INFO,  __FUNCTION__, __func__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)   Logger::log(LogLevel::WARN,  __FUNCTION__, __func__, __LINE__, __VA_ARGS__)
#define LOG_ERROR(...)  Logger::log(LogLevel::ERROR, __FUNCTION__, __func__, __LINE__, __VA_ARGS__)
#define LOG_FATAL(...)  Logger::log(LogLevel::FATAL, __FUNCTION__, __func__, __LINE__, __VA_ARGS__)