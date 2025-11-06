// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 Your Name <your.email@example.com>

#pragma once

#include "irr_v3d.h"
#include "util/threading.h"
#include <unordered_map>
#include <vector>
#include <string>
#include <memory>
#include <set>
#include <functional>

// 世界分片类
class WorldShard {
public:
    struct ShardID {
        u32 x; // 分片X坐标
        u32 y; // 分片Y坐标
        u32 z; // 分片Z坐标

        bool operator==(const ShardID &other) const {
            return x == other.x && y == other.y && z == other.z;
        }

        bool operator<(const ShardID &other) const {
            if (x != other.x) return x < other.x;
            if (y != other.y) return y < other.y;
            return z < other.z;
        }
    };

    struct ShardInfo {
        ShardID id;
        v3s16 min_pos; // 分片最小坐标
        v3s16 max_pos; // 分片最大坐标
        std::string server_address; // 分片所在服务器地址
        u16 server_port; // 分片所在服务器端口
        u32 player_count; // 分片中的玩家数量
        u32 block_count; // 分片中的方块数量
        float load_factor; // 分片负载因子 (0-1)
        bool is_migrating; // 是否正在迁移
    };

    struct EntityTransferInfo {
        u32 entity_id;
        ShardID from_shard;
        ShardID to_shard;
        v3s16 position;
        std::string entity_data; // 实体数据序列化
    };

    struct BlockTransferInfo {
        v3s16 block_pos;
        ShardID from_shard;
        ShardID to_shard;
        std::string block_data; // 方块数据序列化
    };

    WorldShard(IGameDef *gamedef);
    ~WorldShard();

    // 初始化分片系统
    bool init();

    // 获取分片ID
    ShardID getShardID(const v3s16 &position) const;

    // 获取分片信息
    ShardInfo getShardInfo(const ShardID &shard_id) const;

    // 更新分片负载
    void updateShardLoad(const ShardID &shard_id, u32 player_count, u32 block_count);

    // 检查是否需要迁移分片
    bool needShardMigration(const ShardID &shard_id) const;

    // 开始分片迁移
    bool startShardMigration(const ShardID &shard_id, const std::string &target_server, u16 target_port);

    // 完成分片迁移
    bool finishShardMigration(const ShardID &shard_id);

    // 取消分片迁移
    bool cancelShardMigration(const ShardID &shard_id);

    // 转移实体到另一个分片
    bool transferEntity(const EntityTransferInfo &transfer_info);

    // 转移方块到另一个分片
    bool transferBlock(const BlockTransferInfo &transfer_info);

    // 获取所有分片信息
    std::vector<ShardInfo> getAllShards() const;

    // 注册分片状态变化回调
    void registerShardChangeCallback(std::function<void(const ShardInfo &)> callback);

    // 移除分片状态变化回调
    void unregisterShardChangeCallback(std::function<void(const ShardInfo &)> callback);

private:
    IGameDef *m_gamedef;
    mutable Mutex m_mutex;
    std::unordered_map<ShardID, ShardInfo> m_shards;
    std::vector<std::function<void(const ShardInfo &)>> m_callbacks;
    u32 m_shard_size; // 分片大小（方块数量）
    float m_max_load_factor; // 最大负载因子
    float m_min_load_factor; // 最小负载因子
    u32 m_migration_timeout; // 迁移超时时间

    // 生成分片ID
    ShardID generateShardID(const v3s16 &position) const;

    // 计算分片边界
    std::pair<v3s16, v3s16> calculateShardBounds(const ShardID &shard_id) const;

    // 通知分片变化
    void notifyShardChange(const ShardInfo &shard_info);
};

// 哈希函数
namespace std {
    template<> struct hash<WorldShard::ShardID> {
        std::size_t operator()(const WorldShard::ShardID &id) const {
            return ((hash<u32>()(id.x) ^ (hash<u32>()(id.y) << 1)) >> 1) ^ (hash<u32>()(id.z) << 1);
        }
    };
}
