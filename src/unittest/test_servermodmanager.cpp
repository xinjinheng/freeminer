// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2018 nerzhul, Loic Blot <loic.blot@unix-experience.fr>

#include "test.h"
#include <algorithm>
#include "server/mods.h"
#include "scripting_server.h"
#include "settings.h"
#include "util/string.h"

// 模拟的ServerScripting类，用于测试错误处理
class MockServerScripting : public ServerScripting
{
public:
	MockServerScripting() : ServerScripting(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) {}
	
	// 模拟loadMod失败的情况
	bool m_load_mod_fail = false;
	std::string m_last_loaded_mod;
	std::string m_last_loaded_path;
	std::vector<std::string> unloaded_mods;

	bool loadMod(const std::string &script_path, const std::string &mod_name) override
	{
		m_last_loaded_path = script_path;
		m_last_loaded_mod = mod_name;
		
		if (m_load_mod_fail) {
			return false;
		}
		
		return true;
	}
	
	void unloadMod(const std::string &modname) override
	{
		unloaded_mods.push_back(modname);
		// Remove from tracked loaded mod if needed
		if (m_last_loaded_mod == modname) {
			m_last_loaded_mod.clear();
		}
	}

	void on_mods_loaded() override {}
};

#define SUBGAME_ID "devtest"

class TestServerModManager : public TestBase
{
public:
	TestServerModManager() { TestManager::registerTestModule(this); }
	const char *getName() { return "TestServerModManager"; }

	void runTests(IGameDef *gamedef);

	std::string m_worlddir;

	static ServerModManager makeManager(const std::string &worldpath) {
		return ServerModManager(worldpath, findWorldSubgame(worldpath));
	}

	void testCreation();
	void testIsConsistent();
	void testUnsatisfiedMods();
	void testGetMods();
	void testGetModsWrongDir();
	void testGetModspec();
	void testGetModNamesWrongDir();
	void testGetModNames();
	void testGetModMediaPathsWrongDir();
	void testGetModMediaPaths();
	
	// 错误处理测试
	void testEmptyModName();
	void testInvalidModPath();
	void testMissingInitScript();
	void testLoadModFailure();
	// 初始化错误测试
	void testInvalidWorldPath();
	void testEmptyGameID();
};

static TestServerModManager g_test_instance;

void TestServerModManager::runTests(IGameDef *gamedef)
{
	// 先运行初始化错误测试，不需要依赖游戏存在
	runTest(testInvalidWorldPath, "Test invalid world path initialization failure");
	runTest(testEmptyGameID, "Test empty game ID initialization failure");
	
	if (!findSubgame(SUBGAME_ID).isValid()) {
		warningstream << "Can't find game " SUBGAME_ID ", skipping this module." << std::endl;
		return;
	}

	auto test_mods = getTestTempDirectory().append(DIR_DELIM "test_mods");
	{
		auto p = test_mods + (DIR_DELIM "test_mod" DIR_DELIM);
		fs::CreateAllDirs(p);
		std::ofstream ofs1(p + "mod.conf", std::ios::out | std::ios::binary);
		ofs1 << "name = test_mod\n"
			<< "description = Does nothing\n";
		std::ofstream ofs2(p + "init.lua", std::ios::out | std::ios::binary);
		ofs2 << "-- intentionally empty\n";
	}

	setenv("MINETEST_MOD_PATH", test_mods.c_str(), 1);

	m_worlddir = getTestTempDirectory().append(DIR_DELIM "world");
	fs::CreateDir(m_worlddir);

	TEST(testCreation);
	TEST(testIsConsistent);
	TEST(testGetModsWrongDir);
	TEST(testUnsatisfiedMods);
	TEST(testGetMods);
	TEST(testGetModspec);
	TEST(testGetModNamesWrongDir);
	TEST(testGetModNames);
	TEST(testGetModMediaPathsWrongDir);
	TEST(testGetModMediaPaths);
	// 错误处理测试
	TEST(testEmptyModName);
	TEST(testInvalidModPath);
	TEST(testMissingInitScript);
	TEST(testLoadModFailure);
	// TODO: test MINETEST_GAME_PATH

	unsetenv("MINETEST_MOD_PATH");
}

