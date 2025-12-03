#pragma once

// 包含必要的头文件
#include <vector>
#include <vulkan/vulkan.h>

// 全局常量定义
const uint32_t HEIGHT = 900;
const uint32_t WIDTH  = 1600;
const uint32_t PARTICLE_COUNT = 1024;

// 验证层定义
const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

// 设备扩展定义
const std::vector<const char*> deviceExtensions = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};

// 调试模式开关
#ifdef NDEBUG
const bool enableValidationLayers = false;
#else
const bool enableValidationLayers = true;
#endif
