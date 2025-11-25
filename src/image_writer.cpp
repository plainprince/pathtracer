#include "image_writer.h"
#include <fstream>
#include <iostream>
#include <algorithm>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

bool ImageWriter::writePPM(const std::string& filename, int width, int height, const std::vector<float>& pixels) {
    if (pixels.size() != width * height * 4) {
        std::cerr << "Invalid pixel data size for PPM output" << std::endl;
        return false;
    }
    
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open file for writing: " << filename << std::endl;
        return false;
    }
    
    // PPM header
    file << "P6\n" << width << " " << height << "\n255\n";
    
    // Convert float pixels to RGB bytes
    for (int i = 0; i < width * height; i++) {
        float r = std::clamp(pixels[i * 4 + 0], 0.0f, 1.0f);
        float g = std::clamp(pixels[i * 4 + 1], 0.0f, 1.0f);
        float b = std::clamp(pixels[i * 4 + 2], 0.0f, 1.0f);
        
        unsigned char rgb[3] = {
            static_cast<unsigned char>(r * 255.0f),
            static_cast<unsigned char>(g * 255.0f),
            static_cast<unsigned char>(b * 255.0f)
        };
        
        file.write(reinterpret_cast<const char*>(rgb), 3);
    }
    
    file.close();
    std::cout << "PPM image saved: " << filename << std::endl;
    return true;
}

bool ImageWriter::writePNG(const std::string& filename, int width, int height, const std::vector<float>& pixels) {
    if (pixels.size() != width * height * 4) {
        std::cerr << "Invalid pixel data size for PNG output" << std::endl;
        return false;
    }
    
    // Convert float pixels to RGB bytes
    std::vector<unsigned char> rgb_data(width * height * 3);
    for (int i = 0; i < width * height; i++) {
        float r = std::clamp(pixels[i * 4 + 0], 0.0f, 1.0f);
        float g = std::clamp(pixels[i * 4 + 1], 0.0f, 1.0f);
        float b = std::clamp(pixels[i * 4 + 2], 0.0f, 1.0f);
        
        rgb_data[i * 3 + 0] = static_cast<unsigned char>(r * 255.0f);
        rgb_data[i * 3 + 1] = static_cast<unsigned char>(g * 255.0f);
        rgb_data[i * 3 + 2] = static_cast<unsigned char>(b * 255.0f);
    }
    
    if (stbi_write_png(filename.c_str(), width, height, 3, rgb_data.data(), width * 3)) {
        std::cout << "PNG image saved: " << filename << std::endl;
        return true;
    } else {
        std::cerr << "Failed to save PNG image: " << filename << std::endl;
        return false;
    }
} 