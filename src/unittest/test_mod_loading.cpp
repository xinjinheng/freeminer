// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2025 Your Name

#include "test.h"
#include "server/mods.h"
#include "server/mod_load_context.h"
#include "scripting_server.h"
#include "settings.h"
#include <vector>
#include <string>
#include <chrono>

#define SUBGAME_ID "devtest"

class TestModLoading : public TestBase
{
public:
    TestModLoading() { TestManager::registerTestModule(this); }
    const char *getName() { return "TestModLoading"; }

    void runTests(IGameDef *gamedef);
    
    void testModLoadingSuccess();
    void testModLoadingFailure();
    void testModLoadingOrder();
    void testModLoadingDependencies();
    void testModLoadingPerformance();
};

static TestModLoading g_test_instance;

void TestModLoading::runTests(IGameDef *gamedef)
{
    if (!findSubgame(SUBGAME_ID).isValid()) {
        warningstream << "Can't find game " SUBGAME_ID ", skipping this module." << std::endl;
        return;
    }

    TEST(testModLoadingSuccess);
    TEST(testModLoadingFailure);
    TEST(testModLoadingOrder);
    TEST(testModLoadingDependencies);
    TEST(testModLoadingPerformance);
}

void TestModLoading::testModLoadingSuccess()
{
    // 创建测试世界
    std::string worlddir = getTestTempDirectory().append(DIR_DELIM "test_world");
    fs::CreateDir(worlddir);
    
    // 创建测试mod
    std::string mod_path = worlddir + DIR_DELIM "worldmods" + DIR_DELIM "test_mod";
    fs::CreateAllDirs(mod_path);
    
    // 创建mod.conf
    std::ofstream ofs_conf(mod_path + DIR_DELIM "mod.conf");
    ofs_conf << "name = test_mod\n";
    ofs_conf << "description = Test mod for loading\n";
    ofs_conf << "depends = default\n";
    
    // 创建init.lua
    std::ofstream ofs_lua(mod_path + DIR_DELIM "init.lua");
    ofs_lua << "print(\"Test mod loaded successfully\")\n";
    ofs_lua << "minetest.register_node(\"test_mod:test_block\", {\n";
    ofs_lua << "    description = \"Test Block\",\n";
    ofs_lua << "    tiles = {\"default_dirt.png\"},\n";
    ofs_lua << "    groups = {cracky = 3}\n";
    ofs_lua << "})\n";
    
    // 创建world.mt
    std::ofstream ofs_worldmt(worlddir + DIR_DELIM "world.mt");
    ofs_worldmt << "gameid = devtest\n";
    ofs_worldmt << "load_mod_test_mod = true\n";
    
    // 创建ServerModManager
    ServerModManager sm(worlddir, findWorldSubgame(worlddir));
    
    // 验证mod是否被正确加载
    UASSERTEQ(bool, sm.isConsistent(), true);
    UASSERTEQ(bool, sm.getUnsatisfiedMods().empty(), true);
    
    // 验证mod是否存在
    const ModSpec *mod_spec = sm.getModSpec("test_mod");
    UASSERT(mod_spec != NULL);
    UASSERTEQ(std::string, mod_spec->name, "test_mod");
    UASSERTEQ(bool, !mod_spec->path.empty(), true);
    
    // 验证mod依赖是否被正确处理
    UASSERTEQ(bool, mod_spec->dependencies.count("default") > 0, true);
}

void TestModLoading::testModLoadingFailure()
{
    // 创建测试世界
    std::string worlddir = getTestTempDirectory().append(DIR_DELIM "test_world_failure");
    fs::CreateDir(worlddir);
    
    // 创建有问题的mod
    std::string mod_path = worlddir + DIR_DELIM "worldmods" + DIR_DELIM "broken_mod";
    fs::CreateAllDirs(mod_path);
    
    // 创建mod.conf
    std::ofstream ofs_conf(mod_path + DIR_DELIM "mod.conf");
    ofs_conf << "name = broken_mod\n";
    ofs_conf << "description = Broken test mod\n";
    
    // 创建有语法错误的init.lua
    std::ofstream ofs_lua(mod_path + DIR_DELIM "init.lua");
    ofs_lua << "this is not valid Lua code\n";
    
    // 创建world.mt
    std::ofstream ofs_worldmt(worlddir + DIR_DELIM "world.mt");
    ofs_worldmt << "gameid = devtest\n";
    ofs_worldmt << "load_mod_broken_mod = true\n";
    
    // 创建ServerModManager
    ServerModManager sm(worlddir, findWorldSubgame(worlddir));
    
    // 验证mod是否被正确检测为有问题
    UASSERTEQ(bool, sm.isConsistent(), false);
    UASSERTEQ(bool, !sm.getUnsatisfiedMods().empty(), true);
    
    // 验证错误信息是否被正确记录
    std::string error_msg = sm.getUnsatisfiedModsError();
    UASSERTEQ(bool, !error_msg.empty(), true);
    UASSERTEQ(bool, error_msg.find("broken_mod") != std::string::npos, true);
}

