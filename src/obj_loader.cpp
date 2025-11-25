#include "obj_loader.h"
#include <iostream>
#include <cfloat>
#include <algorithm>

bool ObjLoader::loadObj(const std::string& filename, SimpleScene& scene, int materialId) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Failed to open OBJ file: " << filename << std::endl;
        return false;
    }
    
    std::vector<Vec3> vertices;
    std::vector<Vec3> texCoords;
    std::vector<Vec3> normals;
    
    std::string line;
    int lineNumber = 0;
    
    std::cout << "Loading OBJ file: " << filename << std::endl;
    
    while (std::getline(file, line)) {
        lineNumber++;
        
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') {
            continue;
        }
        
        // Parse different line types
        if (line.substr(0, 2) == "v ") {
            parseVertexLine(line, vertices);
        }
        else if (line.substr(0, 3) == "vt ") {
            parseTexCoordLine(line, texCoords);
        }
        else if (line.substr(0, 3) == "vn ") {
            parseNormalLine(line, normals);
        }
        else if (line.substr(0, 2) == "f ") {
            parseFaceLine(line, vertices, texCoords, normals, scene, materialId);
        }
        // Ignore other line types (materials, groups, etc.)
    }
    
    file.close();
    
    // Auto-scale model to reasonable size
    if (!vertices.empty()) {
        // Calculate bounding box
        Vec3 min_bounds(FLT_MAX, FLT_MAX, FLT_MAX);
        Vec3 max_bounds(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        
        for (const auto& vertex : vertices) {
            min_bounds.x = std::min(min_bounds.x, vertex.x);
            min_bounds.y = std::min(min_bounds.y, vertex.y);
            min_bounds.z = std::min(min_bounds.z, vertex.z);
            max_bounds.x = std::max(max_bounds.x, vertex.x);
            max_bounds.y = std::max(max_bounds.y, vertex.y);
            max_bounds.z = std::max(max_bounds.z, vertex.z);
        }
        
        Vec3 size = Vec3(
            max_bounds.x - min_bounds.x,
            max_bounds.y - min_bounds.y,
            max_bounds.z - min_bounds.z
        );
        Vec3 center = Vec3(
            (min_bounds.x + max_bounds.x) * 0.5f,
            (min_bounds.y + max_bounds.y) * 0.5f,
            (min_bounds.z + max_bounds.z) * 0.5f
        );
        
        // Scale model to fit within unit cube
        float max_size = std::max({size.x, size.y, size.z});
        float scale = 1.5f / max_size; // Scale to fit in ~1.5 unit cube
        
        std::cout << "Model bounds: " << min_bounds.x << "," << min_bounds.y << "," << min_bounds.z 
                  << " to " << max_bounds.x << "," << max_bounds.y << "," << max_bounds.z << std::endl;
        std::cout << "Model size: " << size.x << "," << size.y << "," << size.z 
                  << ", scaling by " << scale << std::endl;
        
        // Apply scaling and centering to all triangles - MOVE MODEL TO NEGATIVE Z
        for (auto& triangle : scene.triangles) {
            triangle.v0 = Vec3((triangle.v0.x - center.x) * scale, (triangle.v0.y - center.y) * scale, (triangle.v0.z - center.z) * scale - 0.2f);
            triangle.v1 = Vec3((triangle.v1.x - center.x) * scale, (triangle.v1.y - center.y) * scale, (triangle.v1.z - center.z) * scale - 0.2f);
            triangle.v2 = Vec3((triangle.v2.x - center.x) * scale, (triangle.v2.y - center.y) * scale, (triangle.v2.z - center.z) * scale - 0.2f);
        }
        
        // Debug: Check first few model triangles
        if (!scene.triangles.empty()) {
            const auto& first = scene.triangles[0];
            std::cout << "First model triangle after transform: v0=(" << first.v0.x << "," << first.v0.y << "," << first.v0.z << ") material=" << first.material_id << std::endl;
        }
    }
    
    std::cout << "Loaded " << vertices.size() << " vertices, " 
              << scene.triangles.size() << " triangles" << std::endl;
    
    return true;
}

void ObjLoader::parseVertexLine(const std::string& line, std::vector<Vec3>& vertices) {
    std::istringstream iss(line.substr(2)); // Skip "v "
    float x, y, z;
    if (iss >> x >> y >> z) {
        vertices.emplace_back(x, y, z);
    }
}

void ObjLoader::parseTexCoordLine(const std::string& line, std::vector<Vec3>& texCoords) {
    std::istringstream iss(line.substr(3)); // Skip "vt "
    float u, v;
    if (iss >> u >> v) {
        texCoords.emplace_back(u, v, 0.0f);
    }
}

void ObjLoader::parseNormalLine(const std::string& line, std::vector<Vec3>& normals) {
    std::istringstream iss(line.substr(3)); // Skip "vn "
    float x, y, z;
    if (iss >> x >> y >> z) {
        normals.emplace_back(x, y, z);
    }
}

void ObjLoader::parseFaceLine(const std::string& line, 
                             const std::vector<Vec3>& vertices,
                             const std::vector<Vec3>& texCoords,
                             const std::vector<Vec3>& normals,
                             SimpleScene& scene, int materialId) {
    
    std::istringstream iss(line.substr(2)); // Skip "f "
    std::string vertex;
    std::vector<Vec3> faceVertices;
    
    // Parse each vertex in the face
    while (iss >> vertex) {
        auto parts = split(vertex, '/');
        
        if (parts.empty()) continue;
        
        // Get vertex index (OBJ is 1-indexed, we need 0-indexed)
        int vertexIndex = std::stoi(parts[0]) - 1;
        
        if (vertexIndex >= 0 && vertexIndex < vertices.size()) {
            faceVertices.push_back(vertices[vertexIndex]);
        }
    }
    
    // Triangulate the face (fan triangulation for convex faces)
    if (faceVertices.size() >= 3) {
        for (size_t i = 1; i < faceVertices.size() - 1; i++) {
            Triangle triangle;
            triangle.v0 = faceVertices[0];
            triangle.v1 = faceVertices[i];
            triangle.v2 = faceVertices[i + 1];
            triangle.material_id = materialId;
            
            scene.triangles.push_back(triangle);
        }
    }
}

std::vector<std::string> ObjLoader::split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    
    return tokens;
} 