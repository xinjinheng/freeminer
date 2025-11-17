# Freeminer 安装和使用指南

## 1. 系统要求

- Windows 10/11 (64位)
- 至少4GB RAM
- 至少10GB可用磁盘空间
- 互联网连接（用于下载依赖）

## 2. 安装编译工具

### 2.1 安装 Git

1. 访问 [Git 官网](https://git-scm.com/) 下载最新版本的 Git for Windows
2. 运行安装程序，选择默认选项即可
3. 完成后，打开命令提示符验证安装：
   ```bash
   git --version
   ```

### 2.2 安装 CMake

1. 访问 [CMake 官网](https://cmake.org/download/) 下载最新版本的 Windows x64 Installer
2. 运行安装程序，勾选 "Add CMake to system PATH"
3. 选择 "Install for all users" 或 "Install only for me"
4. 完成后，打开命令提示符验证安装：
   ```bash
   cmake --version
   ```

### 2.3 安装 Visual Studio

1. 访问 [Visual Studio 官网](https://visualstudio.microsoft.com/) 下载 Visual Studio Community 2022
2. 运行安装程序，选择 "Desktop development with C++" 工作负载
3. 确保勾选以下组件：
   - C++ core desktop features
   - MSVC v143 - VS 2022 C++ x64/x86 build tools
   - Windows 10 SDK (10.0.22000.0) 或更高版本
   - C++ CMake tools for Windows
4. 点击 "Install" 完成安装

## 3. 克隆仓库

```bash
git clone https://github.com/freeminer/freeminer.git
cd freeminer
```

## 4. 构建项目

```bash
# 创建 build 目录
mkdir build
cd build

# 配置 CMake
cmake .. -G "Visual Studio 17 2022" -A x64

# 编译项目
cmake --build . --config Release
```

## 5. 运行游戏

```bash
# 在 build 目录中
cd Release
freeminer.exe
```

## 6. 测试功能

### 6.1 测试分布式地形生成系统

1. 启动多个 Freeminer 实例
2. 在游戏中探索不同区域
3. 观察地形生成的分布情况

### 6.2 测试智能生物行为系统

1. 创建一个新的世界
2. 找到智能生物（如村民）
3. 观察生物的行为模式和策略变化

### 6.3 测试区块链系统

```bash
# 编译测试程序
cd build
cmake .. -DBUILD_TESTS=ON
cmake --build . --config Release

# 运行区块链测试
cd Release
test_blockchain.exe
```

## 7. 常见问题

### 7.1 编译失败

- 确保所有依赖都已正确安装
- 确保使用的是最新版本的 Visual Studio 和 CMake
- 尝试清理 build 目录并重新构建：
  ```bash
  rmdir /s build
  mkdir build
  cd build
  cmake .. -G "Visual Studio 17 2022" -A x64
  cmake --build . --config Release
  ```

### 7.2 游戏无法启动

- 确保安装了最新的显卡驱动
- 尝试以管理员身份运行游戏
- 检查游戏日志文件：`~/.freeminer/debug.txt`

## 8. 开发指南

### 8.1 代码结构

- `src/` - 主要源代码
  - `distributed/` - 分布式地形生成系统
  - `ai/` - 智能生物行为系统
  - `blockchain/` - 区块链系统
  - `game/` - 游戏逻辑
  - `client/` - 客户端代码
  - `server/` - 服务器代码

### 8.2 贡献代码

1. Fork 仓库
2. 创建新的分支：`git checkout -b feature/my-feature`
3. 提交代码：`git commit -m "Add my feature"`
4. 推送分支：`git push origin feature/my-feature`
5. 创建 Pull Request

## 9. 许可证

Freeminer 采用 LGPL-2.1-or-later 许可证。详情请见 COPYING.LESSER 文件。
