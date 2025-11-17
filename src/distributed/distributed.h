// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <mutex>
#include <functional>
#include <chrono>

#include "irr_v3d.h"
#include "network/address.h"
#include "threading/mutex.h"

// 分布式计算节点类型
enum class NodeType {
    MASTER,    // 主节点，负责任务分配和协调
    WORKER,    // 工作节点，负责实际地形生成
    PROXY,     // 代理节点，负责网络转发和负载均衡
    CLIENT     // 客户端节点，负责玩家交互
};

// 区块坐标类型
typedef v3s16 BlockPos;

// 节点ID类型
typedef std::string NodeID;

// 任务类型
enum class TaskType {
    BLOCK_GENERATION,    // 区块生成任务
    BLOCK_SYNC,          // 区块同步任务
    LOAD_BALANCING,      // 负载均衡任务
    BIOME_GENERATION,    // 生物群系生成任务
    NOISE_GENERATION     // 噪声生成任务
};

// 任务状态
enum class TaskStatus {
    PENDING,    // 任务待处理
    RUNNING,    // 任务执行中
    COMPLETED,  // 任务已完成
    FAILED,     // 任务失败
    CANCELLED   // 任务已取消
};

// 任务结构
struct Task {
    std::string task_id;
    TaskType type;
    BlockPos block_pos;
    std::string data;
    TaskStatus status;
    NodeID assigned_node;
    std::chrono::time_point<std::chrono::system_clock> created_time;
    std::chrono::time_point<std::chrono::system_clock> started_time;
    std::chrono::time_point<std::chrono::system_clock> completed_time;
};

// 节点状态信息
struct NodeStatus {
    NodeID node_id;
    NodeType type;
    Address address;
    float cpu_usage;
    float memory_usage;
    float network_latency;
    int active_tasks;
    int completed_tasks;
    bool is_alive;
    std::chrono::time_point<std::chrono::system_clock> last_heartbeat;
};

// 哈希分片策略：将区块坐标哈希到不同节点
class ShardingStrategy {
public:
    virtual ~ShardingStrategy() = default;
    
    // 根据区块坐标计算应该分配到的节点ID
    virtual NodeID getNodeForBlock(const BlockPos &block_pos) const = 0;
    
    // 更新节点列表
    virtual void updateNodes(const std::vector<NodeID> &nodes) = 0;
};

// 简单哈希分片策略
class SimpleHashSharding : public ShardingStrategy {
public:
    NodeID getNodeForBlock(const BlockPos &block_pos) const override;
    void updateNodes(const std::vector<NodeID> &nodes) override;
    
private:
    mutable std::mutex m_mutex;
    std::vector<NodeID> m_nodes;
};

// 分布式计算管理器
class DistributedManager {
public:
    DistributedManager(NodeType type, const NodeID &node_id);
    ~DistributedManager();
    
    // 初始化分布式系统
    bool init(const Address &listen_addr);
    
    // 连接到主节点
    bool connectToMaster(const Address &master_addr);
    
    // 启动服务
    void start();
    
    // 停止服务
    void stop();
    
    // 提交任务
    bool submitTask(const Task &task);
    
    // 获取任务
    Task getTask(const NodeID &node_id);
    
    // 完成任务
    bool completeTask(const std::string &task_id, const std::string &result);
    
    // 更新节点状态
    void updateNodeStatus(const NodeStatus &status);
    
    // 注册任务处理函数
    void registerTaskHandler(TaskType type, std::function<void(const Task &)> handler);
    
    // 获取当前节点ID
    NodeID getNodeID() const { return m_node_id; }
    
    // 获取当前节点类型
    NodeType getNodeType() const { return m_type; }
    
private:
    NodeType m_type;
    NodeID m_node_id;
    Address m_listen_addr;
    
    std::unique_ptr<ShardingStrategy> m_sharding_strategy;
    
    mutable std::mutex m_tasks_mutex;
    std::unordered_map<std::string, Task> m_tasks;
    
    mutable std::mutex m_nodes_mutex;
    std::unordered_map<NodeID, NodeStatus> m_nodes;
    
    std::unordered_map<TaskType, std::function<void(const Task &)>> m_task_handlers;
    
    bool m_running;
    std::thread m_worker_thread;
    
    // 处理网络消息
    void handleNetworkMessages();
    
    // 心跳检查
    void heartbeatCheck();
};

// 全局分布式管理器实例
extern std::unique_ptr<DistributedManager> g_distributed_manager;
