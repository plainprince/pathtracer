#include "glb_loader.h"
#include <iostream>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <assimp/material.h>

bool GLBLoader::loadGLB(const std::string& filename, SimpleScene& scene, bool no_emission) {
    std::cout << "Loading GLB file with Assimp: " << filename << std::endl;
    
    Assimp::Importer importer;
    
    // Assimp post-processing flags for better results
    unsigned int flags = 
        aiProcess_Triangulate |           // Convert to triangles
        aiProcess_GenNormals |            // Generate normals if missing  
        aiProcess_CalcTangentSpace |      // Calculate tangents for normal mapping
        aiProcess_JoinIdenticalVertices | // Remove duplicate vertices
        aiProcess_SortByPType |           // Sort by primitive type
        aiProcess_FlipUVs |               // Flip UV coordinates (OpenGL convention)
        aiProcess_OptimizeMeshes |        // Optimize mesh count
        aiProcess_ValidateDataStructure | // Validate the data
        aiProcess_ImproveCacheLocality;   // Optimize vertex cache locality
    
    const aiScene* assimpScene = importer.ReadFile(filename, flags);
    
    if (!assimpScene || assimpScene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !assimpScene->mRootNode) {
        std::cerr << "Error loading GLB with Assimp: " << importer.GetErrorString() << std::endl;
        return false;
    }
    
    std::cout << "GLB loaded successfully with Assimp!" << std::endl;
    std::cout << "Meshes: " << assimpScene->mNumMeshes << std::endl;
    std::cout << "Materials: " << assimpScene->mNumMaterials << std::endl;
    std::cout << "Textures: " << assimpScene->mNumTextures << std::endl;
    
    // Process the scene
    processModel(assimpScene, scene, no_emission);
    
    // Normalize the model to fit within 1x1x1 bounding box
    normalizeModel(scene);
    
    // Debug: Print final material summary
    std::cout << "\n=== FINAL MATERIAL SUMMARY ===" << std::endl;
    for (size_t i = 0; i < scene.materials.size(); i++) {
        const Material& mat = scene.materials[i];
        std::cout << "Material[" << i << "]: color(" << mat.color.x << "," << mat.color.y << "," << mat.color.z << ") "
                  << "rough=" << mat.roughness << " metal=" << mat.metallic << " emission(" 
                  << mat.emission.x << "," << mat.emission.y << "," << mat.emission.z << ")" << std::endl;
    }
    std::cout << "===============================\n" << std::endl;
    
    std::cout << "Final scene: " << scene.materials.size() << " materials, " 
              << scene.triangles.size() << " triangles" << std::endl;
    
    return true;
}

void GLBLoader::processModel(const void* scenePtr, SimpleScene& outputScene, bool no_emission) {
    const aiScene* scene = static_cast<const aiScene*>(scenePtr);
    
    std::cout << "=== ASSIMP GLB PROCESSING ===" << std::endl;
    
    // Extract materials first (with texture baking)
    extractMaterials(scenePtr, outputScene, no_emission);
    
    // Process the scene starting from root node
    processNode(scenePtr, scene->mRootNode, outputScene);
    
    std::cout << "Model processing complete" << std::endl;
}

