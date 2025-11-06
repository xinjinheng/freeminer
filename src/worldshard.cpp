// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 Your Name <your.email@example.com>

#include "worldshard.h"
#include "gamedef.h"
#include "settings.h"
#include "log.h"

WorldShard::WorldShard(IGameDef *gamedef):
    m_gamedef(gamedef),
    m_shard_size(1024), // 默认分片大小：1024x1024x1024方块
    m_max_load_factor(0.8f), // 最大负载因子
    m_min_load_factor(0.2f), // 最小负载因子
    m_migration_timeout(300000) // 迁移超时时间：5分钟
{
    // 从配置文件读取参数
    if (gamedef && gamedef->getSettings()) {
        Settings *settings = gamedef->getSettings();
        m_shard_size = settings->getU32("world_shard_size", m_shard_size);
        m_max_load_factor = settings->getFloat("world_shard_max_load", m_max_load_factor);
        m_min_load_factor = settings->getFloat("world_shard_min_load", m_min_load_factor);
        m_migration_timeout = settings->getU32("world_shard_migration_timeout", m_migration_timeout);
    }
}

WorldShard::~WorldShard()
{
}

bool WorldShard::init()
{
    // 初始化分片系统
    infostream << "WorldShard: Initializing with shard size " << m_shard_size << std::endl;
    return true;
}

WorldShard::ShardID WorldShard::getShardID(const v3s16 &position) const
{
    return generateShardID(position);
}

WorldShard::ShardInfo WorldShard::getShardInfo(const ShardID &shard_id) const
{
    MutexAutoLock lock(m_mutex);
    auto it = m_shards.find(shard_id);
    if (it != m_shards.end()) {
        return it->second;
    }
    // 如果分片不存在，创建一个新的
    ShardInfo info;
    info.id = shard_id;
    auto bounds = calculateShardBounds(shard_id);
    info.min_pos = bounds.first;
    info.max_pos = bounds.second;
    info.server_address = "localhost"; // 默认本地服务器
    info.server_port = 30000; // 默认端口
    info.player_count = 0;
    info.block_count = 0;
    info.load_factor = 0.0f;
    info.is_migrating = false;
    return info;
}

void WorldShard::updateShardLoad(const ShardID &shard_id, u32 player_count, u32 block_count)
{
    MutexAutoLock lock(m_mutex);
    ShardInfo &info = m_shards[shard_id];
    info.id = shard_id;
    if (info.min_pos == v3s16(0, 0, 0) && info.max_pos == v3s16(0, 0, 0)) {
        auto bounds = calculateShardBounds(shard_id);
        info.min_pos = bounds.first;
        info.max_pos = bounds.second;
    }
    info.player_count = player_count;
    info.block_count = block_count;
    
    // 计算负载因子：(玩家数量 + 方块数量/1000000) / 最大容量
    // 这里假设每100万个方块相当于1个玩家的负载
    float load = (player_count + (float)block_count / 1000000.0f) / (m_shard_size * m_shard_size * m_shard_size / 1000000.0f);
    info.load_factor = std::min(1.0f, std::max(0.0f, load));
    
    infostream << "WorldShard: Updated load for shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << "): " 
               << "players=" << player_count << ", blocks=" << block_count << ", load=" << info.load_factor << std::endl;
    
    // 通知分片变化
    notifyShardChange(info);
}

bool WorldShard::needShardMigration(const ShardID &shard_id) const
{
    MutexAutoLock lock(m_mutex);
    auto it = m_shards.find(shard_id);
    if (it != m_shards.end()) {
        return it->second.load_factor > m_max_load_factor;
    }
    return false;
}

bool WorldShard::startShardMigration(const ShardID &shard_id, const std::string &target_server, u16 target_port)
{
    MutexAutoLock lock(m_mutex);
    auto it = m_shards.find(shard_id);
    if (it == m_shards.end()) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") not found for migration" << std::endl;
        return false;
    }
    
    ShardInfo &info = it->second;
    if (info.is_migrating) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") is already migrating" << std::endl;
        return false;
    }
    
    info.is_migrating = true;
    info.server_address = target_server;
    info.server_port = target_port;
    
    infostream << "WorldShard: Starting migration of shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") to " << target_server << ":" << target_port << std::endl;
    
    // 通知分片变化
    notifyShardChange(info);
    
    return true;
}

bool WorldShard::finishShardMigration(const ShardID &shard_id)
{
    MutexAutoLock lock(m_mutex);
    auto it = m_shards.find(shard_id);
    if (it == m_shards.end()) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") not found for migration finish" << std::endl;
        return false;
    }
    
    ShardInfo &info = it->second;
    if (!info.is_migrating) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") is not migrating" << std::endl;
        return false;
    }
    
    info.is_migrating = false;
    
    infostream << "WorldShard: Finished migration of shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ")" << std::endl;
    
    // 通知分片变化
    notifyShardChange(info);
    
    return true;
}

