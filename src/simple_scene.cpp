#include "simple_scene.h"
#include "obj_loader.h"
#include "glb_loader.h"
#include <iostream>

void SimpleScene::createTestScene(float aspectRatio) {
    // Camera setup
    camera.position = Vec3(0, 0, 3);
    camera.look_at = Vec3(0, 0, 0);
    camera.up = Vec3(0, 1, 0);
    camera.fov = 45.0f;
    camera.aspect = aspectRatio;
    
    // Materials
    materials.clear();
    
    // Material 0: Ground (gray diffuse)
    Material ground;
    ground.color = Vec3(0.8f, 0.8f, 0.8f);
    ground.emission = Vec3(0, 0, 0);
    ground.roughness = 1.0f;
    ground.metallic = 0.0f;
    ground.transmission = 0.0f;
    ground.ior = 1.0f;
    ground.thin_walled = 0.0f;
    ground.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    ground.absorption_density = 0.0f;
    ground.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    ground.scattering_density = 0.0f;
    materials.push_back(ground);
    
    // Material 1: Regular Diffuse Material (NOT glass - for back sphere)
    Material back_diffuse;
    back_diffuse.color = Vec3(1.0f, 0.0f, 0.0f);  // Light gray color
    back_diffuse.emission = Vec3(0, 0, 0);
    back_diffuse.roughness = 1.0f;  // Diffuse surface - NOT glass
    back_diffuse.metallic = 0.0f;
    back_diffuse.transmission = 0.0f;  // NO transmission = NOT glass
    back_diffuse.ior = 1.0f;  // Air IOR = NOT glass
    back_diffuse.thin_walled = 0.0f;
    back_diffuse.absorption_color = Vec3(1.0f, 1.0f, 1.0f);  // No absorption
    back_diffuse.absorption_density = 0.0f;
    back_diffuse.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    back_diffuse.scattering_density = 0.0f;
    materials.push_back(back_diffuse);
    
    // Material 2: Clear Glass (for front/center sphere)
    Material front_glass;
    front_glass.color = Vec3(1.0f, 1.0f, 1.0f);
    front_glass.emission = Vec3(0, 0, 0);
    front_glass.roughness = 0.0f;  // Smooth glass
    front_glass.metallic = 0.0f;
    front_glass.transmission = 0.9f;  // Highly transparent = GLASS
    front_glass.ior = 1.5f;  // Glass IOR
    front_glass.thin_walled = 0.0f;
    front_glass.absorption_color = Vec3(0.95f, 0.98f, 1.0f);  // Slight blue tint
    front_glass.absorption_density = 0.1f;
    front_glass.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    front_glass.scattering_density = 0.0f;
    materials.push_back(front_glass);
    
    // Material 3: Glass with Volume Scattering (like frosted glass)
    Material scattering_glass;
    scattering_glass.color = Vec3(1.0f, 1.0f, 1.0f);  // White base
    scattering_glass.emission = Vec3(0, 0, 0);
    scattering_glass.roughness = 0.0f;  // Smooth surface 
    scattering_glass.metallic = 0.0f;
    scattering_glass.transmission = 0.9f;  // Mostly transparent
    scattering_glass.ior = 1.4f;  // Lower IOR for different look
    scattering_glass.thin_walled = 0.0f;
    scattering_glass.absorption_color = Vec3(1.0f, 1.0f, 1.0f);  // No absorption
    scattering_glass.absorption_density = 0.0f;
    scattering_glass.scattering_color = Vec3(0.95f, 0.85f, 0.75f);  // Warm scattering
    scattering_glass.scattering_density = 0.3f;  // Reduced scattering
    materials.push_back(scattering_glass);
    
    // Material 4: Light
    Material light;
    light.color = Vec3(1, 1, 1);
    light.emission = Vec3(8, 8, 8);
    light.roughness = 1.0f;
    light.metallic = 0.0f;
    light.transmission = 0.0f;
    light.ior = 1.0f;
    light.thin_walled = 0.0f;
    light.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    light.absorption_density = 0.0f;
    light.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    light.scattering_density = 0.0f;
    materials.push_back(light);
    
    // Spheres
    spheres.clear();
    
    // Ground sphere
    Sphere ground_sphere;
    ground_sphere.center = Vec3(0, -100.5f, 0);
    ground_sphere.radius = 100.0f;
    ground_sphere.material_id = 0;
    spheres.push_back(ground_sphere);
    
    // Center clear glass sphere (moved from left to center)
    Sphere glass_sphere;
    glass_sphere.center = Vec3(0.8f, 0, -3.0f);  // Now in center
    glass_sphere.radius = 0.5f;
    glass_sphere.material_id = 1;
    spheres.push_back(glass_sphere);
    
    // Green glass sphere behind clear sphere 
    Sphere colored_sphere;
    colored_sphere.center = Vec3(0, 0, 0.0f);  // Behind the clear sphere
    colored_sphere.radius = 0.5f;
    colored_sphere.material_id = 2;
    spheres.push_back(colored_sphere);
    
    // Left scattering sphere (moved from right to left)
    Sphere scattering_sphere;
    scattering_sphere.center = Vec3(-1.2f, 0, 0);  // Now on the left
    scattering_sphere.radius = 0.5f;
    scattering_sphere.material_id = 3;
    spheres.push_back(scattering_sphere);
    
    // Light sphere (above)
    Sphere light_sphere;
    light_sphere.center = Vec3(0, 2, 0);
    light_sphere.radius = 0.3f;
    light_sphere.material_id = 4;
    spheres.push_back(light_sphere);
    
    // Triangles (empty for now - focus on getting spheres working first)
    triangles.clear();
}

