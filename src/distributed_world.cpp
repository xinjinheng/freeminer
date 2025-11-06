// SPDX-License-Identifier: LGPL-2.1-or-later

#include "distributed_world.h"
#include "server.h"
#include "map.h"
#include "mapblock.h"
#include "player.h"
#include "serveractiveobject.h"
#include "settings.h"
#include <random>
#include <algorithm>
#include <cmath>

namespace DistributedWorld {

DistributedWorldManager::DistributedWorldManager(Server *server) 
	: m_server(server), m_local_server_id(1), m_running(true), 
	m_balance_timer(0.0f), m_sync_timer(0.0f)
{
	// Initialize local server information
	m_local_server_info.id = m_local_server_id;
	m_local_server_info.address = g_settings->get("server_address");
	m_local_server_info.port = g_settings->getU16("server_port");
	m_local_server_info.max_shards = MAX_SHARDS_PER_SERVER;
	m_local_server_info.current_shards = 0;
	m_local_server_info.cpu_usage = 0.0f;
	m_local_server_info.memory_usage = 0.0f;
	m_local_server_info.network_bandwidth = 0;
	m_local_server_info.is_edge_node = g_settings->getBool("edge_node");
	
	// Add local server to the list
	m_servers[m_local_server_id] = m_local_server_info;
}

bool DistributedWorldManager::initialize()
{
	// Load configuration from settings
	int default_shard_size = g_settings->getU16("default_shard_size", DEFAULT_SHARD_SIZE);
	
	// Create initial shards
	// For simplicity, create a single shard covering the origin
	v3s16 min_pos(-default_shard_size / 2, -default_shard_size / 2, -default_shard_size / 2);
	v3s16 max_pos(default_shard_size / 2, default_shard_size / 2, default_shard_size / 2);
	
	createShard(min_pos, max_pos, m_local_server_id);
	
	infostream << "[DistributedWorld] Initialized with default shard size: " << default_shard_size << std::endl;
	return true;
}

void DistributedWorldManager::update(float dtime)
{
	if (!m_running) return;
	
	// Update timers
	m_balance_timer += dtime;
	m_sync_timer += dtime;
	
	// Balance shards periodically
	if (m_balance_timer >= SHARD_BALANCE_INTERVAL / 1000.0f) {
		balanceShards();
		m_balance_timer = 0.0f;
	}
	
	// Sync data periodically
	if (m_sync_timer >= DATA_SYNC_INTERVAL / 1000.0f) {
		syncData();
		m_sync_timer = 0.0f;
	}
	
	// Update migrations
	updateMigrations();
	
	// Update local server load
	updateLocalServerLoad();
}

ShardID DistributedWorldManager::getShardID(const v3s16 &pos) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Calculate block coordinates
	v3s16 block_pos = pos / MAP_BLOCKSIZE;
	
	// Find shard for this block
	auto it = m_block_shard_map.find(block_pos);
	if (it != m_block_shard_map.end()) {
		return it->second;
	}
	
	// If no shard found, return the first shard
	if (!m_shards.empty()) {
		return m_shards.begin()->first;
	}
	
	// No shards exist
	return 0;
}

const ShardInfo *DistributedWorldManager::getShardInfo(ShardID shard_id) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_shards.find(shard_id);
	if (it != m_shards.end()) {
		return &it->second;
	}
	
	return nullptr;
}

const std::map<ShardID, ShardInfo> &DistributedWorldManager::getAllShards() const
{
	return m_shards;
}

const ServerInfo *DistributedWorldManager::getServerInfo(ServerID server_id) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_servers.find(server_id);
	if (it != m_servers.end()) {
		return &it->second;
	}
	
	return nullptr;
}

const std::map<ServerID, ServerInfo> &DistributedWorldManager::getAllServers() const
{
	return m_servers;
}

void DistributedWorldManager::addServer(const ServerInfo &server_info)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	m_servers[server_info.id] = server_info;
	infostream << "[DistributedWorld] Added server: " << server_info.id << " - " << server_info.address << std::endl;
}

void DistributedWorldManager::removeServer(ServerID server_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Check if server has any shards
	for (auto &shard : m_shards) {
		if (shard.second.current_server == server_id) {
			// Find a new server for the shard
			ServerID new_server = findOptimalServer(shard.first);
			if (new_server != 0) {
				startShardMigration(shard.first, new_server);
			}
		}
	}
	
	m_servers.erase(server_id);
	infostream << "[DistributedWorld] Removed server: " << server_id << std::endl;
}

