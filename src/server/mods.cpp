// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#include "mods.h"
#include "filesys.h"
#include "log.h"
#include "scripting_server.h"
#include "content/subgames.h"
#include "porting.h"
#include "util/string.h"
#include <stdexcept>
#include <filesystem>
#include <vector>
#include <chrono>
#include <fstream>
#include <mutex>
#include <iomanip>
#include <sstream>
#include <algorithm>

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
	ModLoadLogger logger("mod_load.log");
	std::vector<ModLoadContext> load_contexts;

	// 初始化加载上下文
	for (const ModSpec &mod : configuration.getMods()) {
		ModLoadContext context;
		context.mod_name = mod.name;
		context.mod_path = mod.path;
		context.status = ModLoadStatus::PENDING;
		load_contexts.push_back(context);
	}

	// 打印加载的 mod 列表
	logger.info("System", "Initialization", "Loading mods:");
	for (const ModSpec &mod : configuration.getMods()) {
		logger.info("System", "Initialization", "  - " + mod.name);
	}

	// 加载并运行 "mod" 脚本
	auto t0 = std::chrono::steady_clock::now();
	for (size_t i = 0; i < configuration.getMods().size(); ++i) {
		const ModSpec &mod = configuration.getMods()[i];
		ModLoadContext &context = load_contexts[i];

		// 开始加载
		context.status = ModLoadStatus::LOADING;
		context.start_time = std::chrono::steady_clock::now();
		logger.info(mod.name, "Loading", "Starting to load mod");

		// 参数校验
		if (mod.name.empty()) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "Mod name is empty";
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Validation", "Mod name is empty");
			continue;
		}

		if (mod.path.empty()) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "Mod path is empty";
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Validation", "Mod path is empty");
			continue;
		}

		// 验证路径合法性
		if (!fs::IsDir(mod.path)) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "Mod path is not a valid directory: " + mod.path;
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Validation", "Mod path is not a valid directory: " + mod.path);
			continue;
		}

		// 处理路径拼接，避免连续斜杠
		std::string script_path = mod.path;
		if (!script_path.empty() && script_path.back() != DIR_DELIM) {
			script_path += DIR_DELIM;
		}
		script_path += "init.lua";

		context.script_path = script_path;

		// 检查脚本文件是否存在
		if (!fs::PathExists(script_path)) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "init.lua file not found: " + script_path;
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Validation", "init.lua file not found: " + script_path);
			continue;
		}

		// 加载 mod，使用 try-catch 捕获异常
		try {
			// 创建独立作用域，确保资源释放
			{
				script.loadMod(script_path, mod.name);
			}

			context.status = ModLoadStatus::SUCCESS;
			context.end_time = std::chrono::steady_clock::now();
			logger.info(mod.name, "Loading", "Mod loaded successfully");
		} catch (const std::exception &e) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "Failed to load mod: " + std::string(e.what());
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Loading", "Failed to load mod: " + std::string(e.what()));
		} catch (...) {
			context.status = ModLoadStatus::FAILED;
			context.error_message = "Unknown error occurred while loading mod";
			context.end_time = std::chrono::steady_clock::now();
			logger.error(mod.name, "Loading", "Unknown error occurred while loading mod");
		}

		// 记录加载耗时
		long long duration = context.getDurationMs();
		logger.info(mod.name, "Loading", "Mod loaded in " + std::to_string(duration) + " ms");
	}

	// 运行 mod 加载完成回调
	auto callback_start = std::chrono::steady_clock::now();
	logger.info("System", "Callback", "Running on_mods_loaded callback");
	try {
		script.on_mods_loaded();
		logger.info("System", "Callback", "on_mods_loaded callback completed successfully");
	} catch (const std::exception &e) {
		logger.error("System", "Callback", "on_mods_loaded callback failed: " + std::string(e.what()));
	} catch (...) {
		logger.error("System", "Callback", "Unknown error in on_mods_loaded callback");
	}
	auto callback_end = std::chrono::steady_clock::now();

	// 生成加载报告
	auto t1 = std::chrono::steady_clock::now();
	long long total_duration = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
	long long callback_duration = std::chrono::duration_cast<std::chrono::milliseconds>(callback_end - callback_start).count();

	logger.info("System", "Summary", "All mods loaded after " + std::to_string(total_duration) + " ms");
	logger.info("System", "Summary", "Callback execution time: " + std::to_string(callback_duration) + " ms");

	// 生成详细报告
	logger.generateReport(load_contexts);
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
