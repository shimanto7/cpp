#pragma once
#include <string>
#include <fstream>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <iostream>

enum class LogLevel { DEBUG, INFO, WARNING, ERROR };

class Logger {
public:
    static Logger& instance() {
        static Logger inst;
        return inst;
    }

    void init(const std::string& filepath, LogLevel min_level = LogLevel::INFO) {
        std::lock_guard<std::mutex> lock(mutex_);
        file_.open(filepath, std::ios::app);
        min_level_ = min_level;
    }

    void log(LogLevel level, const std::string& msg) {
        if (level < min_level_) return;
        std::lock_guard<std::mutex> lock(mutex_);
        std::string entry = format(level, msg);
        std::cout << entry << "\n";
        if (file_.is_open()) file_ << entry << "\n" << std::flush;
    }

    void debug(const std::string& m)   { log(LogLevel::DEBUG,   m); }
    void info(const std::string& m)    { log(LogLevel::INFO,    m); }
    void warning(const std::string& m) { log(LogLevel::WARNING, m); }
    void error(const std::string& m)   { log(LogLevel::ERROR,   m); }

private:
    Logger() = default;
    std::ofstream file_;
    std::mutex    mutex_;
    LogLevel      min_level_ = LogLevel::INFO;

    static std::string format(LogLevel lvl, const std::string& msg) {
        auto now = std::chrono::system_clock::now();
        auto t   = std::chrono::system_clock::to_time_t(now);
        std::ostringstream ss;
        ss << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S")
           << " [" << level_str(lvl) << "] " << msg;
        return ss.str();
    }

    static const char* level_str(LogLevel l) {
        switch (l) {
            case LogLevel::DEBUG:   return "DEBUG";
            case LogLevel::INFO:    return "INFO ";
            case LogLevel::WARNING: return "WARN ";
            case LogLevel::ERROR:   return "ERROR";
        }
        return "?";
    }
};

#define LOG_DEBUG(m)   Logger::instance().debug(m)
#define LOG_INFO(m)    Logger::instance().info(m)
#define LOG_WARN(m)    Logger::instance().warning(m)
#define LOG_ERROR(m)   Logger::instance().error(m)
