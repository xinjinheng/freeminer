// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <vector>
#include <unordered_map>
#include <memory>
#include <string>
#include <functional>

#include "irr_v3d.h"
#include "util/string.h"

// 神经网络层类型
enum class LayerType {
    DENSE,          // 全连接层
    CONV2D,         // 2D卷积层
    POOL2D,         // 2D池化层
    LSTM,           // LSTM层
    ACTIVATION      // 激活函数层
};

// 激活函数类型
enum class ActivationType {
    RELU,           // ReLU激活函数
    SIGMOID,        // Sigmoid激活函数
    TANH,           // Tanh激活函数
    SOFTMAX         // Softmax激活函数
};

// 神经网络张量结构
struct Tensor {
    std::vector<size_t> shape;
    std::vector<float> data;
    
    Tensor() = default;
    Tensor(const std::vector<size_t> &shape_);
    
    size_t getSize() const;
    size_t getNumDims() const;
    float &operator[](size_t index);
    const float &operator[](size_t index) const;
};

// 神经网络层基类
class NeuralLayer {
public:
    virtual ~NeuralLayer() = default;
    virtual Tensor forward(const Tensor &input) = 0;
    virtual LayerType getType() const = 0;
    virtual std::string getName() const = 0;
};

// 全连接层
class DenseLayer : public NeuralLayer {
public:
    DenseLayer(size_t input_size, size_t output_size, ActivationType activation);
    
    Tensor forward(const Tensor &input) override;
    LayerType getType() const override { return LayerType::DENSE; }
    std::string getName() const override { return "Dense"; }
    
private:
    size_t m_input_size;
    size_t m_output_size;
    ActivationType m_activation;
    
    Tensor m_weights;
    Tensor m_biases;
};

// 激活函数层
class ActivationLayer : public NeuralLayer {
public:
    ActivationLayer(ActivationType activation);
    
    Tensor forward(const Tensor &input) override;
    LayerType getType() const override { return LayerType::ACTIVATION; }
    std::string getName() const override { return "Activation"; }
    
private:
    ActivationType m_activation;
    
    float activate(float x) const;
};

// 神经网络模型
class NeuralNetwork {
public:
    NeuralNetwork();
    ~NeuralNetwork();
    
    // 添加层
    void addLayer(std::shared_ptr<NeuralLayer> layer);
    
    // 前向传播
    Tensor forward(const Tensor &input);
    
    // 加载模型权重
    bool loadWeights(const std::string &path);
    
    // 保存模型权重
    bool saveWeights(const std::string &path);
    
    // 获取网络层数量
    size_t getLayerCount() const;
    
private:
    std::vector<std::shared_ptr<NeuralLayer>> m_layers;
};

// 生物感知输入类型
enum class PerceptionType {
    VISION,         // 视觉感知
    AUDITION,       // 听觉感知
    SMELL,          // 嗅觉感知
    TOUCH,          // 触觉感知
    BALANCE,        // 平衡感知
    PROPRIOCEPTION  // 本体感知
};

// 生物感知信息
struct Perception {
    PerceptionType type;
    Tensor data;
    std::string description;
};

// 生物行动类型
enum class ActionType {
    MOVE_FORWARD,   // 向前移动
    MOVE_BACKWARD,  // 向后移动
    TURN_LEFT,      // 向左转
    TURN_RIGHT,     // 向右转
    JUMP,           // 跳跃
    ATTACK,         // 攻击
    COLLECT,        // 采集
    BUILD,          // 建造
    REST,           // 休息
    COMMUNICATE     // 交流
};

// 生物行动
struct Action {
    ActionType type;
    float value;    // 行动强度或参数
    float confidence;// 行动置信度
};

// 生物状态
struct CreatureState {
    v3f position;
    v3f velocity;
    v3f rotation;
    float health;
    float energy;
    float hunger;
    float thirst;
    float age;
    std::string species;
    
    // 环境状态
    std::unordered_map<std::string, float> environment;
};

// 智能生物控制器
class CreatureAI {
public:
    CreatureAI(const std::string &species, const std::string &model_path);
    ~CreatureAI();
    
    // 初始化AI
    bool init();
    
    // 更新AI状态
    Action update(const CreatureState &state, const std::vector<Perception> &perceptions);
    
    // 获取当前策略
    std::string getCurrentStrategy() const;
    
    // 学习（强化学习）
    void learn(float reward, const Action &last_action, const CreatureState &new_state);
    
private:
    std::string m_species;
    std::string m_model_path;
    
    std::unique_ptr<NeuralNetwork> m_brain;
    
    CreatureState m_last_state;
    Action m_last_action;
    
    std::string m_current_strategy;
    
    // 将感知转换为神经网络输入
    Tensor processPerceptions(const std::vector<Perception> &perceptions);
    
    // 将神经网络输出转换为行动
    Action processOutput(const Tensor &output);
    
    // 计算奖励
    float calculateReward(const CreatureState &old_state, const CreatureState &new_state);
};

// AI管理器
class AIManager {
public:
    static AIManager &getInstance();
    
    // 注册生物AI
    void registerCreatureAI(const std::string &species, const std::string &model_path);
    
    // 创建生物AI实例
    std::shared_ptr<CreatureAI> createCreatureAI(const std::string &species);
    
    // 加载所有AI模型
    bool loadAllModels();
    
private:
    AIManager() = default;
    ~AIManager() = default;
    AIManager(const AIManager &) = delete;
    AIManager &operator=(const AIManager &) = delete;
    
    std::unordered_map<std::string, std::string> m_ai_registry;
    std::unordered_map<std::string, std::shared_ptr<NeuralNetwork>> m_model_cache;
};
