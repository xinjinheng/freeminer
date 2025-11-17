// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "blockchain.h"
#include "util/serialize.h"
#include "log.h"
#include "filesys.h"
#include "network/connection.h"

#include <sstream>
#include <random>
#include <chrono>
#include <algorithm>

std::unique_ptr<BlockchainClient> g_blockchain_client;

// Transaction implementation
std::string Transaction::calculateID() const {
    std::ostringstream oss;
    oss << version << "|" 
        << locktime << "|" 
        << static_cast<uint32_t>(type) << "|" 
        << data;
    
    for (const auto &input : inputs) {
        oss << "|" << input.txid << ":" << input.vout;
    }
    
    for (const auto &output : outputs) {
        oss << "|" << output.value << ":" << output.address << ":" << output.asset_id;
    }
    
    return sha256(oss.str());
}

bool Transaction::verify() const {
    // 验证交易ID
    if (txid != calculateID()) {
        return false;
    }
    
    // 验证输入签名
    // TODO: 实现签名验证
    
    return true;
}

// BlockHeader implementation
std::string BlockHeader::calculateHash() const {
    std::ostringstream oss;
    oss << version << "|" 
        << prev_block_hash << "|" 
        << merkle_root << "|" 
        << timestamp << "|" 
        << bits << "|" 
        << nonce << "|" 
        << height;
    
    return sha256(oss.str());
}

// Block implementation
std::string Block::calculateHash() const {
    return header.calculateHash();
}

bool Block::verify() const {
    // 验证区块头哈希
    std::string hash = calculateHash();
    
    // 验证交易
    for (const auto &tx : transactions) {
        if (!tx.verify()) {
            return false;
        }
    }
    
    // 验证Merkle根
    if (header.merkle_root != generateMerkleRoot()) {
        return false;
    }
    
    return true;
}

std::string Block::generateMerkleRoot() const {
    if (transactions.empty()) {
        return sha256("");
    }
    
    std::vector<std::string> hashes;
    for (const auto &tx : transactions) {
        hashes.push_back(tx.calculateID());
    }
    
    // 构建Merkle树
    while (hashes.size() > 1) {
        // 如果哈希数量是奇数，复制最后一个哈希
        if (hashes.size() % 2 != 0) {
            hashes.push_back(hashes.back());
        }
        
        std::vector<std::string> new_hashes;
        for (size_t i = 0; i < hashes.size(); i += 2) {
            // 连接两个哈希并计算新的哈希
            std::string combined = hashes[i] + hashes[i + 1];
            new_hashes.push_back(sha256(combined));
        }
        
        hashes = std::move(new_hashes);
    }
    
    return hashes[0];
}

// SimpleBlockchainStorage implementation
bool SimpleBlockchainStorage::saveBlock(const Block &block) {
    // 验证区块头哈希
    std::string hash = block.calculateHash();
    
    // 验证前一个区块是否存在（创世区块除外）
    if (block.header.height > 0) {
        auto prev_block = getBlockByHeight(block.header.height - 1);
        if (prev_block.header.prev_block_hash != block.header.prev_block_hash) {
            errorstream << "Blockchain: Invalid previous block hash for block at height " << block.header.height << "\n";
            return false;
        }
    }
    
    m_blocks[hash] = block;
    m_blocks_by_height[block.header.height] = block;
    
    // 保存交易
    for (const auto &tx : block.transactions) {
        m_transactions[tx.txid] = tx;
        
        // 更新余额
        for (const auto &output : tx.outputs) {
            if (m_balances.find(output.address) == m_balances.end()) {
                m_balances[output.address] = 0;
            }
            m_balances[output.address] += output.value;
        }
        
        for (const auto &input : tx.inputs) {
            // 找到前一笔交易并减少余额
            auto it = m_transactions.find(input.txid);
            if (it != m_transactions.end()) {
                const auto &prev_tx = it->second;
                if (input.vout < prev_tx.outputs.size()) {
                    const auto &prev_output = prev_tx.outputs[input.vout];
                    m_balances[prev_output.address] -= prev_output.value;
                }
            }
        }
    }
    
    return true;
}

Block SimpleBlockchainStorage::getBlock(const std::string &hash) {
    auto it = m_blocks.find(hash);
    if (it != m_blocks.end()) {
        return it->second;
    }
    return Block();
}

Block SimpleBlockchainStorage::getBlockByHeight(uint32_t height) {
    auto it = m_blocks_by_height.find(height);
    if (it != m_blocks_by_height.end()) {
        return it->second;
    }
    return Block();
}

Block SimpleBlockchainStorage::getLatestBlock() {
    if (m_blocks_by_height.empty()) {
        return m_genesis_block;
    }
    
    uint32_t max_height = m_blocks_by_height.rbegin()->first;
    return m_blocks_by_height[max_height];
}

