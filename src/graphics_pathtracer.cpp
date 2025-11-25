#include "graphics_pathtracer.h"
#include "image_writer.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <thread>
#include <chrono>

// Helper math functions
Vec3 operator-(const Vec3& a, const Vec3& b) {
    return Vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

Vec3 normalize(const Vec3& v) {
    float len = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
    if (len > 0.0f) return Vec3(v.x/len, v.y/len, v.z/len);
    return Vec3(0, 0, 0);
}

float length(const Vec3& v) {
    return sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
}

Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

GraphicsPathtracer::GraphicsPathtracer(int width, int height) 
    : width(width), height(height), samples(32), maxDepth(8), sceneLoaded(false),
      currentSample(0), renderingActive(false) {
    
    // Initialize render parameters
    renderParams.width = width;
    renderParams.height = height;
    renderParams.sample_count = 1;
    renderParams.max_depth = maxDepth;
    renderParams.frame = 0;
    renderParams.tile_offset_x = 0;
    renderParams.tile_offset_y = 0;
    renderParams.full_width = width;
    renderParams.full_height = height;
    
    // Initialize handles
    renderPass = VK_NULL_HANDLE;
    pipelineLayout = VK_NULL_HANDLE;
    graphicsPipeline = VK_NULL_HANDLE;
    framebuffer = VK_NULL_HANDLE;
    colorImage = VK_NULL_HANDLE;
    colorImageMemory = VK_NULL_HANDLE;
    colorImageView = VK_NULL_HANDLE;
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
    bvhNodesBuffer = VK_NULL_HANDLE;
    bvhNodesMemory = VK_NULL_HANDLE;
    readbackCommandBuffer = VK_NULL_HANDLE;
    commandBufferInitialized = false;
    descriptorSetLayout = VK_NULL_HANDLE;
    descriptorPool = VK_NULL_HANDLE;
    descriptorSet = VK_NULL_HANDLE;
    
    // BVH acceleration structure
    std::unique_ptr<BVH> bvh;
    
    // Command buffer pool for readback operations (prevent allocation overhead)
    VkCommandBuffer readbackCommandBuffer;
    bool commandBufferInitialized;
    
    // Descriptor sets
}

GraphicsPathtracer::~GraphicsPathtracer() {
    stopTerminalDisplay();
    cleanup();
}

bool GraphicsPathtracer::initialize() {
    try {
        vulkanContext = std::make_unique<VulkanContext>();
        vulkanContext->initialize();
        
        std::cout << "Graphics pathtracer initialized successfully" << std::endl;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize graphics pathtracer: " << e.what() << std::endl;
        return false;
    }
}

void GraphicsPathtracer::setScene(const SimpleScene& scene) {
    currentScene = scene;
    
    std::cout << "Scene loaded - materials: " << scene.materials.size() 
              << ", spheres: " << scene.spheres.size() 
              << ", triangles: " << scene.triangles.size() << std::endl;
    
    // Build BVH BEFORE creating buffers if we have triangles
    if (!scene.triangles.empty()) { // RE-ENABLE BVH WITH FIXED POSITIONING
        std::cout << "Building BVH for " << scene.triangles.size() << " triangles..." << std::endl;
        bvh = std::make_unique<BVH>();
        bvh->build(scene.triangles);
        
        // currentScene.triangles = bvh->getOrderedTriangles(); // DISABLE FOR DEBUGGING
        currentScene.triangles = bvh->getOrderedTriangles(); // ENABLE TRIANGLE REORDERING FOR BVH CONSISTENCY
        std::cout << "BVH built: " << bvh->getNodeCount() << " nodes, max depth: " 
                  << bvh->getMaxDepth() << ", build time: " << bvh->getBuildTime() << "ms" << std::endl;
        std::cout << "Triangle reordering ENABLED for BVH consistency" << std::endl;
    }
    
    sceneLoaded = true;
    
    // Create all the graphics pipeline resources AFTER BVH is built
    if (!createRenderPass() ||
        !createRenderTarget() ||
        !createVertexBuffer() ||
        !createUniformBuffers() ||
        !createDescriptorSets() ||
        !createGraphicsPipeline() ||
        !createFramebuffer()) {
        throw std::runtime_error("Failed to create graphics pipeline resources");
    }
    
    std::cout << "    Graphics pipeline created successfully" << std::endl;
    
    // Pre-allocate command buffer for readback operations
    VkDevice device = vulkanContext->getDevice();
    VkCommandPool commandPool = vulkanContext->getCommandPool();
    
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;
    
    if (vkAllocateCommandBuffers(device, &allocInfo, &readbackCommandBuffer) == VK_SUCCESS) {
        commandBufferInitialized = true;
        std::cout << "Pre-allocated readback command buffer for memory efficiency" << std::endl;
    }
}

std::vector<float> GraphicsPathtracer::render(uint32_t samples) {
    if (!sceneLoaded) {
        throw std::runtime_error("No scene loaded");
    }
    
    std::cout << "PROGRESSIVE GPU PATHTRACING - " << samples << " samples (1 sample per GPU call)..." << std::endl;
    
    std::vector<float> accumulatedPixels(width * height * 4, 0.0f);
    
    // CRITICAL: Create OPTIMIZED staging buffer ONCE and reuse for all samples
    VkDevice device = vulkanContext->getDevice();
    VkDeviceSize imageSize = width * height * 4 * sizeof(float);
    
    // Use cached coherent memory for better performance
    auto stagingResult = vulkanContext->createBuffer(
        imageSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT
    );
    VkBuffer stagingBuffer = stagingResult.first;
    VkDeviceMemory stagingMemory = stagingResult.second;
    
    std::cout << "Created optimized staging buffer: " << imageSize << " bytes" << std::endl;
    
    // Memory usage summary
    size_t totalGPUMemory = 0;
    totalGPUMemory += imageSize; // Staging buffer
    totalGPUMemory += width * height * 4 * sizeof(float); // Color attachment
    if (bvh && !bvh->getNodes().empty()) {
        totalGPUMemory += bvh->getNodes().size() * sizeof(BVHNode); // BVH
    }
    totalGPUMemory += currentScene.triangles.size() * sizeof(Triangle); // Triangles
    std::cout << "Total GPU memory usage: ~" << (totalGPUMemory / 1024 / 1024) << " MB" << std::endl;
    
    // RENDER ONE SAMPLE AT A TIME (perfect for real-time progressive rendering!)
    for (uint32_t sample = 0; sample < samples; sample++) {
        // Set to exactly 1 sample per GPU call
        this->samples = 1;
        
        // CRITICAL: Update frame number to seed RNG differently for each sample!
        renderParams.frame = sample;
        renderParams.sample_count = 1;
        
        if (sample % 10 == 0 || sample < 10) {
            std::cout << "Sample " << (sample + 1) << "/" << samples << " (Frame: " << renderParams.frame << ")" << std::endl;
        }
        
        // Update uniforms for this sample with new frame number
        updateUniforms();
        
        // Execute GPU render for this single sample
        executeGraphicsRender();
        
        // Wait for GPU to finish this sample
        VkQueue queue = vulkanContext->getComputeQueue();
        vkQueueWaitIdle(queue);
        vkDeviceWaitIdle(device);
        
        // Read single sample result and accumulate on CPU
        std::vector<float> samplePixels = readRenderTargetWithStagingBuffer(stagingBuffer, stagingMemory);
        
        // CPU ACCUMULATION: Add this sample to the running total
        for (size_t i = 0; i < accumulatedPixels.size(); i++) {
            accumulatedPixels[i] += samplePixels[i];
        }
        
        // Clean up single sample data immediately
        samplePixels.clear();
        samplePixels.shrink_to_fit();
        
        // NO DELAY needed - single samples are super light on GPU!
    }
    
    // CRITICAL: Clean up staging buffer after all samples
    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);
    
    // Average all accumulated samples
    float totalSamplesFloat = float(samples);
    for (size_t i = 0; i < accumulatedPixels.size(); i++) {
        accumulatedPixels[i] /= totalSamplesFloat;
    }
    
    std::cout << "Progressive rendering completed - " << samples << " samples accumulated on CPU!" << std::endl;
    
    return accumulatedPixels;
}

