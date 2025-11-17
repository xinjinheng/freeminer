// Freeminer
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "deep_ai.h"
#include "util/serialize.h"
#include "log.h"
#include "filesys.h"

#include <cmath>
#include <fstream>
#include <sstream>
#include <algorithm>

// Tensor implementation
Tensor::Tensor(const std::vector<size_t> &shape_) : shape(shape_) {
    size_t size = 1;
    for (size_t dim : shape) {
        size *= dim;
    }
    data.resize(size, 0.0f);
}

size_t Tensor::getSize() const {
    return data.size();
}

size_t Tensor::getNumDims() const {
    return shape.size();
}

float &Tensor::operator[](size_t index) {
    return data[index];
}

const float &Tensor::operator[](size_t index) const {
    return data[index];
}

// DenseLayer implementation
DenseLayer::DenseLayer(size_t input_size, size_t output_size, ActivationType activation)
    : m_input_size(input_size), m_output_size(output_size), m_activation(activation) {
    // 初始化权重和偏置（随机初始化）
    m_weights = Tensor({input_size, output_size});
    m_biases = Tensor({output_size});
    
    // 使用 Xavier初始化
    std::random_device rd;
    std::mt19937 gen(rd());
    std::normal_distribution<float> dist(0.0f, std::sqrt(2.0f / (input_size + output_size)));
    
    for (size_t i = 0; i < m_weights.getSize(); ++i) {
        m_weights[i] = dist(gen);
    }
    
    for (size_t i = 0; i < m_biases.getSize(); ++i) {
        m_biases[i] = dist(gen);
    }
}

Tensor DenseLayer::forward(const Tensor &input) {
    if (input.getSize() != m_input_size) {
        errorstream << "DenseLayer::forward: Input size mismatch!" << std::endl;
        return Tensor();
    }
    
    Tensor output({m_output_size});
    
    // 矩阵乘法：output = input * weights + biases
    for (size_t i = 0; i < m_output_size; ++i) {
        float sum = 0.0f;
        for (size_t j = 0; j < m_input_size; ++j) {
            sum += input[j] * m_weights[j * m_output_size + i];
        }
        output[i] = sum + m_biases[i];
    }
    
    // 应用激活函数
    ActivationLayer activation_layer(m_activation);
    return activation_layer.forward(output);
}

// ActivationLayer implementation
ActivationLayer::ActivationLayer(ActivationType activation) : m_activation(activation) {}

float ActivationLayer::activate(float x) const {
    switch (m_activation) {
        case ActivationType::RELU:
            return std::max(0.0f, x);
        case ActivationType::SIGMOID:
            return 1.0f / (1.0f + std::exp(-x));
        case ActivationType::TANH:
            return std::tanh(x);
        case ActivationType::SOFTMAX:
            // Softmax通常在输出层单独处理
            return x;
        default:
            return x;
    }
}

Tensor ActivationLayer::forward(const Tensor &input) {
    Tensor output(input.shape);
    
    for (size_t i = 0; i < input.getSize(); ++i) {
        output[i] = activate(input[i]);
    }
    
    // 处理Softmax
    if (m_activation == ActivationType::SOFTMAX) {
        float max_val = *std::max_element(input.data.begin(), input.data.end());
        float sum = 0.0f;
        
        for (size_t i = 0; i < input.getSize(); ++i) {
            sum += std::exp(input[i] - max_val);
        }
        
        float inv_sum = 1.0f / sum;
        for (size_t i = 0; i < output.getSize(); ++i) {
            output[i] = std::exp(input[i] - max_val) * inv_sum;
        }
    }
    
    return output;
}

// NeuralNetwork implementation
NeuralNetwork::NeuralNetwork() {}

NeuralNetwork::~NeuralNetwork() {}

void NeuralNetwork::addLayer(std::shared_ptr<NeuralLayer> layer) {
    m_layers.push_back(layer);
}

Tensor NeuralNetwork::forward(const Tensor &input) {
    Tensor current = input;
    
    for (const auto &layer : m_layers) {
        current = layer->forward(current);
    }
    
    return current;
}

bool NeuralNetwork::loadWeights(const std::string &path) {
    // TODO: 实现模型权重加载
    return true;
}

bool NeuralNetwork::saveWeights(const std::string &path) {
    // TODO: 实现模型权重保存
    return true;
}

