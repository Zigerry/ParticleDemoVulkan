#include "ComputeShaderApplication.h"
#include "setting.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <optional>

// ======================
// 原来的两个 free 函数
// ======================

VkResult CreateDebugUtilsMessengerEXT(
    VkInstance instance,
    const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
    const VkAllocationCallbacks* pAllocator,
    VkDebugUtilsMessengerEXT* pDebugMessenger) {

    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT");

    if (func != nullptr) {
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    } else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

void DestroyDebugUtilsMessengerEXT(
    VkInstance instance,
    VkDebugUtilsMessengerEXT debugMessenger,
    const VkAllocationCallbacks* pAllocator) {

    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)
        vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT");

    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
    }
}

// ======================
// Particle 静态函数实现
// ======================

VkVertexInputBindingDescription Particle::getBindingDescription() {
    VkVertexInputBindingDescription bindingDescription{};
    bindingDescription.binding   = 0;
    bindingDescription.stride    = sizeof(Particle);
    bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
    return bindingDescription;
}

std::array<VkVertexInputAttributeDescription, 3>
Particle::getAttributeDescriptions() {
    std::array<VkVertexInputAttributeDescription, 3> attributeDescriptions{};

    // position
    attributeDescriptions[0].binding  = 0;
    attributeDescriptions[0].location = 0;
    attributeDescriptions[0].format   = VK_FORMAT_R32G32_SFLOAT;
    attributeDescriptions[0].offset   = offsetof(Particle, position);

    // velocity
    attributeDescriptions[1].binding  = 0;
    attributeDescriptions[1].location = 1;
    attributeDescriptions[1].format   = VK_FORMAT_R32G32_SFLOAT;
    attributeDescriptions[1].offset   = offsetof(Particle, velocity);

    // color
    attributeDescriptions[2].binding  = 0;
    attributeDescriptions[2].location = 2;
    attributeDescriptions[2].format   = VK_FORMAT_R32G32B32A32_SFLOAT;
    attributeDescriptions[2].offset   = offsetof(Particle, color);

    return attributeDescriptions;
}

// ======================
// ComputeShaderApplication 成员函数实现
// ======================

// ---- run() ----
void ComputeShaderApplication::run() {
    initWindow();
    initVulkan();
    mainLoop();
    cleanup();
}

// ---- 窗口 & 回调 ----
void ComputeShaderApplication::initWindow() {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

    window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan", nullptr, nullptr);
    glfwSetWindowUserPointer(window, this);
    glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);

    lastTime = glfwGetTime();
}

void ComputeShaderApplication::framebufferResizeCallback(
    GLFWwindow* window, int width, int height) {

    auto app = reinterpret_cast<ComputeShaderApplication*>(
        glfwGetWindowUserPointer(window));
    app->framebufferResized = true;
}


void ComputeShaderApplication::initVulkan() {
    createInstance();
    setupDebugMessenger();
    createSurface();
    pickPhysicalDevice();
    createLogicalDevice();
    createSwapChain();
    createImageViews();
    createRenderPass();
    createPresentRenderPass();
    createComputeDescriptorSetLayout();
    createGraphicsDescriptorSetLayout();
    createGraphicsPipeline();
    createComputePipeline();
    createGBuffers();
    createFramebuffers();
    createCommandPool();
    createShaderStorageBuffers();
    createUniformBuffers();
    createDescriptorPool();
    createGraphicsDescriptorSets();
    createComputeDescriptorSets();
    createCommandBuffers();
    createPresentCommandBuffers();
    createComputeCommandBuffers();
    createSyncObjects();
}

// ---- 主循环 ----
void ComputeShaderApplication::mainLoop() {
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double currentTime = glfwGetTime();
        lastFrameTime = static_cast<float>((currentTime - lastTime) * 1000.0);
        lastTime = currentTime;

        drawFrame();
    }

    vkDeviceWaitIdle(device);
}

