#pragma once

#include "simple_scene.h"
#include <string>
#include <vector>
#include <fstream>
#include <sstream>

class ObjLoader {
public:
    static bool loadObj(const std::string& filename, SimpleScene& scene, int materialId = 0);
    
private:
    static void parseVertexLine(const std::string& line, std::vector<Vec3>& vertices);
    static void parseTexCoordLine(const std::string& line, std::vector<Vec3>& texCoords);
    static void parseNormalLine(const std::string& line, std::vector<Vec3>& normals);
    static void parseFaceLine(const std::string& line, 
                             const std::vector<Vec3>& vertices,
                             const std::vector<Vec3>& texCoords,
                             const std::vector<Vec3>& normals,
                             SimpleScene& scene, int materialId);
    
    static std::vector<std::string> split(const std::string& str, char delimiter);
}; 