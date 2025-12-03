# Vulkan Compute Shader Demo

这是一个基于Vulkan的计算着色器演示项目，实现了一个完整的粒子系统，展示了如何使用Vulkan API实现计算着色器、图形渲染和GBuffer渲染管线。项目包含完整的Vulkan渲染流程，适合初学者学习Vulkan编程。

**跨平台支持**：项目使用纯C++17编写，无平台特定代码，支持Windows、Linux和macOS平台。

## 测试状态

- ✅ **Linux**：已成功测试，能够正常构建和运行
- ⏳ **Windows**：理论上支持，代码已适配Windows，但尚未实际测试
- ⏳ **macOS**：理论上支持，代码已适配macOS，但尚未实际测试

欢迎其他平台的用户尝试构建和运行，并反馈测试结果！

## 项目结构

```
project/
├── assets/            # 资源目录
│   └── shaders/       # 着色器源代码
│       ├── comp_shader.comp      # 计算着色器（粒子更新）
│       ├── frag_gbuffer.frag     # GBuffer片段着色器
│       ├── frag_present.frag     # 呈现片段着色器
│       ├── geom_shader.geom      # 几何着色器（粒子渲染）
│       └── vert_shader.vert      # 顶点着色器
├── bin/               # 构建工具
├── build/             # 构建输出目录
│   ├── shaders/       # 编译后的SPIR-V文件
│   └── vulkantest     # 可执行文件
├── includes/          # 头文件
│   ├── ComputeShaderApplication.h # 主应用类
│   ├── setting.h      # 配置参数
│   └── VulkanStructs.h # Vulkan辅助结构体
├── src/               # C++源代码
│   ├── ComputeShaderApplication.cpp # 主应用实现
│   └── main.cpp       # 程序入口
├── build.sh           # 构建脚本
├── CMakeLists.txt     # CMake配置
└── README.md          # 项目说明
```

## 构建方式

### 方式1：使用 CMake

#### Linux/macOS
```bash
# 1. 创建构建目录
mkdir -p build
cd build

# 2. 运行CMake生成Makefile
cmake ..

# 3. 编译项目
make
```

#### Windows（使用Visual Studio）
```bash
# 1. 创建构建目录
mkdir -p build
cd build

# 2. 运行CMake生成Visual Studio项目
cmake .. -G "Visual Studio 17 2022" -A x64

# 3. 打开生成的解决方案并编译
start vulkantest.sln
```

#### Windows（使用MinGW-w64）
```bash
# 1. 创建构建目录
mkdir -p build
cd build

# 2. 运行CMake生成Makefile
cmake .. -G "MinGW Makefiles"

# 3. 编译项目
mingw32-make
```

### 方式2：使用 build.sh（仅Linux, 推荐新手）

```bash
# 1. 给脚本添加执行权限（首次使用）
chmod +x ./build.sh

# 2. 运行构建脚本
./build.sh
```

## 运行方式

```bash
# 方式1：从项目根目录运行
./build/vulkantest

# 方式2：从build目录运行
cd build && ./vulkantest
```

## 功能说明

### 核心功能

- ✅ **粒子系统**：实现了基于计算着色器的粒子系统，支持大量粒子的实时更新和渲染
- ✅ **计算着色器**：使用计算着色器进行粒子位置和速度的更新
- ✅ **图形渲染**：使用几何着色器将粒子渲染为四边形
- ✅ **GBuffer渲染**：实现了双附件GBuffer（颜色+速度）渲染管线
- ✅ **双缓冲机制**：支持双缓冲渲染，提高性能和稳定性
- ✅ **现代C++**：使用C++17特性，代码结构清晰，易于维护

### Vulkan特性

- ✅ **完整的Vulkan初始化流程**：包括实例创建、物理设备选择、逻辑设备创建等
- ✅ **调试工具**：集成了Vulkan调试信使，便于开发和调试
- ✅ **描述符集管理**：实现了计算着色器和图形着色器的描述符集
- ✅ **命令缓冲管理**：分离了GBuffer、呈现和计算的命令缓冲
- ✅ **同步机制**：使用信号量和围栏确保正确的执行顺序
- ✅ **资源管理**：包括缓冲区、图像、采样器等资源的创建和管理

## 依赖项

- **Vulkan SDK**：用于Vulkan API支持
- **GLFW**：用于窗口创建和输入处理
- **GLM**：用于数学计算
- **glslangValidator**：用于编译着色器

## 系统要求

- 支持Vulkan的操作系统：Windows 10/11、Linux、macOS
- 支持Vulkan的GPU
- 编译器：
  - Windows: Visual Studio 2017+ 或 MinGW-w64
  - Linux: GCC 7.1+ 或 Clang 5.0+
  - macOS: Clang 5.0+

## 许可证

MIT License
