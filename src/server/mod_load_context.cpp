// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2025 Your Name

#include "mod_load_context.h"
#include <iomanip>
#include <sstream>
#include <algorithm>

ModLoadLogger::ModLoadLogger(const std::string &log_file) : m_log_file_path(log_file) {
    // 打开日志文件，追加模式
    m_log_file.open(log_file, std::ios::out | std::ios::app);
    if (!m_log_file.is_open()) {
        // 如果无法打开日志文件，只输出到控制台
        std::cerr << "Warning: Could not open log file: " << log_file << std::endl;
    }
}

ModLoadLogger::~ModLoadLogger() {
    if (m_log_file.is_open()) {
        m_log_file.close();
    }
}

std::string ModLoadLogger::getTimestamp() const {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch() % std::chrono::seconds(1));
    
    std::ostringstream oss;
    oss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S")
        << "." << std::setw(3) << std::setfill('0') << ms.count();
    return oss.str();
}

std::string ModLoadLogger::levelToString(LogLevel level) const {
    switch (level) {
        case LogLevel::DEBUG: return "DEBUG";
        case LogLevel::INFO: return "INFO";
        case LogLevel::WARN: return "WARN";
        case LogLevel::ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

void ModLoadLogger::log(LogLevel level, const std::string &mod_name, const std::string &stage, 
                        const std::string &message, bool to_console) {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    
    std::string timestamp = getTimestamp();
    std::string level_str = levelToString(level);
    
    // 构建日志消息
    std::ostringstream oss;
    oss << "[" << timestamp << "] "
        << "[" << level_str << "] "
        << "[Mod: " << mod_name << "] "
        << "[Stage: " << stage << "] "
        << message;
    
    std::string log_message = oss.str();
    
    // 输出到控制台
    if (to_console) {
        switch (level) {
            case LogLevel::DEBUG:
                std::cout << log_message << std::endl;
                break;
            case LogLevel::INFO:
                std::cout << log_message << std::endl;
                break;
            case LogLevel::WARN:
                std::cerr << "WARNING: " << log_message << std::endl;
                break;
            case LogLevel::ERROR:
                std::cerr << "ERROR: " << log_message << std::endl;
                break;
        }
    }
    
    // 写入日志文件
    if (m_log_file.is_open()) {
        m_log_file << log_message << std::endl;
        m_log_file.flush();
    }
}

void ModLoadLogger::generateReport(const std::vector<ModLoadContext> &contexts) {
    ModLoadStats stats;
    
    // 计算统计信息
    for (const auto &context : contexts) {
        stats.update(context);
    }
    
    // 生成报告
    std::ostringstream report;
    report << "=== Mod Loading Report ===\n";
    report << "Total mods: " << stats.total_mods << "\n";
    report << "Successfully loaded: " << stats.successful_mods << "\n";
    report << "Failed to load: " << stats.failed_mods << "\n";
    report << "Total loading time: " << stats.total_duration_ms << " ms\n";
    report << "Average loading time: " << stats.getAverageDuration() << " ms\n";
    
    if (stats.total_mods > 0) {
        report << "Fastest mod: " << stats.fastest_mod << " (" << stats.min_duration_ms << " ms)\n";
        report << "Slowest mod: " << stats.slowest_mod << " (" << stats.max_duration_ms << " ms)\n";
    }
    
    report << "\n=== Detailed Loading Results ===\n";
    for (const auto &context : contexts) {
        report << "Mod: " << context.mod_name << "\n";
        report << "  Status: " << (context.status == ModLoadStatus::SUCCESS ? "SUCCESS" : "FAILED") << "\n";
        report << "  Duration: " << context.getDurationMs() << " ms\n";
        if (!context.error_message.empty()) {
            report << "  Error: " << context.error_message << "\n";
        }
        report << "\n";
    }
    
    // 输出报告
    std::cout << report.str() << std::endl;
    
    // 写入日志文件
    if (m_log_file.is_open()) {
        m_log_file << report.str() << std::endl;
        m_log_file.flush();
    }
}

void ModLoadStats::update(const ModLoadContext &context) {
    total_mods++;
    
    if (context.status == ModLoadStatus::SUCCESS) {
        successful_mods++;
    } else if (context.status == ModLoadStatus::FAILED) {
        failed_mods++;
    }
    
    long long duration = context.getDurationMs();
    total_duration_ms += duration;
    
    if (total_mods == 1) {
        max_duration_ms = duration;
        min_duration_ms = duration;
        slowest_mod = context.mod_name;
        fastest_mod = context.mod_name;
    } else {
        if (duration > max_duration_ms) {
            max_duration_ms = duration;
            slowest_mod = context.mod_name;
        }
        if (duration < min_duration_ms) {
            min_duration_ms = duration;
            fastest_mod = context.mod_name;
        }
    }
}
