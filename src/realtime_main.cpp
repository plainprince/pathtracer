#include "realtime_pathtracer.h"
#include "simple_scene.h"
#include "obj_loader.h"
#include <iostream>
#include <chrono>

int main(int argc, char* argv[]) {
    std::cout << "Real-time Vulkan Pathtracer Starting..." << std::endl;
    
    // Parse command line arguments
    std::string scene_type = "spheres";
    std::string model_path = "";
    
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "--scene" && i + 1 < argc) {
            scene_type = argv[i + 1];
            i++;
        } else if (std::string(argv[i]) == "--model" && i + 1 < argc) {
            model_path = argv[i + 1];
            scene_type = "model";
            i++;
        }
    }
    
    // Create pathtracer
    RealtimePathtracer pathtracer(800, 600);
    
    if (!pathtracer.initialize()) {
        std::cerr << "Failed to initialize pathtracer" << std::endl;
        return -1;
    }
    
    // Create scene with dynamic aspect ratio
    SimpleScene scene;
    float aspectRatio = 800.0f / 600.0f;  // Fixed aspect for realtime (could be made configurable)
    if (scene_type == "spheres") {
        scene.createTestScene(aspectRatio);
    } else if (scene_type == "triangles") {
        scene.createTriangleScene(aspectRatio);
    } else if (scene_type == "showcase") {
        scene.createShowcaseScene(aspectRatio);
    } else if (scene_type == "model" && !model_path.empty()) {
        scene.createModelScene(model_path, false, aspectRatio);
    } else {
        std::cerr << "Invalid scene type or missing model path" << std::endl;
        return -1;
    }
    
    pathtracer.loadScene(scene);
    
    std::cout << "Real-time rendering started..." << std::endl;
    std::cout << "- Single sample per frame" << std::endl;
    std::cout << "- Progressive accumulation" << std::endl;
    std::cout << "- Press ESC to exit" << std::endl;
    
    // Main rendering loop
    auto start_time = std::chrono::high_resolution_clock::now();
    int frame_count = 0;
    
    while (true) {
        pathtracer.handleInput();
        pathtracer.renderFrame();
        
        frame_count++;
        
        // Print progress every 60 frames
        if (frame_count % 60 == 0) {
            auto current_time = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - start_time).count();
            double fps = frame_count * 1000.0 / elapsed;
            
            std::cout << "Frame " << frame_count << " - " << fps << " FPS - " 
                      << frame_count << " samples accumulated" << std::endl;
        }
        
        // For now, run for a limited time then exit
        if (frame_count >= 300) { // 5 seconds at 60 FPS
            break;
        }
    }
    
    pathtracer.cleanup();
    
    std::cout << "Real-time pathtracing completed after " << frame_count << " frames" << std::endl;
    
    return 0;
} 