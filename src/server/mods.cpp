// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#include "mods.h"
#include "filesys.h"
#include "log.h"
#include "scripting_server.h"
#include "content/subgames.h"
#include "porting.h"

/**
 * Manage server mods
 *
 * All new calls to this class must be tested in test_servermodmanager.cpp
 */

ServerModManager::ServerModManager(const std::string &worldpath, SubgameSpec gamespec)
{
	try {
		// 参数校验：检查worldpath是否为空
		if (worldpath.empty()) {
			m_init_error = "World path is empty";
			errorstream << "[ServerModManager] ERROR: " << m_init_error << std::endl;
			return;
		}

		// 参数校验：检查worldpath是否是有效目录
		if (!fs::IsDir(worldpath)) {
			m_init_error = "World path is not a valid directory: " + worldpath;
			errorstream << "[ServerModManager] ERROR: " << m_init_error << std::endl;
			return;
		}

		// 参数校验：检查gamespec是否有效
		if (gamespec.id.empty()) {
			m_init_error = "Invalid game specification: empty game ID";
			errorstream << "[ServerModManager] ERROR: " << m_init_error << std::endl;
			return;
		}

		infostream << "[ServerModManager] Initializing mods for world: " << worldpath << std::endl;
		infostream << "[ServerModManager] Using game: " << gamespec.id << std::endl;

		// Add all game mods and all world mods
		configuration.addGameMods(gamespec);
		
		std::string worldmods_path = fixPathSlashes(worldpath + DIR_DELIM + "worldmods");
		if (fs::IsDir(worldmods_path)) {
			configuration.addModsInPath(worldmods_path, "worldmods");
			infostream << "[ServerModManager] Loaded world mods from: " << worldmods_path << std::endl;
		} else {
			warningstream << "[ServerModManager] Worldmods directory not found: " << worldmods_path << std::endl;
		}

		// Load normal mods
		std::string worldmt = fixPathSlashes(worldpath + DIR_DELIM + "world.mt");
		if (fs::PathExists(worldmt)) {
			configuration.addModsFromConfig(worldmt, gamespec.addon_mods_paths);
			infostream << "[ServerModManager] Loaded mod config from: " << worldmt << std::endl;
		} else {
			warningstream << "[ServerModManager] World config not found: " << worldmt << std::endl;
		}

		// 检查mod依赖冲突
		configuration.checkConflictsAndDeps();
		
		if (!configuration.isConsistent()) {
			m_init_error = configuration.getUnsatisfiedModsError();
			errorstream << "[ServerModManager] Mod consistency check failed: " << m_init_error << std::endl;
			return;
		}

		// 初始化成功
		m_valid = true;
		infostream << "[ServerModManager] Successfully initialized, found " << configuration.getMods().size() << " mods" << std::endl;
	} catch (const std::exception &e) {
		m_init_error = "Exception during initialization: " + std::string(e.what());
		errorstream << "[ServerModManager] FATAL ERROR: " << m_init_error << std::endl;
	} catch (...) {
		m_init_error = "Unknown exception during initialization";
		errorstream << "[ServerModManager] FATAL ERROR: " << m_init_error << std::endl;
	}
}

// 处理路径中的连续斜杠问题
std::string fixPathSlashes(const std::string &path)
{
	std::string fixed_path;
	bool last_was_delim = false;
	
	for (char c : path) {
		if (c == DIR_DELIM) {
			if (!last_was_delim) {
				fixed_path += c;
				last_was_delim = true;
			}
		} else {
			fixed_path += c;
			last_was_delim = false;
		}
	}
	
	return fixed_path;
}

bool ServerModManager::isConsistent() const
{
	if (!m_valid) {
		return false;
	}
	
	return configuration.isConsistent();
}

std::string ServerModManager::getUnsatisfiedModsError() const
{
	if (!m_valid && !m_init_error.empty()) {
		return m_init_error;
	}
	
	return configuration.getUnsatisfiedModsError();
}

bool ServerModManager::isValid() const
{
	return m_valid;
}

const std::string &ServerModManager::getInitError() const
{
	return m_init_error;
}

