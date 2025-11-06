// Luanti
// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2024 Your Name <your.email@example.com>

#include "server.h"
#include "worldshard.h"
#include "log.h"

bool Server::initWorldShard()
{
    m_world_shard = std::make_unique<WorldShard>(m_gamedef);
    if (!m_world_shard->init()) {
        errorstream << "Server: Failed to initialize world shard system" << std::endl;
        return false;
    }
    
    infostream << "Server: World shard system initialized" << std::endl;
    return true;
}

void Server::updateShardLoad(const WorldShard::ShardID &shard_id, u32 player_count, u32 block_count)
{
    if (m_world_shard) {
        m_world_shard->updateShardLoad(shard_id, player_count, block_count);
    }
}

bool Server::needShardMigration(const WorldShard::ShardID &shard_id) const
{
    if (m_world_shard) {
        return m_world_shard->needShardMigration(shard_id);
    }
    return false;
}

bool Server::startShardMigration(const WorldShard::ShardID &shard_id, const std::string &target_server, u16 target_port)
{
    if (m_world_shard) {
        return m_world_shard->startShardMigration(shard_id, target_server, target_port);
    }
    return false;
}
bool Server::initEcosystemSimulator()
{
    try {
        // Create ecosystem simulator
        m_ecosystem_simulator = std::make_unique<Ecosystem::EcosystemSimulator>(this, &m_env->getServerMap());
        
        // Initialize simulator
        m_ecosystem_simulator->initialize();
        
        infostream << "[Server] Ecosystem simulator initialized" << std::endl;
        return true;
    } catch (const std::exception &e) {
        errorstream << "[Server] Failed to initialize ecosystem simulator: " << e.what() << std::endl;
        return false;
    }
}
Ecosystem::EcosystemSimulator* Server::getEcosystemSimulator() const
{
    return m_ecosystem_simulator.get();
}