void TestServerModManager::testCreation()
{
	std::string path = m_worlddir + DIR_DELIM + "world.mt";
	Settings world_config;
	world_config.set("gameid", SUBGAME_ID);
	world_config.set("load_mod_test_mod", "true");
	UASSERTEQ(bool, world_config.updateConfigFile(path.c_str()), true);

	auto sm = makeManager(m_worlddir);
}

void TestServerModManager::testGetModsWrongDir()
{
	// Test in non worlddir to ensure no mods are found
	auto sm = makeManager(m_worlddir + DIR_DELIM "..");
	UASSERTEQ(bool, sm.getMods().empty(), true);
}

void TestServerModManager::testUnsatisfiedMods()
{
	auto sm = makeManager(m_worlddir);
	UASSERTEQ(bool, sm.getUnsatisfiedMods().empty(), true);
}

void TestServerModManager::testIsConsistent()
{
	auto sm = makeManager(m_worlddir);
	UASSERTEQ(bool, sm.isConsistent(), true);
}

void TestServerModManager::testGetMods()
{
	auto sm = makeManager(m_worlddir);
	const auto &mods = sm.getMods();
	// `ls ./games/devtest/mods | wc -l` + 1 (test mod)
	UASSERTEQ(std::size_t, mods.size(), 35 + 1);

	// Ensure we found basenodes mod (part of devtest)
	// and test_mod (for testing MINETEST_MOD_PATH).
	bool default_found = false;
	bool test_mod_found = false;
	for (const auto &m : mods) {
		if (m.name == "basenodes")
			default_found = true;
		if (m.name == "test_mod")
			test_mod_found = true;

		// Verify if paths are not empty
		UASSERTEQ(bool, m.path.empty(), false);
	}

	UASSERTEQ(bool, default_found, true);
	UASSERTEQ(bool, test_mod_found, true);

	UASSERT(mods.front().name == "first_mod");
	UASSERT(mods.back().name == "last_mod");
}

void TestServerModManager::testGetModspec()
{
	auto sm = makeManager(m_worlddir);
	UASSERTEQ(const ModSpec *, sm.getModSpec("wrongmod"), NULL);
	UASSERT(sm.getModSpec("basenodes") != NULL);
}

void TestServerModManager::testGetModNamesWrongDir()
{
	auto sm = makeManager(m_worlddir + DIR_DELIM "..");
	std::vector<std::string> result;
	sm.getModNames(result);
	UASSERTEQ(bool, result.empty(), true);
}

void TestServerModManager::testGetModNames()
{
	auto sm = makeManager(m_worlddir);
	std::vector<std::string> result;
	sm.getModNames(result);
	UASSERTEQ(bool, result.empty(), false);
	UASSERT(std::find(result.begin(), result.end(), "basenodes") != result.end());
}

void TestServerModManager::testGetModMediaPathsWrongDir()
{
	auto sm = makeManager(m_worlddir + DIR_DELIM "..");
	std::vector<std::string> result;
	sm.getModsMediaPaths(result);
	UASSERTEQ(bool, result.empty(), true);
}

void TestServerModManager::testGetModMediaPaths()
{
	auto sm = makeManager(m_worlddir);
	std::vector<std::string> result;
	sm.getModsMediaPaths(result);
	UASSERTEQ(bool, result.empty(), false);

	// Test media overriding:
	// unittests depends on basenodes to override default_dirt.png,
	// thus the unittests texture path must come first in the returned media paths to take priority
	auto it = std::find(result.begin(), result.end(), sm.getModSpec("unittests")->path + DIR_DELIM + "textures");
	UASSERT(it != result.end());
	UASSERT(std::find(++it, result.end(), sm.getModSpec("basenodes")->path + DIR_DELIM + "textures") != result.end());
}

