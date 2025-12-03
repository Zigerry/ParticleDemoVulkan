#!/bin/bash

set -e # 一旦有命令出错就退出，避免继续往下编

# 设置构建目录变量
BUILD_DIR="build"
SHADER_OUTPUT_DIR="$BUILD_DIR/shaders"
EXECUTABLE_NAME="vulkantest"

FILE=/usr/include/vulkan/vulkan.h
if [ -f "$FILE" ]; then
    VULKAN_INCLUDE=/usr/include/vulkan/
else
    echo "Error: vulkan not found at /usr/include/vulkan/vulkan.h"
    exit 1
fi

includes="-Iincludes -I$VULKAN_INCLUDE"
defines="-DDEBUG -DVK_USE_PLATFORM_XLIB_KHR"
links="-lX11 -lvulkan -lglfw"
flags="-std=c++17 -g"

echo "Compiling shaders..."

# 确保构建目录存在
mkdir -p "$SHADER_OUTPUT_DIR"

# 遍历 ./assets/shaders/ 下的所有文件，跳过已经是 .spv 的
for src in ./assets/shaders/*; do
    # 不是普通文件就跳过（比如目录）
    [ -f "$src" ] || continue

    ext="${src##*.}"
    if [ "$ext" = "spv" ]; then
        # 已经是编译好的 SPIR-V，跳过
        continue
    fi

    # 输出到 SHADER_OUTPUT_DIR 目录
    base_name="$(basename "$src")"
    out="$SHADER_OUTPUT_DIR/${base_name%.*}.spv"
    echo "  $src -> $out"
    ./bin/glslangValidator -V -g "$src" -o "$out"
done

echo "Building project..."
g++ $flags ./src/main.cpp ./src/ComputeShaderApplication.cpp -o "$BUILD_DIR/$EXECUTABLE_NAME" $includes $defines $links

echo "Build completed successfully!"
echo "===================================="
echo "Target files generated in: $BUILD_DIR"
echo ""
echo "Executable: $BUILD_DIR/$EXECUTABLE_NAME"
echo "Shader files: $SHADER_OUTPUT_DIR"
echo ""
echo "To run the application:"
echo "  ./$BUILD_DIR/$EXECUTABLE_NAME"
echo "  or"
echo "  cd $BUILD_DIR && ./$EXECUTABLE_NAME"
echo "===================================="
