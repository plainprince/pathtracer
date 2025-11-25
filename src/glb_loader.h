#pragma once

#include "simple_scene.h"
#include <string>
#include <vector>

// Assimp-based GLB loader with texture baking support
class GLBLoader {
public:
    // Main loading function
    static bool loadGLB(const std::string& filename, SimpleScene& scene, bool no_emission = false);

private:
    // Helper functions for Assimp processing
    static void processModel(const void* scene, SimpleScene& outputScene, bool no_emission = false);
    static void processNode(const void* scene, const void* node, SimpleScene& outputScene);
    static void processMesh(const void* scene, const void* mesh, SimpleScene& outputScene);
    static Vec3 sampleTexture(const void* material, unsigned int textureType, 
                             float u = 0.5f, float v = 0.5f);
    static Vec3 calculateAverageColor(const void* material, unsigned int textureType);
    
    // Material processing with texture baking
    static void extractMaterials(const void* scene, SimpleScene& outputScene, bool no_emission = false);
    
    // Utility functions
    static Vec3 assimpToVec3(const void* vec);
    static void normalizeModel(SimpleScene& scene);
}; 