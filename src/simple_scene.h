#pragma once

#include <vector>

struct Vec3 {
    float x, y, z;
    Vec3() : x(0), y(0), z(0) {}
    Vec3(float x, float y, float z) : x(x), y(y), z(z) {}
};

struct Material {
    Vec3 color;
    float padding1;
    Vec3 emission;
    float roughness;
    float metallic;
    
    // NEW: Transmission and glass properties
    float transmission;      // 0.0 = opaque, 1.0 = fully transparent
    float ior;              // Index of refraction (1.0 = air, 1.5 = glass, 2.4 = diamond)
    float thin_walled;      // 0.0 = thick glass, 1.0 = thin film
    
    // NEW: Volume properties (Beer's law absorption and scattering)
    Vec3 absorption_color;   // Color tint for Beer's law absorption
    float absorption_density; // Density multiplier for absorption
    Vec3 scattering_color;   // Color for subsurface/volume scattering  
    float scattering_density; // Density for volume scattering
    
    // EXPANDED PADDING: Pad to 256 bytes for Vulkan minUniformBufferOffsetAlignment
    float padding2, padding3, padding4, padding5, padding6, padding7, padding8, padding9;
    float padding10, padding11, padding12, padding13, padding14, padding15, padding16, padding17;
    float padding18, padding19, padding20, padding21, padding22, padding23, padding24, padding25;
    float padding26, padding27, padding28, padding29, padding30, padding31, padding32, padding33;
    float padding34, padding35, padding36, padding37, padding38, padding39, padding40, padding41;
    float padding42, padding43, padding44, padding45; // Total: 256 bytes (88 + 168 padding)
};

struct Sphere {
    Vec3 center;
    float radius;
    float material_id;
    float padding1, padding2, padding3;
};

struct Triangle {
    Vec3 v0;
    float padding1;
    Vec3 v1;
    float padding2;
    Vec3 v2;
    float material_id;
};

struct Camera {
    Vec3 position;
    float padding1;
    Vec3 look_at;
    float padding2;
    Vec3 up;
    float fov;
    float aspect;
    float padding3, padding4, padding5;
};

struct RenderParams {
    uint32_t width;
    uint32_t height;
    uint32_t sample_count;
    uint32_t max_depth;
    uint32_t frame;
    uint32_t tile_offset_x;
    uint32_t tile_offset_y;
    uint32_t full_width;
    uint32_t full_height;
};

class SimpleScene {
public:
    Camera camera;
    std::vector<Material> materials;
    std::vector<Sphere> spheres;
    std::vector<Triangle> triangles;
    
    void createTestScene(float aspectRatio = 800.0f / 600.0f);
    void createTriangleScene(float aspectRatio = 800.0f / 600.0f);
    void createModelScene(const std::string& modelPath, bool no_emission = false, float aspectRatio = 800.0f / 600.0f);
    void createShowcaseScene(float aspectRatio = 800.0f / 600.0f);  // NEW: Advanced materials showcase with Suzanne
    void clear();
}; 