void GraphicsPathtracer::cleanup() {
    VkDevice device = vulkanContext->getDevice();
    
    if (graphicsPipeline != VK_NULL_HANDLE) {
        vkDestroyPipeline(device, graphicsPipeline, nullptr);
        graphicsPipeline = VK_NULL_HANDLE;
    }
    
    if (pipelineLayout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
        pipelineLayout = VK_NULL_HANDLE;
    }
    
    if (framebuffer != VK_NULL_HANDLE) {
        vkDestroyFramebuffer(device, framebuffer, nullptr);
        framebuffer = VK_NULL_HANDLE;
    }
    
    if (colorImageView != VK_NULL_HANDLE) {
        vkDestroyImageView(device, colorImageView, nullptr);
        colorImageView = VK_NULL_HANDLE;
    }
    
    if (colorImage != VK_NULL_HANDLE) {
        vkDestroyImage(device, colorImage, nullptr);
        colorImage = VK_NULL_HANDLE;
    }
    
    if (colorImageMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, colorImageMemory, nullptr);
        colorImageMemory = VK_NULL_HANDLE;
    }
    
    if (renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device, renderPass, nullptr);
        renderPass = VK_NULL_HANDLE;
    }
    
    if (descriptorSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);
        descriptorSetLayout = VK_NULL_HANDLE;
    }
    
    if (vertexBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, vertexBuffer, nullptr);
        vertexBuffer = VK_NULL_HANDLE;
    }
    
    if (vertexMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, vertexMemory, nullptr);
        vertexMemory = VK_NULL_HANDLE;
    }
    
    // Clean up uniform buffers
    if (cameraBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, cameraBuffer, nullptr);
        cameraBuffer = VK_NULL_HANDLE;
    }
    if (cameraMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, cameraMemory, nullptr);
        cameraMemory = VK_NULL_HANDLE;
    }
    
    if (paramsBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, paramsBuffer, nullptr);
        paramsBuffer = VK_NULL_HANDLE;
    }
    if (paramsMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, paramsMemory, nullptr);
        paramsMemory = VK_NULL_HANDLE;
    }
    
    if (materialsBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, materialsBuffer, nullptr);
        materialsBuffer = VK_NULL_HANDLE;
    }
    if (materialsMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, materialsMemory, nullptr);
        materialsMemory = VK_NULL_HANDLE;
    }
    
    if (spheresBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, spheresBuffer, nullptr);
        spheresBuffer = VK_NULL_HANDLE;
    }
    if (spheresMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, spheresMemory, nullptr);
        spheresMemory = VK_NULL_HANDLE;
    }
    
    if (trianglesBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, trianglesBuffer, nullptr);
        trianglesBuffer = VK_NULL_HANDLE;
    }
    if (trianglesMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, trianglesMemory, nullptr);
        trianglesMemory = VK_NULL_HANDLE;
    }
    
    if (bvhNodesBuffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, bvhNodesBuffer, nullptr);
        bvhNodesBuffer = VK_NULL_HANDLE;
    }
    if (bvhNodesMemory != VK_NULL_HANDLE) {
        vkFreeMemory(device, bvhNodesMemory, nullptr);
        bvhNodesMemory = VK_NULL_HANDLE;
    }
    
    // Clean up pre-allocated command buffer
    if (readbackCommandBuffer != VK_NULL_HANDLE && commandBufferInitialized) {
        VkCommandPool commandPool = vulkanContext->getCommandPool();
        vkFreeCommandBuffers(device, commandPool, 1, &readbackCommandBuffer);
        readbackCommandBuffer = VK_NULL_HANDLE;
        commandBufferInitialized = false;
    }
}

