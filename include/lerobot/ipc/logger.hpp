#pragma once

#include <iostream>
#include <sstream>
#include <mutex>
#include <chrono>
#include <iomanip>

namespace lerobot::ipc {

enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3,
    OFF = 4
};

class Logger {
public:
    static Logger& instance() {
        static Logger logger;
        return logger;
    }

    void set_level(LogLevel level) {
        level_ = level;
    }

    LogLevel level() const {
        return level_;
    }

    template<typename... Args>
    void log(LogLevel level, const char* file, int line, Args&&... args) {
        if (level < level_) return;

        std::ostringstream ss;
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;

        ss << "[" << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %H:%M:%S")
           << "." << std::setfill('0') << std::setw(3) << ms.count() << "] "
           << "[" << level_to_string(level) << "] "
           << "[" << extract_filename(file) << ":" << line << "] ";

        (ss << ... << std::forward<Args>(args));
        ss << "\n";

        std::lock_guard<std::mutex> lock(mutex_);
        if (level == LogLevel::ERROR || level == LogLevel::WARN) {
            std::cerr << ss.str() << std::flush;
        } else {
            std::cout << ss.str() << std::flush;
        }
    }

private:
    Logger() = default;
    LogLevel level_{LogLevel::INFO};
    std::mutex mutex_;

    static const char* level_to_string(LogLevel level) {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO:  return "INFO ";
            case LogLevel::WARN:  return "WARN ";
            case LogLevel::ERROR: return "ERROR";
            default:              return "UNKNOWN";
        }
    }

    static const char* extract_filename(const char* path) {
        const char* file = path;
        while (*path) {
            if (*path == '/' || *path == '\\') {
                file = path + 1;
            }
            path++;
        }
        return file;
    }
};

#define IPC_LOG_DEBUG(...) ::lerobot::ipc::Logger::instance().log(::lerobot::ipc::LogLevel::DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#define IPC_LOG_INFO(...)  ::lerobot::ipc::Logger::instance().log(::lerobot::ipc::LogLevel::INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define IPC_LOG_WARN(...)  ::lerobot::ipc::Logger::instance().log(::lerobot::ipc::LogLevel::WARN,  __FILE__, __LINE__, __VA_ARGS__)
#define IPC_LOG_ERROR(...) ::lerobot::ipc::Logger::instance().log(::lerobot::ipc::LogLevel::ERROR, __FILE__, __LINE__, __VA_ARGS__)

} // namespace lerobot::ipc
