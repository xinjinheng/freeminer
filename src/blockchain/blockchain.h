// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <chrono>
#include <cstdint>

#include "util/sha256.h"
#include "util/string.h"
#include "irr_v3d.h"
#include "network/address.h"

// 区块链地址类型
typedef std::string Address;

// 交易类型
enum class TransactionType {
    ASSET_TRANSFER,     // 资产转移
    ASSET_CREATE,       // 资产创建
    PROGRESS_UPDATE,    // 进度更新
    IDENTITY_UPDATE,    // 身份更新
    SMART_CONTRACT      // 智能合约
};

// 交易输入
struct TransactionInput {
    std::string txid;       // 前一笔交易ID
    uint32_t vout;         // 前一笔交易的输出索引
    std::string signature;  // 签名
    Address pubkey;         // 公钥
};

// 交易输出
struct TransactionOutput {
    uint64_t value;        // 价值（可以是游戏内货币或资产数量）
    Address address;       // 接收地址
    std::string asset_id;   // 资产ID（如果是资产交易）
    std::string metadata;   // 元数据
};

// 交易结构
struct Transaction {
    std::string txid;                           // 交易ID
    uint32_t version;                          // 版本
    std::vector<TransactionInput> inputs;       // 输入列表
    std::vector<TransactionOutput> outputs;     // 输出列表
    uint32_t locktime;                          // 锁定时间
    TransactionType type;                       // 交易类型
    std::string data;                           // 交易数据
    std::chrono::time_point<std::chrono::system_clock> timestamp; // 时间戳
    
    // 计算交易ID
    std::string calculateID() const;
    // 验证交易
    bool verify() const;
};

// 区块头
struct BlockHeader {
    uint32_t version;                          // 版本
    std::string prev_block_hash;                // 前一个区块的哈希
    std::string merkle_root;                    // Merkle根
    uint32_t timestamp;                        // 时间戳
    uint32_t bits;                             // 难度目标
    uint32_t nonce;                            // Nonce
    uint32_t height;                           // 区块高度
    
    // 计算区块头哈希
    std::string calculateHash() const;
};

// 区块结构
struct Block {
    BlockHeader header;                         // 区块头
    std::vector<Transaction> transactions;      // 交易列表
    
    // 计算区块哈希
    std::string calculateHash() const;
    
    // 验证区块
    bool verify() const;
    
    // 生成Merkle根
    std::string generateMerkleRoot() const;
};

// 区块链存储接口
class BlockchainStorage {
public:
    virtual ~BlockchainStorage() = default;
    
    // 保存区块
    virtual bool saveBlock(const Block &block) = 0;
    
    // 获取区块
    virtual Block getBlock(const std::string &hash) = 0;
    
    // 获取区块高度
    virtual Block getBlockByHeight(uint32_t height) = 0;
    
    // 获取最新区块
    virtual Block getLatestBlock() = 0;
    
    // 获取交易
    virtual Transaction getTransaction(const std::string &txid) = 0;
    
    // 获取余额
    virtual uint64_t getBalance(const Address &address) = 0;
};

// 简单区块链存储实现
class SimpleBlockchainStorage : public BlockchainStorage {
public:
    bool saveBlock(const Block &block) override;
    Block getBlock(const std::string &hash) override;
    Block getBlockByHeight(uint32_t height) override;
    Block getLatestBlock() override;
    Transaction getTransaction(const std::string &txid) override;
    uint64_t getBalance(const Address &address) override;
    
private:
    std::unordered_map<std::string, Block> m_blocks;          // 哈希 -> 区块
    std::unordered_map<uint32_t, Block> m_blocks_by_height;   // 高度 -> 区块
    std::unordered_map<std::string, Transaction> m_transactions;// 交易ID -> 交易
    std::unordered_map<Address, uint64_t> m_balances;         // 地址 -> 余额
    
    Block m_genesis_block;                                     // 创世区块
};