size_t NeuralNetwork::getLayerCount() const {
    return m_layers.size();
}

// CreatureAI implementation
CreatureAI::CreatureAI(const std::string &species, const std::string &model_path)
    : m_species(species), m_model_path(model_path), m_current_strategy("explore") {
    m_brain = std::make_unique<NeuralNetwork>();
}

CreatureAI::~CreatureAI() {}

bool CreatureAI::init() {
    // 加载预训练模型
    if (!m_brain->loadWeights(m_model_path)) {
        errorstream << "CreatureAI::init: Failed to load model weights: " << m_model_path << std::endl;
        return false;
    }
    
    infostream << "CreatureAI::init: Loaded model for species: " << m_species << std::endl;
    return true;
}

Action CreatureAI::update(const CreatureState &state, const std::vector<Perception> &perceptions) {
    // 将感知转换为神经网络输入
    Tensor input = processPerceptions(perceptions);
    
    // 神经网络前向传播
    Tensor output = m_brain->forward(input);
    
    // 将输出转换为行动
    Action action = processOutput(output);
    
    // 更新策略
    updateStrategy(state);
    
    return action;
}

std::string CreatureAI::getCurrentStrategy() const {
    return m_current_strategy;
}

void CreatureAI::learn(float reward, const Action &last_action, const CreatureState &new_state) {
    // 简单的强化学习实现 - Q学习
    // TODO: 实现更复杂的强化学习算法
    
    // 这里只是一个简单的示例，实际实现需要更复杂的神经网络训练逻辑
    float learning_rate = 0.1f;
    float discount_factor = 0.9f;
    
    // 计算Q值的更新
    // Q(s,a) = Q(s,a) + α * [r + γ * max_a' Q(s',a') - Q(s,a)]
    
    // 注意：这个实现非常简化，需要根据实际情况扩展
    // 实际实现需要保存Q表或使用神经网络来近似Q值
}

Tensor CreatureAI::processPerceptions(const std::vector<Perception> &perceptions) {
    // 简单实现：将所有感知数据拼接成一个向量
    std::vector<float> input_data;
    
    for (const auto &perception : perceptions) {
        for (float value : perception.data.data) {
            input_data.push_back(value);
        }
    }
    
    return Tensor({input_data.size()});
}

Action CreatureAI::processOutput(const Tensor &output) {
    // 简单实现：选择概率最大的行动
    if (output.getSize() == 0) {
        return Action{ActionType::REST, 0.0f, 0.0f};
    }
    
    size_t max_index = 0;
    float max_value = output[0];
    
    for (size_t i = 1; i < output.getSize(); ++i) {
        if (output[i] > max_value) {
            max_value = output[i];
            max_index = i;
        }
    }
    
    ActionType action_type = static_cast<ActionType>(max_index);
    return Action{action_type, max_value, max_value};
}

float CreatureAI::calculateReward(const CreatureState &old_state, const CreatureState &new_state) {
    // TODO: 实现奖励函数
    return 0.0f;
}

void CreatureAI::updateStrategy(const CreatureState &state) {
    // 简单的策略切换逻辑
    if (state.hunger > 0.8f) {
        m_current_strategy = "seek_food";
    } else if (state.health < 0.3f) {
        m_current_strategy = "flee";
    } else if (state.energy < 0.2f) {
        m_current_strategy = "rest";
    } else {
        m_current_strategy = "explore";
    }
}

// AIManager implementation
AIManager &AIManager::getInstance() {
    static AIManager instance;
    return instance;
}

void AIManager::registerCreatureAI(const std::string &species, const std::string &model_path) {
    m_ai_registry[species] = model_path;
}

std::shared_ptr<CreatureAI> AIManager::createCreatureAI(const std::string &species) {
    auto it = m_ai_registry.find(species);
    if (it == m_ai_registry.end()) {
        errorstream << "AIManager::createCreatureAI: Unknown species: " << species << std::endl;
        return nullptr;
    }
    
    auto ai = std::make_shared<CreatureAI>(species, it->second);
    if (!ai->init()) {
        errorstream << "AIManager::createCreatureAI: Failed to initialize AI for species: " << species << std::endl;
        return nullptr;
    }
    
    return ai;
}

bool AIManager::loadAllModels() {
    // TODO: 实现加载所有模型的逻辑
    return true;
}
