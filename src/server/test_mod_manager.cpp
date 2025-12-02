#include <gtest/gtest.h>
#include "server/mods.h"
#include "script/scripting_server.h"
#include "content/mod_configuration.h"
#include "content/mods.h"
#include "util/string.h"
#include "test_utilities.h"

#include <memory>
#include <string>
#include <vector>
#include <stdexcept>

// 模拟 ServerScripting 类用于测试
class MockServerScripting : public ServerScripting {
public:
    MockServerScripting(Server *server) : ServerScripting(server) {}
    
    // 记录调用次数和参数
    int loadMod_call_count = 0;
    std::string last_mod_name;
    std::string last_script_path;
    bool throw_exception = false;
    
    void loadMod(const std::string &script_path, const std::string &mod_name) override {
        loadMod_call_count++;
        last_script_path = script_path;
        last_mod_name = mod_name;
        
        if (throw_exception) {
            throw std::runtime_error("Test exception from loadMod");
        }
    }
    
    void on_mods_loaded() override {
        // 空实现，用于测试
    }
    
    void reset() {
        loadMod_call_count = 0;
        last_mod_name.clear();
        last_script_path.clear();
        throw_exception = false;
    }
};

// 测试 ServerModManager 的错误处理
class ServerModManagerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // 创建模拟服务器对象
        server = std::make_shared<TestServer>();
        script = std::make_unique<MockServerScripting>(server.get());
        
        // 创建临时目录用于测试
        test_dir = fs::CreateTempDir();
    }
    
    void TearDown() override {
        // 清理临时目录
        if (!test_dir.empty()) {
            fs::DeleteDir(test_dir);
        }
    }
    
    // 创建测试用的 mod 配置
    ModConfiguration createTestModConfig(const std::vector<std::string> &mod_names,
                                        const std::vector<std::string> &mod_paths) {
        ModConfiguration config;
        
        for (size_t i = 0; i < mod_names.size(); ++i) {
            ModSpec mod;
            mod.name = mod_names[i];
            mod.path = mod_paths[i];
            config.addMod(mod);
        }
        
        return config;
    }
    
    // 创建有效的 mod 目录和 init.lua 文件
    void createValidMod(const std::string &mod_name) {
        std::string mod_dir = test_dir + DIR_DELIM + mod_name;
        fs::CreateDir(mod_dir);
        
        std::string init_lua = mod_dir + DIR_DELIM + "init.lua";
        std::ofstream file(init_lua);
        file << "-- Test mod: " << mod_name << std::endl;
        file.close();
    }
    
    std::shared_ptr<TestServer> server;
    std::unique_ptr<MockServerScripting> script;
    std::string test_dir;
};

// 测试空 mod 名称的处理
TEST_F(ServerModManagerTest, EmptyModName) {
    ModConfiguration config = createTestModConfig(
        {"", "test_mod"},
        {test_dir, test_dir + DIR_DELIM + "test_mod"}
    );
    
    ServerModManager manager(config);
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 只有非空名称的 mod 应该被加载
    EXPECT_EQ(script->loadMod_call_count, 1);
    EXPECT_EQ(script->last_mod_name, "test_mod");
}

// 测试空 mod 路径的处理
TEST_F(ServerModManagerTest, EmptyModPath) {
    ModConfiguration config = createTestModConfig(
        {"test_mod", "empty_path"},
        {test_dir + DIR_DELIM + "test_mod", ""}
    );
    
    ServerModManager manager(config);
    
    // 创建有效的 mod 目录
    createValidMod("test_mod");
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 只有有效路径的 mod 应该被加载
    EXPECT_EQ(script->loadMod_call_count, 1);
    EXPECT_EQ(script->last_mod_name, "test_mod");
}

// 测试无效路径的处理
TEST_F(ServerModManagerTest, InvalidModPath) {
    ModConfiguration config = createTestModConfig(
        {"valid_mod", "invalid_mod"},
        {test_dir + DIR_DELIM + "valid_mod", test_dir + DIR_DELIM + "nonexistent"}
    );
    
    ServerModManager manager(config);
    
    // 创建有效的 mod 目录
    createValidMod("valid_mod");
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 只有有效路径的 mod 应该被加载
    EXPECT_EQ(script->loadMod_call_count, 1);
    EXPECT_EQ(script->last_mod_name, "valid_mod");
}