Transaction SimpleBlockchainStorage::getTransaction(const std::string &txid) {
    auto it = m_transactions.find(txid);
    if (it != m_transactions.end()) {
        return it->second;
    }
    return Transaction();
}

uint64_t SimpleBlockchainStorage::getBalance(const Address &address) {
    auto it = m_balances.find(address);
    if (it != m_balances.end()) {
        return it->second;
    }
    return 0;
}

// BlockchainClient implementation
BlockchainClient::BlockchainClient(const Address &address) 
    : m_address(address), m_running(false) {
    m_storage = std::make_unique<SimpleBlockchainStorage>();
}

BlockchainClient::~BlockchainClient() {
    stop();
}

bool BlockchainClient::init(const std::vector<Address> &peers) {
    m_peers = peers;
    
    // 创建创世区块
    createGenesisBlock();
    
    infostream << "BlockchainClient::init: Initialized with address: " << m_address << std::endl;
    return true;
}

void BlockchainClient::start() {
    if (m_running) {
        return;
    }
    
    m_running = true;
    
    // 启动网络消息处理线程
    // TODO: 实现网络线程
    
    infostream << "BlockchainClient::start: Started blockchain client" << std::endl;
}

void BlockchainClient::stop() {
    if (!m_running) {
        return;
    }
    
    m_running = false;
    
    // 等待挖矿线程结束
    if (m_mining_thread.joinable()) {
        m_mining_thread.join();
    }
    
    infostream << "BlockchainClient::stop: Stopped blockchain client" << std::endl;
}

Transaction BlockchainClient::createTransaction(TransactionType type, const std::string &data, const std::vector<TransactionOutput> &outputs) {
    Transaction tx;
    tx.version = 1;
    tx.type = type;
    tx.data = data;
    tx.outputs = outputs;
    tx.timestamp = std::chrono::system_clock::now();
    tx.txid = tx.calculateID();
    
    return tx;
}

bool BlockchainClient::sendTransaction(const Transaction &tx) {
    // 验证交易
    if (!verifyTransaction(tx)) {
        errorstream << "BlockchainClient::sendTransaction: Invalid transaction" << std::endl;
        return false;
    }
    
    // 加入到待处理交易池
    {  // 锁定交易池
        std::lock_guard<std::mutex> lock(m_tx_pool_mutex);
        if (m_tx_pool.find(tx.txid) == m_tx_pool.end()) {
            m_tx_pool[tx.txid] = tx;
            infostream << "BlockchainClient::sendTransaction: Added transaction " << tx.txid << " to pool" << std::endl;
        } else {
            infostream << "BlockchainClient::sendTransaction: Transaction " << tx.txid << " already in pool" << std::endl;
        }
    }
    
    // 广播交易
    if (!broadcastTransaction(tx)) {
        errorstream << "BlockchainClient::sendTransaction: Failed to broadcast transaction" << std::endl;
        return false;
    }
    
    return true;
}

Block BlockchainClient::mineBlock() {
    Block latest_block = m_storage->getLatestBlock();
    
    Block new_block;
    new_block.header.version = 1;
    new_block.header.prev_block_hash = latest_block.calculateHash();
    new_block.header.timestamp = static_cast<uint32_t>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    new_block.header.bits = 0x1d00ffff; // 默认难度
    new_block.header.nonce = 0;
    new_block.header.height = latest_block.header.height + 1;
    
    // 添加待处理交易到区块
    {  // 锁定交易池
        std::lock_guard<std::mutex> lock(m_tx_pool_mutex);
        for (const auto &it : m_tx_pool) {
            new_block.transactions.push_back(it.second);
        }
    }
    
    // 计算Merkle根
    new_block.header.merkle_root = new_block.generateMerkleRoot();
    
    // 挖矿
    std::string hash;
    do {
        new_block.header.nonce++;
        hash = new_block.calculateHash();
    } while (hash.substr(0, 4) != "0000" && m_running);
    
    if (!m_running) {
        return Block();
    }
    
    infostream << "BlockchainClient::mineBlock: Mined block " << hash << " at height " << new_block.header.height << " with " << new_block.transactions.size() << " transactions" << std::endl;
    
    // 保存区块
    m_storage->saveBlock(new_block);
    
    // 清空已包含的交易
    {  // 锁定交易池
        std::lock_guard<std::mutex> lock(m_tx_pool_mutex);
        for (const auto &tx : new_block.transactions) {
            m_tx_pool.erase(tx.txid);
        }
    }
    
    // 广播区块
    broadcastBlock(new_block);
    
    return new_block;
}

uint32_t BlockchainClient::getBlockHeight() const {
    Block latest_block = m_storage->getLatestBlock();
    return latest_block.header.height;
}

bool BlockchainClient::syncBlocks() {
    // TODO: 实现区块同步逻辑
    return true;
}

