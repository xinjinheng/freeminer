// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>
// Copyright (C) 2025 Your Name <your.email@example.com>

#include "mods.h"
#include "filesys.h"
#include "log.h"
#include "scripting_server.h"
#include "content/subgames.h"
#include "porting.h"
#include <ctime>
#include <cstdio>
#include <iostream>
#include <sstream>

// ModLoadLogger类成员函数实现
ModLoadLogger::ModLoadLogger(const std::string &log_file_path)
    : m_log_level(LogLevel::INFO),
      m_log_file_path(log_file_path),
      m_log_file(nullptr)
{
    // 打开日志文件，如果失败则只输出到控制台
    m_log_file = fopen(m_log_file_path.c_str(), "w");
    if (!m_log_file) {
        errorstream << "Failed to open mod load log file: " << m_log_file_path << std::endl;
    } else {
        // 写入日志文件头
        fprintf(m_log_file, "Mod Load Log - %s\n", getCurrentTimeString().c_str());
        fprintf(m_log_file, "----------------------------------------\n");
        fflush(m_log_file);
    }
}

ModLoadLogger::~ModLoadLogger()
{
    // 关闭日志文件
    if (m_log_file) {
        fclose(m_log_file);
        m_log_file = nullptr;
    }
}

void ModLoadLogger::setLogLevel(LogLevel level)
{
    m_log_level = level;
}

void ModLoadLogger::log(LogLevel level, const std::string &mod_name, const std::string &stage, const std::string &message)
{
    // 如果日志级别低于当前设置的级别，则不记录
    if (level < m_log_level) {
        return;
    }

    // 构建日志消息
    std::stringstream ss;
    ss << getCurrentTimeString() << " [" << getLevelString(level) << "] "
       << "Mod: " << mod_name << " Stage: " << stage << " - " << message;

    std::string log_message = ss.str();

    // 输出到控制台
    switch (level) {
        case LogLevel::DEBUG:
            infostream << log_message << std::endl;
            break;
        case LogLevel::INFO:
            infostream << log_message << std::endl;
            break;
        case LogLevel::WARN:
            warningstream << log_message << std::endl;
            break;
        case LogLevel::ERROR:
            errorstream << log_message << std::endl;
            break;
    }

    // 输出到日志文件
    if (m_log_file) {
        fprintf(m_log_file, "%s\n", log_message.c_str());
        fflush(m_log_file);
    }
}

void ModLoadLogger::logContext(const ModLoadContext &context)
{
    std::stringstream ss;
    ss << "Mod: " << context.mod.name << " Path: " << context.mod.path
       << " Status: " << context.getStatusString() << " Duration: " << context.duration_ms << "ms";

    if (!context.error_message.empty()) {
        ss << " Error: " << context.error_message;
    }

    LogLevel level = context.status == ModLoadContext::LoadStatus::SUCCESS ? LogLevel::INFO : LogLevel::ERROR;
    log(level, context.mod.name, "complete", ss.str());
}

void ModLoadLogger::logStats(const ModLoadStats &stats)
		{
			std::stringstream ss;
			ss << "Total mods: " << stats.total_mods << " Successful: " << stats.successful_mods.size()
			   << " Failed: " << stats.failed_mods.size() << " Total duration: " << stats.total_duration_ms << "ms"
			   << " Average duration: " << stats.average_duration_ms << "ms";

			log(LogLevel::INFO, "all", "summary", ss.str());
		}

std::string ModLoadLogger::getLevelString(LogLevel level) const
{
    switch (level) {
        case LogLevel::DEBUG:
            return "DEBUG";
        case LogLevel::INFO:
            return "INFO";
        case LogLevel::WARN:
            return "WARN";
        case LogLevel::ERROR:
            return "ERROR";
        default:
            return "UNKNOWN";
    }
}

std::string ModLoadLogger::getCurrentTimeString() const
{
    time_t now = time(nullptr);
    tm tm_now = *localtime(&now);
    char buffer[20];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &tm_now);
    return buffer;
}

/**
 * Manage server mods
 *
 * All new calls to this class must be tested in test_servermodmanager.cpp
 */