void DistributedWorldManager::updateServerLoad(ServerID server_id, const ServerInfo &server_info)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_servers.find(server_id);
	if (it != m_servers.end()) {
		it->second = server_info;
	}
}

void DistributedWorldManager::updateShardLoad(ShardID shard_id, const ShardLoad &load_info)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_shards.find(shard_id);
	if (it != m_shards.end()) {
		it->second.load = load_info;
		it->second.last_update = std::chrono::steady_clock::now();
	}
}

bool DistributedWorldManager::isPositionInDifferentShard(const v3s16 &old_pos, const v3s16 &new_pos) const
{
	return getShardID(old_pos) != getShardID(new_pos);
}

bool DistributedWorldManager::transferEntity(ServerActiveObject *entity, const v3f &target_pos)
{
	if (!entity) return false;
	
	v3s16 old_pos = floatToInt(entity->getBasePosition(), BS);
	v3s16 new_pos = floatToInt(target_pos, BS);
	
	ShardID old_shard = getShardID(old_pos);
	ShardID new_shard = getShardID(new_pos);
	
	if (old_shard == new_shard) return true;
	
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Create entity transfer
	EntityTransfer transfer;
	transfer.entity = entity;
	transfer.target_position = target_pos;
	transfer.source_shard = old_shard;
	transfer.target_shard = new_shard;
	transfer.completed = false;
	
	// Add to migration queue if shard is migrating
	auto migration_it = m_migrations.find(old_shard);
	if (migration_it != m_migrations.end()) {
		migration_it->second.entities.push_back(transfer);
	} else {
		// TODO: Implement immediate entity transfer
	}
	
	return true;
}

bool DistributedWorldManager::transferBlock(MapBlock *block, const v3s16 &target_pos)
{
	if (!block) return false;
	
	v3s16 old_pos = block->getPos();
	v3s16 new_pos = target_pos;
	
	ShardID old_shard = getShardID(old_pos);
	ShardID new_shard = getShardID(new_pos);
	
	if (old_shard == new_shard) return true;
	
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Create block transfer
	BlockTransfer transfer;
	transfer.block = block;
	transfer.block_pos = new_pos;
	transfer.source_shard = old_shard;
	transfer.target_shard = new_shard;
	transfer.completed = false;
	
	// Add to migration queue if shard is migrating
	auto migration_it = m_migrations.find(old_shard);
	if (migration_it != m_migrations.end()) {
		migration_it->second.blocks.push_back(transfer);
	} else {
		// TODO: Implement immediate block transfer
	}
	
	return true;
}

bool DistributedWorldManager::startShardMigration(ShardID shard_id, ServerID target_server)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Check if shard exists
	auto shard_it = m_shards.find(shard_id);
	if (shard_it == m_shards.end()) {
		errstream << "[DistributedWorld] Shard not found: " << shard_id << std::endl;
		return false;
	}
	
	// Check if target server exists
	auto server_it = m_servers.find(target_server);
	if (server_it == m_servers.end()) {
		errstream << "[DistributedWorld] Target server not found: " << target_server << std::endl;
		return false;
	}
	
	// Check if shard is already migrating
	if (shard_it->second.status == ShardStatus::MIGRATING) {
		errstream << "[DistributedWorld] Shard already migrating: " << shard_id << std::endl;
		return false;
	}
	
	// Check if target server can accept the shard
	if (!server_it->second.canAcceptShards()) {
		errstream << "[DistributedWorld] Target server cannot accept more shards: " << target_server << std::endl;
		return false;
	}
	
	// Initialize migration
	ShardMigration migration;
	migration.shard_id = shard_id;
	migration.source_server = shard_it->second.current_server;
	migration.target_server = target_server;
	migration.total_entities = 0;
	migration.transferred_entities = 0;
	migration.total_blocks = 0;
	migration.transferred_blocks = 0;
	migration.completed = false;
	migration.failed = false;
	
	// Calculate total entities and blocks in the shard
	// TODO: Implement actual entity and block counting
	migration.total_entities = 100;
	migration.total_blocks = 1000;
	
	// Add migration to list
	m_migrations[shard_id] = migration;
	
	// Update shard status
	shard_it->second.status = ShardStatus::MIGRATING;
	shard_it->second.target_server = target_server;
	shard_it->second.migration_start = std::chrono::steady_clock::now();
	
	// Update server shard counts
	auto source_server_it = m_servers.find(migration.source_server);
	if (source_server_it != m_servers.end()) {
		source_server_it->second.current_shards--;
	}
	
	server_it->second.current_shards++;
	
	infostream << "[DistributedWorld] Started shard migration: " << shard_id << " from " << migration.source_server << " to " << target_server << std::endl;
	
	return true;
}