void ComputeShaderApplication::cleanupSwapChain() {
    // 1. 先销毁帧缓冲区（依赖于图像视图）
    for (auto framebuffer : presentFramebuffers) {
      vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    presentFramebuffers.clear();

    for (auto framebuffer : swapChainFramebuffers) {
      vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    swapChainFramebuffers.clear();

    // 2. 销毁GBuffer资源（按正确顺序：先视图，再图像，最后内存）
    for (size_t i = 0; i < gBufferImageViews.size(); i++) {
      if (gBufferImageViews[i] != VK_NULL_HANDLE) {
        vkDestroyImageView(device, gBufferImageViews[i], nullptr);
        gBufferImageViews[i] = VK_NULL_HANDLE;
      }
    }
    
    for (size_t i = 0; i < gBufferImages.size(); i++) {
      if (gBufferImages[i] != VK_NULL_HANDLE) {
        vkDestroyImage(device, gBufferImages[i], nullptr);
        gBufferImages[i] = VK_NULL_HANDLE;
      }
    }
    
    for (size_t i = 0; i < gBufferMemory.size(); i++) {
      if (gBufferMemory[i] != VK_NULL_HANDLE) {
        vkFreeMemory(device, gBufferMemory[i], nullptr);
        gBufferMemory[i] = VK_NULL_HANDLE;
      }
    }

    // 3. 销毁交换链图像视图
    for (auto imageView : swapChainImageViews) {
      vkDestroyImageView(device, imageView, nullptr);
    }
    swapChainImageViews.clear();

    // 4. 最后销毁交换链
    vkDestroySwapchainKHR(device, swapChain, nullptr);
}



  // 清理所有Vulkan资源
  void ComputeShaderApplication::cleanup() {
    // 先清理交换链相关资源
    cleanupSwapChain();

    // 销毁同步原语（信号量和围栏）
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vkDestroySemaphore(device, presentFinishedSemaphores[i], nullptr);
      vkDestroySemaphore(device, computeFinishedSemaphores[i], nullptr);
      vkDestroySemaphore(device, renderFinishedSemaphores[i], nullptr);
      vkDestroySemaphore(device, imageAvailableSemaphores[i], nullptr);
      vkDestroyFence(device, computeInFlightFences[i], nullptr);
      vkDestroyFence(device, inFlightFences[i], nullptr);
    }

    // 1) 先销毁使用 pipelineLayout 的 pipeline
    vkDestroyPipeline(device, computePipeline, nullptr);
    vkDestroyPipeline(device, presentPipeline, nullptr);
    vkDestroyPipeline(device, gBufferPipeline, nullptr);

    // 2) 再销毁 pipelineLayout（管线销毁后）
    vkDestroyPipelineLayout(device, computePipelineLayout, nullptr);
    vkDestroyPipelineLayout(device, pipelineLayout, nullptr);

    // 3) 再销毁 descriptorPool（其中的 descriptor sets 全部被释放）
    vkDestroyDescriptorPool(device, descriptorPool, nullptr);

    // 4) 最后销毁 descriptorSetLayout（描述符池销毁后）
    vkDestroyDescriptorSetLayout(device, computeDescriptorSetLayout, nullptr);
    vkDestroyDescriptorSetLayout(device, graphicsDescriptorSetLayout, nullptr);

    // 5) 销毁 renderPass（通常在 pipeline 之后）
    vkDestroyRenderPass(device, presentRenderPass, nullptr);
    vkDestroyRenderPass(device, renderPass, nullptr);

    // 销毁统一缓冲区（先解除内存映射，再销毁缓冲区，最后释放内存）
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vkUnmapMemory(device, uniformBuffersMemory[i]);
      vkDestroyBuffer(device, uniformBuffers[i], nullptr);
      vkFreeMemory(device, uniformBuffersMemory[i], nullptr);
    }

    // 销毁着色器存储缓冲区（粒子数据）
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      vkDestroyBuffer(device, shaderStorageBuffers[i], nullptr);
      vkFreeMemory(device, shaderStorageBuffersMemory[i], nullptr);
    }

    // 销毁其他资源
    vkDestroyCommandPool(device, commandPool, nullptr);
    vkDestroySampler(device, sampler, nullptr);



    // 最后销毁设备和实例
    vkDestroyDevice(device, nullptr);

    if (enableValidationLayers) {
      DestroyDebugUtilsMessengerEXT(instance, debugMessenger, nullptr);
    }

    vkDestroySurfaceKHR(instance, surface, nullptr);
    vkDestroyInstance(instance, nullptr);

    glfwDestroyWindow(window);
    glfwTerminate();
  }

  // 重建交换链和相关资源（窗口大小变化时调用）
  void ComputeShaderApplication::recreateSwapChain() {
    // 获取新的窗口大小
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    
    // 处理最小化窗口的情况，等待窗口恢复大小
    while (width == 0 || height == 0) {
      glfwGetFramebufferSize(window, &width, &height);
      glfwWaitEvents(); // 等待窗口事件
    }

    // 等待设备空闲，确保所有正在进行的操作完成
    vkDeviceWaitIdle(device);

    // 清理旧的交换链资源
    cleanupSwapChain();

    // 重新创建交换链及相关资源
    createSwapChain();          // 创建新的交换链
    createImageViews();         // 创建新的图像视图
    createGBuffers();           // 重新创建GBuffer以匹配新的交换链尺寸
    createFramebuffers();       // 创建新的帧缓冲区
    
    // 重新创建所有命令缓冲区（因为交换链图像数量可能改变）
    createCommandBuffers();       // 重建GBuffer渲染命令缓冲
    createPresentCommandBuffers(); // 重建呈现渲染命令缓冲
    createComputeCommandBuffers(); // 重建计算命令缓冲
    
    // 更新compute descriptor中的imageView引用，使用新创建的GBuffer imageView
    // 双缓冲模式，为每个帧更新对应的GBuffer
    for (int frame = 0; frame < MAX_FRAMES_IN_FLIGHT; frame++) {
      
      // 计算当前帧索引，实现双缓冲交替
      uint32_t currentFrameIndex = frame;
      uint32_t prevFrameIndex = (frame - 1 + MAX_FRAMES_IN_FLIGHT) % MAX_FRAMES_IN_FLIGHT;
      
      // 使用上一帧槽位的 GBuffer 作为当前帧 compute 的输入（temporal 双缓冲）
      VkDescriptorImageInfo colorImageInfo{};
      colorImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      colorImageInfo.imageView = gBufferImageViews[prevFrameIndex * 2];
      colorImageInfo.sampler = sampler;

      VkDescriptorImageInfo velocityImageInfo{};
      velocityImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      velocityImageInfo.imageView = gBufferImageViews[prevFrameIndex * 2 + 1];
      velocityImageInfo.sampler = sampler;

      std::array<VkWriteDescriptorSet, 2> descriptorWrites{};

      // 颜色纹理绑定更新
      descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      descriptorWrites[0].dstSet = computeDescriptorSets[currentFrameIndex];
      descriptorWrites[0].dstBinding = 1;
      descriptorWrites[0].dstArrayElement = 0;
      descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
      descriptorWrites[0].descriptorCount = 1;
      descriptorWrites[0].pImageInfo = &colorImageInfo;

      // 速度纹理绑定更新
      descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      descriptorWrites[1].dstSet = computeDescriptorSets[currentFrameIndex];
      descriptorWrites[1].dstBinding = 2;
      descriptorWrites[1].dstArrayElement = 0;
      descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
      descriptorWrites[1].descriptorCount = 1;
      descriptorWrites[1].pImageInfo = &velocityImageInfo;

      vkUpdateDescriptorSets(device, 2, descriptorWrites.data(), 0, nullptr);
    }
  }

  // 创建Vulkan实例
  void ComputeShaderApplication::createInstance() {
    // 检查是否支持请求的验证层
    if (enableValidationLayers && !checkValidationLayerSupport()) {
      throw std::runtime_error(
          "validation layers requested, but not available!");
    }

    // 配置应用程序信息
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "Hello, Particle System";  // 应用名称
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0); // 应用版本
    appInfo.pEngineName = "No Engine";  // 引擎名称
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);  // 引擎版本
    appInfo.apiVersion = VK_API_VERSION_1_0;  // 使用的Vulkan API版本

    // 配置实例创建信息
    VkInstanceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    createInfo.pApplicationInfo = &appInfo;

    // 获取并设置所需的扩展
    auto extensions = getRequiredExtensions();
    createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    createInfo.ppEnabledExtensionNames = extensions.data();

    // 配置调试消息回调（如果启用了验证层）
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
    if (enableValidationLayers) {
      // 启用验证层
      createInfo.enabledLayerCount =
          static_cast<uint32_t>(validationLayers.size());
      createInfo.ppEnabledLayerNames = validationLayers.data();

      // 设置调试消息回调信息
      populateDebugMessengerCreateInfo(debugCreateInfo);
      createInfo.pNext = (VkDebugUtilsMessengerCreateInfoEXT *)&debugCreateInfo;
    } else {
      createInfo.enabledLayerCount = 0;  // 禁用验证层
      createInfo.pNext = nullptr;
    }

    // 创建Vulkan实例
    if (vkCreateInstance(&createInfo, nullptr, &instance) != VK_SUCCESS) {
      throw std::runtime_error("failed to create instance!");
    }
  }

  // 配置调试消息回调的创建信息
  void ComputeShaderApplication::populateDebugMessengerCreateInfo(
      VkDebugUtilsMessengerCreateInfoEXT &createInfo) {
    createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    
    // 设置消息严重性级别 - 捕获详细信息、警告和错误
    createInfo.messageSeverity =
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |  // 详细信息
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |  // 警告
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;     // 错误
    
    // 设置消息类型 - 捕获一般信息、验证错误和性能警告
    createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                             VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    
    // 设置用户回调函数，用于处理接收到的消息
    createInfo.pfnUserCallback = debugCallback;
  }

  // 设置调试消息回调
  void ComputeShaderApplication::setupDebugMessenger() {
    // 如果未启用验证层，则跳过设置
    if (!enableValidationLayers)
      return;

    // 创建调试消息回调配置
    VkDebugUtilsMessengerCreateInfoEXT createInfo;
    populateDebugMessengerCreateInfo(createInfo);

    // 创建调试消息回调
    if (CreateDebugUtilsMessengerEXT(instance, &createInfo, nullptr,
                                     &debugMessenger) != VK_SUCCESS) {
      throw std::runtime_error("failed to set up debug messenger!");
    }
  }

  // 创建窗口表面（用于在窗口中呈现图像）
  void ComputeShaderApplication::createSurface() {
    // 使用GLFW辅助函数创建Vulkan表面
    if (glfwCreateWindowSurface(instance, window, nullptr, &surface) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create window surface!");
    }
  }

  // 选择合适的物理设备
  void ComputeShaderApplication::pickPhysicalDevice() {
    // 获取系统中支持Vulkan的物理设备数量
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);

    // 检查是否有可用的GPU
    if (deviceCount == 0) {
      throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }

    // 获取所有支持Vulkan的物理设备
    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    // 遍历所有设备，选择第一个适合的设备
    for (const auto &device : devices) {
      if (isDeviceSuitable(device)) {
        physicalDevice = device;
        break;
      }
    }

    if (physicalDevice == VK_NULL_HANDLE) {
      throw std::runtime_error("failed to find a suitable GPU!");
    }
  }

  // 创建逻辑设备
  void ComputeShaderApplication::createLogicalDevice() {
    // 查找物理设备上的队列族
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);

    // 准备队列创建信息，使用set确保队列族索引唯一
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    std::set<uint32_t> uniqueQueueFamilies = {
        indices.graphicsAndComputeFamily.value(),  // 图形和计算队列族
        indices.presentFamily.value()              // 呈现队列族
    };

    // 设置队列优先级（0.0f到1.0f之间，1.0f为最高优先级）
    float queuePriority = 1.0f;
    for (uint32_t queueFamily : uniqueQueueFamilies) {
      VkDeviceQueueCreateInfo queueCreateInfo{};
      queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
      queueCreateInfo.queueFamilyIndex = queueFamily;  // 队列族索引
      queueCreateInfo.queueCount = 1;                 // 每个队列族创建一个队列
      queueCreateInfo.pQueuePriorities = &queuePriority;  // 队列优先级
      queueCreateInfos.push_back(queueCreateInfo);
    }

    // 启用设备功能
    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures.geometryShader = VK_TRUE; // 启用几何着色器（粒子系统需要）

    // 配置逻辑设备创建信息
    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;

    // 设置队列创建信息
    createInfo.queueCreateInfoCount =
        static_cast<uint32_t>(queueCreateInfos.size());
    createInfo.pQueueCreateInfos = queueCreateInfos.data();

    // 设置启用的设备功能
    createInfo.pEnabledFeatures = &deviceFeatures;

    // 设置设备扩展
    createInfo.enabledExtensionCount =
        static_cast<uint32_t>(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    // 设置验证层（仅在调试模式下）
    if (enableValidationLayers) {
      createInfo.enabledLayerCount =
          static_cast<uint32_t>(validationLayers.size());
      createInfo.ppEnabledLayerNames = validationLayers.data();
    } else {
      createInfo.enabledLayerCount = 0;
    }

    // 创建逻辑设备
    if (vkCreateDevice(physicalDevice, &createInfo, nullptr, &device) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create logical device!");
    }

    // 获取队列句柄
    // 注意：图形和计算使用同一个队列族
    vkGetDeviceQueue(device, indices.graphicsAndComputeFamily.value(), 0,
                     &graphicsQueue);  // 获取图形队列
    vkGetDeviceQueue(device, indices.graphicsAndComputeFamily.value(), 0,
                     &computeQueue);   // 获取计算队列
    vkGetDeviceQueue(device, indices.presentFamily.value(), 0, &presentQueue); // 获取呈现队列
  }

  // 创建交换链
  void ComputeShaderApplication::createSwapChain() {
    // 查询物理设备对交换链的支持情况
    SwapChainSupportDetails swapChainSupport =
        querySwapChainSupport(physicalDevice);

    // 选择合适的表面格式（颜色格式和颜色空间）
    VkSurfaceFormatKHR surfaceFormat =
        chooseSwapSurfaceFormat(swapChainSupport.formats);
    // 选择合适的呈现模式（如FIFO、MAILBOX等）
    VkPresentModeKHR presentMode =
        chooseSwapPresentMode(swapChainSupport.presentModes);
    // 选择合适的交换链图像尺寸
    VkExtent2D extent = chooseSwapExtent(swapChainSupport.capabilities);

    // 确定交换链中的图像数量
    // 比最小数量多1，以获得更好的性能（减少等待）
    uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
    // 确保不超过设备支持的最大图像数量
    if (swapChainSupport.capabilities.maxImageCount > 0 &&
        imageCount > swapChainSupport.capabilities.maxImageCount) {
      imageCount = swapChainSupport.capabilities.maxImageCount;
    }

    // 配置交换链创建信息
    VkSwapchainCreateInfoKHR createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    createInfo.surface = surface;  // 关联的窗口表面

    // 设置基本参数
    createInfo.minImageCount = imageCount;        // 交换链图像数量
    createInfo.imageFormat = surfaceFormat.format; // 图像格式
    createInfo.imageColorSpace = surfaceFormat.colorSpace; // 颜色空间
    createInfo.imageExtent = extent;              // 图像尺寸
    createInfo.imageArrayLayers = 1;              // 层数（用于立体渲染等）
    // 图像用途：颜色附件和传输目标
    createInfo.imageUsage =
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    // 处理队列族所有权
    QueueFamilyIndices indices = findQueueFamilies(physicalDevice);
    uint32_t queueFamilyIndices[] = {indices.graphicsAndComputeFamily.value(),
                                     indices.presentFamily.value()};

    // 如果图形队列族和呈现队列族不同，需要设置并发共享模式
    if (indices.graphicsAndComputeFamily != indices.presentFamily) {
      createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT; // 并发共享
      createInfo.queueFamilyIndexCount = 2;                    // 队列族数量
      createInfo.pQueueFamilyIndices = queueFamilyIndices;     // 队列族索引
    } else {
      createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;  // 独占模式
    }

    // 设置其他参数
    createInfo.preTransform = swapChainSupport.capabilities.currentTransform; // 变换
    createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;           // 透明度
    createInfo.presentMode = presentMode;                                 // 呈现模式
    createInfo.clipped = VK_TRUE;                                          // 裁剪

    // 创建交换链
    if (vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapChain) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create swap chain!");
    }

    // 获取交换链中的图像
    vkGetSwapchainImagesKHR(device, swapChain, &imageCount, nullptr);
    swapChainImages.resize(imageCount);
    vkGetSwapchainImagesKHR(device, swapChain, &imageCount,
                            swapChainImages.data());

    // 保存交换链的格式和尺寸供后续使用
    swapChainImageFormat = surfaceFormat.format;
    swapChainExtent = extent;
  }

  // 创建交换链图像视图
  void ComputeShaderApplication::createImageViews() {
    // 调整图像视图数组大小以匹配交换链图像数量
    swapChainImageViews.resize(swapChainImages.size());

    // 为每个交换链图像创建对应的图像视图
    for (size_t i = 0; i < swapChainImages.size(); i++) {
      VkImageViewCreateInfo createInfo{};
      createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
      createInfo.image = swapChainImages[i];  // 关联的交换链图像
      createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;  // 视图类型为2D
      createInfo.format = swapChainImageFormat;  // 使用交换链的图像格式

      // 设置组件映射（颜色通道映射关系）
      // 这里使用IDENTITY表示直接使用原始通道
      createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
      createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
      createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
      createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;

      // 设置子资源范围
      createInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;  // 颜色图像
      createInfo.subresourceRange.baseMipLevel = 0;  // 起始mipmap级别
      createInfo.subresourceRange.levelCount = 1;    // mipmap级别数量
      createInfo.subresourceRange.baseArrayLayer = 0; // 起始数组层
      createInfo.subresourceRange.layerCount = 1;    // 数组层数量

      // 创建图像视图
      if (vkCreateImageView(device, &createInfo, nullptr,
                            &swapChainImageViews[i]) != VK_SUCCESS) {
        throw std::runtime_error("failed to create image views!");
      }
    }
  }

  // 创建渲染通道
  // 渲染通道定义了渲染管线如何使用图像附件，这里创建的是GBuffer渲染通道
  void ComputeShaderApplication::createRenderPass() {
    // GBuffer有两个附件：颜色和速度
    std::array<VkAttachmentDescription, 2> attachments{};
    
    // 颜色附件
    // 使用与交换链相同的图像格式，确保颜色数据格式一致性
    attachments[0].format = swapChainImageFormat;
    // 不使用多重采样，单样本渲染
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    // 渲染前清除附件内容，确保每帧开始时有干净的状态
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    // 渲染后保存附件内容，使其可用于后续处理
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    // 不关心模板缓冲操作，因为我们不使用模板测试
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    // 初始布局未定义，让Vulkan自动处理最佳转换
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    // 最终布局设为着色器只读，因为计算着色器会读取这些数据
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    
    // 速度附件
    // 使用RG32浮点格式存储2D速度向量
    attachments[1].format = VK_FORMAT_R32G32_SFLOAT;
    // 不使用多重采样
    attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
    // 渲染前清除
    attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    // 渲染后保存
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    // 不关心模板缓冲
    attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    // 初始布局未定义
    attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    // 最终布局为着色器只读，供计算着色器使用
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    
    // 附件引用
    // 定义子通道如何引用这些附件
    std::array<VkAttachmentReference, 2> attachmentRefs{};
    // 第一个引用指向颜色附件（索引0）
    attachmentRefs[0].attachment = 0;
    // 在渲染过程中使用颜色附件最佳布局
    attachmentRefs[0].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    // 第二个引用指向速度附件（索引1）
    attachmentRefs[1].attachment = 1;
    // 同样使用颜色附件最佳布局
    attachmentRefs[1].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    
    // 子通道描述
    // 定义渲染通道中的一个子通道，这里只有一个子通道
    VkSubpassDescription subpass{};
    // 使用图形管线
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    // 使用2个颜色附件
    subpass.colorAttachmentCount = 2;
    // 指向附件引用数组
    subpass.pColorAttachments = attachmentRefs.data();
    
    // 添加子通道依赖，确保正确的布局转换和执行顺序
    std::array<VkSubpassDependency, 2> dependencies{};
    
    // 输入依赖：从外部到子通道0
    // 确保在子通道开始前，没有对颜色附件的写入操作
    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    // 从管道顶部开始
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    // 到颜色附件输出阶段
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    // 源没有访问限制
    dependencies[0].srcAccessMask = 0;
    // 目标可以写入颜色附件
    dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    
    // 输出依赖：从子通道0到外部
    // 确保在子通道完成后，后续操作（如计算着色器）能正确读取附件
    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    // 从颜色附件输出阶段开始
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    // 到计算着色器阶段
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    // 源有写入颜色附件的权限
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    // 目标有读取着色器资源的权限
    dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    
    // 创建渲染通道
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    // 使用2个附件
    renderPassInfo.attachmentCount = 2;
    // 附件描述数组
    renderPassInfo.pAttachments = attachments.data();
    // 1个子通道
    renderPassInfo.subpassCount = 1;
    // 子通道配置
    renderPassInfo.pSubpasses = &subpass;
    // 2个依赖关系
    renderPassInfo.dependencyCount = 2;
    // 依赖关系配置
    renderPassInfo.pDependencies = dependencies.data();

    // 实际创建渲染通道
    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create render pass!");
    }
  }

  // 创建呈现渲染通道（用于将最终图像呈现到交换链）
  void ComputeShaderApplication::createPresentRenderPass() {
    // 定义颜色附件（用于最终显示到屏幕）
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapChainImageFormat;          // 使用交换链图像格式
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;         // 不使用多重采样
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;    // 渲染前清除
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;  // 渲染后保存
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;  // 不关心模板
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    // 初始布局可以是UNDEFINED（第一帧）或PRESENT_SRC_KHR（后续帧）
    // RenderPass会自动处理从UNDEFINED到COLOR_ATTACHMENT_OPTIMAL的转换
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR; // 最终用于呈现

    // 设置颜色附件引用
    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0; // 对应索引0的附件
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // 颜色附件布局

    // 定义子通道（渲染通道中的一个阶段）
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; // 图形管线
    subpass.colorAttachmentCount = 1; // 只有一个颜色附件
    subpass.pColorAttachments = &colorAttachmentRef; // 颜色附件引用

    // 设置子通道依赖关系
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL; // 外部依赖
    dependency.dstSubpass = 0;                   // 目标是第一个子通道
    dependency.srcStageMask = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT; // 源阶段为管线顶部
    dependency.srcAccessMask = 0;                // 源没有访问掩码
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; // 目标阶段为颜色输出
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT; // 目标可以写入颜色附件
    dependency.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT; // 区域依赖，提高并行性

    // 配置渲染通道创建信息
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1; // 只有一个附件
    renderPassInfo.pAttachments = &colorAttachment; // 附件描述
    renderPassInfo.subpassCount = 1;    // 只有一个子通道
    renderPassInfo.pSubpasses = &subpass; // 子通道配置
    renderPassInfo.dependencyCount = 1; // 一个依赖关系
    renderPassInfo.pDependencies = &dependency; // 依赖关系配置

    // 创建呈现渲染通道
    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &presentRenderPass) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create present render pass!");
    }
  }

  // 创建图像并分配内存
  void ComputeShaderApplication::createImage(uint32_t width, uint32_t height, VkFormat format,
                   VkImageTiling tiling, VkImageUsageFlags usage,
                   VkMemoryPropertyFlags properties, VkImage &image,
                   VkDeviceMemory &imageMemory) {
    // 参数验证：确保格式有效
    if (format == VK_FORMAT_UNDEFINED) {
      throw std::runtime_error("Cannot create image with undefined format!");
    }

    // 参数验证：确保尺寸有效
    if (width == 0 || height == 0) {
      throw std::runtime_error("Cannot create image with zero dimensions!");
    }

    // 配置图像创建信息
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;        // 2D图像
    imageInfo.extent.width = width;                // 图像宽度
    imageInfo.extent.height = height;              // 图像高度
    imageInfo.extent.depth = 1;                    // 图像深度（非3D图像）
    imageInfo.mipLevels = 1;                       // 不使用mipmap
    imageInfo.arrayLayers = 1;                     // 不使用数组
    imageInfo.format = format;                     // 图像格式（如RGBA8、RGBA32F等）
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;     // 不使用多重采样
    imageInfo.tiling = tiling;                     // 图像布局方式（线性或最佳）
    imageInfo.usage = usage;                       // 图像用途标志
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE; // 独占模式
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; // 初始布局不确定

    // 创建图像对象
    if (vkCreateImage(device, &imageInfo, nullptr, &image) != VK_SUCCESS) {
      throw std::runtime_error("failed to create image!");
    }

    // 获取图像所需的内存要求
    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(device, image, &memRequirements);

    // 确保内存大小有效
    if (memRequirements.size == 0) {
      throw std::runtime_error("Invalid memory requirements size!");
    }

    // 配置内存分配信息
    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size; // 分配大小
    // 查找匹配的内存类型
    allocInfo.memoryTypeIndex =
        findMemoryType(memRequirements.memoryTypeBits, properties);

    // 分配设备内存
    if (vkAllocateMemory(device, &allocInfo, nullptr, &imageMemory) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to allocate image memory!");
    }

    // 将图像与内存绑定
    vkBindImageMemory(device, image, imageMemory, 0);
  }

  // 创建图像视图（GPU访问图像数据的接口）
  void ComputeShaderApplication::createImageView(VkImage image, VkFormat format,
                       VkImageAspectFlags aspectFlags, VkImageView &imageView) {
    // 配置图像视图创建信息
    VkImageViewCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    createInfo.image = image;                    // 关联的图像对象
    createInfo.viewType = VK_IMAGE_VIEW_TYPE_2D; // 视图类型为2D
    createInfo.format = format;                  // 图像格式
    
    // 设置组件映射（颜色通道映射关系）
    // 使用IDENTITY表示直接使用原始通道
    createInfo.components.r = VK_COMPONENT_SWIZZLE_IDENTITY;
    createInfo.components.g = VK_COMPONENT_SWIZZLE_IDENTITY;
    createInfo.components.b = VK_COMPONENT_SWIZZLE_IDENTITY;
    createInfo.components.a = VK_COMPONENT_SWIZZLE_IDENTITY;
    
    // 设置子资源范围（指定要访问的图像部分）
    createInfo.subresourceRange.aspectMask = aspectFlags; // 图像方面（颜色、深度等）
    createInfo.subresourceRange.baseMipLevel = 0;         // 起始mipmap级别
    createInfo.subresourceRange.levelCount = 1;           // mipmap级别数量
    createInfo.subresourceRange.baseArrayLayer = 0;       // 起始数组层
    createInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(device, &createInfo, nullptr, &imageView) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create image view!");
    }
  }

  // 创建GBuffer（几何缓冲区）
  void ComputeShaderApplication::createGBuffers() {
    // 双缓冲模式，为每个并发帧创建一组GBuffer实例
    // 这允许多帧并行处理，提高性能
    for (int frame = 0; frame < MAX_FRAMES_IN_FLIGHT; frame++) {
      // 创建颜色附件（GBuffer的第一个附件）
      createImage(
          swapChainExtent.width, swapChainExtent.height, swapChainImageFormat, // 尺寸和格式
          VK_IMAGE_TILING_OPTIMAL, // 使用最佳布局以获得更好的GPU访问性能
          // 用途：颜色附件、可采样、传输源/目标
          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
              VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, // 设备本地内存
          gBufferImages[frame * 2],            // 存储颜色图像
          gBufferMemory[frame * 2]);           // 存储颜色图像内存
      
      // 为颜色附件创建图像视图
      createImageView(gBufferImages[frame * 2], swapChainImageFormat,
                      VK_IMAGE_ASPECT_COLOR_BIT, gBufferImageViews[frame * 2]);

      // 创建速度附件（GBuffer的第二个附件）
      // 注意：虽然目前代码中未直接使用速度附件，但仍创建以保持结构完整性
      createImage(
          swapChainExtent.width, swapChainExtent.height, VK_FORMAT_R32G32_SFLOAT, // RG32浮点格式
          VK_IMAGE_TILING_OPTIMAL,
          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
              VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
          VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
          gBufferImages[frame * 2 + 1], // 存储速度图像
          gBufferMemory[frame * 2 + 1]); // 存储速度图像内存
      
      // 为速度附件创建图像视图
      createImageView(gBufferImages[frame * 2 + 1], VK_FORMAT_R32G32_SFLOAT,
                      VK_IMAGE_ASPECT_COLOR_BIT, gBufferImageViews[frame * 2 + 1]);
    }
  }

  // 创建计算着色器的描述符集布局
  void ComputeShaderApplication::createComputeDescriptorSetLayout() {
    // 创建采样器（用于纹理访问）
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    samplerInfo.magFilter = VK_FILTER_LINEAR;              // 放大过滤
    samplerInfo.minFilter = VK_FILTER_LINEAR;              // 缩小过滤
    // 纹理寻址模式
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.anisotropyEnable = VK_FALSE;               // 禁用各向异性过滤
    samplerInfo.borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK; // 边界颜色
    samplerInfo.unnormalizedCoordinates = VK_TRUE;          // 使用像素坐标（非标准化）

    // 创建采样器对象
    if (vkCreateSampler(device, &samplerInfo, nullptr, &sampler) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create sampler!");
    }

    // 定义描述符集布局绑定
    std::array<VkDescriptorSetLayoutBinding, 5> layoutBindings{};
    
    // 绑定点0: 统一缓冲区对象(UBO)
    layoutBindings[0].binding = 0;                          // 绑定点索引
    layoutBindings[0].descriptorCount = 1;                  // 描述符数量
    layoutBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; // 描述符类型
    layoutBindings[0].pImmutableSamplers = nullptr;         // 不使用不可变采样器
    layoutBindings[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT; // 在计算着色器阶段使用

    // 绑定点1: 颜色纹理采样器
    layoutBindings[1].binding = 1;
    layoutBindings[1].descriptorCount = 1;
    layoutBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; // 图像+采样器
    layoutBindings[1].pImmutableSamplers = &sampler;        // 使用之前创建的采样器
    layoutBindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    // 绑定点2: 速度纹理采样器
    layoutBindings[2].binding = 2;
    layoutBindings[2].descriptorCount = 1;
    layoutBindings[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    layoutBindings[2].pImmutableSamplers = &sampler;
    layoutBindings[2].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    // 绑定点3: 源粒子缓冲区（只读）
    layoutBindings[3].binding = 3;
    layoutBindings[3].descriptorCount = 1;
    layoutBindings[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; // 存储缓冲区
    layoutBindings[3].pImmutableSamplers = nullptr;
    layoutBindings[3].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    // 绑定点4: 目标粒子缓冲区（只写）
    layoutBindings[4].binding = 4;
    layoutBindings[4].descriptorCount = 1;
    layoutBindings[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    layoutBindings[4].pImmutableSamplers = nullptr;
    layoutBindings[4].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

    // 配置描述符集布局创建信息
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 5;                    // 绑定数量
    layoutInfo.pBindings = layoutBindings.data();   // 绑定数组

    // 创建计算着色器的描述符集布局
    if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr,
                                    &computeDescriptorSetLayout) !=
        VK_SUCCESS) {
      throw std::runtime_error(
          "failed to create compute descriptor set layout!");
    }
  }

  // 创建图形着色器的描述符集布局
  void ComputeShaderApplication::createGraphicsDescriptorSetLayout() {
    // 定义统一缓冲区对象(UBO)的描述符绑定
    VkDescriptorSetLayoutBinding uboLayoutBinding{};
    uboLayoutBinding.binding = 1;                          // 绑定点索引
    uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; // 描述符类型为UBO
    uboLayoutBinding.descriptorCount = 1;                  // 描述符数量
    uboLayoutBinding.stageFlags = VK_SHADER_STAGE_GEOMETRY_BIT; // 在几何着色器阶段使用
    uboLayoutBinding.pImmutableSamplers = nullptr;         // 不使用不可变采样器

    // 配置描述符集布局创建信息
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    layoutInfo.bindingCount = 1;                          // 只有一个绑定
    layoutInfo.pBindings = &uboLayoutBinding;             // 绑定配置

    // 创建图形着色器的描述符集布局
    if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr,
                                    &graphicsDescriptorSetLayout) !=
        VK_SUCCESS) {
      throw std::runtime_error(
          "failed to create graphics descriptor set layout!");
    }
  }

  // 创建图形渲染管线
  void ComputeShaderApplication::createGraphicsPipeline() {
    // 读取着色器字节码文件（SPIR-V格式）
    auto vertShaderCode        = readFile("shaders/vert_shader.spv");         // 顶点着色器
    auto geomShaderCode        = readFile("shaders/geom_shader.spv");         // 几何着色器
    auto fragGBufferShaderCode = readFile("shaders/frag_gbuffer.spv");        // GBuffer片段着色器
    auto fragPresentShaderCode = readFile("shaders/frag_present.spv");        // 呈现片段着色器

    // 注意：图形描述符集布局已在其他地方创建，这里被注释掉了
    // createGraphicsDescriptorSetLayout();

    // 从着色器字节码创建着色器模块
    VkShaderModule vertShaderModule        = createShaderModule(vertShaderCode);
    VkShaderModule geomShaderModule        = createShaderModule(geomShaderCode);
    VkShaderModule fragGBufferShaderModule = createShaderModule(fragGBufferShaderCode);
    VkShaderModule fragPresentShaderModule = createShaderModule(fragPresentShaderCode);

    // 配置顶点着色器阶段
    VkPipelineShaderStageCreateInfo vertStage{};
    vertStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertStage.stage  = VK_SHADER_STAGE_VERTEX_BIT;       // 顶点着色器阶段
    vertStage.module = vertShaderModule;                 // 顶点着色器模块
    vertStage.pName  = "main";                           // 入口函数名

    // 配置几何着色器阶段（用于粒子渲染）
    VkPipelineShaderStageCreateInfo geomStage{};
    geomStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    geomStage.stage  = VK_SHADER_STAGE_GEOMETRY_BIT;     // 几何着色器阶段
    geomStage.module = geomShaderModule;                 // 几何着色器模块
    geomStage.pName  = "main";                           // 入口函数名

    // 配置GBuffer片段着色器阶段
    VkPipelineShaderStageCreateInfo fragGBufferStage{};
    fragGBufferStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragGBufferStage.stage  = VK_SHADER_STAGE_FRAGMENT_BIT; // 片段着色器阶段
    fragGBufferStage.module = fragGBufferShaderModule;     // GBuffer片段着色器模块
    fragGBufferStage.pName  = "main";                      // 入口函数名

    // 配置Present片段着色器阶段
    VkPipelineShaderStageCreateInfo fragPresentStage{};
    fragPresentStage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragPresentStage.stage  = VK_SHADER_STAGE_FRAGMENT_BIT; // 片段着色器阶段
    fragPresentStage.module = fragPresentShaderModule;     // Present片段着色器模块
    fragPresentStage.pName  = "main";                      // 入口函数名

    // 组装GBuffer渲染管线的着色器阶段数组
    VkPipelineShaderStageCreateInfo gbufferStages[] = {
        vertStage, geomStage, fragGBufferStage  // 顶点→几何→片段着色器
    };
    
    // 组装Present渲染管线的着色器阶段数组
    VkPipelineShaderStageCreateInfo presentStages[] = {
        vertStage, geomStage, fragPresentStage  // 顶点→几何→片段着色器
    };

    // 配置顶点输入状态（定义如何从缓冲区读取粒子数据）
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    // 获取粒子的绑定描述和属性描述（描述粒子数据的内存布局）
    auto bindingDescription = Particle::getBindingDescription();
    auto attributeDescriptions = Particle::getAttributeDescriptions();

    // 设置顶点输入信息
    vertexInputInfo.vertexBindingDescriptionCount = 1;  // 一个绑定描述
    vertexInputInfo.vertexAttributeDescriptionCount =
        static_cast<uint32_t>(attributeDescriptions.size()); // 属性描述数量
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription; // 绑定描述指针
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data(); // 属性描述数组

    // 配置输入装配状态（定义如何组装顶点数据为图元）
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST; // 使用点列表（每个粒子是一个点）
    inputAssembly.primitiveRestartEnable = VK_FALSE;           // 禁用图元重启

    // 配置视口状态（视口和裁剪区域）
    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;  // 一个视口
    viewportState.scissorCount = 1;   // 一个裁剪区域
    // 注意：视口和裁剪区域的具体参数会在命令缓冲中动态设置

    // 配置光栅化状态
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;  // 禁用深度范围限制
    rasterizer.rasterizerDiscardEnable = VK_FALSE; // 不禁用光栅化器
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL; // 填充多边形
    rasterizer.lineWidth = 1.0f;           // 线宽
    // 禁用面剔除，因为几何着色器生成的四边形可能面向任意方向
    // 临时关闭剔除以确保所有粒子都可见
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; // 正面为逆时针环绕
    rasterizer.depthBiasEnable = VK_FALSE; // 禁用深度偏移

    // 配置多重采样状态
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;  // 禁用样本着色
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT; // 1x采样（无多重采样）

    // 配置管线布局（连接描述符集和推送常量）
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;  // 一个描述符集布局
    pipelineLayoutInfo.pSetLayouts = &graphicsDescriptorSetLayout; // 图形描述符集布局

    // 创建管线布局
    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr,
                               &pipelineLayout) != VK_SUCCESS) {
      throw std::runtime_error("failed to create pipeline layout!");
    }

    // 1. 创建用于GBuffer渲染的管线
    // 为GBuffer的两个附件（颜色和速度）配置混合状态
    std::array<VkPipelineColorBlendAttachmentState, 2> gBufferBlendAttachments{};
    
    // 为每个附件设置相同的混合状态
    for (auto& attachment : gBufferBlendAttachments) {
        // 颜色写入掩码（启用所有通道的写入）
        attachment.colorWriteMask = 
            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | 
            VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        attachment.blendEnable = VK_FALSE;          // 禁用混合（直接覆盖）
        attachment.colorBlendOp = VK_BLEND_OP_ADD;  // 颜色混合操作
        attachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;  // 源混合因子
        attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO; // 目标混合因子
        attachment.alphaBlendOp = VK_BLEND_OP_ADD;  // Alpha混合操作
        attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;  // 源Alpha混合因子
        attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; // 目标Alpha混合因子
    }

    // 配置GBuffer颜色混合状态
    VkPipelineColorBlendStateCreateInfo gBufferColorBlending{};
    gBufferColorBlending.sType = 
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    gBufferColorBlending.logicOpEnable = VK_FALSE;  // 禁用逻辑操作
    gBufferColorBlending.logicOp = VK_LOGIC_OP_COPY;  // 默认逻辑操作
    gBufferColorBlending.attachmentCount = 2;  // 两个附件
    gBufferColorBlending.pAttachments = gBufferBlendAttachments.data(); // 附件混合状态数组
    gBufferColorBlending.blendConstants[0] = 0.0f;  // 混合常量（未使用）
    gBufferColorBlending.blendConstants[1] = 0.0f;
    gBufferColorBlending.blendConstants[2] = 0.0f;
    gBufferColorBlending.blendConstants[3] = 0.0f;

    // 配置动态状态
    std::vector<VkDynamicState> dynamicStates = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR}; // 视口和裁剪区域动态设置
    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount =
        static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    // 组装GBuffer渲染管线创建信息
    VkGraphicsPipelineCreateInfo gBufferPipelineInfo{};
    gBufferPipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gBufferPipelineInfo.stageCount = 3;  // 三个着色器阶段
    gBufferPipelineInfo.pStages = gbufferStages;  // 着色器阶段数组
    gBufferPipelineInfo.pVertexInputState = &vertexInputInfo;  // 顶点输入状态
    gBufferPipelineInfo.pInputAssemblyState = &inputAssembly;  // 输入装配状态
    gBufferPipelineInfo.pViewportState = &viewportState;  // 视口状态
    gBufferPipelineInfo.pRasterizationState = &rasterizer;  // 光栅化状态
    gBufferPipelineInfo.pMultisampleState = &multisampling;  // 多重采样状态
    gBufferPipelineInfo.pColorBlendState = &gBufferColorBlending;  // 颜色混合状态
    gBufferPipelineInfo.pDynamicState = &dynamicState;  // 动态状态
    gBufferPipelineInfo.layout = pipelineLayout;  // 管线布局
    gBufferPipelineInfo.renderPass = renderPass;  // 使用GBuffer渲染通道
    gBufferPipelineInfo.subpass = 0;  // 第一个子通道
    gBufferPipelineInfo.basePipelineHandle = VK_NULL_HANDLE;  // 不使用基础管线

    // 创建GBuffer渲染管线
    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gBufferPipelineInfo,
                                  nullptr, &gBufferPipeline) != VK_SUCCESS) {
      throw std::runtime_error("failed to create GBuffer graphics pipeline!");
    }

    // 2. 创建用于呈现渲染的管线（将结果显示到屏幕）
    // 为呈现渲染通道配置单附件混合状态
    VkPipelineColorBlendAttachmentState presentBlendAttachment{};
    presentBlendAttachment.colorWriteMask = 
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | 
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    presentBlendAttachment.blendEnable = VK_FALSE;  // 禁用混合
    presentBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
    presentBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    presentBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO;
    presentBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;
    presentBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    presentBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;

    // 配置呈现颜色混合状态
    VkPipelineColorBlendStateCreateInfo presentColorBlending{};
    presentColorBlending.sType = 
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    presentColorBlending.logicOpEnable = VK_FALSE;
    presentColorBlending.logicOp = VK_LOGIC_OP_COPY;
    presentColorBlending.attachmentCount = 1;  // 一个附件
    presentColorBlending.pAttachments = &presentBlendAttachment;
    presentColorBlending.blendConstants[0] = 0.0f;
    presentColorBlending.blendConstants[1] = 0.0f;
    presentColorBlending.blendConstants[2] = 0.0f;
    presentColorBlending.blendConstants[3] = 0.0f;

    // 组装Present渲染管线创建信息
    VkGraphicsPipelineCreateInfo presentPipelineInfo{};
    presentPipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    presentPipelineInfo.stageCount = 3;  // 三个着色器阶段
    presentPipelineInfo.pStages = presentStages;  // 使用Present着色器阶段
    presentPipelineInfo.pVertexInputState = &vertexInputInfo;
    presentPipelineInfo.pInputAssemblyState = &inputAssembly;
    presentPipelineInfo.pViewportState = &viewportState;  // 视口状态
    presentPipelineInfo.pRasterizationState = &rasterizer;  // 光栅化状态
    presentPipelineInfo.pMultisampleState = &multisampling;  // 多重采样状态
    presentPipelineInfo.pColorBlendState = &presentColorBlending;  // 颜色混合状态
    presentPipelineInfo.pDynamicState = &dynamicState;  // 动态状态
    presentPipelineInfo.layout = pipelineLayout;  // 管线布局
    presentPipelineInfo.renderPass = presentRenderPass;  // 使用呈现渲染通道
    presentPipelineInfo.subpass = 0;  // 第一个子通道
    presentPipelineInfo.basePipelineHandle = VK_NULL_HANDLE;  // 不使用基础管线

    // 创建Present渲染管线
    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &presentPipelineInfo,
                                  nullptr, &presentPipeline) != VK_SUCCESS) {
      throw std::runtime_error("failed to create present graphics pipeline!");
    }

    // 清理着色器模块 - 管线创建成功后，不再需要这些模块
    vkDestroyShaderModule(device, fragPresentShaderModule, nullptr);  // 呈现片段着色器模块
    vkDestroyShaderModule(device, fragGBufferShaderModule, nullptr);  // GBuffer片段着色器模块
    vkDestroyShaderModule(device, geomShaderModule, nullptr);  // 几何着色器模块
    vkDestroyShaderModule(device, vertShaderModule, nullptr);  // 顶点着色器模块
  }

  /**
   * 创建计算管线，用于粒子系统的计算着色器处理
   * 计算管线相比图形管线简单，只包含一个计算着色器阶段
   */
  void ComputeShaderApplication::createComputePipeline() {
    // 读取计算着色器SPIR-V二进制代码
    auto computeShaderCode = readFile("shaders/comp_shader.spv");

    // 创建计算着色器模块
    VkShaderModule computeShaderModule = createShaderModule(computeShaderCode);

    // 配置计算着色器阶段信息
    VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
    computeShaderStageInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;  // 计算着色器阶段
    computeShaderStageInfo.module = computeShaderModule;  // 着色器模块
    computeShaderStageInfo.pName = "main";  // 入口函数名

    // 配置推送常量范围，用于传递PARTICLE_COUNT到计算着色器
    VkPushConstantRange pushConstantRange{};
    pushConstantRange.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;  // 只在计算着色器阶段可用
    pushConstantRange.offset = 0;  // 偏移量
    pushConstantRange.size = sizeof(uint32_t);  // 只需要一个uint32_t来传递PARTICLE_COUNT

    // 配置计算管线布局信息
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;  // 一个描述符集布局
    pipelineLayoutInfo.pSetLayouts = &computeDescriptorSetLayout;  // 计算着色器描述符集布局
    pipelineLayoutInfo.pushConstantRangeCount = 1;  // 一个推送常量范围
    pipelineLayoutInfo.pPushConstantRanges = &pushConstantRange;  // 推送常量范围

    // 创建计算管线布局
    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr,
                               &computePipelineLayout) != VK_SUCCESS) {
      throw std::runtime_error("failed to create compute pipeline layout!");
    }

    // 配置计算管线创建信息
    VkComputePipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipelineInfo.layout = computePipelineLayout;  // 管线布局
    pipelineInfo.stage = computeShaderStageInfo;  // 计算着色器阶段

    // 创建计算管线
    if (vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo,
                                 nullptr, &computePipeline) != VK_SUCCESS) {
      throw std::runtime_error("failed to create compute pipeline!");
    }

    // 清理着色器模块（管线创建后不再需要）
    vkDestroyShaderModule(device, computeShaderModule, nullptr);
  }

  /**
   * 创建帧缓冲区，包括两种类型：
   * 1. GBuffer帧缓冲区 - 用于渲染到纹理
   * 2. Present帧缓冲区 - 用于渲染到交换链图像
   *
   * GBuffer帧缓冲区:
   * - 每个并发帧创建一个GBuffer帧缓冲区
   * - 使用对应的GBuffer图像视图作为附件（颜色和速度）
   * - 附件数量: 2 (颜色附件 + 速度附件)
   * - 渲染通道: renderPass (GBuffer渲染通道)
   * - 尺寸: swapChainExtent (与交换链图像尺寸一致)
   *
   * Present帧缓冲区:
   * - 为每个交换链图像创建一个帧缓冲区
   * - 使用交换链图像视图作为附件
   * - 附件数量: 1 (交换链图像)
   * - 渲染通道: presentRenderPass (呈现渲染通道)
   * - 尺寸: swapChainExtent (与交换链图像尺寸一致)
   */
  void ComputeShaderApplication::createFramebuffers() {
    // 创建GBuffer帧缓冲区 - 双缓冲模式，为每个并发帧创建一个
    swapChainFramebuffers.resize(MAX_FRAMES_IN_FLIGHT);
    
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      // 为当前帧使用对应的GBuffer附件（颜色和速度）
      // 每个帧需要两个附件：颜色和速度
      std::array<VkImageView, 2> attachments = {gBufferImageViews[i * 2], gBufferImageViews[i * 2 + 1]};

      // 配置GBuffer帧缓冲区创建信息
      VkFramebufferCreateInfo framebufferInfo{};
      framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
      framebufferInfo.renderPass = renderPass;  // 使用GBuffer渲染通道
      framebufferInfo.attachmentCount = 2;  // 两个附件
      framebufferInfo.pAttachments = attachments.data();  // 附件数组
      framebufferInfo.width = swapChainExtent.width;  // 宽度
      framebufferInfo.height = swapChainExtent.height;  // 高度
      framebufferInfo.layers = 1;  // 层数

      // 创建GBuffer帧缓冲区
      if (vkCreateFramebuffer(device, &framebufferInfo, nullptr,
                              &swapChainFramebuffers[i]) != VK_SUCCESS) {
        throw std::runtime_error("failed to create gbuffer framebuffer!");
      }
    }

    // 创建Present帧缓冲区 - 连接到交换链图像，用于最终呈现
    presentFramebuffers.resize(swapChainImageViews.size());  // 为每个交换链图像创建一个帧缓冲区
    for (size_t i = 0; i < swapChainImageViews.size(); i++) {
      VkImageView attachment = swapChainImageViews[i];  // 使用交换链图像视图作为附件

      // 配置Present帧缓冲区创建信息
      VkFramebufferCreateInfo framebufferInfo{};
      framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
      framebufferInfo.renderPass = presentRenderPass;  // 使用Present渲染通道
      framebufferInfo.attachmentCount = 1;  // 一个附件（交换链图像）
      framebufferInfo.pAttachments = &attachment;  // 附件
      framebufferInfo.width = swapChainExtent.width;  // 宽度
      framebufferInfo.height = swapChainExtent.height;  // 高度
      framebufferInfo.layers = 1;  // 层数

      // 创建Present帧缓冲区
      if (vkCreateFramebuffer(device, &framebufferInfo, nullptr,
                              &presentFramebuffers[i]) != VK_SUCCESS) {
        throw std::runtime_error("failed to create present framebuffer!");
      }
    }
  }

  /**
   * 创建命令池，用于分配和管理命令缓冲区
   * 命令池需要与特定的队列族关联，因为命令缓冲区最终会提交到该队列族的队列中执行
   */
  void ComputeShaderApplication::createCommandPool() {
    // 查找队列族索引，确定与哪个队列族关联命令池
    QueueFamilyIndices queueFamilyIndices = findQueueFamilies(physicalDevice);

    // 配置命令池创建信息
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    // 设置标志：允许重置单个命令缓冲区
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    // 指定命令池关联的队列族索引（图形和计算队列族）
    poolInfo.queueFamilyIndex =
        queueFamilyIndices.graphicsAndComputeFamily.value();

    // 创建命令池
    if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create graphics command pool!");
    }
  }

  /**
   * 创建着色器存储缓冲区，用于粒子系统的数据存储
   * 使用双缓冲机制，每个帧有自己的缓冲区，避免并发访问问题
   */
  void ComputeShaderApplication::createShaderStorageBuffers() {
    // 初始化随机数生成器，用于生成粒子的初始位置、速度和颜色
    std::default_random_engine rndEngine((unsigned)time(nullptr));
    std::uniform_real_distribution<float> rndDist(0.0f, 1.0f);

    // 在圆形上生成初始粒子位置
    std::vector<Particle> particles(PARTICLE_COUNT);
    for (auto &particle : particles) {
      // 使用平方根分布生成半径，使粒子在圆内均匀分布
      float r = 0.25f * sqrt(rndDist(rndEngine));
      // 生成随机角度（0到2π）
      float theta = rndDist(rndEngine) * 2.0f * 3.14159265358979323846f;
      
      // 转换为笛卡尔坐标，考虑宽高比校正
      float x = r * cos(theta) * HEIGHT / WIDTH;  // x坐标，考虑宽高比
      float y = r * sin(theta);  // y坐标
      
      // 设置粒子属性
      particle.position = glm::vec2(x, y);  // 位置
      // 速度方向指向圆心，大小与半径相关
      particle.velocity = glm::normalize(glm::vec2(x, y)) * (0.125f / WIDTH);
      // 随机颜色，透明度为1
      particle.color = glm::vec4(rndDist(rndEngine), rndDist(rndEngine),
                                 rndDist(rndEngine), 1.0f);
    }

    // 计算总缓冲区大小：只包含粒子数据
    // 注意：计算着色器不再写入单独的colorData和velocityData，所以不需要为它们预留空间
    VkDeviceSize particleDataSize = sizeof(Particle) * PARTICLE_COUNT;
    VkDeviceSize bufferSize = particleDataSize;

    // 创建暂存缓冲区，用于将数据上传到GPU
    VkBuffer stagingBuffer;
    VkDeviceMemory stagingBufferMemory;
    createBuffer(
      bufferSize,  // 缓冲区大小
      VK_BUFFER_USAGE_TRANSFER_SRC_BIT,  // 传输源用途
      // 内存属性：主机可见（可映射）且主机一致（自动刷新缓存）
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
      stagingBuffer,  // 输出缓冲区
      stagingBufferMemory  // 输出缓冲区内存
    );

    // 映射内存并复制数据
    void *data;
    vkMapMemory(device, stagingBufferMemory, 0, bufferSize, 0, &data);  // 映射内存
    memcpy(data, particles.data(), (size_t)particleDataSize);  // 复制粒子数据
    vkUnmapMemory(device, stagingBufferMemory);  // 解除映射

    // 为每个并发帧创建一个着色器存储缓冲区（双缓冲）
    shaderStorageBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    shaderStorageBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);

    // 为每个并发帧创建着色器存储缓冲区并复制初始粒子数据
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      // 创建着色器存储缓冲区，用于存储粒子数据
      createBuffer(
        bufferSize,
        // 缓冲区用途：存储缓冲区、顶点缓冲区、传输目标
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT |
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, // 设备本地内存（最快的GPU访问速度）
        shaderStorageBuffers[i],  // 输出缓冲区
        shaderStorageBuffersMemory[i]  // 输出缓冲区内存
      );
      
      // 从暂存缓冲区复制初始粒子数据到着色器存储缓冲区
      copyBuffer(stagingBuffer, shaderStorageBuffers[i], bufferSize);
    }

    // 清理暂存缓冲区资源 - 数据已成功复制到GPU
    vkDestroyBuffer(device, stagingBuffer, nullptr);  // 销毁暂存缓冲区
    vkFreeMemory(device, stagingBufferMemory, nullptr);  // 释放暂存缓冲区内存
  }

  /**
   * 创建统一缓冲区，用于存储着色器中使用的统一变量
   * 为每个并发帧创建一个缓冲区，避免资源竞争
   */
  void ComputeShaderApplication::createUniformBuffers() {
    // 计算统一缓冲区大小，等于UniformBufferObject结构体的大小
    VkDeviceSize bufferSize = sizeof(UniformBufferObject);

    // 调整容器大小，为每个并发帧创建对应的数据结构
    uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);  // 统一缓冲区数组
    uniformBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);  // 统一缓冲区内存数组
    uniformBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);  // 已映射内存指针数组

    // 为每个帧创建统一缓冲区
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      // 创建统一缓冲区
      createBuffer(
        bufferSize,
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,  // 统一缓冲区用途
        // 内存属性：主机可见（CPU可写）且主机一致（自动同步）
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        uniformBuffers[i],  // 输出缓冲区
        uniformBuffersMemory[i]  // 输出缓冲区内存
      );

      // 映射内存，使其可以被CPU直接访问和修改
      // 注意：这里映射整个缓冲区的生命周期，避免频繁映射/解除映射
      vkMapMemory(device, uniformBuffersMemory[i], 0, bufferSize, 0,
                  &uniformBuffersMapped[i]);
    }
  }

  /**
   * 创建描述符池，用于分配描述符集
   * 描述符池定义了可分配的描述符类型和数量
   */
  void ComputeShaderApplication::createDescriptorPool() {
    // 配置描述符池大小，指定各种描述符类型的数量
    std::array<VkDescriptorPoolSize, 4> poolSizes{};
    
    // 1. 统一缓冲区描述符
    poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    // 每个帧需要计算和图形管线各一个，总共MAX_FRAMES_IN_FLIGHT * 2个
    poolSizes[0].descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT) * 2;

    // 2. 组合图像采样器描述符（纹理+采样器）
    poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    // 每个帧需要颜色和速度纹理各一个，总共MAX_FRAMES_IN_FLIGHT * 2个
    poolSizes[1].descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT) * 2;

    // 3. 存储缓冲区描述符（用于计算着色器）
    poolSizes[2].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    // 每个帧需要源和目标粒子缓冲区各一个，总共MAX_FRAMES_IN_FLIGHT * 2个
    poolSizes[2].descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT) * 2;

    // 4. 额外的存储缓冲区描述符（用于图形管线）
    poolSizes[3].type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    poolSizes[3].descriptorCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT) * 2;

    // 配置描述符池创建信息
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = 4;  // 4种描述符类型
    poolInfo.pPoolSizes = poolSizes.data();  // 描述符池大小数组
    // 最大描述符集数量：每个帧需要计算和图形描述符集各一个
    poolInfo.maxSets = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT) * 2;

    // 创建描述符池
    if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create descriptor pool!");
    }
  }

  /**
   * 创建图形着色器描述符集
   * 为每个并发帧创建一个描述符集，用于将统一缓冲区绑定到图形着色器
   */
  void ComputeShaderApplication::createGraphicsDescriptorSets() {
    // 调整描述符集容器大小，为每个并发帧准备一个描述符集
    graphicsDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);

    // 创建描述符集布局数组，所有描述符集使用相同的布局
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT,
                                               graphicsDescriptorSetLayout);
    
    // 配置描述符集分配信息
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;  // 从描述符池分配
    allocInfo.descriptorSetCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);  // 分配MAX_FRAMES_IN_FLIGHT个描述符集
    allocInfo.pSetLayouts = layouts.data();  // 布局数组

    // 分配描述符集
    if (vkAllocateDescriptorSets(device, &allocInfo,
                                 graphicsDescriptorSets.data()) != VK_SUCCESS) {
      throw std::runtime_error("failed to allocate graphics descriptor sets!");
    }

    // 为每个描述符集更新内容（绑定统一缓冲区）
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      // 配置统一缓冲区描述符信息
      VkDescriptorBufferInfo bufferInfo{};
      bufferInfo.buffer = uniformBuffers[i];  // 当前帧的统一缓冲区
      bufferInfo.offset = 0;  // 偏移量
      bufferInfo.range = sizeof(UniformBufferObject);  // 范围（整个缓冲区）

      // 配置描述符写入信息
      VkWriteDescriptorSet descriptorWrite{};
      descriptorWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      descriptorWrite.dstSet = graphicsDescriptorSets[i];  // 目标描述符集
      descriptorWrite.dstBinding = 1;  // 绑定点索引（对应着色器中的layout(binding = 1)）
      descriptorWrite.dstArrayElement = 0;  // 数组索引
      descriptorWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;  // 描述符类型
      descriptorWrite.descriptorCount = 1;  // 描述符数量
      descriptorWrite.pBufferInfo = &bufferInfo;  // 缓冲区信息

      // 更新描述符集
      vkUpdateDescriptorSets(device, 1, &descriptorWrite, 0, nullptr);
    }
  }

  // 注意：outputImages相关函数已被删除，颜色和速度信息现在通过shaderStorageBuffers管理

    /**
   * 创建计算着色器描述符集
   * 为每个并发帧创建一个描述符集，包含5个绑定点：
   * 1. UBO - 统一缓冲区
   * 2. 颜色纹理 - 前一帧的GBuffer颜色附件
   * 3. 速度纹理 - 前一帧的GBuffer速度附件
   * 4. 源粒子缓冲区 - 读取粒子数据的存储缓冲区
   * 5. 目标粒子缓冲区 - 写入新粒子数据的存储缓冲区
   */
  void ComputeShaderApplication::createComputeDescriptorSets() {
    // 创建描述符集布局数组，所有描述符集使用相同的布局
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT,
                                               computeDescriptorSetLayout);
    
    // 配置描述符集分配信息
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;  // 从描述符池分配
    allocInfo.descriptorSetCount = static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT);  // 分配MAX_FRAMES_IN_FLIGHT个描述符集
    allocInfo.pSetLayouts = layouts.data();  // 布局数组

    // 调整描述符集容器大小并分配描述符集
    computeDescriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(device, &allocInfo,
                                 computeDescriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("failed to allocate descriptor sets!");
    }

    // 为每帧更新描述符集内容
    for (int frame = 0; frame < MAX_FRAMES_IN_FLIGHT; frame++) {
        // 计算前一帧的索引（循环使用）
        uint32_t prevFrameIndex = (frame - 1 + MAX_FRAMES_IN_FLIGHT) % MAX_FRAMES_IN_FLIGHT;

        // 1. 配置统一缓冲区描述符信息
        VkDescriptorBufferInfo uniformBufferInfo{};
        uniformBufferInfo.buffer = uniformBuffers[frame];  // 当前帧的统一缓冲区
        uniformBufferInfo.offset = 0;  // 偏移量
        uniformBufferInfo.range = sizeof(UniformBufferObject);  // 范围

        // 2. 配置颜色纹理描述符信息
        VkDescriptorImageInfo colorImageInfo{};
        colorImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;  // 着色器只读布局
        colorImageInfo.imageView = gBufferImageViews[prevFrameIndex * 2];  // 前一帧的颜色附件
        colorImageInfo.sampler = sampler;  // 采样器

        // 3. 配置速度纹理描述符信息
        VkDescriptorImageInfo velocityImageInfo{};
        velocityImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        velocityImageInfo.imageView = gBufferImageViews[prevFrameIndex * 2 + 1];  // 前一帧的速度附件
        velocityImageInfo.sampler = sampler;

        // 4. 配置源粒子缓冲区描述符信息
        VkDescriptorBufferInfo srcParticleBufferInfo{};
        srcParticleBufferInfo.buffer = shaderStorageBuffers[particleFrontIndex];  // 前缓冲区
        srcParticleBufferInfo.offset = 0;
        srcParticleBufferInfo.range  = VK_WHOLE_SIZE;  // 整个缓冲区

        // 5. 配置目标粒子缓冲区描述符信息
        VkDescriptorBufferInfo dstParticleBufferInfo{};
        dstParticleBufferInfo.buffer = shaderStorageBuffers[particleBackIndex];  // 后缓冲区
        dstParticleBufferInfo.offset = 0;
        dstParticleBufferInfo.range  = VK_WHOLE_SIZE;

        // 创建描述符写入数组，包含5个绑定
        std::array<VkWriteDescriptorSet, 5> descriptorWrites{};

        // 绑定0: UBO
        descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[0].dstSet = computeDescriptorSets[frame];
        descriptorWrites[0].dstBinding = 0;  // 绑定点0
        descriptorWrites[0].dstArrayElement = 0;
        descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        descriptorWrites[0].descriptorCount = 1;
        descriptorWrites[0].pBufferInfo = &uniformBufferInfo;

        // 绑定1: 颜色纹理
        descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[1].dstSet = computeDescriptorSets[frame];
        descriptorWrites[1].dstBinding = 1;  // 绑定点1
        descriptorWrites[1].dstArrayElement = 0;
        descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorWrites[1].descriptorCount = 1;
        descriptorWrites[1].pImageInfo = &colorImageInfo;

        // 绑定2: 速度纹理
        descriptorWrites[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[2].dstSet = computeDescriptorSets[frame];
        descriptorWrites[2].dstBinding = 2;  // 绑定点2
        descriptorWrites[2].dstArrayElement = 0;
        descriptorWrites[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorWrites[2].descriptorCount = 1;
        descriptorWrites[2].pImageInfo = &velocityImageInfo;

        // 绑定3: 源粒子缓冲区
        descriptorWrites[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[3].dstSet = computeDescriptorSets[frame];
        descriptorWrites[3].dstBinding = 3;  // 绑定点3
        descriptorWrites[3].dstArrayElement = 0;
        descriptorWrites[3].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        descriptorWrites[3].descriptorCount = 1;
        descriptorWrites[3].pBufferInfo = &srcParticleBufferInfo;

        // 绑定4: 目标粒子缓冲区
        descriptorWrites[4].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[4].dstSet = computeDescriptorSets[frame];
        descriptorWrites[4].dstBinding = 4;  // 绑定点4
        descriptorWrites[4].dstArrayElement = 0;
        descriptorWrites[4].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        descriptorWrites[4].descriptorCount = 1;
        descriptorWrites[4].pBufferInfo = &dstParticleBufferInfo;

        // 更新所有描述符绑定
        vkUpdateDescriptorSets(device,
                               static_cast<uint32_t>(descriptorWrites.size()),
                               descriptorWrites.data(),
                               0, nullptr);
    }
  }



  /**
   * 创建缓冲区并分配内存的通用方法
   * 这是一个基础方法，被用于创建各种类型的缓冲区（统一缓冲区、存储缓冲区等）
   * 
   * @param size 缓冲区大小
   * @param usage 缓冲区用途标志
   * @param properties 内存属性标志
   * @param buffer 输出参数，接收创建的缓冲区
   * @param bufferMemory 输出参数，接收分配的内存
   */
  void ComputeShaderApplication::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                    VkMemoryPropertyFlags properties, VkBuffer &buffer,
                    VkDeviceMemory &bufferMemory) {
    // 1. 创建缓冲区对象
    VkBufferCreateInfo bufferInfo{};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.size = size;  // 缓冲区大小（字节）
    bufferInfo.usage = usage;  // 缓冲区用途（如统一缓冲区、存储缓冲区等）
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;  // 独占模式（不共享）

    if (vkCreateBuffer(device, &bufferInfo, nullptr, &buffer) != VK_SUCCESS) {
      throw std::runtime_error("failed to create buffer!");
    }

    // 2. 获取缓冲区的内存需求
    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(device, buffer, &memRequirements);

    // 3. 配置内存分配信息
    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;  // 所需内存大小
    // 查找满足需求的内存类型
    allocInfo.memoryTypeIndex =
        findMemoryType(memRequirements.memoryTypeBits, properties);

    // 4. 分配内存
    if (vkAllocateMemory(device, &allocInfo, nullptr, &bufferMemory) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to allocate buffer memory!");
    }

    // 5. 将缓冲区绑定到分配的内存
    vkBindBufferMemory(device, buffer, bufferMemory, 0);
  }

  /**
   * 在两个缓冲区之间复制数据
   * 这是一个一次性命令，使用后立即释放命令缓冲区
   * 
   * @param srcBuffer 源缓冲区
   * @param dstBuffer 目标缓冲区
   * @param size 要复制的数据大小（字节）
   */
  void ComputeShaderApplication::copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size) {
    // 1. 分配一个临时命令缓冲区
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // 主命令缓冲区
    allocInfo.commandPool = commandPool;  // 命令池
    allocInfo.commandBufferCount = 1;  // 分配1个命令缓冲区

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    // 2. 开始记录命令缓冲区
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;  // 一次性使用标志

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    // 3. 记录缓冲区复制命令
    VkBufferCopy copyRegion{};
    copyRegion.size = size;  // 复制大小
    // 从源缓冲区复制到目标缓冲区，指定一个复制区域
    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);

    // 4. 结束命令记录
    vkEndCommandBuffer(commandBuffer);

    // 5. 提交命令缓冲区到图形队列
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    vkQueueSubmit(graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
    
    // 6. 等待队列空闲（确保复制操作完成）
    vkQueueWaitIdle(graphicsQueue);

    // 7. 释放命令缓冲区
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
  }

  /**
   * 查找满足特定属性要求的内存类型
   * 这是Vulkan中一个关键的辅助方法，用于为缓冲区或图像分配合适的内存
   * 
   * @param typeFilter 设备支持的内存类型过滤掩码
   * @param properties 所需的内存属性标志
   * @return 找到的内存类型索引
   */
  uint32_t ComputeShaderApplication::findMemoryType(uint32_t typeFilter,
                          VkMemoryPropertyFlags properties) {
    // 获取物理设备的内存属性
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

    // 遍历所有可用的内存类型，查找第一个满足要求的类型
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
      // 条件1：该内存类型在typeFilter中被设置（表示此内存类型受支持）
      // 条件2：该内存类型的属性包含所有请求的属性
      if ((typeFilter & (1 << i)) &&
          (memProperties.memoryTypes[i].propertyFlags & properties) ==
              properties) {
        return i;  // 返回找到的内存类型索引
      }
    }

    // 如果没有找到满足要求的内存类型，抛出错误
    throw std::runtime_error("failed to find suitable memory type!");
  }

  /**
   * 创建GBuffer渲染用的命令缓冲区
   * 为每个并发帧分配一个命令缓冲区，用于记录渲染到GBuffer的命令
   */
  void ComputeShaderApplication::createCommandBuffers() {
    // 调整命令缓冲区容器大小，为每个并发帧准备一个命令缓冲区
    commandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    // 配置命令缓冲区分配信息
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;  // 从命令池分配
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // 主命令缓冲区（可直接提交到队列）
    allocInfo.commandBufferCount = (uint32_t)commandBuffers.size();  // 分配数量

    // 分配命令缓冲区
    if (vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data()) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to allocate command buffers!");
    }
  }

  /**
   * 创建呈现渲染用的命令缓冲区
   * 为每个并发帧分配一个命令缓冲区，用于记录将GBuffer内容渲染到交换链的命令
   */
  void ComputeShaderApplication::createPresentCommandBuffers() {
    // 调整命令缓冲区容器大小，为每个并发帧准备一个命令缓冲区
    presentCommandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    // 配置命令缓冲区分配信息
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;  // 从命令池分配
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // 主命令缓冲区
    allocInfo.commandBufferCount = (uint32_t)presentCommandBuffers.size();  // 分配数量

    // 分配命令缓冲区
    if (vkAllocateCommandBuffers(device, &allocInfo, presentCommandBuffers.data()) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to allocate present command buffers!");
    }
  }

  /**
   * 创建计算着色器用的命令缓冲区
   * 为每个并发帧分配一个命令缓冲区，用于记录粒子物理模拟的计算着色器命令
   */
  void ComputeShaderApplication::createComputeCommandBuffers() {
    // 调整命令缓冲区容器大小，为每个并发帧准备一个命令缓冲区
    computeCommandBuffers.resize(MAX_FRAMES_IN_FLIGHT);

    // 配置命令缓冲区分配信息
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;  // 从命令池分配
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;  // 主命令缓冲区
    allocInfo.commandBufferCount = (uint32_t)computeCommandBuffers.size();  // 分配数量

    // 分配命令缓冲区
    if (vkAllocateCommandBuffers(device, &allocInfo, computeCommandBuffers.data()) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to allocate compute command buffers!");
    }
  }

  /**
   * 记录GBuffer渲染命令到指定的命令缓冲区
   * 这个方法负责设置渲染目标为GBuffer，并执行粒子的几何着色器处理
   * 
   * @param commandBuffer 要记录命令的命令缓冲区
   */
  void ComputeShaderApplication::recordGBufferCommandBuffer(VkCommandBuffer commandBuffer) {
    // 1. 开始记录命令缓冲区
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
      throw std::runtime_error("failed to begin recording gbuffer command buffer!");
    }

    // 2. 获取当前帧索引，用于选择正确的GBuffer帧缓冲区
    const uint32_t frameIndex = currentFrame;

    // 3. 注意：RenderPass将自动处理图像布局转换:
    // - 从UNDEFINED转换为COLOR_ATTACHMENT_OPTIMAL
    // - 渲染完成后转换为SHADER_READ_ONLY_OPTIMAL

    // 4. 设置渲染通道开始信息
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass; // GBuffer渲染通道
    renderPassInfo.framebuffer = swapChainFramebuffers[frameIndex]; // 为当前帧选择帧缓冲区
    renderPassInfo.renderArea.offset = {0, 0};  // 渲染区域偏移
    renderPassInfo.renderArea.extent = swapChainExtent;  // 渲染区域大小

    // 5. 设置清除值 - 清除颜色和速度缓冲区
    std::array<VkClearValue, 2> clearValues{};
    clearValues[0].color.float32[0] = 0.0f;  // 颜色附件清除值（黑色）
    clearValues[0].color.float32[1] = 0.0f;
    clearValues[0].color.float32[2] = 0.0f;
    clearValues[0].color.float32[3] = 1.0f;
    clearValues[1].color.float32[0] = 0.0f;  // 速度附件清除值
    clearValues[1].color.float32[1] = 0.0f;
    renderPassInfo.clearValueCount = 2;
    renderPassInfo.pClearValues = clearValues.data();

    // 6. 开始渲染通道
    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo,
                         VK_SUBPASS_CONTENTS_INLINE);

    // 7. 绑定GBuffer渲染管线
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      gBufferPipeline); // 使用GBuffer专用管线

    // 8. 设置视口
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = (float)swapChainExtent.width;
    viewport.height = (float)swapChainExtent.height;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    // 9. 设置裁剪区域
    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = swapChainExtent;
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    // 10. 绑定图形描述符集 - 包含统一缓冲区
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipelineLayout, 0, 1,
                            &graphicsDescriptorSets[frameIndex], 0, nullptr);

    // 11. 绑定粒子顶点缓冲区 - 读取当前front缓冲区中的粒子数据
    VkDeviceSize offsets[] = {0};
    // 使用当前front世界的粒子数据，而不是按frameIndex
    VkBuffer particleVertexBuffer = shaderStorageBuffers[particleFrontIndex];
    vkCmdBindVertexBuffers(commandBuffer, 0, 1,
                           &particleVertexBuffer, offsets);

    // 12. 执行绘制命令 - 渲染所有粒子
    vkCmdDraw(commandBuffer, PARTICLE_COUNT, 1, 0, 0);

    // 13. 结束渲染通道
    vkCmdEndRenderPass(commandBuffer);

    // 14. 注意：RenderPass已经自动处理了从COLOR_ATTACHMENT_OPTIMAL到SHADER_READ_ONLY_OPTIMAL的转换
    // 通过finalLayout设置和subpass dependency确保计算着色器能够正确读取数据

    // 15. 结束命令记录
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
      throw std::runtime_error("failed to record gbuffer command buffer!");
    }
  }



  /**
   * 记录呈现渲染命令到指定的命令缓冲区
   * 这个方法负责将计算着色器更新后的粒子数据渲染到交换链图像，用于最终显示到屏幕
   * 
   * @param commandBuffer 要记录命令的命令缓冲区
   * @param imageIndex 交换链图像索引，用于选择正确的呈现帧缓冲区
   */
  void ComputeShaderApplication::recordPresentCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
    // 1. 开始记录命令缓冲区
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
      throw std::runtime_error("failed to begin recording present command buffer!");
    }

    // 2. 获取当前帧索引，用于选择正确的描述符集
    const uint32_t frameIndex = currentFrame;

    // 3. 确定要渲染的粒子数据 - 使用计算着色器写入的后缓冲区（新世界）
    VkBuffer worldToDraw = shaderStorageBuffers[particleBackIndex];

    // 4. 设置内存屏障：确保计算着色器对粒子缓冲区的写入操作完成
    //    并使这些写入对顶点输入阶段可见
    VkBufferMemoryBarrier bufferBarrier{};
    bufferBarrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    bufferBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; // 队列族相同，忽略
    bufferBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bufferBarrier.buffer = worldToDraw;                          // 目标缓冲区
    bufferBarrier.size = sizeof(Particle) * PARTICLE_COUNT;       // 缓冲区大小
    bufferBarrier.offset = 0;                                    // 偏移量
    bufferBarrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;    // 源访问掩码：计算着色器写入
    bufferBarrier.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT; // 目标访问掩码：顶点属性读取

    vkCmdPipelineBarrier(commandBuffer,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,    // 源管线阶段：计算着色器
                         VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,     // 目标管线阶段：顶点输入
                         0, 0, nullptr, 1, &bufferBarrier, 0, nullptr);

    // 5. 配置渲染通道开始信息 - 准备渲染到交换链图像
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = presentRenderPass;                // 使用专门的呈现渲染通道
    renderPassInfo.framebuffer = presentFramebuffers[imageIndex]; // 选择当前交换链图像对应的帧缓冲区
    renderPassInfo.renderArea.offset = {0, 0};                    // 渲染区域偏移
    renderPassInfo.renderArea.extent = swapChainExtent;           // 渲染区域大小（与交换链一致）

    // 6. 设置清除值 - 渲染前清除背景为黑色
    VkClearValue clearValue{};
    clearValue.color.float32[0] = 0.0f;  // R
    clearValue.color.float32[1] = 0.0f;  // G
    clearValue.color.float32[2] = 0.0f;  // B
    clearValue.color.float32[3] = 1.0f;  // A
    renderPassInfo.clearValueCount = 1;  // 清除值数量
    renderPassInfo.pClearValues = &clearValue; // 清除值地址

    // 7. 开始渲染通道
    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo,
                         VK_SUBPASS_CONTENTS_INLINE); // 渲染通道内容直接嵌入命令缓冲区

    // 8. 绑定呈现渲染管线 - 使用专用的呈现着色器
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      presentPipeline); // 使用呈现专用管线

    // 9. 设置视口 - 覆盖整个交换链图像
    VkViewport viewport{};
    viewport.x = 0.0f;                   // 视口X坐标
    viewport.y = 0.0f;                   // 视口Y坐标
    viewport.width = (float)swapChainExtent.width;  // 视口宽度
    viewport.height = (float)swapChainExtent.height; // 视口高度
    viewport.minDepth = 0.0f;            // 最小深度值
    viewport.maxDepth = 1.0f;            // 最大深度值
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport); // 设置视口

    // 10. 设置裁剪区域 - 与视口一致
    VkRect2D scissor{};
    scissor.offset = {0, 0};             // 裁剪区域偏移
    scissor.extent = swapChainExtent;    // 裁剪区域大小
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor); // 设置裁剪区域

    // 11. 绑定图形描述符集 - 提供统一缓冲区等资源给着色器
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipelineLayout, 0, 1,
                            &graphicsDescriptorSets[frameIndex], 0, nullptr); // 使用当前帧的描述符集

    // 12. 绑定顶点缓冲区 - 使用计算着色器更新后的粒子数据
    VkDeviceSize offsets[] = {0};        // 缓冲区偏移量
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, &worldToDraw, offsets); // 绑定粒子缓冲区

    // 13. 执行绘制命令 - 绘制所有粒子
    vkCmdDraw(commandBuffer, PARTICLE_COUNT, 1, 0, 0); // 绘制所有粒子

    // 14. 结束渲染通道
    vkCmdEndRenderPass(commandBuffer);

    // 15. 结束命令记录
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
      throw std::runtime_error("failed to record present command buffer!");
    }
  }

