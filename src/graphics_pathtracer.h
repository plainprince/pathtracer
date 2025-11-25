#pragma once

#include "vulkan_context.h"
#include "simple_scene.h"
#include "bvh.h"
#include <memory>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>

class GraphicsPathtracer {
public:
    GraphicsPathtracer(int width = 800, int height = 600);
    ~GraphicsPathtracer();
    
    bool initialize();
    void setScene(const SimpleScene& scene);
    std::vector<float> render(uint32_t samples = 32);
    std::vector<float> renderRealTime(uint32_t samples); // EPIC terminal pathtracing!
    void cleanup();
    
    void setSamples(uint32_t samples) { this->samples = samples; }
    void setMaxDepth(uint32_t depth) { maxDepth = depth; }
    
private:
    int width, height;
    uint32_t samples;
    uint32_t maxDepth;
    
    std::unique_ptr<VulkanContext> vulkanContext;
    
    // Graphics pipeline objects
    VkRenderPass renderPass;
    VkPipelineLayout pipelineLayout;
    VkPipeline graphicsPipeline;
    VkFramebuffer framebuffer;
    
    // Render target
    VkImage colorImage;
    VkDeviceMemory colorImageMemory;
    VkImageView colorImageView;
    
    // Vertex buffer for fullscreen quad
    VkBuffer vertexBuffer;
    VkDeviceMemory vertexMemory;
    
    // Uniform buffers  
    VkBuffer cameraBuffer, paramsBuffer, materialsBuffer, spheresBuffer, trianglesBuffer;
    VkDeviceMemory cameraMemory, paramsMemory, materialsMemory, spheresMemory, trianglesMemory;
    
    // BVH buffers
    VkBuffer bvhNodesBuffer;
    VkDeviceMemory bvhNodesMemory;
    
    // BVH acceleration structure
    std::unique_ptr<BVH> bvh;
    
    // Command buffer pool for readback operations (prevent allocation overhead)
    VkCommandBuffer readbackCommandBuffer;
    bool commandBufferInitialized;
    
    // Descriptor sets
    VkDescriptorSetLayout descriptorSetLayout;
    VkDescriptorPool descriptorPool;
    VkDescriptorSet descriptorSet;
    
    // Scene data
    SimpleScene currentScene;
    bool sceneLoaded;
    RenderParams renderParams;
    
    // Real-time terminal preview
    std::vector<float> currentFrame;
    std::vector<float> accumulatedFrame;
    std::atomic<uint32_t> currentSample;
    std::mutex frameMutex;
    std::atomic<bool> renderingActive;
    std::thread displayThread;
    
    // Helper methods
    bool createRenderPass();
    bool createRenderTarget();
    bool createVertexBuffer();
    bool createUniformBuffers();
    bool createDescriptorSets();
    bool createGraphicsPipeline();
    bool createFramebuffer();
    void updateUniforms();
    void uploadBVHToGPU();  // Upload BVH data to device-local memory
    void executeGraphicsRender(); // ACTUAL GPU rendering
    std::vector<float> readRenderTarget();
    std::vector<float> readRenderTargetWithStagingBuffer(VkBuffer stagingBuffer, VkDeviceMemory stagingMemory); // MEMORY-SAFE version
    
    // Real-time terminal preview (private helpers)
    void startTerminalDisplay();
    void stopTerminalDisplay();
    void displayFrameInTerminal();
}; 