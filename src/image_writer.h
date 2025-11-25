#pragma once

#include <string>
#include <vector>
 
class ImageWriter {
public:
    static bool writePPM(const std::string& filename, int width, int height, const std::vector<float>& pixels);
    static bool writePNG(const std::string& filename, int width, int height, const std::vector<float>& pixels);
}; 