bool DistributedWorldManager::cancelShardMigration(ShardID shard_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto migration_it = m_migrations.find(shard_id);
	if (migration_it == m_migrations.end()) {
		errstream << "[DistributedWorld] Migration not found: " << shard_id << std::endl;
		return false;
	}
	
	// Update shard status
	auto shard_it = m_shards.find(shard_id);
	if (shard_it != m_shards.end()) {
		shard_it->second.status = ShardStatus::ACTIVE;
		shard_it->second.target_server = 0;
	}
	
	// Update server shard counts
	auto source_server_it = m_servers.find(migration_it->second.source_server);
	if (source_server_it != m_servers.end()) {
		source_server_it->second.current_shards++;
	}
	
	auto target_server_it = m_servers.find(migration_it->second.target_server);
	if (target_server_it != m_servers.end()) {
		target_server_it->second.current_shards--;
	}
	
	// Remove migration
	m_migrations.erase(migration_it);
	
	infostream << "[DistributedWorld] Cancelled shard migration: " << shard_id << std::endl;
	
	return true;
}

bool DistributedWorldManager::completeShardMigration(ShardID shard_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto migration_it = m_migrations.find(shard_id);
	if (migration_it == m_migrations.end()) {
		errstream << "[DistributedWorld] Migration not found: " << shard_id << std::endl;
		return false;
	}
	
	// Update shard status
	auto shard_it = m_shards.find(shard_id);
	if (shard_it != m_shards.end()) {
		shard_it->second.status = ShardStatus::ACTIVE;
		shard_it->second.current_server = migration_it->second.target_server;
		shard_it->second.target_server = 0;
	}
	
	// Remove migration
	m_migrations.erase(migration_it);
	
	infostream << "[DistributedWorld] Completed shard migration: " << shard_id << std::endl;
	
	return true;
}

const ShardMigration *DistributedWorldManager::getShardMigration(ShardID shard_id) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto it = m_migrations.find(shard_id);
	if (it != m_migrations.end()) {
		return &it->second;
	}
	
	return nullptr;
}

const std::map<ShardID, ShardMigration> &DistributedWorldManager::getAllMigrations() const
{
	return m_migrations;
}

int DistributedWorldManager::calculateOptimalShardSize(const v3s16 &region_min, const v3s16 &region_max) const
{
	// Simple algorithm based on region size and estimated complexity
	int region_volume = (region_max.X - region_min.X) * (region_max.Y - region_min.Y) * (region_max.Z - region_min.Z);
	
	// Default shard size for small regions
	int shard_size = DEFAULT_SHARD_SIZE;
	
	// Increase shard size for larger regions
	if (region_volume > 1000000) {
		shard_size = DEFAULT_SHARD_SIZE * 2;
	} else if (region_volume > 10000000) {
		shard_size = DEFAULT_SHARD_SIZE * 4;
	}
	
	return shard_size;
}

ShardID DistributedWorldManager::createShard(const v3s16 &min_pos, const v3s16 &max_pos, ServerID server_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Generate shard ID
	ShardID shard_id = generateShardID();
	
	// If no server ID provided, find optimal server
	if (server_id == 0) {
		server_id = findOptimalServer(shard_id);
		if (server_id == 0) {
			errstream << "[DistributedWorld] No available server for new shard" << std::endl;
			return 0;
		}
	}
	
	// Create shard info
	ShardInfo shard_info;
	shard_info.id = shard_id;
	shard_info.min_pos = min_pos;
	shard_info.max_pos = max_pos;
	shard_info.current_server = server_id;
	shard_info.target_server = 0;
	shard_info.status = ShardStatus::ACTIVE;
	shard_info.last_update = std::chrono::steady_clock::now();
	shard_info.migration_start = std::chrono::steady_clock::time_point();
	
	// Initialize load info
	shard_info.load.player_count = 0;
	shard_info.load.entity_count = 0;
	shard_info.load.block_update_rate = 0;
	shard_info.load.cpu_usage = 0.0f;
	shard_info.load.memory_usage = 0.0f;
	shard_info.load.network_bandwidth = 0;
	
	// Add shard to map
	m_shards[shard_id] = shard_info;
	
	// Update block-shard map
	updateBlockShardMap(shard_id, min_pos, max_pos);
	
	// Update server shard count
	auto server_it = m_servers.find(server_id);
	if (server_it != m_servers.end()) {
		server_it->second.current_shards++;
	}
	
	infostream << "[DistributedWorld] Created new shard: " << shard_id << " at server " << server_id << std::endl;
	
	return shard_id;
}