bool GraphicsPathtracer::createRenderPass() {
    std::cout << "Creating render pass..." << std::endl;
    
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = VK_FORMAT_R32G32B32A32_SFLOAT;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;

    VkDevice device = vulkanContext->getDevice();
    if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS) {
        std::cerr << "Failed to create render pass!" << std::endl;
        return false;
    }
    
    return true;
}

bool GraphicsPathtracer::createRenderTarget() {
    std::cout << "Creating render target..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    
    // Create color image
    VkImageCreateInfo imageInfo{};
    imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent.width = width;
    imageInfo.extent.height = height;
    imageInfo.extent.depth = 1;
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = VK_FORMAT_R32G32B32A32_SFLOAT;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vkCreateImage(device, &imageInfo, nullptr, &colorImage) != VK_SUCCESS) {
        std::cerr << "Failed to create color image!" << std::endl;
        return false;
    }

    // Allocate memory for color image
    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(device, colorImage, &memRequirements);

    VkMemoryAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = vulkanContext->findMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    if (vkAllocateMemory(device, &allocInfo, nullptr, &colorImageMemory) != VK_SUCCESS) {
        std::cerr << "Failed to allocate color image memory!" << std::endl;
        return false;
    }

    vkBindImageMemory(device, colorImage, colorImageMemory, 0);

    // Create color image view
    VkImageViewCreateInfo viewInfo{};
    viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    viewInfo.image = colorImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = VK_FORMAT_R32G32B32A32_SFLOAT;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.baseMipLevel = 0;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.baseArrayLayer = 0;
    viewInfo.subresourceRange.layerCount = 1;

    if (vkCreateImageView(device, &viewInfo, nullptr, &colorImageView) != VK_SUCCESS) {
        std::cerr << "Failed to create color image view!" << std::endl;
        return false;
    }
    
    return true;
}

