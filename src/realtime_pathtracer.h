#pragma once

#include "vulkan_context.h"
#include "simple_scene.h"
#include <memory>
#include <vector>

class RealtimePathtracer {
public:
    RealtimePathtracer(int width, int height);
    ~RealtimePathtracer();
    
    // Main interface
    bool initialize();
    void renderFrame();
    void handleInput();
    void cleanup();
    
    // Scene management
    void loadScene(const SimpleScene& scene);
    void updateCamera(const Camera& camera);
    
    // Settings
    void setMaxBounces(int bounces) { maxBounces = bounces; }
    void setProgressive(bool enabled) { progressiveMode = enabled; }
    void resetAccumulation() { frameCount = 0; }
    
private:
    // Core Vulkan objects
    std::unique_ptr<VulkanContext> vulkanContext;
    
    // Window and display
    int windowWidth, windowHeight;
    
    // Graphics pipeline objects
    VkRenderPass renderPass;
    VkPipelineLayout pipelineLayout;
    VkPipeline graphicsPipeline;
    VkFramebuffer framebuffer;
    
    // Vertex buffer for fullscreen quad
    VkBuffer vertexBuffer;
    VkDeviceMemory vertexMemory;
    
    // Uniform buffers
    VkBuffer cameraBuffer;
    VkDeviceMemory cameraMemory;
    VkBuffer paramsBuffer;
    VkDeviceMemory paramsMemory;
    VkBuffer materialsBuffer;
    VkDeviceMemory materialsMemory;
    VkBuffer spheresBuffer;
    VkDeviceMemory spheresMemory;
    VkBuffer trianglesBuffer;
    VkDeviceMemory trianglesMemory;
    
    // Accumulation textures for progressive rendering
    VkImage accumulationImage;
    VkDeviceMemory accumulationMemory;
    VkImageView accumulationView;
    VkImage outputImage;
    VkDeviceMemory outputMemory;
    VkImageView outputView;
    
    // Descriptor sets
    VkDescriptorSetLayout descriptorSetLayout;
    VkDescriptorPool descriptorPool;
    VkDescriptorSet descriptorSet;
    
    // Scene data
    SimpleScene currentScene;
    bool sceneLoaded;
    
    // Rendering parameters
    int maxBounces;
    bool progressiveMode;
    int frameCount;
    
    // Performance tracking
    double lastFrameTime;
    double averageFPS;
    int totalSamples;
    
    // Helper methods
    bool createGraphicsPipeline();
    bool createFramebuffer();
    bool createVertexBuffer();
    bool createUniformBuffers();
    bool createAccumulationTextures();
    bool createDescriptorSets();
    void updateUniforms();
    void drawImGui();
    
    // Cleanup helpers
    void cleanupBuffers();
    void cleanupTextures();
    void cleanupPipeline();
}; 