void SimpleScene::createTriangleScene(float aspectRatio) {
    clear();
    
    // Camera setup
    camera.position = Vec3(0, 0, 3);
    camera.look_at = Vec3(0, 0, 0);
    camera.up = Vec3(0, 1, 0);
    camera.fov = 45.0f;
    camera.aspect = aspectRatio;
    
    // Materials
    // Material 0: Ground (gray diffuse)
    Material ground;
    ground.color = Vec3(0.8f, 0.8f, 0.8f);
    ground.emission = Vec3(0, 0, 0);
    ground.roughness = 1.0f;
    ground.metallic = 0.0f;
    materials.push_back(ground);
    
    // Material 1: Red triangle
    Material red;
    red.color = Vec3(0.8f, 0.2f, 0.2f);
    red.emission = Vec3(0, 0, 0);
    red.roughness = 1.0f;
    red.metallic = 0.0f;
    materials.push_back(red);
    
    // Material 2: Green triangle
    Material green;
    green.color = Vec3(0.2f, 0.8f, 0.2f);
    green.emission = Vec3(0, 0, 0);
    green.roughness = 1.0f;
    green.metallic = 0.0f;
    materials.push_back(green);
    
    // Material 3: Blue triangle
    Material blue;
    blue.color = Vec3(0.2f, 0.2f, 0.8f);
    blue.emission = Vec3(0, 0, 0);
    blue.roughness = 1.0f;
    blue.metallic = 0.0f;
    materials.push_back(blue);
    
    // Material 4: Light
    Material light;
    light.color = Vec3(1, 1, 1);
    light.emission = Vec3(5, 5, 5);
    light.roughness = 1.0f;
    light.metallic = 0.0f;
    materials.push_back(light);
    
    // Ground plane (made of two triangles)
    Triangle ground1, ground2;
    ground1.v0 = Vec3(-10, -0.5f, -10);
    ground1.v1 = Vec3(10, -0.5f, -10);
    ground1.v2 = Vec3(-10, -0.5f, 10);
    ground1.material_id = 0;
    
    ground2.v0 = Vec3(10, -0.5f, -10);
    ground2.v1 = Vec3(10, -0.5f, 10);
    ground2.v2 = Vec3(-10, -0.5f, 10);
    ground2.material_id = 0;
    
    triangles.push_back(ground1);
    triangles.push_back(ground2);
    
    // Red triangle (vertical)
    Triangle redTri;
    redTri.v0 = Vec3(-1, 0, 0);
    redTri.v1 = Vec3(-0.5f, 1, 0);
    redTri.v2 = Vec3(0, 0, 0);
    redTri.material_id = 1;
    triangles.push_back(redTri);
    
    // Green triangle
    Triangle greenTri;
    greenTri.v0 = Vec3(0, 0, 0);
    greenTri.v1 = Vec3(0.5f, 1, 0);
    greenTri.v2 = Vec3(1, 0, 0);
    greenTri.material_id = 2;
    triangles.push_back(greenTri);
    
    // Blue triangle (behind)
    Triangle blueTri;
    blueTri.v0 = Vec3(-0.5f, 0.5f, -1);
    blueTri.v1 = Vec3(0.5f, 0.5f, -1);
    blueTri.v2 = Vec3(0, 1.5f, -1);
    blueTri.material_id = 3;
    triangles.push_back(blueTri);
    
    // Light sphere (small)
    Sphere light_sphere;
    light_sphere.center = Vec3(0, 2, 0);
    light_sphere.radius = 0.2f;
    light_sphere.material_id = 4;
    spheres.push_back(light_sphere);
}

