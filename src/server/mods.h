// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>
// Copyright (C) 2025 Your Name <your.email@example.com>

#pragma once

#include "content/mod_configuration.h"
#include "content/mods.h"
#include <memory>
#include <string>
#include <chrono>

class ServerScripting;

/**
 * 记录每个mod加载过程中的上下文信息
 */
struct ModLoadContext
{
    /**
     * mod加载状态枚举
     */
    enum class LoadStatus
    {
        UNINITIALIZED,  // 未初始化
        INITIALIZED,    // 已初始化
        LOADING,        // 正在加载
        SUCCESS,        // 加载成功
        FAILED          // 加载失败
    };

    /**
     * 构造函数
     * @param mod 要加载的mod的ModSpec
     */
    explicit ModLoadContext(const ModSpec &mod)
        : mod(mod),
          status(LoadStatus::UNINITIALIZED),
          start_time(std::chrono::steady_clock::time_point::min()),
          end_time(std::chrono::steady_clock::time_point::min()),
          duration_ms(0)
    {}

    /**
     * 开始加载mod
     */
    void startLoading()
    {
        status = LoadStatus::LOADING;
        start_time = std::chrono::steady_clock::now();
    }

    /**
     * 结束加载mod
     * @param success 加载是否成功
     */
    void finishLoading(bool success)
    {
        end_time = std::chrono::steady_clock::now();
        duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            end_time - start_time).count();
        status = success ? LoadStatus::SUCCESS : LoadStatus::FAILED;
    }

    /**
     * 获取加载状态的字符串表示
     * @return 加载状态的字符串表示
     */
    std::string getStatusString() const
    {
        switch (status)
        {
            case LoadStatus::UNINITIALIZED:
                return "uninitialized";
            case LoadStatus::INITIALIZED:
                return "initialized";
            case LoadStatus::LOADING:
                return "loading";
            case LoadStatus::SUCCESS:
                return "success";
            case LoadStatus::FAILED:
                return "failed";
            default:
                return "unknown";
        }
    }

    const ModSpec &mod;                 // mod的基本信息
    LoadStatus status;                   // 加载状态
    std::chrono::steady_clock::time_point start_time;  // 开始加载时间
    std::chrono::steady_clock::time_point end_time;    // 结束加载时间
    long long duration_ms;               // 加载耗时（毫秒）
    std::string error_message;           // 错误信息（如果加载失败）
};

/**
 * 加载统计信息
 */
struct ModLoadStats
{
    ModLoadStats()
        : total_mods(0),
          total_duration_ms(0),
          average_duration_ms(0)
    {}

    /**
     * 更新统计信息
     * @param context 已完成加载的mod的上下文
     */
    void update(const ModLoadContext &context)
    {
        total_mods++;
        total_duration_ms += context.duration_ms;
        average_duration_ms = total_mods > 0 ? static_cast<double>(total_duration_ms) / total_mods : 0.0;

        if (context.status == ModLoadContext::LoadStatus::SUCCESS) {
            successful_mods.push_back(context.mod.name);
        } else {
            failed_mods.push_back(context.mod.name);
        }
    }

    int total_mods;               // 总mod数量
    std::vector<std::string> successful_mods; // 成功加载的mod名称列表
    std::vector<std::string> failed_mods;     // 加载失败的mod名称列表
    long long total_duration_ms;   // 总加载耗时（毫秒）
    double average_duration_ms;    // 平均加载耗时（毫秒）
};

/**
 * mod加载日志类
 */
class ModLoadLogger
{
public:
    /**
     * 日志级别枚举
     */
    enum class LogLevel
    {
        DEBUG,   // 调试信息
        INFO,    // 普通信息
        WARN,    // 警告信息
        ERROR    // 错误信息
    };

    /**
     * 构造函数
     * @param log_file_path 日志文件路径（可选）
     */
    explicit ModLoadLogger(const std::string &log_file_path = "mod_load.log");

    /**
     * 析构函数
     */
    ~ModLoadLogger();

    /**
     * 设置日志级别
     * @param level 日志级别
     */
    void setLogLevel(LogLevel level);

    /**
     * 记录日志
     * @param level 日志级别
     * @param mod_name mod名称
     * @param stage 加载阶段
     * @param message 日志信息
     */
    void log(LogLevel level, const std::string &mod_name, const std::string &stage, const std::string &message);

    /**
     * 记录mod加载上下文
     * @param context mod加载上下文
     */
    void logContext(const ModLoadContext &context);

    /**
     * 记录加载统计信息
     * @param stats 加载统计信息
     */
    void logStats(const ModLoadStats &stats);

private:
    /**
     * 获取日志级别的字符串表示
     * @param level 日志级别
     * @return 日志级别的字符串表示
     */
    std::string getLevelString(LogLevel level) const;

    /**
     * 获取当前时间的字符串表示
     * @return 当前时间的字符串表示
     */
    std::string getCurrentTimeString() const;

    LogLevel m_log_level;              // 日志级别
    std::string m_log_file_path;       // 日志文件路径
    FILE *m_log_file;                   // 日志文件指针
};


/**
 * Manages server mods
 *
 * All new calls to this class must be tested in test_servermodmanager.cpp
 */
class ServerModManager
{
	ModConfiguration configuration;

public:

	/**
	 * Creates a ServerModManager
	 * @param worldpath path to world
	 * @param gamespec game used by the world
	 */
	ServerModManager(const std::string &worldpath, SubgameSpec gamespec);

	/**
	 * Creates an empty ServerModManager. For testing purposes.
	 * Note: definition looks like this so it isn't accidentally used.
	*/
	explicit ServerModManager(std::nullptr_t) {};

	void loadMods(ServerScripting &script);
	const ModSpec *getModSpec(const std::string &modname) const;
	void getModNames(std::vector<std::string> &modlist) const;

	inline const std::vector<ModSpec> &getMods() const {
		return configuration.getMods();
	}

	inline const std::vector<ModSpec> &getUnsatisfiedMods() const {
		return configuration.getUnsatisfiedMods();
	}

	inline bool isConsistent() const {
		return configuration.isConsistent();
	}

	inline std::string getUnsatisfiedModsError() const {
		return configuration.getUnsatisfiedModsError();
	}

	/**
	 * Recursively gets all paths of mod folders that can contain media files.
	 *
	 * Result is ordered in descending priority, ie. files from an earlier path
	 * should not be replaced by files from a latter one.
	 *
	 * @param paths result vector
	 */
	void getModsMediaPaths(std::vector<std::string> &paths) const;
};
