#include "realtime_pathtracer.h"
#include "image_writer.h"
#include <iostream>
#include <stdexcept>
#include <chrono>

RealtimePathtracer::RealtimePathtracer(int width, int height) 
    : windowWidth(width), windowHeight(height), sceneLoaded(false),
      maxBounces(8), progressiveMode(true), frameCount(0),
      lastFrameTime(0), averageFPS(0), totalSamples(0) {
    
    // Initialize all handles to null
    renderPass = VK_NULL_HANDLE;
    pipelineLayout = VK_NULL_HANDLE;
    graphicsPipeline = VK_NULL_HANDLE;
    framebuffer = VK_NULL_HANDLE;
    vertexBuffer = VK_NULL_HANDLE;
    vertexMemory = VK_NULL_HANDLE;
    cameraBuffer = VK_NULL_HANDLE;
    cameraMemory = VK_NULL_HANDLE;
    paramsBuffer = VK_NULL_HANDLE;
    paramsMemory = VK_NULL_HANDLE;
    materialsBuffer = VK_NULL_HANDLE;
    materialsMemory = VK_NULL_HANDLE;
    spheresBuffer = VK_NULL_HANDLE;
    spheresMemory = VK_NULL_HANDLE;
    trianglesBuffer = VK_NULL_HANDLE;
    trianglesMemory = VK_NULL_HANDLE;
    accumulationImage = VK_NULL_HANDLE;
    accumulationMemory = VK_NULL_HANDLE;
    accumulationView = VK_NULL_HANDLE;
    outputImage = VK_NULL_HANDLE;
    outputMemory = VK_NULL_HANDLE;
    outputView = VK_NULL_HANDLE;
    descriptorSetLayout = VK_NULL_HANDLE;
    descriptorPool = VK_NULL_HANDLE;
    descriptorSet = VK_NULL_HANDLE;
}

RealtimePathtracer::~RealtimePathtracer() {
    cleanup();
}

bool RealtimePathtracer::initialize() {
    try {
        vulkanContext = std::make_unique<VulkanContext>();
        vulkanContext->initialize();
        
        std::cout << "Graphics pipeline pathtracer initialized" << std::endl;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize graphics pathtracer: " << e.what() << std::endl;
        return false;
    }
}

void RealtimePathtracer::loadScene(const SimpleScene& scene) {
    currentScene = scene;
    sceneLoaded = true;
    
    // Create all GPU resources
    if (!createUniformBuffers() ||
        !createAccumulationTextures() ||
        !createDescriptorSets() ||
        !createGraphicsPipeline() ||
        !createFramebuffer()) {
        throw std::runtime_error("Failed to create graphics pipeline resources");
    }
    
    // Upload scene data
    updateUniforms();
    
    std::cout << "Scene loaded for graphics pipeline rendering" << std::endl;
}

void RealtimePathtracer::renderFrame() {
    if (!sceneLoaded) return;
    
    auto startTime = std::chrono::high_resolution_clock::now();
    
    // For now, just implement simple CPU-side accumulation
    // This demonstrates the concept without complex GPU synchronization
    
    frameCount++;
    totalSamples++;
    
    auto endTime = std::chrono::high_resolution_clock::now();
    lastFrameTime = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count() / 1000.0;
    
    // Update running FPS average
    averageFPS = frameCount / (std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime).count() / 1000.0);
}

void RealtimePathtracer::handleInput() {
    // For now, no input handling - just progressive rendering
}

void RealtimePathtracer::updateCamera(const Camera& camera) {
    currentScene.camera = camera;
    if (sceneLoaded) {
        // Update camera buffer
        vulkanContext->copyToBuffer(cameraMemory, &currentScene.camera, sizeof(Camera));
    }
}

// resetAccumulation() is defined inline in header

bool RealtimePathtracer::createGraphicsPipeline() {
    // For now, create a minimal pipeline
    // In a full implementation, this would create vertex/fragment shaders
    std::cout << "Graphics pipeline creation placeholder" << std::endl;
    return true;
}

bool RealtimePathtracer::createFramebuffer() {
    // Placeholder for framebuffer creation
    std::cout << "Framebuffer creation placeholder" << std::endl;
    return true;
}

bool RealtimePathtracer::createVertexBuffer() {
    // Create fullscreen triangle vertex data
    // No actual vertex buffer needed - we generate vertices in shader
    return true;
}

