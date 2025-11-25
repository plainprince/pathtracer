#include "graphics_pathtracer.h"
#include "simple_scene.h"
#include "obj_loader.h"
#include "image_writer.h"
#include <iostream>
#include <chrono>

int main(int argc, char* argv[]) {
    std::cout << "Graphics Pipeline Vulkan Pathtracer Starting..." << std::endl;
    
    // Parse command line arguments
    std::string scene_type = "spheres";
    std::string model_path = "";
    uint32_t samples = 32;
    uint32_t bounces = 8;
    uint32_t width = 800;
    uint32_t height = 600;
    bool realtime = false;
    bool no_emission = false;
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--model" && i + 1 < argc) {
            model_path = argv[++i];
            scene_type = "model";  // Set scene type when model is specified
        } else if (arg == "--scene" && i + 1 < argc) {
            scene_type = argv[++i];
        } else if (arg == "--samples" && i + 1 < argc) {
            samples = std::stoi(argv[++i]);
        } else if (arg == "--bounces" && i + 1 < argc) {
            bounces = std::stoi(argv[++i]);
        } else if (arg == "--width" && i + 1 < argc) {
            width = std::stoi(argv[++i]);
        } else if (arg == "--height" && i + 1 < argc) {
            height = std::stoi(argv[++i]);
        } else if (arg == "--realtime") {
            realtime = true;
        } else if (arg == "--no-emission") {
            no_emission = true;
        } else if (arg == "--help") {
            std::cout << "Usage: " << argv[0] << " [options]" << std::endl;
            std::cout << "Options:" << std::endl;
            std::cout << "  --model <path>     Load model from file" << std::endl;
            std::cout << "  --scene <name>     Load predefined scene (spheres, triangles, showcase)" << std::endl;
            std::cout << "  --samples <n>      Number of samples per pixel (default: 64)" << std::endl;
            std::cout << "  --bounces <n>      Maximum ray bounces (default: 8)" << std::endl;
            std::cout << "  --width <n>        Image width in pixels (default: 800)" << std::endl;
            std::cout << "  --height <n>       Image height in pixels (default: 600)" << std::endl;
            std::cout << "  --realtime         Enable real-time progressive rendering" << std::endl;
            std::cout << "  --no-emission      Remove emission from all materials" << std::endl;
            std::cout << "  --help             Show this help message" << std::endl;
            return 0;
        }
    }
    
    std::cout << "Using GRAPHICS PIPELINE (not compute)" << std::endl;
    
    // Create graphics pathtracer
    GraphicsPathtracer pathtracer(width, height);
    pathtracer.setSamples(samples);
    pathtracer.setMaxDepth(bounces);
    
    if (!pathtracer.initialize()) {
        std::cerr << "Failed to initialize graphics pathtracer" << std::endl;
        return -1;
    }
    
    // Create scene with dynamic aspect ratio
    SimpleScene scene;
    float aspectRatio = (float)width / (float)height;
    if (scene_type == "spheres") {
        scene.createTestScene(aspectRatio);
        std::cout << "Scene: spheres" << std::endl;
    } else if (scene_type == "triangles") {
        scene.createTriangleScene(aspectRatio);
        std::cout << "Scene: triangles" << std::endl;
    } else if (scene_type == "showcase") {
        scene.createShowcaseScene(aspectRatio);
        std::cout << "Scene: showcase (Suzanne with advanced materials)" << std::endl;
    } else if (scene_type == "model" && !model_path.empty()) {
        scene.createModelScene(model_path, no_emission, aspectRatio);
        std::cout << "Scene: " << model_path << std::endl;
        if (no_emission) {
            std::cout << "Emission disabled for all materials" << std::endl;
        }
    } else {
        std::cerr << "Invalid scene type or missing model path" << std::endl;
        return -1;
    }
    
    pathtracer.setScene(scene);
    
    std::cout << "Resolution: " << width << "x" << height << std::endl;
    std::cout << "Samples: " << samples << ", Bounces: " << bounces << std::endl;
    
    auto startTime = std::chrono::high_resolution_clock::now();
    std::vector<float> pixels;
    
    if (realtime) {
        std::cout << "🚀 REAL-TIME TERMINAL PATHTRACING MODE! 🚀" << std::endl;
        pixels = pathtracer.renderRealTime(samples);
    } else {
        std::cout << "Rendering with GRAPHICS PIPELINE..." << std::endl;
        pixels = pathtracer.render(samples);
    }
    
    auto endTime = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    std::cout << "Graphics pipeline rendering completed in " << duration.count() << "ms" << std::endl;
    
    // Save output
    std::string baseFilename = (scene_type == "model") ? "model_graphics" : scene_type + "_graphics";
    if (realtime) baseFilename += "_realtime";
    
    // Save PPM
    ImageWriter::writePPM("renders/" + baseFilename + ".ppm", width, height, pixels);
    std::cout << "PPM image saved: renders/" << baseFilename << ".ppm" << std::endl;
    
    // Save PNG  
    ImageWriter::writePNG("renders/" + baseFilename + ".png", width, height, pixels);
    std::cout << "PNG image saved: renders/" + baseFilename << ".png" << std::endl;
    
    // Performance metrics
    uint64_t totalRays = (uint64_t)samples * width * height * bounces;
    double rayRate = totalRays / (duration.count() / 1000.0);
    
    std::cout << "\n=== GRAPHICS PIPELINE PERFORMANCE ===" << std::endl;
    std::cout << "Total rays traced: " << totalRays << std::endl;
    std::cout << "Rays/second: " << (rayRate / 1e6) << " M-rays/s" << std::endl;
    std::cout << "Render time: " << (duration.count() / 1000.0) << "s" << std::endl;
    
    pathtracer.cleanup();
    
    std::cout << "Graphics pipeline pathtracing complete!" << std::endl;
    
    return 0;
} 