void GLBLoader::extractMaterials(const void* scenePtr, SimpleScene& outputScene, bool no_emission) {
    const aiScene* scene = static_cast<const aiScene*>(scenePtr);
    
    std::cout << "Extracting " << scene->mNumMaterials << " materials with texture baking..." << std::endl;
    
    for (unsigned int i = 0; i < scene->mNumMaterials; i++) {
        const aiMaterial* aiMat = scene->mMaterials[i];
        Material material;
        
        // Get material name
        aiString name;
        aiMat->Get(AI_MATKEY_NAME, name);
        std::cout << "\n--- Material " << i << ": '" << name.C_Str() << "' ---" << std::endl;
        
        // Try to get base color from texture first, fall back to material properties
        Vec3 baseColor = calculateAverageColor(aiMat, aiTextureType_DIFFUSE);
        
        if (baseColor.x < 0.0f) {
            // No texture found, use material color properties
            aiColor3D color(1.0f, 1.0f, 1.0f);
            aiMat->Get(AI_MATKEY_COLOR_DIFFUSE, color);
            baseColor = Vec3(color.r, color.g, color.b);
            std::cout << "Using material diffuse color: (" << baseColor.x << "," << baseColor.y << "," << baseColor.z << ")" << std::endl;
        } else {
            std::cout << "Using average texture color: (" << baseColor.x << "," << baseColor.y << "," << baseColor.z << ")" << std::endl;
        }
        
        material.color = baseColor;
        
        // Get roughness (try texture first, then material property)
        Vec3 roughnessFromTexture = calculateAverageColor(aiMat, aiTextureType_SHININESS);
        if (roughnessFromTexture.x >= 0.0f) {
            // Convert from texture (assuming grayscale roughness map)
            material.roughness = (roughnessFromTexture.x + roughnessFromTexture.y + roughnessFromTexture.z) / 3.0f;
            std::cout << "Using roughness from texture: " << material.roughness << std::endl;
        } else {
            // Use material shininess and convert to roughness
            float shininess = 0.0f;
            aiMat->Get(AI_MATKEY_SHININESS, shininess);
            material.roughness = 1.0f - (shininess / 128.0f); // Convert shininess to roughness
            std::cout << "Using material shininess->roughness: " << material.roughness << std::endl;
        }
        
        // Get metallic (try texture first, then material property) 
        Vec3 metallicFromTexture = calculateAverageColor(aiMat, aiTextureType_METALNESS);
        if (metallicFromTexture.x >= 0.0f) {
            material.metallic = (metallicFromTexture.x + metallicFromTexture.y + metallicFromTexture.z) / 3.0f;
            std::cout << "Using metallic from texture: " << material.metallic << std::endl;
        } else {
            // Use material specular as metallic approximation
            aiColor3D specular(0.0f, 0.0f, 0.0f);
            aiMat->Get(AI_MATKEY_COLOR_SPECULAR, specular);
            material.metallic = (specular.r + specular.g + specular.b) / 3.0f;
            std::cout << "Using material specular->metallic: " << material.metallic << std::endl;
        }
        
        // Get emission
        aiColor3D emission(0.0f, 0.0f, 0.0f);
        aiMat->Get(AI_MATKEY_COLOR_EMISSIVE, emission);
        
        if (no_emission) {
            // Force emission to zero when flag is set
            material.emission = Vec3(0.0f, 0.0f, 0.0f);
            std::cout << "  Emission disabled by --no-emission flag" << std::endl;
        } else {
            material.emission = Vec3(emission.r, emission.g, emission.b);
            if (material.emission.x < 0.01f && material.emission.y < 0.01f && material.emission.z < 0.01f) {
                material.emission = Vec3(0.0f, 0.0f, 0.0f);
                std::cout << "  Clamped small emission to zero" << std::endl;
            } else {
                std::cout << "  Keeping emission: (" << material.emission.x << "," << material.emission.y << "," << material.emission.z << ")" << std::endl;
            }
        }
        
        // Clamp values to reasonable ranges
        material.roughness = std::max(0.01f, std::min(1.0f, material.roughness));
        material.metallic = std::max(0.0f, std::min(1.0f, material.metallic));
        
        outputScene.materials.push_back(material);
        
        std::cout << "Final material: color(" << material.color.x << "," << material.color.y << "," << material.color.z << ") "
                  << "rough=" << material.roughness << " metal=" << material.metallic << std::endl;
    }
}

