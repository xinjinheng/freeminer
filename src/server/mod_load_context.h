// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2025 Your Name

#pragma once

#include <string>
#include <chrono>
#include <vector>
#include <fstream>
#include <mutex>

// 加载状态枚举
enum class ModLoadStatus {
    UNKNOWN,
    PENDING,
    LOADING,
    SUCCESS,
    FAILED
};

// 每个 mod 加载过程的上下文信息
struct ModLoadContext {
    std::string mod_name;                 // mod 名称
    std::string mod_path;                 // mod 路径
    std::string script_path;              // 脚本路径
    ModLoadStatus status = ModLoadStatus::UNKNOWN; // 加载状态
    std::chrono::steady_clock::time_point start_time; // 开始时间
    std::chrono::steady_clock::time_point end_time;   // 结束时间
    std::string error_message;           // 错误信息
    std::vector<std::string> log_messages; // 日志消息

    // 计算加载耗时（毫秒）
    long long getDurationMs() const {
        if (status != ModLoadStatus::SUCCESS && status != ModLoadStatus::FAILED)
            return 0;
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        return duration.count();
    }

    // 重置上下文
    void reset() {
        status = ModLoadStatus::UNKNOWN;
        error_message.clear();
        log_messages.clear();
    }
};

// 日志级别枚举
enum class LogLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR
};

// Mod 加载日志类
class ModLoadLogger {
public:
    ModLoadLogger(const std::string &log_file = "mod_load.log");
    ~ModLoadLogger();

    // 记录日志
    void log(LogLevel level, const std::string &mod_name, const std::string &stage, 
             const std::string &message, bool to_console = true);

    // 记录调试信息
    void debug(const std::string &mod_name, const std::string &stage, const std::string &message) {
        log(LogLevel::DEBUG, mod_name, stage, message);
    }

    // 记录信息
    void info(const std::string &mod_name, const std::string &stage, const std::string &message) {
        log(LogLevel::INFO, mod_name, stage, message);
    }

    // 记录警告
    void warn(const std::string &mod_name, const std::string &stage, const std::string &message) {
        log(LogLevel::WARN, mod_name, stage, message);
    }

    // 记录错误
    void error(const std::string &mod_name, const std::string &stage, const std::string &message) {
        log(LogLevel::ERROR, mod_name, stage, message);
    }

    // 生成加载报告
    void generateReport(const std::vector<ModLoadContext> &contexts);

private:
    // 获取当前时间戳字符串
    std::string getTimestamp() const;

    // 将日志级别转换为字符串
    std::string levelToString(LogLevel level) const;

    std::ofstream m_log_file;          // 日志文件流
    std::mutex m_log_mutex;            // 日志互斥锁
    std::string m_log_file_path;       // 日志文件路径
};

// 加载统计信息
struct ModLoadStats {
    int total_mods = 0;                // 总 mod 数量
    int successful_mods = 0;           // 成功加载的 mod 数量
    int failed_mods = 0;               // 加载失败的 mod 数量
    long long total_duration_ms = 0;   // 总加载时间（毫秒）
    long long max_duration_ms = 0;     // 最长加载时间（毫秒）
    long long min_duration_ms = 0;     // 最短加载时间（毫秒）
    std::string slowest_mod;           // 加载最慢的 mod
    std::string fastest_mod;           // 加载最快的 mod

    // 计算平均加载时间
    double getAverageDuration() const {
        if (total_mods == 0) return 0.0;
        return static_cast<double>(total_duration_ms) / total_mods;
    }

    // 更新统计信息
    void update(const ModLoadContext &context);
};