// 测试缺少 init.lua 文件的处理
TEST_F(ServerModManagerTest, MissingInitLua) {
    ModConfiguration config = createTestModConfig(
        {"valid_mod", "missing_lua"},
        {test_dir + DIR_DELIM + "valid_mod", test_dir + DIR_DELIM + "missing_lua"}
    );
    
    ServerModManager manager(config);
    
    // 创建有效的 mod 目录（有 init.lua）
    createValidMod("valid_mod");
    
    // 创建没有 init.lua 的 mod 目录
    std::string missing_dir = test_dir + DIR_DELIM + "missing_lua";
    fs::CreateDir(missing_dir);
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 只有有 init.lua 的 mod 应该被加载
    EXPECT_EQ(script->loadMod_call_count, 1);
    EXPECT_EQ(script->last_mod_name, "valid_mod");
}

// 测试加载失败时的异常处理
TEST_F(ServerModManagerTest, LoadModException) {
    ModConfiguration config = createTestModConfig(
        {"valid_mod", "exception_mod"},
        {test_dir + DIR_DELIM + "valid_mod", test_dir + DIR_DELIM + "exception_mod"}
    );
    
    ServerModManager manager(config);
    
    // 创建两个有效的 mod 目录
    createValidMod("valid_mod");
    createValidMod("exception_mod");
    
    // 让第二个 mod 抛出异常
    script->throw_exception = true;
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 两个 mod 都应该被尝试加载，但第二个会失败
    EXPECT_EQ(script->loadMod_call_count, 2);
    EXPECT_EQ(script->last_mod_name, "exception_mod");
}

// 测试路径拼接处理（避免连续斜杠）
TEST_F(ServerModManagerTest, PathHandling) {
    ModConfiguration config = createTestModConfig(
        {"normal_path", "trailing_slash", "double_slash"},
        {
            test_dir + DIR_DELIM + "normal",
            test_dir + DIR_DELIM + "trailing" + DIR_DELIM,
            test_dir + DIR_DELIM + "double" + DIR_DELIM + DIR_DELIM
        }
    );
    
    ServerModManager manager(config);
    
    // 创建所有 mod 目录
    createValidMod("normal");
    createValidMod("trailing");
    createValidMod("double");
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 所有 mod 都应该被加载
    EXPECT_EQ(script->loadMod_call_count, 3);
    EXPECT_EQ(script->last_mod_name, "double_slash");
}

// 测试多个 mod 加载时的错误隔离
TEST_F(ServerModManagerTest, ErrorIsolation) {
    ModConfiguration config = createTestModConfig(
        {"valid1", "invalid", "valid2"},
        {
            test_dir + DIR_DELIM + "valid1",
            test_dir + DIR_DELIM + "invalid",  // 无效路径
            test_dir + DIR_DELIM + "valid2"
        }
    );
    
    ServerModManager manager(config);
    
    // 创建有效的 mod 目录
    createValidMod("valid1");
    createValidMod("valid2");
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 两个有效 mod 应该被加载，无效的被跳过
    EXPECT_EQ(script->loadMod_call_count, 2);
    EXPECT_EQ(script->last_mod_name, "valid2");
}

// 测试没有 mod 时的处理
TEST_F(ServerModManagerTest, NoMods) {
    ModConfiguration config;
    ServerModManager manager(config);
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 没有 mod 被加载
    EXPECT_EQ(script->loadMod_call_count, 0);
}

// 测试复杂场景的错误处理
TEST_F(ServerModManagerTest, ComplexErrorHandling) {
    ModConfiguration config = createTestModConfig(
        {"", "valid1", "", "invalid_path", "valid2", "missing_lua"},
        {
            "",  // 空名称
            test_dir + DIR_DELIM + "valid1",
            "empty_name",  // 空名称
            test_dir + DIR_DELIM + "nonexistent",  // 无效路径
            test_dir + DIR_DELIM + "valid2",
            test_dir + DIR_DELIM + "missing_lua"  // 缺少 init.lua
        }
    );
    
    ServerModManager manager(config);
    
    // 创建有效的 mod 目录
    createValidMod("valid1");
    createValidMod("valid2");
    
    // 创建缺少 init.lua 的目录
    std::string missing_dir = test_dir + DIR_DELIM + "missing_lua";
    fs::CreateDir(missing_dir);
    
    // 应该能正常执行，不会崩溃
    manager.loadMods(*script);
    
    // 只有两个有效 mod 应该被加载
    EXPECT_EQ(script->loadMod_call_count, 2);
    EXPECT_EQ(script->last_mod_name, "valid2");
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}