void TestModLoading::testModLoadingOrder()
{
    // 创建测试世界
    std::string worlddir = getTestTempDirectory().append(DIR_DELIM "test_world_order");
    fs::CreateDir(worlddir);
    
    // 创建多个mod，测试加载顺序
    for (int i = 1; i <= 3; ++i) {
        std::string mod_name = "mod" + std::to_string(i);
        std::string mod_path = worlddir + DIR_DELIM "worldmods" + DIR_DELIM + mod_name;
        fs::CreateAllDirs(mod_path);
        
        // 创建mod.conf
        std::ofstream ofs_conf(mod_path + DIR_DELIM "mod.conf");
        ofs_conf << "name = " << mod_name << "\n";
        ofs_conf << "description = Test mod " << i << "\n";
        
        // 创建init.lua
        std::ofstream ofs_lua(mod_path + DIR_DELIM "init.lua");
        ofs_lua << "print(\"Mod " << i << " loaded\")\n";
    }
    
    // 创建world.mt
    std::ofstream ofs_worldmt(worlddir + DIR_DELIM "world.mt");
    ofs_worldmt << "gameid = devtest\n";
    ofs_worldmt << "load_mod_mod1 = true\n";
    ofs_worldmt << "load_mod_mod2 = true\n";
    ofs_worldmt << "load_mod_mod3 = true\n";
    
    // 创建ServerModManager
    ServerModManager sm(worlddir, findWorldSubgame(worlddir));
    
    // 验证mod加载顺序
    const std::vector<ModSpec> &mods = sm.getMods();
    UASSERTEQ(std::size_t, mods.size(), 3);
    
    // 检查mod是否按正确顺序加载
    UASSERTEQ(std::string, mods[0].name, "mod1");
    UASSERTEQ(std::string, mods[1].name, "mod2");
    UASSERTEQ(std::string, mods[2].name, "mod3");
}

void TestModLoading::testModLoadingDependencies()
{
    // 创建测试世界
    std::string worlddir = getTestTempDirectory().append(DIR_DELIM "test_world_deps");
    fs::CreateDir(worlddir);
    
    // 创建依赖mod
    std::vector<std::string> mod_names = {"base_mod", "dependent_mod", "another_dependent_mod"};
    
    for (const std::string &mod_name : mod_names) {
        std::string mod_path = worlddir + DIR_DELIM "worldmods" + DIR_DELIM + mod_name;
        fs::CreateAllDirs(mod_path);
        
        // 创建mod.conf
        std::ofstream ofs_conf(mod_path + DIR_DELIM "mod.conf");
        ofs_conf << "name = " << mod_name << "\n";
        ofs_conf << "description = Test mod with dependencies\n";
        
        // 设置依赖关系
        if (mod_name == "dependent_mod") {
            ofs_conf << "depends = base_mod\n";
        } else if (mod_name == "another_dependent_mod") {
            ofs_conf << "depends = base_mod, dependent_mod\n";
        }
        
        // 创建init.lua
        std::ofstream ofs_lua(mod_path + DIR_DELIM "init.lua");
        ofs_lua << "print(\"" << mod_name << " loaded\")\n";
    }
    
    // 创建world.mt
    std::ofstream ofs_worldmt(worlddir + DIR_DELIM "world.mt");
    ofs_worldmt << "gameid = devtest\n";
    for (const std::string &mod_name : mod_names) {
        ofs_worldmt << "load_mod_" << mod_name << " = true\n";
    }
    
    // 创建ServerModManager
    ServerModManager sm(worlddir, findWorldSubgame(worlddir));
    
    // 验证依赖关系是否被正确处理
    UASSERTEQ(bool, sm.isConsistent(), true);
    UASSERTEQ(bool, sm.getUnsatisfiedMods().empty(), true);
    
    // 验证mod加载顺序是否符合依赖关系
    const std::vector<ModSpec> &mods = sm.getMods();
    UASSERTEQ(std::size_t, mods.size(), 3);
    
    // 检查base_mod是否在dependent_mod之前加载
    size_t base_index = 0, dependent_index = 0, another_index = 0;
    for (size_t i = 0; i < mods.size(); ++i) {
        if (mods[i].name == "base_mod") base_index = i;
        if (mods[i].name == "dependent_mod") dependent_index = i;
        if (mods[i].name == "another_dependent_mod") another_index = i;
    }
    
    UASSERT(base_index < dependent_index);
    UASSERT(dependent_index < another_index);
}

void TestModLoading::testModLoadingPerformance()
{
    // 创建测试世界
    std::string worlddir = getTestTempDirectory().append(DIR_DELIM "test_world_perf");
    fs::CreateDir(worlddir);
    
    // 创建多个简单mod，测试加载性能
    for (int i = 1; i <= 10; ++i) {
        std::string mod_name = "perf_mod" + std::to_string(i);
        std::string mod_path = worlddir + DIR_DELIM "worldmods" + DIR_DELIM + mod_name;
        fs::CreateAllDirs(mod_path);
        
        // 创建mod.conf
        std::ofstream ofs_conf(mod_path + DIR_DELIM "mod.conf");
        ofs_conf << "name = " << mod_name << "\n";
        ofs_conf << "description = Performance test mod " << i << "\n";
        
        // 创建简单的init.lua
        std::ofstream ofs_lua(mod_path + DIR_DELIM "init.lua");
        ofs_lua << "print(\"Performance mod " << i << " loaded\")\n";
    }
    
    // 创建world.mt
    std::ofstream ofs_worldmt(worlddir + DIR_DELIM "world.mt");
    ofs_worldmt << "gameid = devtest\n";
    for (int i = 1; i <= 10; ++i) {
        ofs_worldmt << "load_mod_perf_mod" << i << " = true\n";
    }
    
    // 测试mod加载性能
    auto start_time = std::chrono::steady_clock::now();
    
    // 创建ServerModManager
    ServerModManager sm(worlddir, findWorldSubgame(worlddir));
    
    auto end_time = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    // 验证mod加载时间是否在合理范围内
    UASSERT(duration.count() < 1000); // 1秒内完成
    
    // 验证所有mod都被正确加载
    UASSERTEQ(bool, sm.isConsistent(), true);
    UASSERTEQ(bool, sm.getUnsatisfiedMods().empty(), true);
    
    const std::vector<ModSpec> &mods = sm.getMods();
    UASSERTEQ(std::size_t, mods.size(), 10);
}