/**
 * 记录计算着色器命令到指定的命令缓冲区
 * 这个方法负责执行粒子物理模拟，更新粒子位置和速度
 * 
 * @param commandBuffer 要记录命令的命令缓冲区
 */
void ComputeShaderApplication::recordComputeCommandBuffer(VkCommandBuffer commandBuffer) {
    // 1. 开始记录命令缓冲区
    VkCommandBufferBeginInfo beginInfo = {};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;

    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording compute command buffer!");
    }

    // 2. 获取当前帧索引和前一帧索引
    const uint32_t frameIndex = currentFrame;
    const uint32_t prevFrameIndex = (currentFrame + MAX_FRAMES_IN_FLIGHT - 1) % MAX_FRAMES_IN_FLIGHT;

    // 3. 获取前一帧的GBuffer图像引用（颜色和速度）
    // 这里 colorImage / velocityImage 获取仍然可以保留（即便没直接用），表示逻辑上读的是 prevFrame 的 GBuffer
    VkImage colorImage = gBufferImages[prevFrameIndex * 2];
    VkImage velocityImage = gBufferImages[prevFrameIndex * 2 + 1];

    // 4. 在目标粒子缓冲区（back）上设置内存屏障，确保写入前状态正确
    VkBufferMemoryBarrier bufferBarrier = {};
    bufferBarrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    bufferBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bufferBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bufferBarrier.buffer = shaderStorageBuffers[particleBackIndex];
    bufferBarrier.offset = 0;
    bufferBarrier.size = sizeof(Particle) * PARTICLE_COUNT;
    bufferBarrier.srcAccessMask = 0; // 之前对 back 的使用已经通过 fence 等保证完成
    bufferBarrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT; // 计算着色器将写入此缓冲区

    // 5. 插入内存屏障，同步管道阶段
    vkCmdPipelineBarrier(commandBuffer,
                         VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                         VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         0, 0, nullptr, 1, &bufferBarrier, 0, nullptr);

    // 6. 绑定计算管线
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, computePipeline);

    // 7. 绑定计算描述符集，提供所有必要的资源给计算着色器
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
                            computePipelineLayout, 0, 1,
                            &computeDescriptorSets[frameIndex], 0, nullptr);

    // 8. 推送常量数据 - 传递粒子总数到计算着色器
    vkCmdPushConstants(commandBuffer, computePipelineLayout,
                       VK_SHADER_STAGE_COMPUTE_BIT, 0,
                       sizeof(uint32_t), &PARTICLE_COUNT);

    // 9. 调度计算着色器工作组
    // 每个工作组处理32个粒子，向上取整确保所有粒子都被处理
    uint32_t groupCount = (PARTICLE_COUNT + 31) / 32;
    vkCmdDispatch(commandBuffer, groupCount, 1, 1);

    // 10. 结束命令记录
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record compute command buffer!");
    }
}

  /**
   * 创建同步对象
   * 为每个并发帧创建信号量和围栏，用于同步GPU和CPU操作，以及不同队列间的操作
   */
  void ComputeShaderApplication::createSyncObjects() {
    // 调整各种同步对象的容器大小，为每个并发帧准备
    imageAvailableSemaphores.resize(MAX_FRAMES_IN_FLIGHT);          // 图像可用信号量
    renderFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);          // 渲染完成信号量
    computeFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);         // 计算完成信号量
    presentFinishedSemaphores.resize(MAX_FRAMES_IN_FLIGHT);         // 呈现完成信号量
    inFlightFences.resize(MAX_FRAMES_IN_FLIGHT);                    // 渲染围栏
    computeInFlightFences.resize(MAX_FRAMES_IN_FLIGHT);             // 计算围栏

    // 信号量创建信息 - 用于GPU内部同步
    VkSemaphoreCreateInfo semaphoreInfo{};
    semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

    // 围栏创建信息 - 用于GPU-CPU同步
    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;  // 初始状态为已信号化

    // 为每个并发帧创建同步对象
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
      // 创建图形同步对象
      if (vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                            &imageAvailableSemaphores[i]) != VK_SUCCESS || // 图像可用信号量
          vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                            &renderFinishedSemaphores[i]) != VK_SUCCESS || // 渲染完成信号量
          vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                            &presentFinishedSemaphores[i]) != VK_SUCCESS || // 呈现完成信号量
          vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS) { // 渲染围栏
        throw std::runtime_error(
            "failed to create graphics synchronization objects for a frame!");
      }
      
      // 创建计算同步对象
      if (vkCreateSemaphore(device, &semaphoreInfo, nullptr,
                            &computeFinishedSemaphores[i]) != VK_SUCCESS || // 计算完成信号量
          vkCreateFence(device, &fenceInfo, nullptr,
                        &computeInFlightFences[i]) != VK_SUCCESS) { // 计算围栏
        throw std::runtime_error(
            "failed to create compute synchronization objects for a frame!");
      }
    }
  }

  /**
   * 更新统一缓冲区
   * 每帧更新着色器使用的统一变量，如时间增量等
   * 
   * @param currentFrame 当前帧索引，用于选择正确的统一缓冲区
   */
  void ComputeShaderApplication::updateUniformBuffer(uint32_t currentFrame) {
    // 使用currentFrame索引选择对应的统一缓冲区
    const uint32_t frameIndex = currentFrame;
    
    // 创建统一缓冲区对象
    UniformBufferObject ubo{};
    // 更新时间增量（乘以2.0f加速模拟）
    ubo.deltaTime = lastFrameTime * 2.0f;

    // 将更新后的数据复制到已映射的内存中
    // 由于内存已映射，此操作会直接更新GPU可见的统一缓冲区内容
    memcpy(uniformBuffersMapped[frameIndex], &ubo, sizeof(ubo));
  }
  /**
   * 更新计算着色器粒子描述符
   * 每帧根据当前粒子世界的front/back状态更新计算着色器的粒子缓冲区绑定
   * 实现双重缓冲机制，保证计算着色器能够正确读取和写入粒子数据
   * 
   * @param frameIndex 当前帧索引，用于选择要更新的描述符集
   */
  void ComputeShaderApplication::updateComputeParticleDescriptors(uint32_t frameIndex) {
    // 配置源粒子缓冲区信息（当前front缓冲区，作为读取源）
    VkDescriptorBufferInfo srcParticleBufferInfo{};
    srcParticleBufferInfo.buffer = shaderStorageBuffers[particleFrontIndex]; // 源缓冲区
    srcParticleBufferInfo.offset = 0;  // 偏移量
    srcParticleBufferInfo.range = VK_WHOLE_SIZE;  // 整个缓冲区范围

    // 配置目标粒子缓冲区信息（当前back缓冲区，作为写入目标）
    VkDescriptorBufferInfo dstParticleBufferInfo{};
    dstParticleBufferInfo.buffer = shaderStorageBuffers[particleBackIndex]; // 目标缓冲区
    dstParticleBufferInfo.offset = 0;  // 偏移量
    dstParticleBufferInfo.range = VK_WHOLE_SIZE;  // 整个缓冲区范围

    // 创建描述符写入数组
    std::array<VkWriteDescriptorSet, 2> writes{};

    // 配置源粒子缓冲区的描述符写入（binding 3）
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = computeDescriptorSets[frameIndex];  // 目标描述符集
    writes[0].dstBinding = 3;  // 绑定点3：源粒子缓冲区
    writes[0].dstArrayElement = 0;  // 数组元素索引
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;  // 存储缓冲区类型
    writes[0].descriptorCount = 1;  // 描述符数量
    writes[0].pBufferInfo = &srcParticleBufferInfo;  // 缓冲区信息

    // 配置目标粒子缓冲区的描述符写入（binding 4）
    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = computeDescriptorSets[frameIndex];  // 目标描述符集
    writes[1].dstBinding = 4;  // 绑定点4：目标粒子缓冲区
    writes[1].dstArrayElement = 0;  // 数组元素索引
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;  // 存储缓冲区类型
    writes[1].descriptorCount = 1;  // 描述符数量
    writes[1].pBufferInfo = &dstParticleBufferInfo;  // 缓冲区信息

    // 提交描述符写入操作到设备
    vkUpdateDescriptorSets(device,
                           static_cast<uint32_t>(writes.size()),
                           writes.data(),
                           0, nullptr);
  }

  /**
   * 更新计算着色器的图像描述符
   * 为计算着色器提供GBuffer图像（颜色和速度），用于粒子与场景的交互计算
   * 
   * @param frameIndex 当前帧索引，用于选择要更新的描述符集
   */
  void ComputeShaderApplication::updateComputeImagesForFrame(uint32_t frameIndex) {
    // 确定源帧索引：
    // - 首帧使用当前帧的GBuffer（因为没有前一帧）
    // - 非首帧使用前一帧的GBuffer（实现运动模糊等效果）
    uint32_t srcFrameIndex;
    if (firstFrame) {
        srcFrameIndex = frameIndex;   // 首帧，用自己的GBuffer
    } else {
        srcFrameIndex = (frameIndex + MAX_FRAMES_IN_FLIGHT - 1) % MAX_FRAMES_IN_FLIGHT; // 前一帧
    }

    // 配置颜色图像描述符信息
    VkDescriptorImageInfo colorImageInfo{};
    colorImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;  // 着色器只读布局
    colorImageInfo.imageView = gBufferImageViews[srcFrameIndex * 2];  // 颜色图像视图（偶数索引）
    colorImageInfo.sampler = sampler;  // 采样器

    // 配置速度图像描述符信息
    VkDescriptorImageInfo velocityImageInfo{};
    velocityImageInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;  // 着色器只读布局
    velocityImageInfo.imageView = gBufferImageViews[srcFrameIndex * 2 + 1];  // 速度图像视图（奇数索引）
    velocityImageInfo.sampler = sampler;  // 采样器

    // 创建描述符写入数组
    std::array<VkWriteDescriptorSet, 2> writes{};
    writes[0].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet          = computeDescriptorSets[frameIndex];
    writes[0].dstBinding      = 1;
    writes[0].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[0].descriptorCount = 1;
    writes[0].pImageInfo      = &colorImageInfo;

    writes[1].sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet          = computeDescriptorSets[frameIndex];
    writes[1].dstBinding      = 2;
    writes[1].descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[1].descriptorCount = 1;
    writes[1].pImageInfo      = &velocityImageInfo;

    vkUpdateDescriptorSets(device,
                           static_cast<uint32_t>(writes.size()),
                           writes.data(), 0, nullptr);
}

  /**
   * 渲染单帧的完整流程
   * 这个方法是渲染循环的核心，协调计算着色器、GBuffer渲染和最终呈现过程
   */
  void ComputeShaderApplication::drawFrame() {
    // 获取当前帧和前一帧的索引
    const uint32_t currentFrameIndex = currentFrame;
    const uint32_t prevFrameIndex = (currentFrame - 1 + MAX_FRAMES_IN_FLIGHT) % MAX_FRAMES_IN_FLIGHT;

    // 等待当前帧的围栏完成（确保前一帧的渲染操作已完成）
    vkWaitForFences(device, 1, &inFlightFences[currentFrameIndex], VK_TRUE, UINT64_MAX);

    // 获取下一个可用的交换链图像
    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(device, swapChain, UINT64_MAX, 
                                          imageAvailableSemaphores[currentFrameIndex], 
                                          VK_NULL_HANDLE, &imageIndex);

    // 处理交换链过时的情况
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapChain();  // 重建交换链
        return;  // 跳过当前帧
    } else if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    // 重置围栏，准备新的渲染操作
    vkResetFences(device, 1, &inFlightFences[currentFrameIndex]);

    // 更新统一缓冲区数据
    updateUniformBuffer(currentFrame);

    // 记录GBuffer渲染命令
    vkResetCommandBuffer(commandBuffers[currentFrameIndex], 0);  // 重置命令缓冲区
    recordGBufferCommandBuffer(commandBuffers[currentFrameIndex]);  // 记录渲染命令

    // 配置GBuffer渲染提交信息
    VkSubmitInfo gBufferSubmitInfo{};  
    gBufferSubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    gBufferSubmitInfo.waitSemaphoreCount = 0;  // 不需要等待其他信号量
    gBufferSubmitInfo.pWaitSemaphores = nullptr;
    gBufferSubmitInfo.pWaitDstStageMask = nullptr;
    gBufferSubmitInfo.commandBufferCount = 1;  // 提交1个命令缓冲区
    gBufferSubmitInfo.pCommandBuffers = &commandBuffers[currentFrameIndex];  // GBuffer命令缓冲区
    gBufferSubmitInfo.signalSemaphoreCount = 1;  // 信号化渲染完成信号量
    gBufferSubmitInfo.pSignalSemaphores = &renderFinishedSemaphores[currentFrameIndex];

    // 提交GBuffer渲染命令缓冲区到图形队列
    if (vkQueueSubmit(graphicsQueue, 1, &gBufferSubmitInfo, inFlightFences[currentFrameIndex]) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit gbuffer command buffer!");
    }

    // 计算着色器部分
    // 1. 等待计算队列的栅栏完成（确保前一帧的计算操作已完成）
    vkWaitForFences(device, 1, &computeInFlightFences[currentFrameIndex], VK_TRUE, UINT64_MAX);
    vkResetFences(device, 1, &computeInFlightFences[currentFrameIndex]);

    // 2. 更新计算着色器的粒子描述符 - 交换源和目标缓冲区绑定
    updateComputeParticleDescriptors(currentFrameIndex);

    // 3. 更新计算着色器的图像描述符 - 提供GBuffer图像数据
    updateComputeImagesForFrame(currentFrameIndex);
    
    // 4. 记录计算着色器命令
    vkResetCommandBuffer(computeCommandBuffers[currentFrameIndex], 0);  // 重置命令缓冲区
    recordComputeCommandBuffer(computeCommandBuffers[currentFrameIndex]);  // 记录计算命令

    // 5. 配置计算着色器提交信息
    VkSubmitInfo computeSubmitInfo{};  
    computeSubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    computeSubmitInfo.waitSemaphoreCount = 1;  // 等待GBuffer渲染完成
    computeSubmitInfo.pWaitSemaphores = &renderFinishedSemaphores[currentFrameIndex];  // 等待的信号量
    static VkPipelineStageFlags computeWaitStages[] = {
        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT};  // 等待的管线阶段
    computeSubmitInfo.pWaitDstStageMask = computeWaitStages;
    computeSubmitInfo.commandBufferCount = 1;  // 提交1个命令缓冲区
    computeSubmitInfo.pCommandBuffers = &computeCommandBuffers[currentFrameIndex];  // 计算命令缓冲区
    computeSubmitInfo.signalSemaphoreCount = 1;  // 信号化计算完成信号量
    computeSubmitInfo.pSignalSemaphores = &computeFinishedSemaphores[currentFrameIndex]; 

    // 6. 提交计算命令缓冲区到计算队列
    if (vkQueueSubmit(computeQueue, 1, &computeSubmitInfo, computeInFlightFences[currentFrameIndex]) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit compute command buffer!");
    }

    // 等待计算着色器执行完成
    vkWaitForFences(device, 1, &computeInFlightFences[currentFrameIndex], VK_TRUE, UINT64_MAX);

    // 呈现部分
    // 1. 记录呈现命令缓冲区
    vkResetCommandBuffer(presentCommandBuffers[currentFrameIndex], 0);  // 重置命令缓冲区
    recordPresentCommandBuffer(presentCommandBuffers[currentFrameIndex], imageIndex);  // 记录呈现命令

    // 2. 配置呈现提交信息
    VkSubmitInfo presentSubmitInfo{};  
    presentSubmitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    presentSubmitInfo.waitSemaphoreCount = 2;  // 等待两个信号量
    // 等待：1) 图像可用，2) 计算完成
    VkSemaphore presentWaitSemaphores[] = {imageAvailableSemaphores[currentFrameIndex], computeFinishedSemaphores[currentFrameIndex]};
    presentSubmitInfo.pWaitSemaphores = presentWaitSemaphores;
    // 为每个等待信号量指定目标管线阶段
    static VkPipelineStageFlags presentWaitStages[] = {
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,  // 颜色附件输出阶段
        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT};  // 顶点输入阶段
    presentSubmitInfo.pWaitDstStageMask = presentWaitStages;
    presentSubmitInfo.commandBufferCount = 1;  // 提交1个命令缓冲区
    presentSubmitInfo.pCommandBuffers = &presentCommandBuffers[currentFrameIndex];  // 呈现命令缓冲区
    presentSubmitInfo.signalSemaphoreCount = 1;  // 信号化呈现完成信号量
    presentSubmitInfo.pSignalSemaphores = &presentFinishedSemaphores[currentFrameIndex];

    // 3. 提交呈现命令缓冲区到图形队列
    if (vkQueueSubmit(graphicsQueue, 1, &presentSubmitInfo, VK_NULL_HANDLE) != VK_SUCCESS) {
        throw std::runtime_error("failed to submit present command buffer!");
    }

    // 帧呈现到屏幕
    // 1. 配置呈现信息
    VkPresentInfoKHR presentInfo{};  
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;  // 等待呈现命令完成
    presentInfo.pWaitSemaphores = &presentFinishedSemaphores[currentFrameIndex];  // 等待的信号量

    VkSwapchainKHR swapChains[] = {swapChain};  // 交换链数组
    presentInfo.swapchainCount = 1;  // 交换链数量
    presentInfo.pSwapchains = swapChains;  // 交换链指针
    presentInfo.pImageIndices = &imageIndex;  // 要呈现的图像索引

    // 2. 提交呈现请求
    result = vkQueuePresentKHR(presentQueue, &presentInfo);

    // 3. 处理交换链状态
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized) {
        framebufferResized = false;  // 重置调整大小标志
        recreateSwapChain();  // 重建交换链
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    // 4. 更新粒子缓冲区状态 - 实现双缓冲机制
    // 本帧已经用back缓冲区写出了下一帧的世界状态并显示完毕，
    // 将其变为新的front缓冲区，形成单一时间线
    std::swap(particleFrontIndex, particleBackIndex);
    
    // 5. 更新帧索引，循环使用MAX_FRAMES_IN_FLIGHT个并发帧
    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
    
    // 6. 标记首帧已过，后续帧使用前一帧的GBuffer
    firstFrame = false;
}





  /**
 * 创建Vulkan着色器模块
 * 
 * 该方法将编译好的SPIR-V着色器代码加载到Vulkan着色器模块中，
 * 以便在图形或计算管线中使用。着色器模块是着色器程序的容器，
 * 包含了GPU可执行的机器代码。
 * 
 * @param code 编译好的SPIR-V着色器代码的字节数组
 * @return 创建的Vulkan着色器模块句柄
 */
