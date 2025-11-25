#version 450

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 fragColor;

// Data structures - same as compute shader but cleaned up
struct Camera {
    vec3 position;
    float padding1;
    vec3 look_at;
    float padding2;
    vec3 up;
    float fov;
    float aspect;
    float padding3, padding4, padding5;
};

struct Material {
    vec3 color;
    float padding1;
    vec3 emission;
    float roughness;
    float metallic;
    
    // NEW: Transmission and glass properties
    float transmission;      // 0.0 = opaque, 1.0 = fully transparent
    float ior;              // Index of refraction (1.0 = air, 1.5 = glass, 2.4 = diamond)
    float thin_walled;      // 0.0 = thick glass, 1.0 = thin film
    
    // NEW: Volume properties (Beer's law absorption and scattering)
    vec3 absorption_color;   // Color tint for Beer's law absorption
    float absorption_density; // Density multiplier for absorption
    vec3 scattering_color;   // Color for subsurface/volume scattering  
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
    vec3 center;
    float radius;
    float material_id;
    float padding1, padding2, padding3;
};

struct Triangle {
    vec3 v0;
    float padding1;
    vec3 v1;
    float padding2;
    vec3 v2;
    float material_id;
};

// BVH Node structure (matches C++ BVHNode)
struct BVHNode {
    float min_x, min_y, min_z, max_x, max_y, max_z;  // AABB bounds
    int left_child;   // Index to left child (-1 if leaf)
    int right_child;  // Index to right child (-1 if leaf)
    int first_triangle; // Index of first triangle (if leaf)
    int triangle_count; // Number of triangles (if leaf)
    float padding1, padding2; // Align to 16 bytes
};

struct Ray {
    vec3 origin;
    vec3 direction;
};

struct HitInfo {
    bool hit;
    float t;
    vec3 point;
    vec3 normal;
    int material_id;
};

struct RenderParams {
    uint width;
    uint height;
    uint sample_count;
    uint max_depth;
    uint frame;
    float time;
    uint padding1, padding2;
};

// Uniform buffers
layout(set = 0, binding = 0) uniform CameraBuffer {
    Camera camera;
};

layout(set = 0, binding = 1) uniform ParamsBuffer {
    RenderParams params;
};

layout(set = 0, binding = 2) readonly buffer MaterialsBuffer {
    Material materials[];
};

layout(set = 0, binding = 3) readonly buffer SpheresBuffer {
    Sphere spheres[];
};

layout(set = 0, binding = 4) readonly buffer TrianglesBuffer {
    Triangle triangles[];
};

layout(set = 0, binding = 5) readonly buffer BVHNodesBuffer {
    BVHNode bvh_nodes[];
};

// No accumulation texture needed for single-frame rendering

// Random number generation - simplified and cleaned up
uint rng_state;

void init_rng(uint pixel_x, uint pixel_y, uint frame) {
    rng_state = (pixel_x * 1973u + pixel_y * 9277u + frame * 26699u) | 1u;
}