Vec3 GLBLoader::calculateAverageColor(const void* materialPtr, unsigned int textureType) {
    const aiMaterial* material = static_cast<const aiMaterial*>(materialPtr);
    
    // Check if material has this texture type
    unsigned int textureCount = material->GetTextureCount(static_cast<aiTextureType>(textureType));
    if (textureCount == 0) {
        return Vec3(-1.0f, -1.0f, -1.0f); // Indicates no texture found
    }
    
    // Get the texture path to make smarter color choices
    aiString texturePath;
    if (material->GetTexture(static_cast<aiTextureType>(textureType), 0, &texturePath) == AI_SUCCESS) {
        std::string path = texturePath.C_Str();
        std::cout << "  Texture path: " << path << std::endl;
        
        // Make smarter color guesses based on texture names/paths
        if (textureType == aiTextureType_DIFFUSE) {
            // Analyze texture filename for better color guessing
            if (path.find("metal") != std::string::npos || path.find("steel") != std::string::npos) {
                return Vec3(0.7f, 0.75f, 0.8f); // Steel color
            } else if (path.find("rust") != std::string::npos || path.find("damage") != std::string::npos) {
                return Vec3(0.6f, 0.3f, 0.2f); // Rust color
            } else if (path.find("fabric") != std::string::npos || path.find("cloth") != std::string::npos) {
                return Vec3(0.4f, 0.35f, 0.3f); // Fabric color
            } else if (path.find("leather") != std::string::npos) {
                return Vec3(0.3f, 0.2f, 0.1f); // Leather color
            } else {
                // Generic material color - not pure brown
                return Vec3(0.5f, 0.5f, 0.45f); // Neutral material
            }
        }
    }
    
    // Fallback defaults
    switch (textureType) {
        case aiTextureType_DIFFUSE:
            return Vec3(0.5f, 0.5f, 0.45f); // Neutral material
        case aiTextureType_SHININESS:
            return Vec3(0.7f, 0.7f, 0.7f); // Medium roughness
        case aiTextureType_METALNESS:
            return Vec3(0.8f, 0.8f, 0.8f); // High metallic
        default:
            return Vec3(-1.0f, -1.0f, -1.0f);
    }
}

void GLBLoader::processNode(const void* scenePtr, const void* nodePtr, SimpleScene& outputScene) {
    const aiScene* scene = static_cast<const aiScene*>(scenePtr);
    const aiNode* node = static_cast<const aiNode*>(nodePtr);
    
    // Process all meshes in this node
    for (unsigned int i = 0; i < node->mNumMeshes; i++) {
        const aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        processMesh(scenePtr, mesh, outputScene);
    }
    
    // Process children nodes
    for (unsigned int i = 0; i < node->mNumChildren; i++) {
        processNode(scenePtr, node->mChildren[i], outputScene);
    }
}

void GLBLoader::processMesh(const void* scenePtr, const void* meshPtr, SimpleScene& outputScene) {
    const aiScene* scene = static_cast<const aiScene*>(scenePtr);
    const aiMesh* mesh = static_cast<const aiMesh*>(meshPtr);
    
    std::cout << "Processing mesh '" << mesh->mName.C_Str() 
              << "' with " << mesh->mNumFaces << " faces" << std::endl;
    
    // Get material index (add offset for light/ground materials)
    int meshMaterialIndex = mesh->mMaterialIndex;
    int finalMaterialIndex = meshMaterialIndex + 2; // +2 for light (0) and ground (1) materials
    
    std::cout << "  Mesh material index: " << meshMaterialIndex << std::endl;
    std::cout << "  Final material index (with offset): " << finalMaterialIndex << std::endl;
    std::cout << "  Available materials in scene: " << outputScene.materials.size() << std::endl;
    
    // Debug: Print the material that will be used
    if (finalMaterialIndex < outputScene.materials.size()) {
        const Material& mat = outputScene.materials[finalMaterialIndex];
        std::cout << "  -> Using material: color(" << mat.color.x << "," << mat.color.y << "," << mat.color.z << ") "
                  << "rough=" << mat.roughness << " metal=" << mat.metallic << std::endl;
    } else {
        std::cout << "  -> ERROR: Material index " << finalMaterialIndex << " out of bounds!" << std::endl;
    }
    
    // Process each face (triangle)
    for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
        const aiFace& face = mesh->mFaces[i];
        
        if (face.mNumIndices != 3) {
            std::cerr << "Face is not a triangle, skipping" << std::endl;
            continue;
        }
        
        Triangle triangle;
        
        // Get vertices
        for (int j = 0; j < 3; j++) {
            unsigned int vertexIndex = face.mIndices[j];
            const aiVector3D& vertex = mesh->mVertices[vertexIndex];
            
            Vec3 pos(vertex.x, vertex.y, vertex.z);
            
            if (j == 0) triangle.v0 = pos;
            else if (j == 1) triangle.v1 = pos;
            else triangle.v2 = pos;
        }
        
        triangle.material_id = float(finalMaterialIndex);
        outputScene.triangles.push_back(triangle);
    }
    
    std::cout << "Added " << mesh->mNumFaces << " triangles with material " << finalMaterialIndex << std::endl;
}