bool GraphicsPathtracer::createVertexBuffer() {
    std::cout << "Creating vertex buffer..." << std::endl;
    // Create fullscreen triangle vertices
    struct Vertex {
        float pos[2];
        float texCoord[2];
    };
    
    std::vector<Vertex> vertices = {
        {{-1.0f, -1.0f}, {0.0f, 0.0f}},  // Bottom-left
        {{ 3.0f, -1.0f}, {2.0f, 0.0f}},  // Bottom-right (oversized)
        {{-1.0f,  3.0f}, {0.0f, 2.0f}}   // Top-left (oversized)
    };
    
    auto result = vulkanContext->createBuffer(
        vertices.size() * sizeof(Vertex),
        VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    
    vertexBuffer = result.first;
    vertexMemory = result.second;
    
    vulkanContext->copyToBuffer(vertexMemory, vertices.data(), vertices.size() * sizeof(Vertex));
    
    return true;
}

bool GraphicsPathtracer::createUniformBuffers() {
    std::cout << "Creating uniform buffers..." << std::endl;
    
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
    
    // Create BVH nodes buffer
    if (bvh && !bvh->getNodes().empty()) {
        size_t bvhSize = bvh->getNodes().size() * sizeof(BVHNode);
        // Use device-local memory for BVH (read-only on GPU)
        auto bvhResult = vulkanContext->createBuffer(
            bvhSize,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
        );
        bvhNodesBuffer = bvhResult.first;
        bvhNodesMemory = bvhResult.second;
        
        // Upload BVH data via staging buffer
        VkDeviceSize stagingSize = bvhSize;
        auto stagingResult = vulkanContext->createBuffer(
            stagingSize,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
        );
        VkBuffer stagingBuffer = stagingResult.first;
        VkDeviceMemory stagingMemory = stagingResult.second;
        
        // Copy BVH data to staging buffer
        vulkanContext->copyToBuffer(stagingMemory, bvh->getNodes().data(), bvhSize);
        
        // Copy from staging to device-local buffer
        VkDevice device = vulkanContext->getDevice();
        VkCommandPool commandPool = vulkanContext->getCommandPool();
        
        VkCommandBufferAllocateInfo allocInfo{};
        allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocInfo.commandPool = commandPool;
        allocInfo.commandBufferCount = 1;
        
        VkCommandBuffer commandBuffer;
        vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);
        
        VkCommandBufferBeginInfo beginInfo{};
        beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(commandBuffer, &beginInfo);
        
        VkBufferCopy copyRegion{};
        copyRegion.size = bvhSize;
        vkCmdCopyBuffer(commandBuffer, stagingBuffer, bvhNodesBuffer, 1, &copyRegion);
        
        vkEndCommandBuffer(commandBuffer);
        
        VkSubmitInfo submitInfo{};
        submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submitInfo.commandBufferCount = 1;
        submitInfo.pCommandBuffers = &commandBuffer;
        
        VkQueue queue = vulkanContext->getComputeQueue();
        vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE);
        vkQueueWaitIdle(queue);
        
        // Cleanup staging buffer immediately
        vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        vkDestroyBuffer(device, stagingBuffer, nullptr);
        vkFreeMemory(device, stagingMemory, nullptr);
        
        std::cout << "Created BVH buffer: " << bvh->getNodes().size() << " nodes (" << bvhSize << " bytes) in device-local memory" << std::endl;
    } else {
        // Create minimal empty BVH buffer if no BVH
        auto bvhResult = vulkanContext->createBuffer(
            sizeof(BVHNode),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
        );
        bvhNodesBuffer = bvhResult.first;
        bvhNodesMemory = bvhResult.second;
    }
    
    return true;
}

bool GraphicsPathtracer::createDescriptorSets() {
    std::cout << "Creating descriptor sets..." << std::endl;
    
    // Create descriptor set layout
    std::vector<VkDescriptorSetLayoutBinding> bindings = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // Camera
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // Params
        {2, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // Materials
        {3, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // Spheres
        {4, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // Triangles
        {5, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}   // BVH Nodes
    };
    
    descriptorSetLayout = vulkanContext->createDescriptorSetLayout(bindings);
    descriptorSet = vulkanContext->allocateDescriptorSet(descriptorSetLayout);
    
    // Update descriptor set
    VkDescriptorBufferInfo cameraInfo = {cameraBuffer, 0, sizeof(Camera)};
    VkDescriptorBufferInfo paramsInfo = {paramsBuffer, 0, sizeof(RenderParams)};
    VkDescriptorBufferInfo materialsInfo = {materialsBuffer, 0, VK_WHOLE_SIZE};
    VkDescriptorBufferInfo spheresInfo = {spheresBuffer, 0, VK_WHOLE_SIZE};
    VkDescriptorBufferInfo trianglesInfo = {trianglesBuffer, 0, VK_WHOLE_SIZE};
    VkDescriptorBufferInfo bvhNodesInfo = {bvhNodesBuffer, 0, VK_WHOLE_SIZE};
    
    std::vector<VkWriteDescriptorSet> writes = {
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &cameraInfo, nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 1, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, nullptr, &paramsInfo, nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 2, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &materialsInfo, nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 3, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &spheresInfo, nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 4, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &trianglesInfo, nullptr},
        {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, descriptorSet, 5, 0, 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &bvhNodesInfo, nullptr}
    };
    
    vulkanContext->updateDescriptorSet(descriptorSet, writes);
    
    return true;
}

bool GraphicsPathtracer::createGraphicsPipeline() {
    std::cout << "Creating graphics pipeline..." << std::endl;
    
    // Load shaders
    auto vertShaderCode = vulkanContext->readFile("shaders_compiled/realtime.vert.spv");
    auto fragShaderCode = vulkanContext->readFile("shaders_compiled/realtime.frag.spv");

    VkShaderModule vertShaderModule = vulkanContext->createShaderModule(vertShaderCode);
    VkShaderModule fragShaderModule = vulkanContext->createShaderModule(fragShaderCode);

    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertShaderModule;
    vertShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragShaderModule;
    fragShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {vertShaderStageInfo, fragShaderStageInfo};

    // Vertex input (using fullscreen triangle from vertex shader)
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkVertexInputBindingDescription bindingDescription{};
    bindingDescription.binding = 0;
    bindingDescription.stride = sizeof(float) * 4; // 2 position + 2 texcoord
    bindingDescription.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    VkVertexInputAttributeDescription attributeDescriptions[2];
    attributeDescriptions[0].binding = 0;
    attributeDescriptions[0].location = 0;
    attributeDescriptions[0].format = VK_FORMAT_R32G32_SFLOAT;
    attributeDescriptions[0].offset = 0;

    attributeDescriptions[1].binding = 0;
    attributeDescriptions[1].location = 1;
    attributeDescriptions[1].format = VK_FORMAT_R32G32_SFLOAT;
    attributeDescriptions[1].offset = sizeof(float) * 2;

    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
    vertexInputInfo.vertexAttributeDescriptionCount = 2;
    vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions;

    // Input assembly
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    // Viewport
    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = (float) width;
    viewport.height = (float) height;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;

    VkRect2D scissor{};
    scissor.offset = {0, 0};
    scissor.extent = {(uint32_t)width, (uint32_t)height};

    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.pViewports = &viewport;
    viewportState.scissorCount = 1;
    viewportState.pScissors = &scissor;

    // Rasterizer
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;

    // Multisampling
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // Color blending
    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;

    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    // Pipeline layout
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 1;
    pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;

    VkDevice device = vulkanContext->getDevice();
    if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
        std::cerr << "Failed to create pipeline layout!" << std::endl;
        return false;
    }

    // Graphics pipeline
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;

    if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &graphicsPipeline) != VK_SUCCESS) {
        std::cerr << "Failed to create graphics pipeline!" << std::endl;
        return false;
    }

    // Cleanup shader modules
    vkDestroyShaderModule(device, fragShaderModule, nullptr);
    vkDestroyShaderModule(device, vertShaderModule, nullptr);
    
    return true;
}