bool WorldShard::cancelShardMigration(const ShardID &shard_id)
{
    MutexAutoLock lock(m_mutex);
    auto it = m_shards.find(shard_id);
    if (it == m_shards.end()) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") not found for migration cancel" << std::endl;
        return false;
    }
    
    ShardInfo &info = it->second;
    if (!info.is_migrating) {
        warningstream << "WorldShard: Shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ") is not migrating" << std::endl;
        return false;
    }
    
    info.is_migrating = false;
    
    infostream << "WorldShard: Cancelled migration of shard (" << shard_id.x << ", " << shard_id.y << ", " << shard_id.z << ")" << std::endl;
    
    // 通知分片变化
    notifyShardChange(info);
    
    return true;
}

bool WorldShard::transferEntity(const EntityTransferInfo &transfer_info)
{
    // 这里应该实现实体转移的网络逻辑
    infostream << "WorldShard: Transferring entity " << transfer_info.entity_id << " from shard (" 
               << transfer_info.from_shard.x << ", " << transfer_info.from_shard.y << ", " << transfer_info.from_shard.z << ") to shard (" 
               << transfer_info.to_shard.x << ", " << transfer_info.to_shard.y << ", " << transfer_info.to_shard.z << ")" << std::endl;
    
    // 实际实现中需要：
    // 1. 序列化实体数据
    // 2. 通过网络发送到目标服务器
    // 3. 在目标服务器上重建实体
    // 4. 从源服务器上移除实体
    
    return true;
}

bool WorldShard::transferBlock(const BlockTransferInfo &transfer_info)
{
    // 这里应该实现方块转移的网络逻辑
    infostream << "WorldShard: Transferring block (" << transfer_info.block_pos.X << ", " << transfer_info.block_pos.Y << ", " << transfer_info.block_pos.Z << ") from shard (" 
               << transfer_info.from_shard.x << ", " << transfer_info.from_shard.y << ", " << transfer_info.from_shard.z << ") to shard (" 
               << transfer_info.to_shard.x << ", " << transfer_info.to_shard.y << ", " << transfer_info.to_shard.z << ")" << std::endl;
    
    // 实际实现中需要：
    // 1. 序列化方块数据
    // 2. 通过网络发送到目标服务器
    // 3. 在目标服务器上重建方块
    // 4. 从源服务器上移除方块
    
    return true;
}

std::vector<WorldShard::ShardInfo> WorldShard::getAllShards() const
{
    MutexAutoLock lock(m_mutex);
    std::vector<ShardInfo> result;
    for (const auto &pair : m_shards) {
        result.push_back(pair.second);
    }
    return result;
}

void WorldShard::registerShardChangeCallback(std::function<void(const ShardInfo &)> callback)
{
    MutexAutoLock lock(m_mutex);
    m_callbacks.push_back(callback);
}

void WorldShard::unregisterShardChangeCallback(std::function<void(const ShardInfo &)> callback)
{
    MutexAutoLock lock(m_mutex);
    auto it = std::remove(m_callbacks.begin(), m_callbacks.end(), callback);
    m_callbacks.erase(it, m_callbacks.end());
}

WorldShard::ShardID WorldShard::generateShardID(const v3s16 &position) const
{
    ShardID id;
    id.x = position.X >= 0 ? position.X / m_shard_size : (position.X - m_shard_size + 1) / m_shard_size;
    id.y = position.Y >= 0 ? position.Y / m_shard_size : (position.Y - m_shard_size + 1) / m_shard_size;
    id.z = position.Z >= 0 ? position.Z / m_shard_size : (position.Z - m_shard_size + 1) / m_shard_size;
    return id;
}

std::pair<v3s16, v3s16> WorldShard::calculateShardBounds(const ShardID &shard_id) const
{
    v3s16 min_pos(shard_id.x * m_shard_size, shard_id.y * m_shard_size, shard_id.z * m_shard_size);
    v3s16 max_pos((shard_id.x + 1) * m_shard_size - 1, (shard_id.y + 1) * m_shard_size - 1, (shard_id.z + 1) * m_shard_size - 1);
    return std::make_pair(min_pos, max_pos);
}

void WorldShard::notifyShardChange(const ShardInfo &shard_info)
{
    for (const auto &callback : m_callbacks) {
        try {
            callback(shard_info);
        } catch (const std::exception &e) {
            errorstream << "WorldShard: Callback failed: " << e.what() << std::endl;
        }
    }
}