void SimpleScene::createModelScene(const std::string& modelPath, bool no_emission, float aspectRatio) {
    clear();
    
    // Camera setup - FIXED to look towards positive Z where models are positioned
    camera.position = Vec3(0, 0, 2);   // Camera at positive Z
    camera.look_at = Vec3(0, 0, 0);    // Look towards origin where model will be
    camera.up = Vec3(0, 1, 0);
    camera.fov = 45.0f;
    camera.aspect = aspectRatio;
    
    // Materials - Create multiple colorful materials for variety
    // Material 0: Primary model material (warm copper)
    Material model_mat;
    model_mat.color = Vec3(0.9f, 0.5f, 0.3f);  // Warm copper
    model_mat.emission = Vec3(0, 0, 0);
    model_mat.roughness = 0.6f;
    model_mat.metallic = 0.3f;
    materials.push_back(model_mat);
    
    // Material 1: Secondary material (cool blue)  
    Material secondary_mat;
    secondary_mat.color = Vec3(0.3f, 0.5f, 0.9f);  // Cool blue
    secondary_mat.emission = Vec3(0, 0, 0);
    secondary_mat.roughness = 0.4f;
    secondary_mat.metallic = 0.7f;
    materials.push_back(secondary_mat);
    
    // Material 2: Accent material (bright green)
    Material accent_mat;
    accent_mat.color = Vec3(0.2f, 0.9f, 0.4f);  // Bright green
    accent_mat.emission = Vec3(0, 0, 0);
    accent_mat.roughness = 0.8f;
    accent_mat.metallic = 0.1f;
    materials.push_back(accent_mat);
    
    // Material 3: Ground
    Material ground;
    ground.color = Vec3(0.7f, 0.7f, 0.7f);
    ground.emission = Vec3(0, 0, 0);
    ground.roughness = 1.0f;
    ground.metallic = 0.0f;
    materials.push_back(ground);
    
    // Material 4: Light
    Material light;
    light.color = Vec3(1, 1, 1);
    light.emission = Vec3(20, 20, 20);  // Much brighter light!
    light.roughness = 1.0f;
    light.metallic = 0.0f;
    materials.push_back(light);
    
    // Load model (GLB or OBJ)
    bool loaded = false;
    
    // Try GLB first if it's a GLB file
    if (modelPath.find(".glb") != std::string::npos || modelPath.find(".gltf") != std::string::npos) {
        std::cout << "Detected GLB/GLTF file, using GLB loader..." << std::endl;
        
        // Clear existing materials since GLB loader will add its own
        materials.clear();
        
        // Create light material first (GLB loader will add model materials after)
        Material light;
        light.color = Vec3(1, 1, 1);
        light.emission = Vec3(20, 20, 20);
        light.roughness = 1.0f;
        light.metallic = 0.0f;
        materials.push_back(light);  // Index 0
        
        // Add ground material
        Material ground;
        ground.color = Vec3(0.7f, 0.7f, 0.7f);
        ground.emission = Vec3(0, 0, 0);
        ground.roughness = 1.0f;
        ground.metallic = 0.0f;
        materials.push_back(ground);  // Index 1
        
                    loaded = GLBLoader::loadGLB(modelPath, *this, no_emission);
    } 
    // Fall back to OBJ loader
    else if (modelPath.find(".obj") != std::string::npos) {
        std::cout << "Detected OBJ file, using OBJ loader..." << std::endl;
        loaded = ObjLoader::loadObj(modelPath, *this, 0);
    }
    
    if (!loaded) {
        std::cout << "Failed to load model, creating fallback scene" << std::endl;
        createTriangleScene();
        return;
    }
    
    std::cout << "DEBUG: Loaded " << triangles.size() << " triangles from " << modelPath << std::endl;
    if (triangles.size() > 0) {
        std::cout << "DEBUG: First triangle: v0=(" << triangles[0].v0.x << "," << triangles[0].v0.y << "," << triangles[0].v0.z << ")" << std::endl;
        std::cout << "DEBUG: Last triangle: v0=(" << triangles.back().v0.x << "," << triangles.back().v0.y << "," << triangles.back().v0.z << ")" << std::endl;
    }
    
    // Ground plane (enabled for proper floor)
    Triangle ground1;
    ground1.v0 = Vec3(-10, -1.0f, -10);
    ground1.v1 = Vec3(10, -1.0f, -10);
    ground1.v2 = Vec3(-10, -1.0f, 10);
    
    Triangle ground2;
    ground2.v0 = Vec3(10, -1.0f, -10);
    ground2.v1 = Vec3(10, -1.0f, 10);
    ground2.v2 = Vec3(-10, -1.0f, 10);
    
    // REMOVE ALL SPHERES TO TEST MODEL VISIBILITY
    
    // Set material IDs based on what we loaded
    if (modelPath.find(".glb") != std::string::npos || modelPath.find(".gltf") != std::string::npos) {
        // GLB: light=0, ground=1, model materials start at 2+
        ground1.material_id = 1;
        ground2.material_id = 1;
    } else {
        // OBJ: model=0-2, ground=3, light=4
        ground1.material_id = 3;
        ground2.material_id = 3;
    }
    
    triangles.push_back(ground1);
    triangles.push_back(ground2);
    
    // Add a light sphere for illumination
    Sphere light_sphere1;
    light_sphere1.center = Vec3(2, 3, 2);
    light_sphere1.radius = 0.5f;
    
    // Set material IDs based on what we loaded
    if (modelPath.find(".glb") != std::string::npos || modelPath.find(".gltf") != std::string::npos) {
        // GLB: light=0, ground=1, model materials start at 2+
        light_sphere1.material_id = 0;
    } else {
        // OBJ: model=0-2, ground=3, light=4
        light_sphere1.material_id = 4;
    }
    
    spheres.push_back(light_sphere1);
}

