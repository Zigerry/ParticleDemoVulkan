#pragma once

// 让 GLFW 顺带帮忙 include Vulkan
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// ======================
// 辅助结构体声明
// ======================

#include "VulkanStructs.h"

// UBO
struct UniformBufferObject {
    float deltaTime = 1.0f;
};

// 粒子结构
struct Particle {
    glm::vec2 position;
    glm::vec2 velocity;
    glm::vec4 color;

    static VkVertexInputBindingDescription getBindingDescription();
    static std::array<VkVertexInputAttributeDescription, 3> getAttributeDescriptions();
};

// ======================
// 主应用类声明
// ======================

class ComputeShaderApplication {
public:
    void run();

private:
    // ---- 窗口相关 ----
    GLFWwindow* window = nullptr;

    // ---- Vulkan 核心对象 ----
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;

    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;

    VkQueue graphicsQueue = VK_NULL_HANDLE;
    VkQueue computeQueue  = VK_NULL_HANDLE;
    VkQueue presentQueue  = VK_NULL_HANDLE;

    // ---- 交换链、RenderPass、Pipeline 等 ----
    VkSwapchainKHR swapChain = VK_NULL_HANDLE;
    std::vector<VkImage> swapChainImages;
    VkFormat swapChainImageFormat{};
    VkExtent2D swapChainExtent{};
    std::vector<VkImageView> swapChainImageViews;
    std::vector<VkFramebuffer> swapChainFramebuffers;   // GBuffer FBO
    std::vector<VkFramebuffer> presentFramebuffers;     // Present FBO

    VkRenderPass renderPass = VK_NULL_HANDLE;           // GBuffer
    VkRenderPass presentRenderPass = VK_NULL_HANDLE;    // Present
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VkPipeline gBufferPipeline = VK_NULL_HANDLE;
    VkPipeline presentPipeline = VK_NULL_HANDLE;

    // ---- 描述符集布局、管线布局和采样器 ----
    VkDescriptorSetLayout computeDescriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorSetLayout graphicsDescriptorSetLayout = VK_NULL_HANDLE;
    VkPipelineLayout computePipelineLayout = VK_NULL_HANDLE;
    VkPipeline computePipeline = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;

    // GBuffer 双缓冲：每帧 2 张图（color + velocity）
    static constexpr int MAX_FRAMES_IN_FLIGHT = 2;
    std::array<VkImage,       MAX_FRAMES_IN_FLIGHT * 2> gBufferImages{};
    std::array<VkImageView,   MAX_FRAMES_IN_FLIGHT * 2> gBufferImageViews{};
    std::array<VkDeviceMemory,MAX_FRAMES_IN_FLIGHT * 2> gBufferMemory{};

    // 命令池 & 命令缓冲
    VkCommandPool commandPool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> commandBuffers;          // GBuffer
    std::vector<VkCommandBuffer> presentCommandBuffers;   // Present
    std::vector<VkCommandBuffer> computeCommandBuffers;   // Compute

    // 粒子双缓冲
    std::vector<VkBuffer>       shaderStorageBuffers;
    std::vector<VkDeviceMemory> shaderStorageBuffersMemory;
    uint32_t particleFrontIndex = 0;
    uint32_t particleBackIndex  = 1;

    // UBO
    std::vector<VkBuffer>       uniformBuffers;
    std::vector<VkDeviceMemory> uniformBuffersMemory;
    std::vector<void*>          uniformBuffersMapped;

    // 描述符
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> computeDescriptorSets;
    std::vector<VkDescriptorSet> graphicsDescriptorSets;

    // 同步原语
    std::vector<VkSemaphore> imageAvailableSemaphores;
    std::vector<VkSemaphore> renderFinishedSemaphores;
    std::vector<VkSemaphore> computeFinishedSemaphores;
    std::vector<VkSemaphore> presentFinishedSemaphores;
    std::vector<VkFence>     inFlightFences;
    std::vector<VkFence>     computeInFlightFences;
    uint32_t currentFrame = 0;

    // 时间相关
    float  lastFrameTime = 0.0f;
    double lastTime      = 0.0;

    // 状态标志
    bool framebufferResized   = false;
    bool firstFrame           = true;
    bool gBufferInitialized   = false;

private:
    // ==== 回调 ====
    static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

    // ==== 顶层流程 ====
    void initWindow();
    void initVulkan();
    void mainLoop();
    void cleanup();
    void cleanupSwapChain();
    void recreateSwapChain();

    // ==== Vulkan 初始化 ====
    void createInstance();
    void setupDebugMessenger();
    void createSurface();
    void pickPhysicalDevice();
    void createLogicalDevice();

    void createSwapChain();
    void createImageViews();
    void createRenderPass();
    void createPresentRenderPass();
    void createGBuffers();
    void createFramebuffers();
    void createCommandPool();

    void createComputeDescriptorSetLayout();
    void createGraphicsDescriptorSetLayout();
    void createGraphicsPipeline();
    void createComputePipeline();

    void createShaderStorageBuffers();
    void createUniformBuffers();
    void createDescriptorPool();
    void createGraphicsDescriptorSets();
    void createComputeDescriptorSets();

    void createCommandBuffers();
    void createPresentCommandBuffers();
    void createComputeCommandBuffers();
    void createSyncObjects();

    // ==== 资源辅助 ====
    void createImage(uint32_t width, uint32_t height, VkFormat format,
                     VkImageTiling tiling, VkImageUsageFlags usage,
                     VkMemoryPropertyFlags properties,
                     VkImage& image, VkDeviceMemory& imageMemory);

    void createImageView(VkImage image, VkFormat format,
                         VkImageAspectFlags aspectFlags,
                         VkImageView& imageView);

    void createBuffer(VkDeviceSize size, VkBufferUsageFlags usage,
                      VkMemoryPropertyFlags properties,
                      VkBuffer& buffer, VkDeviceMemory& bufferMemory);

    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);

    // ==== 命令录制 ====
    void recordGBufferCommandBuffer(VkCommandBuffer commandBuffer);
    void recordPresentCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
    void recordComputeCommandBuffer(VkCommandBuffer commandBuffer);

    // ==== 每帧更新 ====
    void updateUniformBuffer(uint32_t currentFrame);
    void updateComputeParticleDescriptors(uint32_t frameIndex);
    void updateComputeImagesForFrame(uint32_t frameIndex);
    void drawFrame();

    // ==== 杂项工具 ====
    VkShaderModule createShaderModule(const std::vector<char>& code);

    VkSurfaceFormatKHR chooseSwapSurfaceFormat(
        const std::vector<VkSurfaceFormatKHR>& availableFormats);
    VkPresentModeKHR chooseSwapPresentMode(
        const std::vector<VkPresentModeKHR>& availablePresentModes);
    VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities);
    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device);
    bool isDeviceSuitable(VkPhysicalDevice device);
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device);
    std::vector<const char*> getRequiredExtensions();
    bool checkValidationLayerSupport();

    void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);

    // 文件读取（原来就是 static）
    static std::vector<char> readFile(const std::string& filename);

    // validation layer 回调（原来就是 static）
    static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
        VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT        messageType,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void* pUserData);
};

