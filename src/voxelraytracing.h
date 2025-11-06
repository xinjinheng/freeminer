// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 Your Name

#pragma once

#include "voxel.h"
#include "mapnode.h"
#include "util/vector3d.h"
#include <vector>
#include <unordered_map>

class Map;
class MapBlock;
class NodeDefManager;

namespace voxelraytracing {

struct RayHit {
    v3s16 position;
    MapNode node;
    v3f normal;
    float distance;
    bool hit;
};

struct Ray {
    v3f origin;
    v3f direction;
    float max_distance;
};

struct LightSample {
    v3f position;
    v3f color;
    float intensity;
};

struct GlobalLightingConfig {
    int max_bounces = 3;
    float ambient_intensity = 0.1f;
    bool enable_ray_tracing = true;
    bool enable_voxel_lighting = true;
    bool enable_dynamic_shadows = true;
    float shadow_bias = 0.001f;
    int shadow_map_resolution = 2048;
};

class VoxelRayTracer {
public:
    VoxelRayTracer(Map *map, const NodeDefManager *ndef);
    ~VoxelRayTracer();

    RayHit traceRay(const Ray &ray) const;
    std::vector<LightSample> traceLight(const Ray &ray, int bounces = 3) const;
    void updateGlobalLighting(MapBlock *block, std::map<v3s16, MapBlock*> &modified_blocks);
    void setConfig(const GlobalLightingConfig &config);

private:
    Map *m_map;
    const NodeDefManager *m_ndef;
    GlobalLightingConfig m_config;

    RayHit traceVoxelRay(const Ray &ray) const;
    v3f calculateLightColor(const MapNode &node, const v3f &hit_pos, const v3f &normal) const;
    float calculateLightIntensity(const MapNode &node) const;
};

} // namespace voxelraytracing