VkShaderModule ComputeShaderApplication::createShaderModule(const std::vector<char>& code) {
    // 配置着色器模块创建信息
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();  // SPIR-V代码大小（字节数）
    // 强制转换为uint32_t*，SPIR-V代码以32位字为单位存储
    createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule shaderModule;  // 存储创建的着色器模块
    
    // 创建着色器模块
    if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module!");
    }

    return shaderModule;  // 返回创建的着色器模块
}

  /**
   * 选择合适的交换链表面格式
   * 
   * 该方法根据物理设备支持的格式列表，选择最适合应用程序需求的表面格式。
   * 格式决定了像素数据的布局，颜色空间决定了像素值如何映射到显示设备上的颜色。
   * 
   * @param availableFormats 物理设备支持的表面格式列表
   * @return 选择的最佳表面格式
   */
  VkSurfaceFormatKHR ComputeShaderApplication::chooseSwapSurfaceFormat(
      const std::vector<VkSurfaceFormatKHR> &availableFormats) {
    // 优先选择标准的B8G8R8A8_SRGB格式和SRGB颜色空间
    if (auto it = std::find_if(availableFormats.begin(), availableFormats.end(),
        [](const auto& format) {
          return format.format == VK_FORMAT_B8G8R8A8_SRGB &&
                 format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        }); it != availableFormats.end()) {
      return *it;  // 找到理想格式，直接返回
    }

    // 如果没有找到理想格式，则回退到第一个可用格式
    return availableFormats[0];
  }

  /**
   * 选择合适的交换链呈现模式
   * 
   * 该方法根据物理设备支持的呈现模式列表，选择最适合应用程序需求的呈现模式。
   * 呈现模式决定了图像显示的时机和方式，不同模式有不同的性能和视觉效果。
   * 
   * @param availablePresentModes 物理设备支持的呈现模式列表
   * @return 选择的最佳呈现模式
   */
  VkPresentModeKHR ComputeShaderApplication::chooseSwapPresentMode(
      const std::vector<VkPresentModeKHR> &availablePresentModes) {
    // 优先选择MAILBOX模式，提供低延迟和无撕裂
    if (auto it = std::find_if(availablePresentModes.begin(), availablePresentModes.end(),
        [](const auto& mode) {
          return mode == VK_PRESENT_MODE_MAILBOX_KHR;
        }); it != availablePresentModes.end()) {
      return *it;
    }

    // 如果没有找到MAILBOX模式，则回退到FIFO模式（保证无撕裂）
    return VK_PRESENT_MODE_FIFO_KHR;
  }

  VkExtent2D ComputeShaderApplication::chooseSwapExtent(const VkSurfaceCapabilitiesKHR &capabilities) {
    if (capabilities.currentExtent.width !=
        std::numeric_limits<uint32_t>::max()) {
      return capabilities.currentExtent;
    } else {
      // 使用结构化绑定简化变量声明
      int width, height;
      glfwGetFramebufferSize(window, &width, &height);

      VkExtent2D actualExtent = {
          static_cast<uint32_t>(width),
          static_cast<uint32_t>(height)
      };

      // 使用std::clamp直接赋值
      actualExtent.width = std::clamp(actualExtent.width, 
                                     capabilities.minImageExtent.width,
                                     capabilities.maxImageExtent.width);
      actualExtent.height = std::clamp(actualExtent.height,
                                      capabilities.minImageExtent.height,
                                      capabilities.maxImageExtent.height);

      return actualExtent;
    }
  }

  /**
   * 查询物理设备对交换链的支持情况
   * 
   * 该方法获取物理设备支持的交换链相关信息，包括表面能力、支持的格式和呈现模式。
   * 这些信息对于创建最适合当前设备的交换链至关重要。
   * 
   * @param device 要查询的Vulkan物理设备
   * @return 包含交换链支持详情的结构体
   */
  SwapChainSupportDetails ComputeShaderApplication::querySwapChainSupport(VkPhysicalDevice device) {
    SwapChainSupportDetails details;  // 创建结果结构体

    // 1. 获取表面能力（如最小/最大图像数量、尺寸等）
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface,
                                              &details.capabilities);

    // 2. 获取支持的表面格式
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount,
                                         nullptr);  // 先获取数量

    if (formatCount != 0) {
      details.formats.resize(formatCount);  // 调整vector大小
      vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount,
                                           details.formats.data());  // 获取格式详情
    }

    // 3. 获取支持的呈现模式
    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface,
                                              &presentModeCount, nullptr);  // 先获取数量

    if (presentModeCount != 0) {
      details.presentModes.resize(presentModeCount);  // 调整vector大小
      vkGetPhysicalDeviceSurfacePresentModesKHR(
          device, surface, &presentModeCount, details.presentModes.data());  // 获取呈现模式详情
    }

    return details;  // 返回收集的交换链支持信息
  }

  /**
   * 判断物理设备是否满足应用程序需求
   * 
   * 该方法检查物理设备是否支持应用程序所需的所有功能和扩展，
   * 包括队列族支持、设备扩展、交换链支持以及特定硬件功能（如几何着色器）。
   * 
   * @param device 要评估的Vulkan物理设备
   * @return 设备是否满足所有要求
   */
  bool ComputeShaderApplication::isDeviceSuitable(VkPhysicalDevice device) {
    // 1. 检查队列族支持情况
    const auto indices = findQueueFamilies(device);

    // 2. 检查必要的设备扩展是否受支持
    const bool extensionsSupported = checkDeviceExtensionSupport(device);

    // 3. 检查交换链支持情况（只有当扩展支持时才需要检查）
    bool swapChainAdequate = false;
    if (extensionsSupported) {
      const auto swapChainSupport = querySwapChainSupport(device);
      // 确保至少支持一种格式和呈现模式
      swapChainAdequate = !swapChainSupport.formats.empty() &&
                          !swapChainSupport.presentModes.empty();
    }
    // 4. 检查特定的硬件功能
    VkPhysicalDeviceFeatures supportedFeatures;
    vkGetPhysicalDeviceFeatures(device, &supportedFeatures);
    
    // 只有当所有条件都满足时，设备才被视为适合
    return indices.isComplete() && extensionsSupported && swapChainAdequate &&
           supportedFeatures.geometryShader;
  }

  /**
   * 检查设备是否支持所需的扩展
   * 
   * 该方法查询物理设备支持的所有扩展，并验证应用程序所需的每个扩展是否都可用。
   * 使用集合数据结构来高效地检查所有必需扩展是否都被支持。
   * 
   * @param device 要检查的Vulkan物理设备
   * @return 是否支持所有必需的扩展
   */
  bool ComputeShaderApplication::checkDeviceExtensionSupport(VkPhysicalDevice device) {
    // 1. 获取设备支持的扩展数量
    uint32_t extensionCount;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         nullptr);

    // 2. 获取所有可用的扩展详情
    std::vector<VkExtensionProperties> availableExtensions(extensionCount);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
                                         availableExtensions.data());

    // 3. 使用C++17的std::all_of和lambda表达式检查所有必需扩展是否可用
    return std::all_of(deviceExtensions.begin(), deviceExtensions.end(),
        [&availableExtensions](const char* requiredExt) {
          return std::find_if(availableExtensions.begin(), availableExtensions.end(),
              [requiredExt](const auto& ext) {
                return strcmp(ext.extensionName, requiredExt) == 0;
              }) != availableExtensions.end();
        });
  }

  /**
   * 查找物理设备上支持所需操作的队列族
   * 
   * 该方法查找支持图形/计算操作以及呈现操作的队列族索引。
   * 在Vulkan中，不同的操作可能需要在不同的队列上执行，或者可以共享同一个队列。
   * 
   * @param device 要查询的Vulkan物理设备
   * @return 包含所需队列族索引的结构体
   */
  QueueFamilyIndices ComputeShaderApplication::findQueueFamilies(VkPhysicalDevice device) {
    QueueFamilyIndices indices;  // 创建结果结构体

    // 1. 获取设备上的队列族数量
    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             nullptr);

    // 2. 获取所有队列族的属性
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount,
                                             queueFamilies.data());

    // 3. 遍历队列族，查找所需功能
    int i = 0;
    for (const auto &queueFamily : queueFamilies) {
      // 检查队列族是否同时支持图形和计算操作
      if ((queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
          (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT)) {
        indices.graphicsAndComputeFamily = i;
      }

      // 检查队列族是否支持呈现操作
      VkBool32 presentSupport = false;
      vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);

      if (presentSupport) {
        indices.presentFamily = i;
      }

      // 如果已找到所有必需的队列族，则提前退出循环
      if (indices.isComplete()) {
        break;
      }

      i++;  // 索引递增
    }

    return indices;  // 返回找到的队列族索引
  }

  /**
   * 获取应用程序所需的Vulkan实例扩展列表
   * 
   * 该方法收集所有必需的Vulkan实例扩展，包括GLFW窗口库所需的扩展以及可选的验证层扩展。
   * 实例扩展是在Vulkan实例级别启用的功能，用于与窗口系统交互和调试等。
   * 
   * @return 必需的实例扩展名称数组
   */
  std::vector<const char *> ComputeShaderApplication::getRequiredExtensions() {
    // 1. 获取GLFW窗口库所需的实例扩展
    uint32_t glfwExtensionCount = 0;
    const char **glfwExtensions;
    glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // 2. 将GLFW扩展复制到结果vector中
    std::vector<const char *> extensions(glfwExtensions,
                                         glfwExtensions + glfwExtensionCount);

    // 3. 如果启用了验证层，添加调试实用工具扩展
    if (enableValidationLayers) {
      extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    return extensions;  // 返回完整的扩展列表
  }

/**
   * 检查系统是否支持所需的验证层
   * 
   * 该方法验证系统上是否安装了应用程序所需的所有验证层。验证层在开发过程中非常有用，
   * 可以提供额外的调试信息、警告和错误检查。
   * 
   * 实现步骤:
   * 1. 枚举所有可用的验证层
   * 2. 检查每个必需的验证层是否在可用列表中
   * 
   * @return 是否支持所有必需的验证层
   */
  bool ComputeShaderApplication::checkValidationLayerSupport() {
    // 1. 获取可用的验证层数量
    uint32_t layerCount;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

    // 2. 获取所有可用的验证层属性
    std::vector<VkLayerProperties> availableLayers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

    // 3. 检查每个必需的验证层是否可用
    for (const char *layerName : validationLayers) {
      bool layerFound = false;

      // 遍历所有可用层，查找当前必需的层
      for (const auto &layerProperties : availableLayers) {
        if (strcmp(layerName, layerProperties.layerName) == 0) {
          layerFound = true;
          break;  // 找到层后跳出内层循环
        }
      }

      // 如果任何必需的层未找到，则返回false
      if (!layerFound) {
        return false;
      }
    }

    // 所有必需的层都已找到
    return true;
  }

/**
   * 读取二进制文件内容
   * 
   * 该静态方法以二进制模式读取文件内容，主要用于加载编译好的SPIR-V着色器代码。
   * 首先定位到文件末尾获取文件大小，然后读取全部内容到缓冲区。
   * 
   * @param filename 要读取的文件路径
   * @return 包含文件内容的字节向量
   * @throws std::runtime_error 如果文件打开失败
   */
  /**
 * 简化的文件读取函数，使用相对路径或绝对路径
 * 假设着色器文件与可执行文件位于固定的相对位置
 * 
 * @param filename 要读取的文件路径
 * @return 包含文件内容的字节向量
 */
std::vector<char> ComputeShaderApplication::readFile(const std::string &filename) {
    // 尝试多种路径组合，提高兼容性
    std::vector<std::filesystem::path> possiblePaths;
    
    // 1. 直接使用传入的路径
    possiblePaths.emplace_back(filename);
    
    // 2. 如果路径以 "shaders/" 开头，尝试直接使用（相对于可执行文件）
    if (filename.find("shaders/") == 0) {
        possiblePaths.emplace_back(filename);
    }
    
    // 3. 尝试在当前目录下查找
    possiblePaths.emplace_back("./" + filename);
    
    // 4. 尝试在build目录下查找（用于从项目根目录运行的情况）
    possiblePaths.emplace_back("./build/" + filename);
    
    // 遍历所有可能的路径，直到找到存在的文件
    for (const auto& path : possiblePaths) {
        try {
            // 检查文件是否存在
            if (std::filesystem::exists(path)) {
                // 使用C++17 filesystem库获取文件大小
                const auto fileSize = std::filesystem::file_size(path);
                
                // 创建足够大小的缓冲区
                std::vector<char> buffer(fileSize);

                // 打开文件并读取内容
                std::ifstream file(path, std::ios::binary);
                if (!file) {
                    continue;  // 尝试下一个路径
                }
                
                file.read(buffer.data(), fileSize);
                
                return buffer;  // 返回包含文件内容的缓冲区
            }
        } catch (const std::exception&) {
            // 忽略异常，尝试下一个路径
            continue;
        }
    }
    
    // 如果所有路径都失败，抛出异常
    throw std::runtime_error("failed to open file: " + filename + ". Tried paths: " + 
        possiblePaths[0].string() + ", " + 
        possiblePaths[1].string() + ", " + 
        possiblePaths[2].string() + ", " + 
        possiblePaths[3].string());
  }

  /**
   * Vulkan调试回调函数
   * 
   * 该静态方法是Vulkan验证层的消息处理回调函数，当验证层检测到潜在问题时会被调用。
   * 它将调试消息输出到标准错误流，帮助开发者识别和修复Vulkan使用过程中的问题。
   * 
   * @param messageSeverity 消息严重程度标志（如错误、警告、信息等）
   * @param messageType 消息类型标志（如常规、验证、性能等）
   * @param pCallbackData 包含详细消息信息的数据结构指针
   * @param pUserData 用户自定义数据指针（在本实现中未使用）
   * @return VK_FALSE 表示消息已处理，继续执行
   */
  VKAPI_ATTR VkBool32 VKAPI_CALL
  ComputeShaderApplication::debugCallback(
      VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,  // 消息严重程度
      VkDebugUtilsMessageTypeFlagsEXT messageType,  // 消息类型
      const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData,  // 回调数据
      void *pUserData)  // 用户数据
  {
    // 将验证层消息输出到标准错误流
    std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

    // 返回VK_FALSE表示即使处理了消息，程序也应该继续执行
    // 返回VK_TRUE会导致应用程序终止
    return VK_FALSE;
  }