// 区块链客户端
class BlockchainClient {
public:
    BlockchainClient(const Address &address);
    ~BlockchainClient();
    
    // 初始化客户端
    bool init(const std::vector<Address> &peers);
    
    // 启动客户端
    void start();
    
    // 停止客户端
    void stop();
    
    // 创建交易
    Transaction createTransaction(TransactionType type, const std::string &data, const std::vector<TransactionOutput> &outputs);
    
    // 发送交易
    bool sendTransaction(const Transaction &tx);
    
    // 挖矿
    Block mineBlock();
    
    // 获取当前地址
    Address getAddress() const { return m_address; }
    
    // 获取当前区块高度
    uint32_t getBlockHeight() const;
    
    // 同步区块
    bool syncBlocks();
    
private:
    Address m_address;
    std::unique_ptr<BlockchainStorage> m_storage;
    std::vector<Address> m_peers;
    
    bool m_running;
    std::thread m_mining_thread;
    
    // 交易池
    std::unordered_map<std::string, Transaction> m_tx_pool;
    mutable std::mutex m_tx_pool_mutex;
    
    // 创建创世区块
    void createGenesisBlock();
    
    // 验证交易
    bool verifyTransaction(const Transaction &tx) const;
    
    // 广播交易
    bool broadcastTransaction(const Transaction &tx);
    
    // 广播区块
    bool broadcastBlock(const Block &block);
    
    // 网络消息处理
    void handleNetworkMessages();
};

// 资产类型
enum class AssetType {
    ITEM,           // 物品
    SKIN,           // 皮肤
    PET,            // 宠物
    LAND,           // 土地
    ACHIEVEMENT,    // 成就
    SKILL           // 技能
};

// 资产信息
struct Asset {
    std::string asset_id;\      // 资产ID
    AssetType type;\            // 资产类型
    Address owner;\             // 所有者
    uint64_t amount;\          // 数量
    std::string metadata;\      // 元数据（JSON格式）
    std::chrono::time_point<std::chrono::system_clock> created_time;
    std::chrono::time_point<std::chrono::system_clock> updated_time;
};

// 玩家身份信息
struct PlayerIdentity {
    Address address;\           // 区块链地址
    std::string username;\      // 用户名
    std::string public_key;\    // 公钥
    std::string private_key;    // 私钥（本地存储）
    std::string profile;\       // 个人资料
};

// 资产管理器
class AssetManager {
public:
    static AssetManager &getInstance();
    
    // 初始化
    bool init(const Address &player_address);
    
    // 创建资产
    std::string createAsset(AssetType type, const std::string &metadata, uint64_t amount = 1);
    
    // 转移资产
    bool transferAsset(const std::string &asset_id, const Address &to_address, uint64_t amount = 1);
    
    // 获取资产
    Asset getAsset(const std::string &asset_id);
    
    // 获取玩家资产列表
    std::vector<Asset> getPlayerAssets(const Address &player_address);
    
    // 更新资产
    bool updateAsset(const std::string &asset_id, const std::string &metadata);
    
    // 获取玩家身份
    PlayerIdentity getPlayerIdentity() const;
    
    // 导入玩家身份
    bool importIdentity(const std::string &private_key);
    
    // 导出玩家身份
    std::string exportIdentity() const;
    
private:
    AssetManager() = default;
    ~AssetManager() = default;
    AssetManager(const AssetManager &) = delete;
    AssetManager &operator=(const AssetManager &) = delete;
    
    PlayerIdentity m_player_identity;
    std::unique_ptr<BlockchainClient> m_blockchain_client;
    
    // 生成资产ID
    std::string generateAssetID(AssetType type, const Address &owner, const std::string &metadata);
    
    // 从区块链加载资产
    Asset loadAssetFromBlockchain(const std::string &asset_id);
};

// 全局区块链客户端实例
extern std::unique_ptr<BlockchainClient> g_blockchain_client;