ServerModManager::ServerModManager(const std::string &worldpath, SubgameSpec gamespec)
{
	// Add all game mods and all world mods
	configuration.addGameMods(gamespec);
	configuration.addModsInPath(worldpath + DIR_DELIM + "worldmods", "worldmods");

	// Load normal mods
	std::string worldmt = worldpath + DIR_DELIM + "world.mt";
	configuration.addModsFromConfig(worldmt, gamespec.addon_mods_paths);
	configuration.checkConflictsAndDeps();
}

// This function cannot be currenctly easily tested but it should be ASAP
void ServerModManager::loadMods(ServerScripting &script)
{
	// 初始化日志器和统计信息
	ModLoadLogger logger;
	ModLoadStats stats;

	logger.log(ModLoadLogger::LogLevel::INFO, "all", "start", "Beginning mod loading process");

	// 打印要加载的mod列表
	std::stringstream mod_list_ss;
	for (const ModSpec &mod : configuration.getMods()) {
		mod_list_ss << mod.name << " ";
	}
	logger.log(ModLoadLogger::LogLevel::INFO, "all", "mod_list", "Server: Loading mods: " + mod_list_ss.str());

	// 加载并运行mod脚本
for (const ModSpec &mod : configuration.getMods()) {
	ModLoadContext context(mod);
	context.status = ModLoadContext::LoadStatus::INITIALIZED;
	
	// 检查mod是否已经加载
		if (getModSpec(mod.name) != nullptr) {
			context.error_message = "Mod is already loaded: " + mod.name;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 检查mod依赖是否满足
		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "dependencies", "Checking mod dependencies");
		for (const auto &dep : mod.depends) {
			if (getModSpec(dep) == nullptr) {
				context.error_message = "Missing dependency: " + dep;
				context.finishLoading(false);
				stats.update(context);
				logger.logContext(context);
				continue;
			}
		}

		// 参数校验
		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "validation", "Starting parameter validation");

		// 检查mod.name是否为空
		if (mod.name.empty()) {
			context.error_message = "Mod name is empty";
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 检查mod.name是否包含非法字符
		if (mod.name.find_first_of("\/:*?\"<>|") != std::string::npos) {
			context.error_message = "Mod name contains invalid characters: " + mod.name;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 验证mod.path是否为有效目录
		if (!fs::IsDir(mod.path)) {
			context.error_message = "Mod path is not a valid directory: " + mod.path;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 验证mod.path是否存在
		if (!fs::PathExists(mod.path)) {
			context.error_message = "Mod path does not exist: " + mod.path;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 构建script_path，处理DIR_DELIM拼接可能导致的路径错误
		std::string script_path = mod.path;
		if (!script_path.empty() && script_path.back() != DIR_DELIM) {
			script_path += DIR_DELIM;
		}
		script_path += "init.lua";

		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "path_construction", "Constructed script path: " + script_path);

		// 检查script_path是否存在
		if (!fs::PathExists(script_path)) {
			context.error_message = "Ignoring empty mod: init.lua not found at " + script_path;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 检查script_path是否可读取
		if (!fs::IsReadable(script_path)) {
			context.error_message = "Mod script is not readable: " + script_path;
			context.finishLoading(false);
			stats.update(context);
			logger.logContext(context);
			continue;
		}

		// 开始加载mod
		context.startLoading();
		logger.log(ModLoadLogger::LogLevel::INFO, mod.name, "loading", "Starting to load mod");
		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "loading", "Mod path: " + mod.path);
		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "loading", "Mod script: " + script_path);
		logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "loading", "Mod dependencies: " + [&]() {
			std::stringstream ss;
			for (const auto &dep : mod.depends) {
				ss << dep << " ";
			}
			return ss.str();
		}());

		// 增强script.loadMod的异常捕获
		bool load_success = false;
		try {
			// 调用script.loadMod加载mod
			script.loadMod(script_path, mod.name);
			load_success = true;
			logger.log(ModLoadLogger::LogLevel::DEBUG, mod.name, "loading", "Mod loaded successfully");
		} catch (const std::exception &e) {
			load_success = false;
			context.error_message = "Exception caught while loading mod: " + std::string(e.what());
			logger.log(ModLoadLogger::LogLevel::ERROR, mod.name, "loading", context.error_message);
			errorstream << "Failed to load mod " << mod.name << ": " << e.what() << std::endl;
		} catch (...) {
			load_success = false;
			context.error_message = "Unknown exception caught while loading mod";
			logger.log(ModLoadLogger::LogLevel::ERROR, mod.name, "loading", context.error_message);
			errorstream << "Failed to load mod " << mod.name << ": Unknown exception" << std::endl;
		}

		// 检查mod是否成功注册
		if (load_success && getModSpec(mod.name) == nullptr) {
			load_success = false;
			context.error_message = "Mod was loaded but not registered: " + mod.name;
			logger.log(ModLoadLogger::LogLevel::ERROR, mod.name, "registration", context.error_message);
			errorstream << "Failed to register mod " << mod.name << std::endl;
		}

		// 结束加载mod
		context.finishLoading(load_success);
		stats.update(context);
		logger.logContext(context);
		
		// 加载成功后输出详细信息
		if (load_success) {
			logger.log(ModLoadLogger::LogLevel::INFO, mod.name, "post_load", "Mod loaded successfully in " + std::to_string(context.duration_ms) + "ms");
		} else {
			logger.log(ModLoadLogger::LogLevel::WARN, mod.name, "post_load", "Mod failed to load in " + std::to_string(context.duration_ms) + "ms");
		}
	}

	// 运行mod加载完成后的回调
logger.log(ModLoadLogger::LogLevel::INFO, "all", "callback", "Running on_mods_loaded callback");
try {
	script.on_mods_loaded();
	logger.log(ModLoadLogger::LogLevel::DEBUG, "all", "callback", "on_mods_loaded callback executed successfully");
} catch (const std::exception &e) {
	std::string error_msg = "Exception caught while running on_mods_loaded callback: " + std::string(e.what());
	logger.log(ModLoadLogger::LogLevel::ERROR, "all", "callback", error_msg);
	errorstream << error_msg << std::endl;
} catch (...) {
	std::string error_msg = "Unknown exception caught while running on_mods_loaded callback";
	logger.log(ModLoadLogger::LogLevel::ERROR, "all", "callback", error_msg);
	errorstream << error_msg << std::endl;
}

	// 生成并记录加载报告
		logger.logStats(stats);
		logger.log(ModLoadLogger::LogLevel::INFO, "all", "finish", "Mod loading process completed");
		
		// 输出成功加载的mod列表
		if (!stats.successful_mods.empty()) {
			std::stringstream ss;
			ss << "Successfully loaded mods: ";
			for (const auto &mod_name : stats.successful_mods) {
				ss << mod_name << " ";
			}
			logger.log(ModLoadLogger::LogLevel::INFO, "all", "success_list", ss.str());
		}
		
		// 输出加载失败的mod列表
		if (!stats.failed_mods.empty()) {
			std::stringstream ss;
			ss << "Failed to load mods: ";
			for (const auto &mod_name : stats.failed_mods) {
				ss << mod_name << " ";
			}
			logger.log(ModLoadLogger::LogLevel::WARN, "all", "failed_list", ss.str());
		}
}

const ModSpec *ServerModManager::getModSpec(const std::string &modname) const
{
	for (const auto &mod : configuration.getMods()) {
		if (mod.name == modname)
			return &mod;
	}

	return nullptr;
}

void ServerModManager::getModNames(std::vector<std::string> &modlist) const
{
	for (const ModSpec &spec : configuration.getMods())
		modlist.push_back(spec.name);
}

void ServerModManager::getModsMediaPaths(std::vector<std::string> &paths) const
{
	// Iterate mods in reverse load order: Media loading expects higher priority media files first
	// and mods loading later should be able to override media of already loaded mods
	const auto &mods = configuration.getMods();
	for (auto it = mods.crbegin(); it != mods.crend(); it++) {
		const ModSpec &spec = *it;
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "textures");
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "sounds");
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "media");
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "models");
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "locale");
		fs::GetRecursiveDirs(paths, spec.path + DIR_DELIM + "fonts");
	}
}