bool DistributedWorldManager::deleteShard(ShardID shard_id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Check if shard exists
	auto shard_it = m_shards.find(shard_id);
	if (shard_it == m_shards.end()) {
		errstream << "[DistributedWorld] Shard not found: " << shard_id << std::endl;
		return false;
	}
	
	// Check if shard is migrating
	if (shard_it->second.status == ShardStatus::MIGRATING) {
		errstream << "[DistributedWorld] Cannot delete migrating shard: " << shard_id << std::endl;
		return false;
	}
	
	// Remove block-shard map entries
	removeBlockShardMapEntries(shard_id);
	
	// Update server shard count
	auto server_it = m_servers.find(shard_it->second.current_server);
	if (server_it != m_servers.end()) {
		server_it->second.current_shards--;
	}
	
	// Remove shard
	m_shards.erase(shard_it);
	
	infostream << "[DistributedWorld] Deleted shard: " << shard_id << std::endl;
	
	return true;
}

void DistributedWorldManager::balanceShards()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	infostream << "[DistributedWorld] Balancing shards..." << std::endl;
	
	// Find overloaded shards
	std::vector<ShardID> overloaded_shards;
	for (auto &shard : m_shards) {
		if (shard.second.isOverloaded() && shard.second.status == ShardStatus::ACTIVE) {
			overloaded_shards.push_back(shard.first);
		}
	}
	
	// Find underloaded servers
	std::vector<ServerID> underloaded_servers;
	for (auto &server : m_servers) {
		if (server.second.calculateLoadScore() < 30 && server.second.canAcceptShards()) {
			underloaded_servers.push_back(server.first);
		}
	}
	
	// Migrate overloaded shards to underloaded servers
	for (ShardID shard_id : overloaded_shards) {
		if (underloaded_servers.empty()) break;
		
		// Find optimal server for this shard
		ServerID target_server = findOptimalServer(shard_id);
		if (target_server != 0) {
			startShardMigration(shard_id, target_server);
			
			// Remove server from underloaded list if it's now full
			auto server_it = m_servers.find(target_server);
			if (server_it != m_servers.end() && !server_it->second.canAcceptShards()) {
				underloaded_servers.erase(std::remove(underloaded_servers.begin(), underloaded_servers.end(), target_server), underloaded_servers.end());
			}
		}
	}
	
	infostream << "[DistributedWorld] Shard balancing completed" << std::endl;
}

void DistributedWorldManager::syncData()
{
	// TODO: Implement data synchronization between shards
	// This should include:
	// 1. Entity position updates
	// 2. Block changes
	// 3. Player interactions
	// 4. State synchronization
}

void DistributedWorldManager::updateMigrations()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	// Process all active migrations
	for (auto it = m_migrations.begin(); it != m_migrations.end(); ) {
		ShardMigration &migration = it->second;
		
		// Check if migration is timed out
		if (migration.completed || migration.failed) {
			it++; // Will be removed in completeShardMigration or handleMigrationFailure
			continue;
		}
		
		// Simulate migration progress (replace with actual implementation)
		if (migration.transferred_blocks < migration.total_blocks) {
			migration.transferred_blocks += 100;
			if (migration.transferred_blocks > migration.total_blocks) {
				migration.transferred_blocks = migration.total_blocks;
			}
		} else if (migration.transferred_entities < migration.total_entities) {
			migration.transferred_entities += 10;
			if (migration.transferred_entities > migration.total_entities) {
				migration.transferred_entities = migration.total_entities;
			}
		} else {
			// Migration completed
			completeShardMigration(migration.shard_id);
			it = m_migrations.erase(it);
			continue;
		}
		
		it++;
	}
}