void SimpleScene::createShowcaseScene(float aspectRatio) {
    clear();
    
    // Camera setup - positioned to view the showcase scene
    camera.position = Vec3(0, 2, 8);
    camera.look_at = Vec3(0, 1, 0);
    camera.up = Vec3(0, 1, 0);
    camera.fov = 45.0f;
    camera.aspect = aspectRatio;
    
    // Materials showcase - diverse set of advanced materials
    
    // Material 0: Ground - Matte concrete
    Material ground;
    ground.color = Vec3(0.6f, 0.6f, 0.6f);
    ground.emission = Vec3(0, 0, 0);
    ground.roughness = 1.0f;
    ground.metallic = 0.0f;
    ground.transmission = 0.0f;
    ground.ior = 1.0f;
    ground.thin_walled = 0.0f;
    ground.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    ground.absorption_density = 0.0f;
    ground.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    ground.scattering_density = 0.0f;
    materials.push_back(ground);
    
    // Material 1: Suzanne - Polished copper metal
    Material suzanne_mat;
    suzanne_mat.color = Vec3(0.95f, 0.64f, 0.54f);  // Copper color
    suzanne_mat.emission = Vec3(0, 0, 0);
    suzanne_mat.roughness = 0.1f;  // Very smooth/polished
    suzanne_mat.metallic = 1.0f;   // Fully metallic
    suzanne_mat.transmission = 0.0f;
    suzanne_mat.ior = 1.0f;
    suzanne_mat.thin_walled = 0.0f;
    suzanne_mat.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    suzanne_mat.absorption_density = 0.0f;
    suzanne_mat.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    suzanne_mat.scattering_density = 0.0f;
    materials.push_back(suzanne_mat);
    
    // Material 2: Clear glass sphere
    Material clear_glass;
    clear_glass.color = Vec3(1.0f, 1.0f, 1.0f);
    clear_glass.emission = Vec3(0, 0, 0);
    clear_glass.roughness = 0.0f;
    clear_glass.metallic = 0.0f;
    clear_glass.transmission = 0.95f;  // Highly transparent
    clear_glass.ior = 1.5f;           // Glass IOR
    clear_glass.thin_walled = 0.0f;
    clear_glass.absorption_color = Vec3(0.98f, 1.0f, 0.98f);  // Slight green tint
    clear_glass.absorption_density = 0.05f;
    clear_glass.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    clear_glass.scattering_density = 0.0f;
    materials.push_back(clear_glass);
    
    // Material 3: Colored glass with absorption
    Material colored_glass;
    colored_glass.color = Vec3(1.0f, 1.0f, 1.0f);
    colored_glass.emission = Vec3(0, 0, 0);
    colored_glass.roughness = 0.0f;
    colored_glass.metallic = 0.0f;
    colored_glass.transmission = 0.9f;
    colored_glass.ior = 1.6f;  // Higher IOR for more refraction
    colored_glass.thin_walled = 0.0f;
    colored_glass.absorption_color = Vec3(0.2f, 0.6f, 1.0f);  // Blue absorption
    colored_glass.absorption_density = 0.8f;  // Strong absorption for color
    colored_glass.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    colored_glass.scattering_density = 0.0f;
    materials.push_back(colored_glass);
    
    // Material 4: Frosted glass with volume scattering
    Material frosted_glass;
    frosted_glass.color = Vec3(1.0f, 1.0f, 1.0f);
    frosted_glass.emission = Vec3(0, 0, 0);
    frosted_glass.roughness = 0.0f;  // Smooth surface
    frosted_glass.metallic = 0.0f;
    frosted_glass.transmission = 0.85f;
    frosted_glass.ior = 1.45f;
    frosted_glass.thin_walled = 0.0f;
    frosted_glass.absorption_color = Vec3(1.0f, 1.0f, 1.0f);  // No absorption
    frosted_glass.absorption_density = 0.0f;
    frosted_glass.scattering_color = Vec3(0.9f, 0.95f, 1.0f);  // Cool white scattering
    frosted_glass.scattering_density = 1.2f;  // Strong scattering for frosted effect
    materials.push_back(frosted_glass);
    
    // Material 5: Subsurface scattering material (wax/marble-like)
    Material subsurface_mat;
    subsurface_mat.color = Vec3(0.9f, 0.8f, 0.7f);  // Warm marble color
    subsurface_mat.emission = Vec3(0, 0, 0);
    subsurface_mat.roughness = 0.3f;
    subsurface_mat.metallic = 0.0f;
    subsurface_mat.transmission = 0.4f;  // Partial transparency for SSS
    subsurface_mat.ior = 1.4f;
    subsurface_mat.thin_walled = 0.0f;
    subsurface_mat.absorption_color = Vec3(0.95f, 0.85f, 0.75f);  // Warm absorption
    subsurface_mat.absorption_density = 0.3f;
    subsurface_mat.scattering_color = Vec3(1.0f, 0.9f, 0.8f);  // Warm scattering
    subsurface_mat.scattering_density = 0.8f;
    materials.push_back(subsurface_mat);
    
    // Material 6: Rough dielectric (ceramic-like)
    Material rough_dielectric;
    rough_dielectric.color = Vec3(0.8f, 0.3f, 0.2f);  // Terracotta red
    rough_dielectric.emission = Vec3(0, 0, 0);
    rough_dielectric.roughness = 0.8f;  // Very rough surface
    rough_dielectric.metallic = 0.0f;
    rough_dielectric.transmission = 0.0f;
    rough_dielectric.ior = 1.5f;  // Ceramic IOR
    rough_dielectric.thin_walled = 0.0f;
    rough_dielectric.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    rough_dielectric.absorption_density = 0.0f;
    rough_dielectric.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    rough_dielectric.scattering_density = 0.0f;
    materials.push_back(rough_dielectric);
    
    // Material 7: Brushed metal
    Material brushed_metal;
    brushed_metal.color = Vec3(0.7f, 0.7f, 0.75f);  // Steel color
    brushed_metal.emission = Vec3(0, 0, 0);
    brushed_metal.roughness = 0.4f;  // Medium roughness for brushed look
    brushed_metal.metallic = 1.0f;
    brushed_metal.transmission = 0.0f;
    brushed_metal.ior = 1.0f;
    brushed_metal.thin_walled = 0.0f;
    brushed_metal.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    brushed_metal.absorption_density = 0.0f;
    brushed_metal.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    brushed_metal.scattering_density = 0.0f;
    materials.push_back(brushed_metal);
    
    // Material 8: Bright area light
    Material light;
    light.color = Vec3(1, 1, 1);
    light.emission = Vec3(12, 12, 12);  // Bright light
    light.roughness = 1.0f;
    light.metallic = 0.0f;
    light.transmission = 0.0f;
    light.ior = 1.0f;
    light.thin_walled = 0.0f;
    light.absorption_color = Vec3(1.0f, 1.0f, 1.0f);
    light.absorption_density = 0.0f;
    light.scattering_color = Vec3(1.0f, 1.0f, 1.0f);
    light.scattering_density = 0.0f;
    materials.push_back(light);
    
    // Load Suzanne OBJ model as the centerpiece
    std::cout << "Loading Suzanne model for showcase scene..." << std::endl;
    if (!ObjLoader::loadObj("models/suzanne.obj", *this, 1)) {
        std::cout << "Failed to load Suzanne model, using fallback geometry" << std::endl;
        // Fallback: Create a simple cube if Suzanne fails to load
        // Front face
        Triangle t1; t1.v0 = Vec3(-0.5f, -0.5f, 0.5f); t1.v1 = Vec3(0.5f, -0.5f, 0.5f); t1.v2 = Vec3(0.5f, 0.5f, 0.5f); t1.material_id = 1;
        Triangle t2; t2.v0 = Vec3(-0.5f, -0.5f, 0.5f); t2.v1 = Vec3(0.5f, 0.5f, 0.5f); t2.v2 = Vec3(-0.5f, 0.5f, 0.5f); t2.material_id = 1;
        triangles.push_back(t1); triangles.push_back(t2);
    }
    
    // Move Suzanne up so she's sitting on the ground, not embedded in it
    std::cout << "Moving Suzanne up to sit properly on the ground..." << std::endl;
    float suzanne_lift = 1.0f;  // Lift Suzanne up by 1 unit
    for (auto& triangle : triangles) {
        // Only move triangles that belong to Suzanne (material_id = 1), not the ground plane
        if (triangle.material_id == 1) {
            triangle.v0.y += suzanne_lift;
            triangle.v1.y += suzanne_lift;
            triangle.v2.y += suzanne_lift;
        }
    }
    
    std::cout << "Loaded " << triangles.size() << " triangles for Suzanne and positioned above ground" << std::endl;
    
    // Create spheres to showcase different materials
    
    // Clear glass sphere
    Sphere glass_sphere1;
    glass_sphere1.center = Vec3(-3.0f, 1.0f, -1.0f);
    glass_sphere1.radius = 0.8f;
    glass_sphere1.material_id = 2;  // Clear glass
    spheres.push_back(glass_sphere1);
    
    // Colored glass sphere
    Sphere glass_sphere2;
    glass_sphere2.center = Vec3(3.0f, 1.0f, -1.0f);
    glass_sphere2.radius = 0.8f;
    glass_sphere2.material_id = 3;  // Colored glass
    spheres.push_back(glass_sphere2);
    
    // Frosted glass sphere
    Sphere glass_sphere3;
    glass_sphere3.center = Vec3(-2.0f, 1.0f, 2.0f);
    glass_sphere3.radius = 0.7f;
    glass_sphere3.material_id = 4;  // Frosted glass
    spheres.push_back(glass_sphere3);
    
    // Subsurface scattering sphere
    Sphere sss_sphere;
    sss_sphere.center = Vec3(2.0f, 1.0f, 2.0f);
    sss_sphere.radius = 0.7f;
    sss_sphere.material_id = 5;  // Subsurface material
    spheres.push_back(sss_sphere);
    
    // Rough dielectric sphere
    Sphere ceramic_sphere;
    ceramic_sphere.center = Vec3(-1.0f, 0.6f, -3.0f);
    ceramic_sphere.radius = 0.6f;
    ceramic_sphere.material_id = 6;  // Rough dielectric
    spheres.push_back(ceramic_sphere);
    
    // Brushed metal sphere
    Sphere metal_sphere;
    metal_sphere.center = Vec3(1.0f, 0.6f, -3.0f);
    metal_sphere.radius = 0.6f;
    metal_sphere.material_id = 7;  // Brushed metal
    spheres.push_back(metal_sphere);
    
    // Ground plane
    Triangle ground1;
    ground1.v0 = Vec3(-15, 0, -15);
    ground1.v1 = Vec3(15, 0, -15);
    ground1.v2 = Vec3(-15, 0, 15);
    ground1.material_id = 0;
    
    Triangle ground2;
    ground2.v0 = Vec3(15, 0, -15);
    ground2.v1 = Vec3(15, 0, 15);
    ground2.v2 = Vec3(-15, 0, 15);
    ground2.material_id = 0;
    
    triangles.push_back(ground1);
    triangles.push_back(ground2);
    
    // Add multiple light sources for better illumination
    
    // Main overhead light
    Sphere main_light;
    main_light.center = Vec3(0, 8, 0);
    main_light.radius = 1.0f;
    main_light.material_id = 8;
    spheres.push_back(main_light);
    
    // Secondary lights for rim lighting
    Sphere rim_light1;
    rim_light1.center = Vec3(-6, 6, 4);
    rim_light1.radius = 0.5f;
    rim_light1.material_id = 8;
    spheres.push_back(rim_light1);
    
    Sphere rim_light2;
    rim_light2.center = Vec3(6, 6, 4);
    rim_light2.radius = 0.5f;
    rim_light2.material_id = 8;
    spheres.push_back(rim_light2);
    
    std::cout << "Showcase scene created with " << materials.size() << " materials, " 
              << spheres.size() << " spheres, and " << triangles.size() << " triangles" << std::endl;
}

void SimpleScene::clear() {
    materials.clear();
    spheres.clear();
    triangles.clear();
} 