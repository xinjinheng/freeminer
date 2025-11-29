// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 your name

#include "mapgen_biome_transition.h"
#include "settings.h"
#include "log.h"
#include <cmath>

BiomeTransitionManager::BiomeTransitionManager() {
    // 默认过渡规则
    m_default_rule.transition_distance = 50;
    m_default_rule.interpolation = INTERPOLATION_LINEAR;
}

BiomeTransitionManager::~BiomeTransitionManager() {
}

bool BiomeTransitionManager::loadConfig(const std::string &path) {
    Settings settings;
    if (!settings.readConfigFile(path.c_str())) {
        errorstream << "Failed to load biome transition config file: " << path << std::endl;
        return false;
    }
    
    // 读取全局配置
    m_default_rule.transition_distance = settings.getS32("global.default_transition_distance", 50);
    std::string interpolation_str = settings.get("global.default_interpolation", "linear");
    m_default_rule.interpolation = parseInterpolationType(interpolation_str);
    
    // 读取生物群系特定配置
    // ... 这里需要解析每个生物群系的过渡配置
    
    // 读取特殊过渡区域配置
    // ... 这里需要解析每个特殊过渡区域的配置
    
    infostream << "Loaded biome transition config from: " << path << std::endl;
    return true;
}

const BiomeTransitionRule* BiomeTransitionManager::getTransitionRule(const Biome *biome1, const Biome *biome2) const {
    // 查找特定生物群系对的过渡规则
    for (const auto &rule : m_transition_rules) {
        if ((rule.biome1 == biome1->name && rule.biome2 == biome2->name) ||
            (rule.biome1 == biome2->name && rule.biome2 == biome1->name)) {
            return &rule;
        }
    }
    
    // 查找生物群系的通用过渡规则
    // ... 这里需要查找每个生物群系的通用过渡规则
    
    // 返回默认规则
    return &m_default_rule;
}

const BiomeTransitionRule* BiomeTransitionManager::getDefaultTransitionRule() const {
    return &m_default_rule;
}

float BiomeTransitionManager::calculateInterpolationWeight(float distance, const BiomeTransitionRule *rule) const {
    if (!rule || distance >= rule->transition_distance)
        return 0.0f;
    
    float t = distance / rule->transition_distance;
    
    switch (rule->interpolation) {
        case INTERPOLATION_LINEAR:
            return 1.0f - t;
        case INTERPOLATION_EXPONENTIAL:
            return exp(-t * 3.0f); // 指数衰减
        case INTERPOLATION_SINE:
            return sin((1.0f - t) * M_PI / 2.0f); // 正弦曲线
        default:
            return 1.0f - t;
    }
}

InterpolationType BiomeTransitionManager::parseInterpolationType(const std::string &type) const {
    if (type == "exponential")
        return INTERPOLATION_EXPONENTIAL;
    else if (type == "sine")
        return INTERPOLATION_SINE;
    else
        return INTERPOLATION_LINEAR;
}

BiomeTransitionGenerator::BiomeTransitionGenerator(BiomeManager *biomemgr, BiomeTransitionManager *transition_mgr, v3s16 chunksize) {
    m_biomemgr = biomemgr;
    m_transition_mgr = transition_mgr;
    m_csize = chunksize;
}

BiomeTransitionGenerator::~BiomeTransitionGenerator() {
}

void BiomeTransitionGenerator::calculateTransitionBiomes(v3s16 pmin, s16 *heightmap, biome_t *biomemap) {
    // 首先计算每个位置的生物群系
    // ... 这里需要调用现有的生物群系生成逻辑
    
    // 然后计算生物群系之间的过渡
    // ... 这里需要分析每个位置周围的生物群系，计算过渡区域
}

Biome* BiomeTransitionGenerator::getTransitionalBiome(v3s16 pos) const {
    // 计算过渡后的生物群系参数
    // ... 这里需要根据位置周围的生物群系和过渡规则进行插值
    return nullptr;
}