void TestServerModManager::testEmptyModName()
{
	// 创建一个空mod名称的测试mod
	auto test_mods = getTestTempDirectory().append(DIR_DELIM "test_mod_empty_name");
	auto p = test_mods + (DIR_DELIM "empty_name_mod" DIR_DELIM);
	fs::CreateAllDirs(p);
	std::ofstream ofs1(p + "mod.conf", std::ios::out | std::ios::binary);
	// 故意不设置name字段
	ofs1 << "description = Mod with empty name\n";
	std::ofstream ofs2(p + "init.lua", std::ios::out | std::ios::binary);
	ofs2 << "-- intentionally empty\n";

	// 创建临时世界目录
	std::string test_world = getTestTempDirectory().append(DIR_DELIM "test_world_empty_name");
	fs::CreateDir(test_world);
	
	std::string path = test_world + DIR_DELIM + "world.mt";
	Settings world_config;
	world_config.set("gameid", SUBGAME_ID);
	world_config.updateConfigFile(path.c_str());
	
	// 添加空名称mod到配置
	auto sm = ServerModManager(nullptr);
	ModConfiguration &conf = *reinterpret_cast<ModConfiguration*>(&sm.configuration);
	conf.addModsInPath(test_mods, "test_mods");
	conf.checkConflictsAndDeps();
	
	// 测试加载空名称mod
	MockServerScripting script;
	auto contexts = sm.loadModsWithContext(script);
	
	// 检查是否正确处理了空名称mod
	for (const auto &ctx : contexts) {
		if (ctx.mod_name.empty()) {
			UASSERTEQ(ModLoadContext::LoadStatus, ctx.status, ModLoadContext::LoadStatus::FAILED_VALIDATION);
			UASSERTEQ(bool, ctx.error_message.find("Mod name is empty") != std::string::npos, true);
		}
	}
}

void TestServerModManager::testInvalidModPath()
{
	// 创建一个具有无效路径的mod
	ServerModManager sm(nullptr);
	ModConfiguration &conf = *reinterpret_cast<ModConfiguration*>(&sm.configuration);
	
	// 添加一个具有无效路径的mod
	ModSpec invalid_mod("invalid_mod", "/nonexistent/path/mod", false, "test_mods");
	conf.addMods({invalid_mod});
	conf.checkConflictsAndDeps();
	
	// 测试加载无效路径的mod
	MockServerScripting script;
	auto contexts = sm.loadModsWithContext(script);
	
	// 检查是否正确处理了无效路径
	UASSERTEQ(size_t, contexts.size(), 1);
	UASSERTEQ(ModLoadContext::LoadStatus, contexts[0].status, ModLoadContext::LoadStatus::FAILED_VALIDATION);
	UASSERTEQ(bool, contexts[0].error_message.find("not a valid directory") != std::string::npos, true);
}

void TestServerModManager::testMissingInitScript()
{
	// 创建一个没有init.lua的mod
	auto test_mods = getTestTempDirectory().append(DIR_DELIM "test_mod_missing_init");
	auto p = test_mods + (DIR_DELIM "missing_init_mod" DIR_DELIM);
	fs::CreateAllDirs(p);
	std::ofstream ofs1(p + "mod.conf", std::ios::out | std::ios::binary);
	ofs1 << "name = missing_init_mod\n";
	ofs1 << "description = Mod missing init.lua\n";
	// 不创建init.lua文件

	// 创建临时世界目录
	std::string test_world = getTestTempDirectory().append(DIR_DELIM "test_world_missing_init");
	fs::CreateDir(test_world);
	
	std::string path = test_world + DIR_DELIM + "world.mt";
	Settings world_config;
	world_config.set("gameid", SUBGAME_ID);
	world_config.updateConfigFile(path.c_str());
	
	// 添加mod到配置
	auto sm = ServerModManager(nullptr);
	ModConfiguration &conf = *reinterpret_cast<ModConfiguration*>(&sm.configuration);
	conf.addModsInPath(test_mods, "test_mods");
	conf.checkConflictsAndDeps();
	
	// 测试加载缺少init.lua的mod
	MockServerScripting script;
	auto contexts = sm.loadModsWithContext(script);
	
	// 检查是否正确处理了缺少init.lua的mod
	for (const auto &ctx : contexts) {
		if (ctx.mod_name == "missing_init_mod") {
			UASSERTEQ(ModLoadContext::LoadStatus, ctx.status, ModLoadContext::LoadStatus::FAILED_VALIDATION);
			UASSERTEQ(bool, ctx.error_message.find("Init script not found") != std::string::npos, true);
		}
	}
}