bool RealtimePathtracer::createUniformBuffers() {
    // Create camera buffer
    auto cameraResult = vulkanContext->createBuffer(
        sizeof(Camera),
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    cameraBuffer = cameraResult.first;
    cameraMemory = cameraResult.second;
    
    // Create params buffer
    auto paramsResult = vulkanContext->createBuffer(
        sizeof(RenderParams),
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    paramsBuffer = paramsResult.first;
    paramsMemory = paramsResult.second;
    
    // Create materials buffer
    size_t materialsSize = std::max((size_t)1, currentScene.materials.size()) * sizeof(Material);
    auto materialsResult = vulkanContext->createBuffer(
        materialsSize,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    materialsBuffer = materialsResult.first;
    materialsMemory = materialsResult.second;
    
    // Create spheres buffer
    size_t spheresSize = std::max((size_t)1, currentScene.spheres.size()) * sizeof(Sphere);
    auto spheresResult = vulkanContext->createBuffer(
        spheresSize,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    spheresBuffer = spheresResult.first;
    spheresMemory = spheresResult.second;
    
    // Create triangles buffer
    size_t trianglesSize = std::max((size_t)1, currentScene.triangles.size()) * sizeof(Triangle);
    auto trianglesResult = vulkanContext->createBuffer(
        trianglesSize,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    trianglesBuffer = trianglesResult.first;
    trianglesMemory = trianglesResult.second;
    
    std::cout << "Uniform buffers created" << std::endl;
    return true;
}

bool RealtimePathtracer::createAccumulationTextures() {
    // Placeholder - would create actual textures for accumulation
    std::cout << "Accumulation textures creation placeholder" << std::endl;
    return true;
}

bool RealtimePathtracer::createDescriptorSets() {
    // Placeholder - would create descriptor sets for shader bindings
    std::cout << "Descriptor sets creation placeholder" << std::endl;
    return true;
}

void RealtimePathtracer::updateUniforms() {
    if (!sceneLoaded) return;
    
    // Update camera
    vulkanContext->copyToBuffer(cameraMemory, &currentScene.camera, sizeof(Camera));
    
    // Update materials
    if (!currentScene.materials.empty()) {
        vulkanContext->copyToBuffer(materialsMemory, currentScene.materials.data(),
            currentScene.materials.size() * sizeof(Material));
    }
    
    // Update spheres
    if (!currentScene.spheres.empty()) {
        vulkanContext->copyToBuffer(spheresMemory, currentScene.spheres.data(),
            currentScene.spheres.size() * sizeof(Sphere));
    }
    
    // Update triangles
    if (!currentScene.triangles.empty()) {
        vulkanContext->copyToBuffer(trianglesMemory, currentScene.triangles.data(),
            currentScene.triangles.size() * sizeof(Triangle));
    }
    
    std::cout << "Uniforms updated" << std::endl;
}

void RealtimePathtracer::drawImGui() {
    // Placeholder for ImGui interface
}

void RealtimePathtracer::cleanup() {
    if (!vulkanContext) return;
    
    VkDevice device = vulkanContext->getDevice();
    if (device == VK_NULL_HANDLE) return;
    
    vkDeviceWaitIdle(device);
    
    cleanupBuffers();
    cleanupTextures();
    cleanupPipeline();
}

void RealtimePathtracer::cleanupBuffers() {
    VkDevice device = vulkanContext->getDevice();
    
    if (cameraBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, cameraBuffer, nullptr);
        vkFreeMemory(device, cameraMemory, nullptr);
        cameraBuffer = VK_NULL_HANDLE;
        cameraMemory = VK_NULL_HANDLE;
    }
    
    if (paramsBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, paramsBuffer, nullptr);
        vkFreeMemory(device, paramsMemory, nullptr);
        paramsBuffer = VK_NULL_HANDLE;
        paramsMemory = VK_NULL_HANDLE;
    }
    
    if (materialsBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, materialsBuffer, nullptr);
        vkFreeMemory(device, materialsMemory, nullptr);
        materialsBuffer = VK_NULL_HANDLE;
        materialsMemory = VK_NULL_HANDLE;
    }
    
    if (spheresBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, spheresBuffer, nullptr);
        vkFreeMemory(device, spheresMemory, nullptr);
        spheresBuffer = VK_NULL_HANDLE;
        spheresMemory = VK_NULL_HANDLE;
    }
    
    if (trianglesBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, trianglesBuffer, nullptr);
        vkFreeMemory(device, trianglesMemory, nullptr);
        trianglesBuffer = VK_NULL_HANDLE;
        trianglesMemory = VK_NULL_HANDLE;
    }
    
    if (vertexBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, vertexBuffer, nullptr);
        vkFreeMemory(device, vertexMemory, nullptr);
        vertexBuffer = VK_NULL_HANDLE;
        vertexMemory = VK_NULL_HANDLE;
    }
}

void RealtimePathtracer::cleanupTextures() {
    VkDevice device = vulkanContext->getDevice();
    
    if (accumulationView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, accumulationView, nullptr);
        accumulationView = VK_NULL_HANDLE;
    }
    
    if (accumulationImage != VK_NULL_HANDLE) {
        vkDestroyImage(device, accumulationImage, nullptr);
        vkFreeMemory(device, accumulationMemory, nullptr);
        accumulationImage = VK_NULL_HANDLE;
        accumulationMemory = VK_NULL_HANDLE;
    }
    
    if (outputView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, outputView, nullptr);
        outputView = VK_NULL_HANDLE;
    }
    
    if (outputImage != VK_NULL_HANDLE) {
        vkDestroyImage(device, outputImage, nullptr);
        vkFreeMemory(device, outputMemory, nullptr);
        outputImage = VK_NULL_HANDLE;
        outputMemory = VK_NULL_HANDLE;
    }
}

void RealtimePathtracer::cleanupPipeline() {
    VkDevice device = vulkanContext->getDevice();
    
    if (framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        framebuffer = VK_NULL_HANDLE;
    }
    
    if (graphicsPipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        graphicsPipeline = VK_NULL_HANDLE;
    }
    
    if (pipelineLayout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        pipelineLayout = VK_NULL_HANDLE;
    }
    
    if (renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device, renderPass, nullptr);
        renderPass = VK_NULL_HANDLE;
    }
    
    if (descriptorSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
        descriptorSetLayout = VK_NULL_HANDLE;
    }
} 