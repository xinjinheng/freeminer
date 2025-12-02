// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#pragma once

#include "content/mod_configuration.h"
#include "filesys.h"
#include "log.h"
#include "util/string.h"
#include "porting.h"
#include <memory>
#include <fstream>
#include <chrono>
#include <string>
#include <vector>
#include <map>

class ServerScripting;

// 加载上下文，记录每个mod加载的详细信息
struct ModLoadContext
{
	enum class LoadStatus {
		NOT_STARTED,
		VALIDATING,
		LOADING,
		SUCCESS,
		FAILED_VALIDATION,
		FAILED_LOADING
	};

	std::string mod_name;
	std::string mod_path;
	std::string script_path;
	LoadStatus status = LoadStatus::NOT_STARTED;
	std::chrono::steady_clock::time_point start_time;
	std::chrono::steady_clock::time_point end_time;
	std::string error_message;

	ModLoadContext(const std::string &name, const std::string &path) : mod_name(name), mod_path(path) {}

	// 获取加载耗时（毫秒）
	long long getDurationMs() const
	{
		if (status == LoadStatus::NOT_STARTED || end_time.time_since_epoch().count() == 0)
			return 0;
		return std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time).count();
	}
};

// 加载日志器类，负责记录加载过程中的所有日志信息
class ModLoadLogger
{
public:
    // 不同级别的日志记录，对接项目现有日志系统
    void debug(const std::string &mod_name, const std::string &stage, const std::string &message)
    {
        if (verbosestream) {
            verbosestream << string_format("[ModLoader][DEBUG][%s][%s] %s", mod_name.c_str(), stage.c_str(), message.c_str()) << std::endl;
        }
    }
    
    void info(const std::string &mod_name, const std::string &stage, const std::string &message)
    {
        infostream << string_format("[ModLoader][INFO][%s][%s] %s", mod_name.c_str(), stage.c_str(), message.c_str()) << std::endl;
    }
    
    void warn(const std::string &mod_name, const std::string &stage, const std::string &message)
    {
        warningstream << string_format("[ModLoader][WARNING][%s][%s] %s", mod_name.c_str(), stage.c_str(), message.c_str()) << std::endl;
    }
    
    void error(const std::string &mod_name, const std::string &stage, const std::string &message)
    {
        errorstream << string_format("[ModLoader][ERROR][%s][%s] %s", mod_name.c_str(), stage.c_str(), message.c_str()) << std::endl;
    }
    
    // 生成加载报告
    void generateReport(const std::vector<ModLoadContext> &contexts)
    {
        int success_count = 0;
        int fail_count = 0;
        long long total_duration = 0;

        for (const auto &ctx : contexts) {
            if (ctx.status == ModLoadContext::LoadStatus::SUCCESS) {
                success_count++;
                total_duration += ctx.getDurationMs();
            } else if (ctx.status == ModLoadContext::LoadStatus::FAILED_VALIDATION || ctx.status == ModLoadContext::LoadStatus::FAILED_LOADING) {
                fail_count++;
            }
        }

        info("global", "report", string_format("Mod loading completed: %d succeeded, %d failed", success_count, fail_count));
        info("global", "report", string_format("Total loading time: %lld ms", total_duration));
        if (success_count > 0)
            info("global", "report", string_format("Average loading time per mod: %lld ms", total_duration / success_count));
    }
};

/**
 * Manages server mods
 *
 * All new calls to this class must be tested in test_servermodmanager.cpp
 */
class ServerModManager
{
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
	explicit ServerModManager(std::nullptr_t) : m_valid(true) {};

	void loadMods(ServerScripting &script);
	
	// 用于测试的加载函数，返回加载上下文
	std::vector<ModLoadContext> loadModsWithContext(ServerScripting &script);
	const ModSpec *getModSpec(const std::string &modname) const;
	StringSet getModNames() const;

	inline const std::vector<ModSpec> &getMods() const {
		return configuration.getMods();
	}

	inline const std::vector<ModSpec> &getUnsatisfiedMods() const {
		return configuration.getUnsatisfiedMods();
	}

	inline bool isConsistent() const {
		return configuration.isConsistent() && m_valid;
	}

	inline std::string getUnsatisfiedModsError() const {
		if (!m_init_error.empty())
			return m_init_error;
		return configuration.getUnsatisfiedModsError();
	}

	/**
	 * Recursively gets all paths of mod folders that can contain media files.
	 *
	 * Result is ordered in descending priority, ie. files from an earlier path
	 * should not be replaced by files from a latter one.
	 */
	std::vector<std::string> getModsMediaPaths() const;

	// 新增：检查管理器是否初始化有效
	bool isValid() const { return m_valid; }

private:
	ModConfiguration configuration;
	bool m_valid = false;
	std::string m_init_error;
};