std::vector<ModLoadContext> ServerModManager::loadModsWithContext(ServerScripting &script)
{
	ModLoadLogger logger;
	std::vector<ModLoadContext> contexts;

	// 检查管理器是否初始化有效
	if (!isValid()) {
		logger.error("global", "init", "ServerModManager is not properly initialized: " + getUnsatisfiedModsError());
		return contexts;
	}

	// 初始化所有mod的加载上下文
	for (const ModSpec &mod : configuration.getMods()) {
		contexts.emplace_back(mod.name, mod.path);
	}

	logger.info("global", "start", "Starting to load " + std::to_string(contexts.size()) + " mods");

	// Load and run "mod" scripts
	for (auto &ctx : contexts) {
		ctx.status = ModLoadContext::LoadStatus::VALIDATING;
		logger.debug(ctx.mod_name, "validation", "Starting validation");

		// 参数校验：检查mod名称是否为空
		if (ctx.mod_name.empty()) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_VALIDATION;
			ctx.error_message = "Mod name is empty";
			logger.error(ctx.mod_name, "validation", ctx.error_message);
			continue;
		}

		// 参数校验：检查mod路径是否有效
		if (ctx.mod_path.empty()) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_VALIDATION;
			ctx.error_message = "Mod path is empty";
			logger.error(ctx.mod_name, "validation", ctx.error_message);
			continue;
		}

		// 验证路径是否为有效目录
		if (!fs::IsDir(ctx.mod_path)) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_VALIDATION;
			ctx.error_message = "Mod path is not a valid directory: " + ctx.mod_path;
			logger.error(ctx.mod_name, "validation", ctx.error_message);
			continue;
		}

		// 处理路径拼接，避免连续斜杠
		ctx.script_path = fixPathSlashes(ctx.mod_path + DIR_DELIM + "init.lua");
		logger.debug(ctx.mod_name, "validation", "Script path: " + ctx.script_path);

		// 检查脚本文件是否存在
		if (!fs::PathExists(ctx.script_path)) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_VALIDATION;
			ctx.error_message = "Init script not found: " + ctx.script_path;
			logger.warn(ctx.mod_name, "validation", ctx.error_message);
			continue;
		}

		// 执行mod检查日志
		for (const ModSpec &mod : configuration.getMods()) {
			if (mod.name == ctx.mod_name) {
				mod.checkAndLog();
				break;
			}
		}

		// 开始加载mod
		ctx.status = ModLoadContext::LoadStatus::LOADING;
		ctx.start_time = std::chrono::steady_clock::now();
		logger.info(ctx.mod_name, "loading", "Starting to load mod");

		try {
			// 调用script.loadMod并检查返回值
			if (!script.loadMod(ctx.script_path, ctx.mod_name)) {
				ctx.status = ModLoadContext::LoadStatus::FAILED_LOADING;
				ctx.error_message = "script.loadMod returned false";
				logger.error(ctx.mod_name, "loading", ctx.error_message);
				// 资源清理：卸载已部分加载的mod
				script.unloadMod(ctx.mod_name);
			} else {
				ctx.status = ModLoadContext::LoadStatus::SUCCESS;
				logger.info(ctx.mod_name, "loading", "Mod loaded successfully");
			}
		} catch (const std::exception &e) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_LOADING;
			ctx.error_message = "Exception during loadMod: " + std::string(e.what());
			logger.error(ctx.mod_name, "loading", ctx.error_message);
			// 资源清理：卸载已部分加载的mod
			script.unloadMod(ctx.mod_name);
		} catch (...) {
			ctx.status = ModLoadContext::LoadStatus::FAILED_LOADING;
			ctx.error_message = "Unknown exception during loadMod";
			logger.error(ctx.mod_name, "loading", ctx.error_message);
			// 资源清理：卸载已部分加载的mod
			script.unloadMod(ctx.mod_name);
		}

		// 记录加载结束时间
		ctx.end_time = std::chrono::steady_clock::now();
		logger.info(ctx.mod_name, "loading", "Load completed in " + std::to_string(ctx.getDurationMs()) + " ms");
	}

	// Run a callback when mods are loaded
	script.on_mods_loaded();

	// 生成加载报告
	logger.generateReport(contexts);

	return contexts;
}

// This function cannot be currenctly easily tested but it should be ASAP
void ServerModManager::loadMods(ServerScripting &script)
{
	loadModsWithContext(script);
}

const ModSpec *ServerModManager::getModSpec(const std::string &modname) const
{
	if (!isValid()) {
		warningstream << "[ServerModManager] Warning: getModSpec called on invalid manager" << std::endl;
		return nullptr;
	}

	for (const auto &mod : configuration.getMods()) {
		if (mod.name == modname)
			return &mod;
	}

	return nullptr;
}

StringSet ServerModManager::getModNames() const
{
	StringSet modlist;
	
	if (!isValid()) {
		warningstream << "[ServerModManager] Warning: getModNames called on invalid manager" << std::endl;
		return modlist;
	}

	for (const ModSpec &spec : configuration.getMods())
		modlist.insert(spec.name);
	
	return modlist;
}

std::vector<std::string> ServerModManager::getModsMediaPaths() const
{
	std::vector<std::string> paths;
	
	if (!isValid()) {
		warningstream << "[ServerModManager] Warning: getModsMediaPaths called on invalid manager" << std::endl;
		return paths;
	}

	// Iterate mods in reverse load order: Media loading expects higher priority media files first
	// and mods loading later should be able to override media of already loaded mods
	const auto &mods = configuration.getMods();
	for (auto it = mods.crbegin(); it != mods.crend(); it++) {
		const ModSpec &spec = *it;
		
		// 检查mod路径是否有效
		if (!fs::IsDir(spec.path)) {
			warningstream << "[ServerModManager] Warning: Mod path not found: " << spec.path << std::endl;
			continue;
		}
		
		// 使用修复后的路径
		std::string fixed_path = fixPathSlashes(spec.path);
		
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "textures");
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "sounds");
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "media");
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "models");
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "locale");
		fs::GetRecursiveDirs(paths, fixed_path + DIR_DELIM + "fonts");
	}
	
	return paths;
}
