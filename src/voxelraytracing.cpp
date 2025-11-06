// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 Your Name

#include "voxelraytracing.h"
#include "map.h"
#include "mapblock.h"
#include "nodedef.h"
#include <cmath>
#include <algorithm>

namespace voxelraytracing {

VoxelRayTracer::VoxelRayTracer(Map *map, const NodeDefManager *ndef)
    : m_map(map), m_ndef(ndef)
{}

VoxelRayTracer::~VoxelRayTracer()
{}

void VoxelRayTracer::setConfig(const GlobalLightingConfig &config)
{
    m_config = config;
}

RayHit VoxelRayTracer::traceRay(const Ray &ray) const
{
    if (!m_config.enable_ray_tracing) {
        return {v3s16(0, 0, 0), MapNode(), v3f(0, 0, 0), 0.0f, false};
    }

    return traceVoxelRay(ray);
}

RayHit VoxelRayTracer::traceVoxelRay(const Ray &ray) const
{
    RayHit hit = {v3s16(0, 0, 0), MapNode(), v3f(0, 0, 0), 0.0f, false};

    // DDA (Digital Differential Analyzer) ray traversal algorithm
    v3s16 current_pos = v3s16(floor(ray.origin.X), floor(ray.origin.Y), floor(ray.origin.Z));
    v3f direction = ray.direction.normalize();
    v3f inv_direction = v3f(1.0f / direction.X, 1.0f / direction.Y, 1.0f / direction.Z);

    v3s16 step = v3s16(
        direction.X >= 0 ? 1 : -1,
        direction.Y >= 0 ? 1 : -1,
        direction.Z >= 0 ? 1 : -1
    );

    v3f t_max = v3f(
        (current_pos.X + (step.X > 0 ? 1.0f : 0.0f) - ray.origin.X) * inv_direction.X,
        (current_pos.Y + (step.Y > 0 ? 1.0f : 0.0f) - ray.origin.Y) * inv_direction.Y,
        (current_pos.Z + (step.Z > 0 ? 1.0f : 0.0f) - ray.origin.Z) * inv_direction.Z
    );

    v3f t_delta = v3f(
        step.X * inv_direction.X,
        step.Y * inv_direction.Y,
        step.Z * inv_direction.Z
    );

    float distance = 0.0f;

    // Maximum steps to prevent infinite loops
    const int max_steps = 1000;
    int steps = 0;

    while (steps < max_steps && distance < ray.max_distance) {
        // Check if current voxel is solid
        MapNode node = m_map->getNode(current_pos);
        ContentFeatures *features = m_ndef->get(node.getContent());
        
        if (features && !features->transparent && features->walkable) {
            hit.position = current_pos;
            hit.node = node;
            hit.distance = distance;
            hit.hit = true;
            
            // Calculate normal
            if (t_max.X < t_max.Y && t_max.X < t_max.Z) {
                hit.normal = v3f(-step.X, 0, 0);
            } else if (t_max.Y < t_max.Z) {
                hit.normal = v3f(0, -step.Y, 0);
            } else {
                hit.normal = v3f(0, 0, -step.Z);
            }
            
            return hit;
        }

        // Move to next voxel
        if (t_max.X < t_max.Y && t_max.X < t_max.Z) {
            current_pos.X += step.X;
            distance = t_max.X;
            t_max.X += t_delta.X;
        } else if (t_max.Y < t_max.Z) {
            current_pos.Y += step.Y;
            distance = t_max.Y;
            t_max.Y += t_delta.Y;
        } else {
            current_pos.Z += step.Z;
            distance = t_max.Z;
            t_max.Z += t_delta.Z;
        }

        steps++;
    }

    return hit;
}

std::vector<LightSample> VoxelRayTracer::traceLight(const Ray &ray, int bounces) const
{
    std::vector<LightSample> samples;
    
    if (bounces <= 0 || !m_config.enable_ray_tracing) {
        return samples;
    }

    Ray current_ray = ray;
    float current_intensity = 1.0f;

    for (int bounce = 0; bounce < bounces; ++bounce) {
        RayHit hit = traceVoxelRay(current_ray);
        
        if (!hit.hit) {
            break;
        }

        // Calculate light at this hit point
        v3f hit_pos = ray.origin + ray.direction * hit.distance;
        v3f light_color = calculateLightColor(hit.node, hit_pos, hit.normal);
        float light_intensity = calculateLightIntensity(hit.node) * current_intensity;

        samples.push_back({hit_pos, light_color, light_intensity});

        // Calculate reflection direction for next bounce
        v3f reflection_dir = current_ray.direction - 2.0f * (current_ray.direction.dotProduct(hit.normal)) * hit.normal;
        reflection_dir.normalize();

        // Create new ray for next bounce
        current_ray = {
            hit_pos + reflection_dir * 0.001f, // Offset to avoid self-intersection
            reflection_dir,
            ray.max_distance - hit.distance
        };

        // Reduce intensity for each bounce
        current_intensity *= 0.8f;

        // Stop if intensity is too low
        if (current_intensity < 0.01f) {
            break;
        }
    }

    return samples;
}

v3f VoxelRayTracer::calculateLightColor(const MapNode &node, const v3f &hit_pos, const v3f &normal) const
{
    // Get node content features
    ContentFeatures *features = m_ndef->get(node.getContent());
    
    if (!features) {
        return v3f(0.5f, 0.5f, 0.5f); // Default gray
    }

    // Base color from node texture or default
    v3f base_color = v3f(1.0f, 1.0f, 1.0f);
    // TODO: Get actual texture color from node definition

    // Apply lighting based on normal and sun direction
    v3f sun_dir = v3f(0.707f, 0.707f, 0.0f); // Example sun direction
    float diffuse = std::max(0.0f, normal.dotProduct(sun_dir));

    // Combine base color with diffuse lighting
    v3f final_color = base_color * (m_config.ambient_intensity + diffuse * (1.0f - m_config.ambient_intensity));

    return final_color;
}

float VoxelRayTracer::calculateLightIntensity(const MapNode &node) const
{
    // Get node content features
    ContentFeatures *features = m_ndef->get(node.getContent());
    
    if (!features) {
        return 0.0f;
    }

    // If node is a light source, return its intensity
    if (features->light_source > 0) {
        return static_cast<float>(features->light_source) / 15.0f; // Normalize to 0-1 range
    }

    // Otherwise, return reflectivity based on transparency
    return 1.0f - static_cast<float>(features->alpha) / 255.0f;
}

void VoxelRayTracer::updateGlobalLighting(MapBlock *block, std::map<v3s16, MapBlock*> &modified_blocks)
{
    if (!m_config.enable_ray_tracing || !m_config.enable_voxel_lighting) {
        return;
    }

    // Get block position and size
    v3s16 block_pos = block->getPos();
    const int block_size = MAP_BLOCKSIZE;

    // Iterate through all nodes in the block
    for (int x = 0; x < block_size; ++x) {
        for (int y = 0; y < block_size; ++y) {
            for (int z = 0; z < block_size; ++z) {
                v3s16 node_pos = block_pos + v3s16(x, y, z);
                MapNode node = block->getNodeNoCheck(x, y, z);

                // Skip air and fully transparent nodes
                ContentFeatures *features = m_ndef->get(node.getContent());
                if (!features || features->transparent && features->alpha == 0) {
                    continue;
                }

                // Calculate global illumination for this node
                v3f node_world_pos = v3f(node_pos) + v3f(0.5f, 0.5f, 0.5f); // Center of voxel

                // Trace light from multiple directions (simple ambient occlusion approach)
                const int num_directions = 6;
                v3f directions[num_directions] = {
                    v3f(1, 0, 0), v3f(-1, 0, 0),
                    v3f(0, 1, 0), v3f(0, -1, 0),
                    v3f(0, 0, 1), v3f(0, 0, -1)
                };

                v3f total_light = v3f(0, 0, 0);
                float total_intensity = 0.0f;

                for (int i = 0; i < num_directions; ++i) {
                    Ray ray = {
                        node_world_pos,
                        directions[i],
                        5.0f // Maximum distance to trace for ambient occlusion
                    };

                    std::vector<LightSample> samples = traceLight(ray, 1); // 1 bounce for AO
                    
                    for (const LightSample &sample : samples) {
                        total_light += sample.color * sample.intensity;
                        total_intensity += sample.intensity;
                    }
                }

                // Average the light from all directions
                v3f avg_light = total_intensity > 0.0f ? total_light / total_intensity : v3f(0, 0, 0);

                // Combine with existing voxel lighting
                u8 existing_light = node.getLight(LIGHTBANK_DAY, m_ndef->getLightingFlags(node));
                float existing_intensity = static_cast<float>(existing_light) / 15.0f;

                // Calculate new light intensity (weighted average)
                float new_intensity = (existing_intensity * 0.7f) + (total_intensity * 0.3f);
                new_intensity = std::clamp(new_intensity, 0.0f, 1.0f);

                // Update node light
                u8 new_light = static_cast<u8>(new_intensity * 15.0f);
                node.setLight(LIGHTBANK_DAY, new_light, m_ndef->getLightingFlags(node));

                // Update the node in the block
                block->setNodeNoCheck(x, y, z, node);
            }
        }
    }

    // Add the block to modified blocks
    modified_blocks[block_pos] = block;
}

} // namespace voxelraytracing