// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <vector>
#include <map>
#include <unordered_map>
#include <string>
#include <memory>
#include <mutex>
#include <atomic>
#include <chrono>

// Forward declarations
class Server;
class Map;
class MapBlock;
class Player;
class ServerActiveObject;

namespace DistributedWorld {

// Constants for distributed world system
constexpr int DEFAULT_SHARD_SIZE = 1024; // Default shard size in blocks
constexpr int MAX_SHARDS_PER_SERVER = 100;
constexpr int MIN_PLAYERS_PER_SHARD = 1;
constexpr int MAX_PLAYERS_PER_SHARD = 50;
constexpr int SHARD_MIGRATION_THRESHOLD = 70; // 70% of max players trigger migration
constexpr int SHARD_BALANCE_INTERVAL = 5000; // Balance shards every 5 seconds
constexpr int DATA_SYNC_INTERVAL = 10; // Sync data every 10 milliseconds
constexpr int MIGRATION_TIMEOUT = 30000; // Migration timeout after 30 seconds

// Shard ID type
using ShardID = uint64_t;

// Server ID type
using ServerID = uint32_t;

// Shard status
enum class ShardStatus {
	ACTIVE,
	MIGRATING,
	INACTIVE,
	ERROR
};

// Shard load information
struct ShardLoad {
	int player_count;
	int entity_count;
	int block_update_rate;
	float cpu_usage;
	float memory_usage;
	int network_bandwidth;
	
	// Calculate load score (0-100)
	int calculateLoadScore() const {
		// Simple load scoring algorithm
		int player_score = (player_count * 100) / MAX_PLAYERS_PER_SHARD;
		int entity_score = (entity_count * 100) / 1000; // Assume 1000 entities max
		int cpu_score = static_cast<int>(cpu_usage * 100);
		int memory_score = static_cast<int>(memory_usage * 100);
		
		// Weighted average
		return (player_score * 40 + entity_score * 20 + cpu_score * 20 + memory_score * 20) / 100;
	}
};

// Shard information
struct ShardInfo {
	ShardID id;
	v3s16 min_pos;
	v3s16 max_pos;
	ServerID current_server;
	ServerID target_server;
	ShardStatus status;
	ShardLoad load;
	std::chrono::time_point<std::chrono::steady_clock> last_update;
	std::chrono::time_point<std::chrono::steady_clock> migration_start;
	
	// Check if shard is overloaded
	bool isOverloaded() const {
		return load.calculateLoadScore() > SHARD_MIGRATION_THRESHOLD;
	}
	
	// Check if shard migration is timed out
	bool isMigrationTimedOut() const {
		if (status != ShardStatus::MIGRATING) return false;
		auto now = std::chrono::steady_clock::now();
		auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - migration_start);
		return duration.count() > MIGRATION_TIMEOUT;
	}
};

// Server information
struct ServerInfo {
	ServerID id;
	std::string address;
	int port;
	int max_shards;
	int current_shards;
	float cpu_usage;
	float memory_usage;
	int network_bandwidth;
	bool is_edge_node;
	
	// Check if server can accept more shards
	bool canAcceptShards() const {
		return current_shards < max_shards;
	}
	
	// Calculate server load score (0-100)
	int calculateLoadScore() const {
		int shard_score = (current_shards * 100) / max_shards;
		int cpu_score = static_cast<int>(cpu_usage * 100);
		int memory_score = static_cast<int>(memory_usage * 100);
		
		return (shard_score * 40 + cpu_score * 30 + memory_score * 30) / 100;
	}
};

// Entity transfer information
struct EntityTransfer {
	ServerActiveObject *entity;
	v3f target_position;
	ShardID source_shard;
	ShardID target_shard;
	bool completed;
};

// Block transfer information
struct BlockTransfer {
	MapBlock *block;
	v3s16 block_pos;
	ShardID source_shard;
	ShardID target_shard;
	bool completed;
};

// Shard migration state
struct ShardMigration {
	ShardID shard_id;
	ServerID source_server;
	ServerID target_server;
	std::vector<EntityTransfer> entities;
	std::vector<BlockTransfer> blocks;
	int total_entities;
	int transferred_entities;
	int total_blocks;
	int transferred_blocks;
	bool completed;
	bool failed;
	std::string error_message;
};