bool GraphicsPathtracer::createFramebuffer() {
    std::cout << "Creating framebuffer..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    
    VkImageView attachments[] = { colorImageView };

    VkFramebufferCreateInfo framebufferInfo{};
    framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    framebufferInfo.renderPass = renderPass;
    framebufferInfo.attachmentCount = 1;
    framebufferInfo.pAttachments = attachments;
    framebufferInfo.width = width;
    framebufferInfo.height = height;
    framebufferInfo.layers = 1;

    if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffer) != VK_SUCCESS) {
        std::cerr << "Failed to create framebuffer!" << std::endl;
        return false;
    }
    
    return true;
}

void GraphicsPathtracer::updateUniforms() {
    if (!sceneLoaded) return;
    
    // Update camera
    vulkanContext->copyToBuffer(cameraMemory, &currentScene.camera, sizeof(Camera));
    
    // Update render params (use member variable with proper frame seeding)
    renderParams.sample_count = samples; // Update current sample count
    
    vulkanContext->copyToBuffer(paramsMemory, &renderParams, sizeof(RenderParams));
    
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
    
    // BVH data is already uploaded to device-local memory during buffer creation
    // No need to re-upload BVH data (it's read-only)
}

void GraphicsPathtracer::uploadBVHToGPU() {
    if (!bvh || bvh->getNodes().empty()) {
        std::cout << "No BVH data to upload" << std::endl;
        return;
    }
    
    std::cout << "Uploading BVH data to GPU..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    VkCommandPool commandPool = vulkanContext->getCommandPool();
    
    // Create staging buffer for BVH upload
    size_t bvhSize = bvh->getNodes().size() * sizeof(BVHNode);
    auto stagingResult = vulkanContext->createBuffer(
        bvhSize,
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    VkBuffer stagingBuffer = stagingResult.first;
    VkDeviceMemory stagingMemory = stagingResult.second;
    
    // Copy BVH data to staging buffer
    vulkanContext->copyToBuffer(stagingMemory, bvh->getNodes().data(), bvhSize);
    
    // Copy from staging to device-local buffer
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;
    
    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);
    
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);
    
    VkBufferCopy copyRegion{};
    copyRegion.size = bvhSize;
    vkCmdCopyBuffer(commandBuffer, stagingBuffer, bvhNodesBuffer, 1, &copyRegion);
    
    vkEndCommandBuffer(commandBuffer);
    
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;
    
    VkQueue queue = vulkanContext->getComputeQueue();
    vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue);
    
    // Cleanup staging buffer
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);
    
    std::cout << "BVH data uploaded to GPU successfully!" << std::endl;
}

// Triangle intersection using Möller-Trumbore algorithm
bool intersectTriangle(const Vec3& rayOrigin, const Vec3& rayDir, const Triangle& tri, float& t) {
    Vec3 edge1 = Vec3(tri.v1.x - tri.v0.x, tri.v1.y - tri.v0.y, tri.v1.z - tri.v0.z);
    Vec3 edge2 = Vec3(tri.v2.x - tri.v0.x, tri.v2.y - tri.v0.y, tri.v2.z - tri.v0.z);
    
    Vec3 h = cross(rayDir, edge2);
    float a = dot(edge1, h);
    
    if (a > -0.00001f && a < 0.00001f) return false;
    
    float f = 1.0f / a;
    Vec3 s = Vec3(rayOrigin.x - tri.v0.x, rayOrigin.y - tri.v0.y, rayOrigin.z - tri.v0.z);
    float u = f * dot(s, h);
    
    if (u < 0.0f || u > 1.0f) return false;
    
    Vec3 q = cross(s, edge1);
    float v = f * dot(rayDir, q);
    
    if (v < 0.0f || u + v > 1.0f) return false;
    
    t = f * dot(edge2, q);
    return t > 0.001f;
}