void TestServerModManager::testLoadModFailure()
{
	// 创建一个正常的mod，但让loadMod返回失败
	auto test_mods = getTestTempDirectory().append(DIR_DELIM "test_mod_load_fail");
	auto p = test_mods + (DIR_DELIM "load_fail_mod" DIR_DELIM);
	fs::CreateAllDirs(p);
	std::ofstream ofs1(p + "mod.conf", std::ios::out | std::ios::binary);
	ofs1 << "name = load_fail_mod\n";
	ofs1 << "description = Mod that fails to load\n";
	std::ofstream ofs2(p + "init.lua", std::ios::out | std::ios::binary);
	ofs2 << "-- intentionally empty\n";

	// 创建临时世界目录
	std::string test_world = getTestTempDirectory().append(DIR_DELIM "test_world_load_fail");
	fs::CreateDir(test_world);
	
	std::string path = test_world + DIR_DELIM + "world.mt";
	Settings world_config;
	world_config.set("gameid", SUBGAME_ID);
	world_config.set("load_mod_load_fail_mod", "true");
	world_config.updateConfigFile(path.c_str());
	
	// 加载mod
	auto sm = makeManager(test_world);
	MockServerScripting script;
	script.m_load_mod_fail = true; // 让loadMod返回失败
	
	auto contexts = sm.loadModsWithContext(script);
	
	// 检查是否正确处理了loadMod失败
	for (const auto &ctx : contexts) {
		if (ctx.mod_name == "load_fail_mod") {
			UASSERTEQ(ModLoadContext::LoadStatus, ctx.status, ModLoadContext::LoadStatus::FAILED_LOADING);
			UASSERTEQ(bool, ctx.error_message.find("script.loadMod returned false") != std::string::npos, true);
			UASSERTEQ(std::string, script.m_last_loaded_mod, "load_fail_mod");
			// 验证资源清理
			UASSERTEQ(size_t, script.unloaded_mods.size(), 1);
			UASSERTEQ(std::string, script.unloaded_mods[0], "load_fail_mod");
			UASSERTEQ(bool, script.m_last_loaded_mod.empty(), true);
		}
	}
}

void TestServerModManager::testInvalidWorldPath()
{
	// 测试无效世界路径初始化失败
	ServerModManager sm("/invalid/world/path/that/does/not/exist", findSubgame(SUBGAME_ID));
	
	UASSERTEQ(bool, sm.isValid(), false);
	UASSERTEQ(bool, sm.isConsistent(), false);
	UASSERTEQ(bool, sm.getInitError().find("not a valid directory") != std::string::npos, true);
	
	// 测试无效状态下调用其他方法
	StringSet mod_names = sm.getModNames();
	UASSERTEQ(size_t, mod_names.size(), 0);
	
	std::vector<std::string> media_paths = sm.getModsMediaPaths();
	UASSERTEQ(size_t, media_paths.size(), 0);
	
	const ModSpec *spec = sm.getModSpec("test_mod");
	UASSERT(spec == nullptr);
	
	// 测试加载mod时直接返回空
	MockServerScripting script;
	auto contexts = sm.loadModsWithContext(script);
	UASSERTEQ(size_t, contexts.size(), 0);
}

void TestServerModManager::testEmptyGameID()
{
	// 创建临时世界目录
	std::string test_world = getTestTempDirectory().append(DIR_DELIM "test_world_empty_gameid");
	fs::CreateDir(test_world);
	
	// 创建一个空游戏ID的GameSpec
	GameSpec empty_game;
	empty_game.id = "";
	
	ServerModManager sm(test_world, empty_game);
	
	UASSERTEQ(bool, sm.isValid(), false);
	UASSERTEQ(bool, sm.isConsistent(), false);
	UASSERTEQ(bool, sm.getInitError().find("empty game ID") != std::string::npos, true);
}
	UASSERTEQ(bool, script.m_last_loaded_mod.empty(), true);
}