// Distributed world manager
class DistributedWorldManager {
public:
	DistributedWorldManager(Server *server);
	~DistributedWorldManager() = default;
	
	// Initialize the distributed world system
	bool initialize();
	
	// Update the distributed world system
	void update(float dtime);
	
	// Get shard ID for a position
	ShardID getShardID(const v3s16 &pos) const;
	
	// Get shard information
	const ShardInfo *getShardInfo(ShardID shard_id) const;
	
	// Get all shards
	const std::map<ShardID, ShardInfo> &getAllShards() const;
	
	// Get server information
	const ServerInfo *getServerInfo(ServerID server_id) const;
	
	// Get all servers
	const std::map<ServerID, ServerInfo> &getAllServers() const;
	
	// Add a server to the system
	void addServer(const ServerInfo &server_info);
	
	// Remove a server from the system
	void removeServer(ServerID server_id);
	
	// Update server load information
	void updateServerLoad(ServerID server_id, const ServerInfo &server_info);
	
	// Update shard load information
	void updateShardLoad(ShardID shard_id, const ShardLoad &load_info);
	
	// Check if a position is in a different shard
	bool isPositionInDifferentShard(const v3s16 &old_pos, const v3s16 &new_pos) const;
	
	// Transfer an entity to a different shard
	bool transferEntity(ServerActiveObject *entity, const v3f &target_pos);
	
	// Transfer a block to a different shard
	bool transferBlock(MapBlock *block, const v3s16 &target_pos);
	
	// Start shard migration
	bool startShardMigration(ShardID shard_id, ServerID target_server);
	
	// Cancel shard migration
	bool cancelShardMigration(ShardID shard_id);
	
	// Complete shard migration
	bool completeShardMigration(ShardID shard_id);
	
	// Get current migration state for a shard
	const ShardMigration *getShardMigration(ShardID shard_id) const;
	
	// Get all active migrations
	const std::map<ShardID, ShardMigration> &getAllMigrations() const;
	
	// Calculate optimal shard size for a region
	int calculateOptimalShardSize(const v3s16 &region_min, const v3s16 &region_max) const;
	
	// Create a new shard
	ShardID createShard(const v3s16 &min_pos, const v3s16 &max_pos, ServerID server_id = 0);
	
	// Delete a shard
	bool deleteShard(ShardID shard_id);
	
	// Get server ID for this instance
	ServerID getLocalServerID() const {
		return m_local_server_id;
	}
	
private:
	Server *m_server;
	
	// Local server information
	ServerID m_local_server_id;
	ServerInfo m_local_server_info;
	
	// Shard management
	std::map<ShardID, ShardInfo> m_shards;
	std::unordered_map<v3s16, ShardID> m_block_shard_map;
	
	// Server management
	std::map<ServerID, ServerInfo> m_servers;
	
	// Migration management
	std::map<ShardID, ShardMigration> m_migrations;
	
	// Synchronization
	std::mutex m_mutex;
	std::atomic<bool> m_running;
	
	// Timers
	float m_balance_timer;
	float m_sync_timer;
	
	// Private methods
	void balanceShards();
	void syncData();
	void updateMigrations();
	
	// Shard ID generation
	ShardID generateShardID() const;
	
	// Find optimal server for a shard
	ServerID findOptimalServer(ShardID shard_id) const;
	
	// Calculate shard boundaries
	std::pair<v3s16, v3s16> calculateShardBoundaries(const v3s16 &pos, int shard_size) const;
	
	// Update block-shard map
	void updateBlockShardMap(ShardID shard_id, const v3s16 &min_pos, const v3s16 &max_pos);
	
	// Remove block-shard map entries for a shard
	void removeBlockShardMapEntries(ShardID shard_id);
	
	// Check if shard migration is possible
	bool canMigrateShard(ShardID shard_id, ServerID target_server) const;
	
	// Initialize shard migration
	bool initShardMigration(ShardID shard_id, ServerID target_server);
	
	// Process shard migration
	void processShardMigration(ShardID shard_id);
	
	// Finalize shard migration
	void finalizeShardMigration(ShardID shard_id);
	
	// Handle migration failure
	void handleMigrationFailure(ShardID shard_id, const std::string &error_message);
};

} // namespace DistributedWorld