// Sphere intersection
bool intersectSphere(const Vec3& rayOrigin, const Vec3& rayDir, const Sphere& sphere, float& t) {
    Vec3 offset = rayOrigin - Vec3(sphere.center.x, sphere.center.y, sphere.center.z);
    float a = dot(rayDir, rayDir);
    float b = 2.0f * dot(offset, rayDir);
    float c = dot(offset, offset) - sphere.radius * sphere.radius;
    
    float discriminant = b * b - 4.0f * a * c;
    
    if (discriminant >= 0.0f) {
        t = (-b - sqrt(discriminant)) / (2.0f * a);
        return t > 0.001f;
    }
    return false;
}

void GraphicsPathtracer::executeGraphicsRender() {
    // std::cout << "EXECUTING REAL GPU GRAPHICS PIPELINE RENDER..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    VkCommandPool commandPool = vulkanContext->getCommandPool();
    
    // Allocate command buffer
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    // Begin command buffer
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    // Begin render pass
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = framebuffer;
    renderPassInfo.renderArea.offset = {0, 0};
    renderPassInfo.renderArea.extent = {(uint32_t)width, (uint32_t)height};

    VkClearValue clearColor = {{{0.0f, 0.0f, 0.0f, 1.0f}}};
    renderPassInfo.clearValueCount = 1;
    renderPassInfo.pClearValues = &clearColor;

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    // Bind graphics pipeline
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

    // Bind vertex buffer
    VkBuffer vertexBuffers[] = {vertexBuffer};
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);

    // Bind descriptor sets
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);

    // Draw fullscreen triangle (triggers fragment shader pathtracing!)
    vkCmdDraw(commandBuffer, 3, 1, 0, 0);

    // End render pass
    vkCmdEndRenderPass(commandBuffer);

    // End command buffer
    vkEndCommandBuffer(commandBuffer);

    // Submit command buffer
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VkQueue computeQueue = vulkanContext->getComputeQueue(); // Using compute queue for now
    vkQueueSubmit(computeQueue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(computeQueue);

    // Free command buffer
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
    
    // CRITICAL: Force GPU memory cleanup to prevent display driver issues
    vkQueueWaitIdle(computeQueue);
    vkDeviceWaitIdle(device);
    
    // std::cout << "REAL GPU PATHTRACING EXECUTED - Fragment shader ran with " << samples << " samples!" << std::endl;
}

std::vector<float> GraphicsPathtracer::readRenderTarget() {
    std::cout << "Reading ACTUAL GPU render target..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    
    // Create staging buffer to read back GPU image
    VkDeviceSize imageSize = width * height * 4 * sizeof(float);
    auto stagingResult = vulkanContext->createBuffer(
        imageSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    VkBuffer stagingBuffer = stagingResult.first;
    VkDeviceMemory stagingMemory = stagingResult.second;
    
    // Copy image to staging buffer
    VkCommandPool commandPool = vulkanContext->getCommandPool();
    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = commandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    // Transition image layout for transfer
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = colorImage;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;
    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 
                        VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Copy image to buffer
    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {(uint32_t)width, (uint32_t)height, 1};

    vkCmdCopyImageToBuffer(commandBuffer, colorImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, stagingBuffer, 1, &region);

    vkEndCommandBuffer(commandBuffer);

    // Submit and wait
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VkQueue queue = vulkanContext->getComputeQueue();
    vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue);

    // Read staging buffer
    std::vector<float> pixels(width * height * 4);
    vulkanContext->copyFromBuffer(stagingMemory, pixels.data(), imageSize);

    // Cleanup
    vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);
    
    std::cout << "REAL GPU PATHTRACING RESULT READ FROM FRAMEBUFFER!" << std::endl;
    
    return pixels;
}