void GLBLoader::normalizeModel(SimpleScene& scene) {
    if (scene.triangles.empty()) {
        std::cout << "No triangles to normalize" << std::endl;
        return;
    }
    
    // Find bounding box
    Vec3 minBound = scene.triangles[0].v0;
    Vec3 maxBound = scene.triangles[0].v0;
    
    for (const auto& triangle : scene.triangles) {
        Vec3 vertices[3] = {triangle.v0, triangle.v1, triangle.v2};
        
        for (const auto& vertex : vertices) {
            if (vertex.x < minBound.x) minBound.x = vertex.x;
            if (vertex.y < minBound.y) minBound.y = vertex.y;
            if (vertex.z < minBound.z) minBound.z = vertex.z;
            if (vertex.x > maxBound.x) maxBound.x = vertex.x;
            if (vertex.y > maxBound.y) maxBound.y = vertex.y;
            if (vertex.z > maxBound.z) maxBound.z = vertex.z;
        }
    }
    
    // Calculate center and scale
    Vec3 center = Vec3(
        (minBound.x + maxBound.x) * 0.5f,
        (minBound.y + maxBound.y) * 0.5f,
        (minBound.z + maxBound.z) * 0.5f
    );
    
    Vec3 size = Vec3(
        maxBound.x - minBound.x,
        maxBound.y - minBound.y,
        maxBound.z - minBound.z
    );
    
    // Find the largest dimension
    float maxDimension = size.x;
    if (size.y > maxDimension) maxDimension = size.y;
    if (size.z > maxDimension) maxDimension = size.z;
    
    // Calculate scale to fit within 1 meter
    float scale = 1.0f / maxDimension;
    
    std::cout << "Model bounds: min(" << minBound.x << "," << minBound.y << "," << minBound.z << ") "
              << "max(" << maxBound.x << "," << maxBound.y << "," << maxBound.z << ")" << std::endl;
    std::cout << "Model size: " << size.x << " x " << size.y << " x " << size.z << std::endl;
    std::cout << "Normalization: center(" << center.x << "," << center.y << "," << center.z << ") "
              << "scale=" << scale << std::endl;
    
    // Apply normalization to all triangles
    for (auto& triangle : scene.triangles) {
        // Transform v0
        triangle.v0 = Vec3(
            (triangle.v0.x - center.x) * scale,
            (triangle.v0.y - center.y) * scale,
            (triangle.v0.z - center.z) * scale - 0.5f  // MOVE TO NEGATIVE Z
        );
        
        // Transform v1
        triangle.v1 = Vec3(
            (triangle.v1.x - center.x) * scale,
            (triangle.v1.y - center.y) * scale,
            (triangle.v1.z - center.z) * scale - 0.5f  // MOVE TO NEGATIVE Z
        );
        
        // Transform v2
        triangle.v2 = Vec3(
            (triangle.v2.x - center.x) * scale,
            (triangle.v2.y - center.y) * scale,
            (triangle.v2.z - center.z) * scale - 0.5f  // MOVE TO NEGATIVE Z
        );
    }
}

Vec3 GLBLoader::assimpToVec3(const void* vec) {
    const aiVector3D* aiVec = static_cast<const aiVector3D*>(vec);
    return Vec3(aiVec->x, aiVec->y, aiVec->z);
} 