uint pcg_hash() {
    uint state = rng_state;
    rng_state = rng_state * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

float random_float() {
    return float(pcg_hash()) / 4294967296.0;
}

vec3 random_hemisphere(vec3 normal) {
    float u1 = random_float();
    float u2 = random_float();
    
    float cos_theta = sqrt(u1);
    float sin_theta = sqrt(1.0 - u1);
    float phi = 2.0 * 3.14159265359 * u2;
    
    vec3 h = vec3(cos(phi) * sin_theta, sin(phi) * sin_theta, cos_theta);
    
    vec3 up = abs(normal.z) < 0.999 ? vec3(0, 0, 1) : vec3(1, 0, 0);
    vec3 tangent = normalize(cross(up, normal));
    vec3 bitangent = cross(normal, tangent);
    
    return normalize(tangent * h.x + bitangent * h.y + normal * h.z);
}

// Simplified intersection functions
HitInfo intersect_sphere(Ray ray, Sphere sphere) {
    HitInfo hit;
    hit.hit = false;
    hit.t = 1e30;
    
    vec3 offset = ray.origin - sphere.center;
    float a = dot(ray.direction, ray.direction);
    float b = 2.0 * dot(offset, ray.direction);
    float c = dot(offset, offset) - sphere.radius * sphere.radius;
    
    float discriminant = b * b - 4.0 * a * c;
    
    if (discriminant >= 0.0) {
        float t = (-b - sqrt(discriminant)) / (2.0 * a);
        if (t > 0.001) {
            hit.hit = true;
            hit.t = t;
            hit.point = ray.origin + t * ray.direction;
            hit.normal = normalize(hit.point - sphere.center);
            hit.material_id = int(sphere.material_id);
        }
    }
    
    return hit;
}

HitInfo intersect_triangle(Ray ray, Triangle tri) {
    HitInfo hit;
    hit.hit = false;
    hit.t = 1e30;
    
    vec3 edge1 = tri.v1 - tri.v0;
    vec3 edge2 = tri.v2 - tri.v0;
    
    vec3 h = cross(ray.direction, edge2);
    float a = dot(edge1, h);
    
    if (a > -0.00001 && a < 0.00001) {
        return hit;
    }
    
    float f = 1.0 / a;
    vec3 s = ray.origin - tri.v0;
    float u = f * dot(s, h);
    
    if (u < 0.0 || u > 1.0) {
        return hit;
    }
    
    vec3 q = cross(s, edge1);
    float v = f * dot(ray.direction, q);
    
    if (v < 0.0 || u + v > 1.0) {
        return hit;
    }
    
    float t = f * dot(edge2, q);
    
    if (t > 0.001) {
        hit.hit = true;
        hit.t = t;
        hit.point = ray.origin + t * ray.direction;
        hit.normal = normalize(cross(edge1, edge2));
        hit.material_id = int(tri.material_id);
    }
    
    return hit;
}

// AABB intersection test - FIXED VERSION WITH DIVISION BY ZERO HANDLING
float intersect_aabb(Ray ray, float min_x, float min_y, float min_z, 
                     float max_x, float max_y, float max_z) {
    vec3 aabbMin = vec3(min_x, min_y, min_z);
    vec3 aabbMax = vec3(max_x, max_y, max_z);
    
    // Handle division by zero
    vec3 invDir = vec3(
        abs(ray.direction.x) < 1e-8 ? 1e8 : 1.0 / ray.direction.x,
        abs(ray.direction.y) < 1e-8 ? 1e8 : 1.0 / ray.direction.y,
        abs(ray.direction.z) < 1e-8 ? 1e8 : 1.0 / ray.direction.z
    );
    
    vec3 tMin = (aabbMin - ray.origin) * invDir;
    vec3 tMax = (aabbMax - ray.origin) * invDir;

    vec3 t1 = min(tMin, tMax);
    vec3 t2 = max(tMin, tMax);

    float tNear = max(max(t1.x, t1.y), t1.z);
    float tFar  = min(min(t2.x, t2.y), t2.z);

    if (tNear > tFar || tFar < 0.001) {
        return -1.0; // No hit
    }

    return max(tNear, 0.001); // Hit distance, ensure positive
}

// BVH traversal with stack (GPU-friendly)
HitInfo intersect_scene(Ray ray) {
    HitInfo closest_hit;
    closest_hit.hit = false;
    closest_hit.t = 1e30;
    
    // Test spheres first (not in BVH)
    for (int i = 0; i < spheres.length(); i++) {
        HitInfo hit = intersect_sphere(ray, spheres[i]);
        if (hit.hit && hit.t < closest_hit.t) {
            closest_hit = hit;
        }
    }
    
    // BVH traversal for triangles  
    if (bvh_nodes.length() > 0) { // PROPER BVH TRAVERSAL WITH FIXED AABB
        // Stack-based traversal
        int stack[32];
        int stack_ptr = 0;
        stack[0] = 0;  // Start with root node
        
        int iterations = 0;
        const int MAX_ITERATIONS = 1024;
        
        while (stack_ptr >= 0 && iterations < MAX_ITERATIONS) {
            iterations++;
            int node_index = stack[stack_ptr--];
            
            if (node_index < 0 || node_index >= bvh_nodes.length()) continue;
            
            BVHNode node = bvh_nodes[node_index];
            
            // Test AABB intersection using FIXED function
            float aabb_t = intersect_aabb(ray, node.min_x, node.min_y, node.min_z,
                                         node.max_x, node.max_y, node.max_z);
            if (aabb_t < 0.0) { // RE-ENABLE AABB CHECK
                continue; // No AABB hit
            }
            
            // Check if leaf node
            if (node.left_child == -1 && node.right_child == -1) {
                // Leaf node - test triangles with PROPER triangle intersection
                for (int i = 0; i < node.triangle_count; i++) {
                    int tri_index = node.first_triangle + i;
                    if (tri_index >= 0 && tri_index < triangles.length()) {
                        HitInfo hit = intersect_triangle(ray, triangles[tri_index]);
                        if (hit.hit && hit.t < closest_hit.t) {
                            closest_hit = hit;
                        }
                    }
                }
            } else {
                // Internal node - add children to stack (with bounds check)
                if (node.right_child >= 0 && stack_ptr < 30) {
                    stack[++stack_ptr] = node.right_child;
                }
                if (node.left_child >= 0 && stack_ptr < 30) {
                    stack[++stack_ptr] = node.left_child;
                }
            }
        }
    } else {
        // Fallback to brute force if no BVH
        for (int i = 0; i < min(triangles.length(), 1000); i++) { // Limit for memory safety
            HitInfo hit = intersect_triangle(ray, triangles[i]);
            if (hit.hit && hit.t < closest_hit.t) {
                closest_hit = hit;
            }
        }
    }
    
    return closest_hit;
}

// Single sample pathtracing
vec3 trace_ray(Ray ray) {
    vec3 color = vec3(0.0);
    vec3 throughput = vec3(1.0);
    
    for (int bounce = 0; bounce < int(params.max_depth); bounce++) {
        HitInfo hit = intersect_scene(ray);
        
        if (!hit.hit) {
            // Sky color - reduced brightness
            color += throughput * vec3(0.2, 0.3, 0.4);
            break;
        }
        
        // Bounds check for materials
        if (hit.material_id < 0 || hit.material_id >= materials.length()) {
            break;
        }
        
        // Get material and IMMEDIATELY clean up hit data
        Material material = materials[hit.material_id];
        vec3 hit_point = hit.point;
        vec3 hit_normal = hit.normal;
        int material_id = hit.material_id; // Save material ID before clearing
        
        // Clear hit struct to prevent memory buildup
        hit.hit = false;
        hit.t = 0.0;
        hit.point = vec3(0.0);
        hit.normal = vec3(0.0);
        hit.material_id = -1;
        
        // Add emission for ANY material that has emission > 0 (not hardcoded!)
        if (length(material.emission) > 0.01) {
            color += throughput * material.emission;
        }
        
        // Proper Monte Carlo material scattering
        vec3 scatter_direction;
        vec3 attenuation;
        bool is_transmission = false;
        
        // DYNAMIC GLASS DETECTION: Use transmission property instead of hardcoded IDs!
        if (material.transmission > 0.1) {
            // GLASS MATERIAL - Any material with transmission > 0.1 is glass
            float eta = 1.0 / material.ior;
            float cos_theta = min(dot(-ray.direction, hit_normal), 1.0);
            float fresnel = 0.04 + 0.96 * pow(1.0 - cos_theta, 5.0);
            
            if (random_float() < fresnel) {
                // Reflection
                scatter_direction = reflect(ray.direction, hit_normal);
                attenuation = material.color * 0.9;
                is_transmission = false;
            } else {
                // Transmission
                scatter_direction = refract(ray.direction, hit_normal, eta);
                if (length(scatter_direction) > 0.1) {
                    // Valid refraction
                    attenuation = material.color * material.transmission;
                    is_transmission = true;
                } else {
                    // Total internal reflection
                    scatter_direction = reflect(ray.direction, hit_normal);
                    attenuation = material.color * 0.9;
                    is_transmission = false;
                }
            }
        } else if (material.metallic > 0.5) {
            // Metallic reflection
            scatter_direction = reflect(ray.direction, hit_normal);
            attenuation = material.color;
        } else {
            // Diffuse scattering with cosine weighting
            scatter_direction = random_hemisphere(hit_normal);
            attenuation = material.color;
        }
        
        // Update throughput (multiply, don't set!)
        throughput *= attenuation;
        
        // Russian roulette for path termination
        float survival_prob = max(throughput.x, max(throughput.y, throughput.z));
        if (bounce > 3 && random_float() > survival_prob) {
            // Clean up before breaking
            throughput = vec3(0.0);
            break;
        }
        
        if (bounce > 3) {
            throughput /= survival_prob;
        }
        
        // Setup next ray and clean up previous ray data
        if (is_transmission) {
            ray.origin = hit_point - hit_normal * 0.001; // Move into surface for transmission
        } else {
            ray.origin = hit_point + hit_normal * 0.001; // Move away from surface for reflection
        }
        ray.direction = scatter_direction;
        
        // Clean up temporary variables
        hit_point = vec3(0.0);
        hit_normal = vec3(0.0);
        scatter_direction = vec3(0.0);
        material.color = vec3(0.0);
        material.emission = vec3(0.0);
    }
    
    // Clean up before returning
    throughput = vec3(0.0);
    ray.origin = vec3(0.0);
    ray.direction = vec3(0.0);
    
    return color;
}

void main() {
    // Calculate pixel coordinates
    vec2 pixel = fragTexCoord * vec2(params.width, params.height);
    uint pixel_x = uint(pixel.x);
    uint pixel_y = uint(pixel.y);
    
    // Initialize RNG for this pixel and frame
    init_rng(pixel_x, pixel_y, params.frame);
    
    // Calculate ray direction
    float u = (pixel.x + random_float()) / float(params.width);
    float v = (pixel.y + random_float()) / float(params.height);
    
    u = u * 2.0 - 1.0;
    v = v * 2.0 - 1.0;
    v = -v; // Flip Y
    
    // Calculate camera ray
    float aspect = camera.aspect;
    float fov_rad = camera.fov * 3.14159265359 / 180.0;
    float scale = tan(fov_rad * 0.5);
    
    vec3 camera_right = normalize(cross(camera.look_at - camera.position, camera.up));
    vec3 camera_up = normalize(cross(camera_right, camera.look_at - camera.position));
    vec3 camera_forward = normalize(camera.look_at - camera.position);
    
    vec3 ray_dir = normalize(
        u * scale * aspect * camera_right +
        v * scale * camera_up +
        camera_forward
    );
    
    Ray ray;
    ray.origin = camera.position;
    ray.direction = ray_dir;
    
    // PROGRESSIVE RENDERING: Single sample per GPU call (perfect for real-time!)
    vec3 final_color = vec3(0.0);
    uint safe_sample_count = min(params.sample_count, 1u); // Always 1 sample per GPU call for progressive rendering
    
    for (uint s = 0u; s < safe_sample_count; s++) {
        // Re-seed RNG for each sample
        init_rng(pixel_x, pixel_y, params.frame * params.sample_count + s);
        
        // Calculate slightly jittered ray direction
        float u = (pixel.x + random_float()) / float(params.width);
        float v = (pixel.y + random_float()) / float(params.height);
        
        u = u * 2.0 - 1.0;
        v = v * 2.0 - 1.0;
        v = -v; // Flip Y
        
        vec3 ray_dir = normalize(
            u * scale * aspect * camera_right +
            v * scale * camera_up +
            camera_forward
        );
        
        Ray sample_ray;
        sample_ray.origin = camera.position;
        sample_ray.direction = ray_dir;
        
        // Trace this sample
        vec3 sample_color = trace_ray(sample_ray);
        final_color += sample_color;
        
        // CRITICAL: Clean up variables after each sample to prevent memory buildup
        sample_ray.origin = vec3(0.0);
        sample_ray.direction = vec3(0.0);
        ray_dir = vec3(0.0);
        sample_color = vec3(0.0);
        u = 0.0;
        v = 0.0;
    }
    
    // Average the samples
    final_color /= float(safe_sample_count);
    
    // Gamma correction
    final_color = pow(final_color, vec3(1.0 / 2.2));
    
    fragColor = vec4(final_color, 1.0);
} 