std::vector<float> GraphicsPathtracer::readRenderTargetWithStagingBuffer(VkBuffer stagingBuffer, VkDeviceMemory stagingMemory) {
    // std::cout << "Reading GPU render target (MEMORY-SAFE)..." << std::endl;
    
    VkDevice device = vulkanContext->getDevice();
    
    // Use pre-allocated command buffer (MEMORY EFFICIENT)
    VkCommandBuffer commandBuffer = readbackCommandBuffer;

    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &beginInfo);

    // Transition image layout for transfer
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = colorImage;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = 1;
    barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    vkCmdPipelineBarrier(commandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, 
                        VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    // Copy image to buffer
    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = 0;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {(uint32_t)width, (uint32_t)height, 1};

    vkCmdCopyImageToBuffer(commandBuffer, colorImage, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, stagingBuffer, 1, &region);

    vkEndCommandBuffer(commandBuffer);

    // Submit and wait
    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;

    VkQueue queue = vulkanContext->getComputeQueue();
    vkQueueSubmit(queue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(queue);

    // Read staging buffer (reused, no allocation!)
    VkDeviceSize imageSize = width * height * 4 * sizeof(float);
    std::vector<float> pixels(width * height * 4);
    vulkanContext->copyFromBuffer(stagingMemory, pixels.data(), imageSize);

    // No need to free pre-allocated command buffer (MEMORY EFFICIENT!)
    
    // std::cout << "GPU result read (MEMORY-SAFE)!" << std::endl;
    
    return pixels;
}

std::vector<float> GraphicsPathtracer::renderRealTime(uint32_t samples) {
    if (!sceneLoaded) {
        throw std::runtime_error("No scene loaded");
    }
    
    std::cout << "\n🚀 REAL-TIME TERMINAL PATHTRACING! 🚀" << std::endl;
    std::cout << "Rendering " << samples << " samples with live terminal preview..." << std::endl;
    std::cout << "Press Ctrl+C to stop early and save current result.\n" << std::endl;
    
    // Initialize accumulation
    accumulatedFrame.resize(width * height * 4, 0.0f);
    currentFrame.resize(width * height * 4, 0.0f);
    currentSample = 0;
    renderingActive = true;
    
    // Don't start terminal display yet - wait until first sample is done
    
    // CRITICAL: Create staging buffer ONCE and reuse for all samples
    VkDevice device = vulkanContext->getDevice();
    VkDeviceSize imageSize = width * height * 4 * sizeof(float);
    auto stagingResult = vulkanContext->createBuffer(
        imageSize,
        VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    VkBuffer stagingBuffer = stagingResult.first;
    VkDeviceMemory stagingMemory = stagingResult.second;
    
    // PROGRESSIVE RENDERING: 1 sample at a time with live preview!
    for (uint32_t sample = 0; sample < samples && renderingActive; sample++) {
        // Set to exactly 1 sample per GPU call
        this->samples = 1;
        
        // CRITICAL: Update frame number to seed RNG differently for each sample!
        renderParams.frame = sample;
        renderParams.sample_count = 1;
        renderParams.max_depth = maxDepth;
        renderParams.width = width;
        renderParams.height = height;
        renderParams.tile_offset_x = 0;
        renderParams.tile_offset_y = 0;
        renderParams.full_width = width;
        renderParams.full_height = height;
        
        // Update uniforms for this sample with new frame number
        updateUniforms();
        
        // Execute GPU render for this single sample
        executeGraphicsRender();
        
        // Wait for GPU to finish this sample
        VkQueue queue = vulkanContext->getComputeQueue();
        vkQueueWaitIdle(queue);
        vkDeviceWaitIdle(device);
        
        // Read single sample result
        std::vector<float> samplePixels = readRenderTargetWithStagingBuffer(stagingBuffer, stagingMemory);
        
        // CPU ACCUMULATION in thread-safe context
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            
            // Add this sample to accumulated total
            for (size_t i = 0; i < accumulatedFrame.size(); i++) {
                accumulatedFrame[i] += samplePixels[i];
            }
            
            // Update current display frame (averaged so far) for terminal preview
            float avgFactor = 1.0f / float(sample + 1);
            for (size_t i = 0; i < currentFrame.size(); i++) {
                currentFrame[i] = accumulatedFrame[i] * avgFactor;
            }
            
            // Update sample counter atomically
            currentSample.store(sample + 1);
            
            // Start terminal display after first sample is rendered
            if (sample == 0) {
                startTerminalDisplay();
            }
        }
        
        // Clean up sample data immediately
        samplePixels.clear();
        samplePixels.shrink_to_fit();
    }
    
    // Stop display and cleanup
    stopTerminalDisplay();
    vkDestroyBuffer(device, stagingBuffer, nullptr);
    vkFreeMemory(device, stagingMemory, nullptr);
    
    std::cout << "\n✅ Real-time rendering completed!" << std::endl;
    std::cout << "Final result: " << currentSample.load() << " samples" << std::endl;
    
    // Return the properly accumulated and averaged result (NOT the display frame)
    std::vector<float> finalResult(accumulatedFrame.size());
    float totalSamplesFloat = float(currentSample.load());
    
    for (size_t i = 0; i < finalResult.size(); i++) {
        finalResult[i] = accumulatedFrame[i] / totalSamplesFloat;
    }
    
    std::cout << "Final accumulated result prepared for file saving" << std::endl;
    
    return finalResult;
}

void GraphicsPathtracer::startTerminalDisplay() {
    renderingActive = true;
    displayThread = std::thread([this]() {
        while (renderingActive) {
            displayFrameInTerminal();
            std::this_thread::sleep_for(std::chrono::seconds(1)); // Update every second
        }
    });
}

void GraphicsPathtracer::stopTerminalDisplay() {
    renderingActive = false;
    if (displayThread.joinable()) {
        displayThread.join();
    }
}

void GraphicsPathtracer::displayFrameInTerminal() {
    std::lock_guard<std::mutex> lock(frameMutex);
    
    if (currentFrame.empty()) return;
    
    // Terminal dimensions (adjust for your terminal)
    const int termWidth = 80;
    const int termHeight = 20; // Leave room for headers/stats
    
    // PROPER character aspect ratio correction!
    // Characters are ~2x taller than wide, so we need to compress height
    const float charAspectRatio = 2.0f; // Characters are 2x taller than wide
    
    // Start with terminal dimensions and apply aspect correction
    int scaledWidth = termWidth;
    int scaledHeight = termHeight;
    
    // Apply character aspect ratio correction to match image proportions
    float imageAspect = float(width) / float(height);
    float correctedTermAspect = float(scaledWidth) / (float(scaledHeight) * charAspectRatio);
    
    if (imageAspect > correctedTermAspect) {
        // Image is wider - fit to width, reduce height
        scaledHeight = int(float(scaledWidth) / (imageAspect * charAspectRatio));
    } else {
        // Image is taller - fit to height, reduce width  
        scaledWidth = int(float(scaledHeight) * charAspectRatio * imageAspect);
    }
    
    // ASCII art characters for fine brightness stepping (from darkest to brightest)
    const char* asciiChars = " `.'\",:;!>i+~()|}{][?-_+~<>i!lI;:,\"^`'. ";
    // Extended set: More characters for finer gradation
    const std::string extendedAscii = " `.-':_,^=;><+!rc*/z?sLTv)J7(|Fi{C}fI31tlu[neoZ5Yxjya]2ESwqkP6h9d4VpOGbUAKXHm8RD#$Bg0MNWQ%&@";
    const int numChars = extendedAscii.length();
    
    // Clear screen properly (uncomment one option):
    // Option 1: Stack previews (each preview shown below the previous)
    std::cout << "\n";
    
    // Option 2: Actually clear screen (uncomment this and comment above)
    // system("clear");
    
    // Display header with colors!
    std::cout << "\033[1;36m🎨 LIVE PATHTRACING PREVIEW (Sample " << currentSample.load() << ") 🎨\033[0m" << std::endl;
    std::cout << std::string(termWidth, '=') << std::endl;
    
    // Render COLORED ASCII art!
    for (int y = 0; y < scaledHeight; y++) {
        for (int x = 0; x < scaledWidth; x++) {
            // Map terminal coordinates to image coordinates
            float imgX = float(x) / float(scaledWidth) * float(width);
            float imgY = float(y) / float(scaledHeight) * float(height);
            
            // Sample multiple pixels for anti-aliasing and color
            int pixelSize = std::max(1, width / scaledWidth);
            float avgR = 0.0f, avgG = 0.0f, avgB = 0.0f;
            int sampleCount = 0;
            
            for (int dy = 0; dy < pixelSize; dy++) {
                for (int dx = 0; dx < pixelSize; dx++) {
                    int px = int(imgX) + dx;
                    int py = int(imgY) + dy;
                    
                    if (px >= 0 && px < width && py >= 0 && py < height) {
                        int idx = (py * width + px) * 4;
                        
                        avgR += std::clamp(currentFrame[idx + 0], 0.0f, 1.0f);
                        avgG += std::clamp(currentFrame[idx + 1], 0.0f, 1.0f);
                        avgB += std::clamp(currentFrame[idx + 2], 0.0f, 1.0f);
                        sampleCount++;
                    }
                }
            }
            
            if (sampleCount > 0) {
                avgR /= float(sampleCount);
                avgG /= float(sampleCount);
                avgB /= float(sampleCount);
                
                // Calculate brightness for character selection
                float brightness = 0.299f * avgR + 0.587f * avgG + 0.114f * avgB;
                int charIndex = std::clamp(int(brightness * float(numChars)), 0, numChars - 1);
                
                // Normalize color to brightness 1 (preserve hue/saturation, brightness handled by char)
                float maxComponent = std::max({avgR, avgG, avgB});
                if (maxComponent > 0.01f) {  // Avoid division by zero
                    avgR /= maxComponent;
                    avgG /= maxComponent;
                    avgB /= maxComponent;
                } else {
                    avgR = avgG = avgB = 1.0f;  // Default to white for very dark pixels
                }
                
                // Convert normalized RGB to 256-color terminal color
                int termR = int(avgR * 5.0f);
                int termG = int(avgG * 5.0f);
                int termB = int(avgB * 5.0f);
                
                // 256-color mode: 16 + 36*r + 6*g + b (where r,g,b are 0-5)
                int colorCode = 16 + 36 * std::clamp(termR, 0, 5) + 6 * std::clamp(termG, 0, 5) + std::clamp(termB, 0, 5);
                
                // Output colored character using ANSI 256-color mode
                std::cout << "\033[38;5;" << colorCode << "m" << extendedAscii[charIndex] << "\033[0m";
            } else {
                std::cout << ' ';
            }
        }
        std::cout << std::endl;
    }
    
    // Display stats
    std::cout << std::string(termWidth, '=') << std::endl;
    std::cout << "📊 Samples: " << currentSample.load() << " | Resolution: " << width << "x" << height;
    std::cout << " | Preview: " << scaledWidth << "x" << scaledHeight << std::endl;
} 