// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 your name

#pragma once

#include "mg_biome.h"
#include "noise.h"

// 插值算法类型
enum InterpolationType {
    INTERPOLATION_LINEAR,
    INTERPOLATION_EXPONENTIAL,
    INTERPOLATION_SINE
};

// 生物群系过渡规则结构体
struct BiomeTransitionRule {
    std::string biome1;
    std::string biome2;
    s32 transition_distance = 50;
    InterpolationType interpolation = INTERPOLATION_LINEAR;
    std::vector<std::string> markers;
};

// 生物群系过渡管理器类
class BiomeTransitionManager {
public:
    BiomeTransitionManager();
    ~BiomeTransitionManager();
    
    // 加载配置文件
    bool loadConfig(const std::string &path);
    
    // 获取两个生物群系之间的过渡规则
    const BiomeTransitionRule* getTransitionRule(const Biome *biome1, const Biome *biome2) const;
    
    // 获取默认过渡规则
    const BiomeTransitionRule* getDefaultTransitionRule() const;
    
    // 计算两个生物群系之间的插值权重
    float calculateInterpolationWeight(float distance, const BiomeTransitionRule *rule) const;
    
private:
    // 解析插值算法字符串
    InterpolationType parseInterpolationType(const std::string &type) const;
    
    std::vector<BiomeTransitionRule> m_transition_rules;
    BiomeTransitionRule m_default_rule;
};

// 生物群系过渡生成器类
class BiomeTransitionGenerator {
public:
    BiomeTransitionGenerator(BiomeManager *biomemgr, BiomeTransitionManager *transition_mgr, v3s16 chunksize);
    ~BiomeTransitionGenerator();
    
    // 计算生物群系过渡区域的参数
    void calculateTransitionBiomes(v3s16 pmin, s16 *heightmap, biome_t *biomemap);
    
    // 获取过渡后的生物群系参数（插值后的）
    Biome* getTransitionalBiome(v3s16 pos) const;
    
private:
    BiomeManager *m_biomemgr;
    BiomeTransitionManager *m_transition_mgr;
    v3s16 m_csize;
    
    // 临时存储过渡区域的生物群系信息
    std::vector<std::pair<Biome*, float>> m_transitional_biomes;
};