void BlockchainClient::createGenesisBlock() {
    Block genesis_block;
    genesis_block.header.version = 1;
    genesis_block.header.prev_block_hash = "";
    genesis_block.header.timestamp = static_cast<uint32_t>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    genesis_block.header.bits = 0x1d00ffff;
    genesis_block.header.nonce = 0;
    genesis_block.header.height = 0;
    genesis_block.header.merkle_root = "";
    
    // 创建创世交易
    Transaction genesis_tx;
    genesis_tx.version = 1;
    genesis_tx.type = TransactionType::ASSET_CREATE;
    genesis_tx.data = "Genesis block";
    genesis_tx.timestamp = std::chrono::system_clock::now();
    genesis_tx.txid = genesis_tx.calculateID();
    
    // 奖励给创世地址
    TransactionOutput output;
    output.value = 1000000;
    output.address = m_address;
    output.asset_id = "COIN";
    output.metadata = "Freeminer Coin";
    
    genesis_tx.outputs.push_back(output);
    genesis_block.transactions.push_back(genesis_tx);
    
    // 计算区块哈希
    std::string hash;
    do {
        genesis_block.header.nonce++;
        hash = genesis_block.calculateHash();
    } while (hash.substr(0, 4) != "0000");
    
    m_storage->saveBlock(genesis_block);
    
    infostream << "BlockchainClient::createGenesisBlock: Created genesis block " << hash << std::endl;
}

bool BlockchainClient::verifyTransaction(const Transaction &tx) const {
    // 验证交易ID
    if (tx.txid != tx.calculateID()) {
        return false;
    }
    
    // 验证输入签名
    // TODO: 实现签名验证
    
    // 验证余额
    uint64_t total_input = 0;
    for (const auto &input : tx.inputs) {
        auto prev_tx = m_storage->getTransaction(input.txid);
        if (input.vout < prev_tx.outputs.size()) {
            total_input += prev_tx.outputs[input.vout].value;
        }
    }
    
    uint64_t total_output = 0;
    for (const auto &output : tx.outputs) {
        total_output += output.value;
    }
    
    return total_input >= total_output;
}

bool BlockchainClient::broadcastTransaction(const Transaction &tx) {
    // TODO: 实现交易广播
    return true;
}

bool BlockchainClient::broadcastBlock(const Block &block) {
    // TODO: 实现区块广播
    return true;
}

void BlockchainClient::handleNetworkMessages() {
    while (m_running) {
        // TODO: 实现网络消息处理
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}

// AssetManager implementation
AssetManager &AssetManager::getInstance() {
    static AssetManager instance;
    return instance;
}

bool AssetManager::init(const Address &player_address) {
    // 创建或加载玩家身份
    m_player_identity.address = player_address;
    m_player_identity.username = "player_" + player_address.substr(0, 8);
    
    // 初始化区块链客户端
    m_blockchain_client = std::make_unique<BlockchainClient>(player_address);
    
    return m_blockchain_client->init({});
}

std::string AssetManager::createAsset(AssetType type, const std::string &metadata, uint64_t amount) {
    std::string asset_id = generateAssetID(type, m_player_identity.address, metadata);
    
    // 创建资产创建交易
    std::vector<TransactionOutput> outputs;
    TransactionOutput output;
    output.value = amount;
    output.address = m_player_identity.address;
    output.asset_id = asset_id;
    output.metadata = metadata;
    outputs.push_back(output);
    
    Transaction tx = m_blockchain_client->createTransaction(
        TransactionType::ASSET_CREATE, 
        "Create asset: " + asset_id, 
        outputs);
    
    if (!m_blockchain_client->sendTransaction(tx)) {
        return "";
    }
    
    return asset_id;
}

bool AssetManager::transferAsset(const std::string &asset_id, const Address &to_address, uint64_t amount) {
    // TODO: 实现资产转移逻辑
    return true;
}

Asset AssetManager::getAsset(const std::string &asset_id) {
    // TODO: 实现从区块链加载资产
    return Asset();
}

std::vector<Asset> AssetManager::getPlayerAssets(const Address &player_address) {
    // TODO: 实现获取玩家资产列表
    return std::vector<Asset>();
}

bool AssetManager::updateAsset(const std::string &asset_id, const std::string &metadata) {
    // TODO: 实现更新资产
    return true;
}

PlayerIdentity AssetManager::getPlayerIdentity() const {
    return m_player_identity;
}

bool AssetManager::importIdentity(const std::string &private_key) {
    // TODO: 实现导入身份
    return true;
}

std::string AssetManager::exportIdentity() const {
    // TODO: 实现导出身份
    return "";
}

std::string AssetManager::generateAssetID(AssetType type, const Address &owner, const std::string &metadata) {
    std::ostringstream oss;
    oss << static_cast<uint32_t>(type) << "|" 
        << owner << "|" 
        << metadata << "|" 
        << static_cast<uint32_t>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    
    return sha256(oss.str());
}

Asset AssetManager::loadAssetFromBlockchain(const std::string &asset_id) {
    // TODO: 实现从区块链加载资产
    return Asset();
}
