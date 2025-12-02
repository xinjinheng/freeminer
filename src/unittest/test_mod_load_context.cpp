// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2025 Your Name

#include "test.h"
#include "server/mod_load_context.h"
#include <chrono>
#include <vector>
#include <string>

class TestModLoadContext : public TestBase
{
public:
    TestModLoadContext() { TestManager::registerTestModule(this); }
    const char *getName() { return "TestModLoadContext"; }

    void runTests(IGameDef *gamedef);
    
    void testModLoadContext();
    void testModLoadLogger();
    void testModLoadStats();
};

static TestModLoadContext g_test_instance;

void TestModLoadContext::runTests(IGameDef *gamedef)
{
    TEST(testModLoadContext);
    TEST(testModLoadLogger);
    TEST(testModLoadStats);
}

void TestModLoadContext::testModLoadContext()
{
    // 测试 ModLoadContext 结构体
    ModLoadContext context;
    
    // 测试初始状态
    UASSERTEQ(ModLoadStatus, context.status, ModLoadStatus::UNKNOWN);
    UASSERTEQ(bool, context.error_message.empty(), true);
    UASSERTEQ(bool, context.log_messages.empty(), true);
    UASSERTEQ(long long, context.getDurationMs(), 0);
    
    // 测试状态转换
    context.status = ModLoadStatus::PENDING;
    UASSERTEQ(ModLoadStatus, context.status, ModLoadStatus::PENDING);
    
    context.status = ModLoadStatus::LOADING;
    UASSERTEQ(ModLoadStatus, context.status, ModLoadStatus::LOADING);
    
    context.status = ModLoadStatus::SUCCESS;
    UASSERTEQ(ModLoadStatus, context.status, ModLoadStatus::SUCCESS);
    
    // 测试错误消息
    context.error_message = "Test error";
    UASSERTEQ(std::string, context.error_message, "Test error");
    
    // 测试日志消息
    context.log_messages.push_back("Test log");
    UASSERTEQ(std::size_t, context.log_messages.size(), 1);
    UASSERTEQ(std::string, context.log_messages[0], "Test log");
    
    // 测试重置功能
    context.reset();
    UASSERTEQ(ModLoadStatus, context.status, ModLoadStatus::UNKNOWN);
    UASSERTEQ(bool, context.error_message.empty(), true);
    UASSERTEQ(bool, context.log_messages.empty(), true);
}

void TestModLoadContext::testModLoadLogger()
{
    // 测试 ModLoadLogger 类
    ModLoadLogger logger("test_mod_load.log");
    
    // 测试日志记录功能
    logger.debug("test_mod", "Loading", "Debug message");
    logger.info("test_mod", "Loading", "Info message");
    logger.warn("test_mod", "Loading", "Warning message");
    logger.error("test_mod", "Loading", "Error message");
    
    // 测试日志级别转换
    UASSERTEQ(std::string, logger.levelToString(LogLevel::DEBUG), "DEBUG");
    UASSERTEQ(std::string, logger.levelToString(LogLevel::INFO), "INFO");
    UASSERTEQ(std::string, logger.levelToString(LogLevel::WARN), "WARN");
    UASSERTEQ(std::string, logger.levelToString(LogLevel::ERROR), "ERROR");
    UASSERTEQ(std::string, logger.levelToString(static_cast<LogLevel>(4)), "UNKNOWN");
    
    // 测试时间戳功能
    std::string timestamp = logger.getTimestamp();
    UASSERTEQ(bool, !timestamp.empty(), true);
    UASSERTEQ(bool, timestamp.size() > 10, true); // 至少包含日期时间
}

void TestModLoadContext::testModLoadStats()
{
    // 测试 ModLoadStats 结构体
    ModLoadStats stats;
    
    // 测试初始状态
    UASSERTEQ(int, stats.total_mods, 0);
    UASSERTEQ(int, stats.successful_mods, 0);
    UASSERTEQ(int, stats.failed_mods, 0);
    UASSERTEQ(long long, stats.total_duration_ms, 0);
    UASSERTEQ(long long, stats.max_duration_ms, 0);
    UASSERTEQ(long long, stats.min_duration_ms, 0);
    UASSERTEQ(bool, stats.slowest_mod.empty(), true);
    UASSERTEQ(bool, stats.fastest_mod.empty(), true);
    UASSERTEQ(double, stats.getAverageDuration(), 0.0);
    
    // 创建测试上下文
    ModLoadContext context1;
    context1.mod_name = "mod1";
    context1.status = ModLoadStatus::SUCCESS;
    context1.start_time = std::chrono::steady_clock::now();
    context1.end_time = context1.start_time + std::chrono::milliseconds(100);
    
    ModLoadContext context2;
    context2.mod_name = "mod2";
    context2.status = ModLoadStatus::SUCCESS;
    context2.start_time = std::chrono::steady_clock::now();
    context2.end_time = context2.start_time + std::chrono::milliseconds(200);
    
    ModLoadContext context3;
    context3.mod_name = "mod3";
    context3.status = ModLoadStatus::FAILED;
    context3.start_time = std::chrono::steady_clock::now();
    context3.end_time = context3.start_time + std::chrono::milliseconds(150);
    
    // 更新统计信息
    stats.update(context1);
    stats.update(context2);
    stats.update(context3);
    
    // 验证统计结果
    UASSERTEQ(int, stats.total_mods, 3);
    UASSERTEQ(int, stats.successful_mods, 2);
    UASSERTEQ(int, stats.failed_mods, 1);
    UASSERTEQ(long long, stats.total_duration_ms, 450); // 100 + 200 + 150
    UASSERTEQ(long long, stats.max_duration_ms, 200);
    UASSERTEQ(long long, stats.min_duration_ms, 100);
    UASSERTEQ(std::string, stats.slowest_mod, "mod2");
    UASSERTEQ(std::string, stats.fastest_mod, "mod1");
    UASSERTEQ(double, stats.getAverageDuration(), 150.0); // 450 / 3
}