ShardID DistributedWorldManager::generateShardID() const
{
	// Generate a unique shard ID based on current time and random number
	auto now = std::chrono::system_clock::now();
	auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
	
	std::random_device rd;
	std::mt19937 gen(rd());
	std::uniform_int_distribution<uint32_t> dis(0, 0xFFFFFFFF);
	
	return (static_cast<uint64_t>(timestamp) << 32) | dis(gen);
}

ServerID DistributedWorldManager::findOptimalServer(ShardID shard_id) const
{
	ServerID best_server = 0;
	int best_score = 1000; // High initial score
	
	for (auto &server : m_servers) {
		if (!server.second.canAcceptShards()) continue;
		
		int score = server.second.calculateLoadScore();
		
		// Prefer edge nodes for lower latency
		if (server.second.is_edge_node) {
			score -= 10;
		}
		
		if (score < best_score) {
			best_score = score;
			best_server = server.first;
		}
	}
	
	return best_server;
}

std::pair<v3s16, v3s16> DistributedWorldManager::calculateShardBoundaries(const v3s16 &pos, int shard_size) const
{
	v3s16 min_pos = pos - v3s16(shard_size / 2, shard_size / 2, shard_size / 2);
	v3s16 max_pos = pos + v3s16(shard_size / 2, shard_size / 2, shard_size / 2);
	
	return std::make_pair(min_pos, max_pos);
}

void DistributedWorldManager::updateBlockShardMap(ShardID shard_id, const v3s16 &min_pos, const v3s16 &max_pos)
{
	// Calculate block coordinates
	v3s16 min_block = min_pos / MAP_BLOCKSIZE;
	v3s16 max_block = max_pos / MAP_BLOCKSIZE;
	
	// Update block-shard map for all blocks in the shard
	for (int x = min_block.X; x <= max_block.X; x++) {
		for (int y = min_block.Y; y <= max_block.Y; y++) {
			for (int z = min_block.Z; z <= max_block.Z; z++) {
				v3s16 block_pos(x, y, z);
				m_block_shard_map[block_pos] = shard_id;
			}
		}
	}
}

void DistributedWorldManager::removeBlockShardMapEntries(ShardID shard_id)
{
	// Remove all block-shard map entries for this shard
	for (auto it = m_block_shard_map.begin(); it != m_block_shard_map.end(); ) {
		if (it->second == shard_id) {
			it = m_block_shard_map.erase(it);
		} else {
			it++;
		}
	}
}

bool DistributedWorldManager::canMigrateShard(ShardID shard_id, ServerID target_server) const
{
	// Check if shard and server exist
	auto shard_it = m_shards.find(shard_id);
	auto server_it = m_servers.find(target_server);
	
	if (shard_it == m_shards.end() || server_it == m_servers.end()) {
		return false;
	}
	
	// Check if shard is active and server can accept shards
	return shard_it->second.status == ShardStatus::ACTIVE && server_it->second.canAcceptShards();
}

bool DistributedWorldManager::initShardMigration(ShardID shard_id, ServerID target_server)
{
	// TODO: Implement actual migration initialization
	return true;
}

void DistributedWorldManager::processShardMigration(ShardID shard_id)
{
	// TODO: Implement actual migration processing
}

void DistributedWorldManager::finalizeShardMigration(ShardID shard_id)
{
	// TODO: Implement actual migration finalization
}

void DistributedWorldManager::handleMigrationFailure(ShardID shard_id, const std::string &error_message)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	
	auto migration_it = m_migrations.find(shard_id);
	if (migration_it != m_migrations.end()) {
		migration_it->second.failed = true;
		migration_it->second.error_message = error_message;
	}
	
	auto shard_it = m_shards.find(shard_id);
	if (shard_it != m_shards.end()) {
		shard_it->second.status = ShardStatus::ERROR;
	}
	
	errstream << "[DistributedWorld] Shard migration failed: " << shard_id << " - " << error_message << std::endl;
}

void DistributedWorldManager::updateLocalServerLoad()
{
	// TODO: Implement actual load calculation
	m_local_server_info.cpu_usage = 0.1f; // 10% CPU usage
	m_local_server_info.memory_usage = 0.2f; // 20% memory usage
	m_local_server_info.network_bandwidth = 1000; // 1000 Mbps
	
	updateServerLoad(m_local_server_id, m_local_server_info);
}

} // namespace DistributedWorld