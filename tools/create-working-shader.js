#!/usr/bin/env node

import fs from 'fs';

// Common shader header that matches original pathtracer interface
function getShaderHeader() {
    return [
        "#version 450",
        "",
        "layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;",
        "",
        "struct Camera {",
        "    vec3 position; float padding1;",
        "    vec3 look_at; float padding2;",
        "    vec3 up; float fov; float aspect;",
        "    float padding3, padding4, padding5;",
        "};",
        "",
        "struct Material {",
        "    vec3 color; float padding1;",
        "    vec3 emission; float roughness;",
        "    float metallic; float padding2, padding3, padding4;",
        "};",
        "",
        "struct Sphere {",
        "    vec3 center; float radius; float material_id;",
        "    float padding1, padding2, padding3;",
        "};",
        "",
        "struct Triangle {",
        "    vec3 v0; float padding1;",
        "    vec3 v1; float padding2;",
        "    vec3 v2; float material_id;",
        "};",
        "",
        "struct Ray { vec3 origin; vec3 direction; };",
        "struct HitInfo { bool hit; float t; vec3 point; vec3 normal; int material_id; };",
        "",
        "layout(binding = 0) uniform CameraUBO { Camera camera; };",
        "layout(binding = 1) uniform RenderParams {",
        "    uint width, height, sample_count, max_depth, frame;",
        "} params;",
        "layout(binding = 2, std430) readonly buffer MaterialBuffer { Material materials[]; };",
        "layout(binding = 3, std430) readonly buffer SphereBuffer { Sphere spheres[]; };",
        "layout(binding = 4, std430) readonly buffer TriangleBuffer { Triangle triangles[]; };",
        "layout(binding = 5, std430) writeonly buffer OutputBuffer { vec4 output_data[]; };",
        "",
        "const float PI = 3.14159265359;",
        "const float EPSILON = 0.001;",
        "",
        "uint rng_state;",
        "uint wang_hash(uint seed) {",
        "    seed = (seed ^ 61u) ^ (seed >> 16u); seed *= 9u;",
        "    seed = seed ^ (seed >> 4u); seed *= 0x27d4eb2du;",
        "    seed = seed ^ (seed >> 15u); return seed;",
        "}",
        "float random() { rng_state = wang_hash(rng_state); return float(rng_state) / 4294967296.0; }",
        "",
        "vec3 random_hemisphere_direction(vec3 normal) {",
        "    vec3 random_dir;",
        "    do {",
        "        random_dir = vec3(random() * 2.0 - 1.0, random() * 2.0 - 1.0, random() * 2.0 - 1.0);",
        "    } while (length(random_dir) > 1.0);",
        "    random_dir = normalize(random_dir);",
        "    if (dot(random_dir, normal) < 0.0) random_dir = -random_dir;",
        "    return normalize(random_dir);",
        "}"
    ];
}

function getSphereIntersection() {
    return [
        "HitInfo intersect_sphere(Ray ray, Sphere sphere) {",
        "    HitInfo hit; hit.hit = false; hit.t = 1e30;",
        "    vec3 oc = ray.origin - sphere.center;",
        "    float a = dot(ray.direction, ray.direction);",
        "    float b = 2.0 * dot(oc, ray.direction);",
        "    float c = dot(oc, oc) - sphere.radius * sphere.radius;",
        "    float discriminant = b * b - 4.0 * a * c;",
        "    if (discriminant >= 0.0) {",
        "        float sqrt_discriminant = sqrt(discriminant);",
        "        float t1 = (-b - sqrt_discriminant) / (2.0 * a);",
        "        float t2 = (-b + sqrt_discriminant) / (2.0 * a);",
        "        float t = (t1 > EPSILON) ? t1 : t2;",
        "        if (t > EPSILON) {",
        "            hit.hit = true; hit.t = t;",
        "            hit.point = ray.origin + ray.direction * t;",
        "            hit.normal = normalize(hit.point - sphere.center);",
        "            hit.material_id = int(sphere.material_id);",
        "        }",
        "    }",
        "    return hit;",
        "}",
        "",
        "HitInfo intersect_triangle(Ray ray, Triangle triangle) {",
        "    HitInfo hit; hit.hit = false; hit.t = 1e30;",
        "    return hit; // Stub for procedural scenes",
        "}"
    ];
}

function getMainLoop() {
    return [
        "vec3 trace_ray(Ray initial_ray) {",
        "    Ray ray = initial_ray;",
        "    vec3 color = vec3(0.0); vec3 throughput = vec3(1.0);",
        "    for (uint depth = 0u; depth < params.max_depth; depth++) {",
        "        HitInfo hit = intersect_scene(ray);",
        "        if (!hit.hit) {",
        "            float t = 0.5 * (ray.direction.y + 1.0);",
        "            vec3 sky_color = mix(vec3(1.0), vec3(0.5, 0.7, 1.0), t);",
        "            color += throughput * sky_color; break;",
        "        }",
        "        Material material = materials[hit.material_id];",
        "        color += throughput * material.emission;",
        "        if (depth > 3u) {",
        "            float max_component = max(throughput.r, max(throughput.g, throughput.b));",
        "            if (random() > max_component) break;",
        "            throughput /= max_component;",
        "        }",
        "        vec3 new_direction = (material.metallic > 0.5) ?",
        "            normalize(mix(reflect(ray.direction, hit.normal), random_hemisphere_direction(hit.normal), material.roughness)) :",
        "            random_hemisphere_direction(hit.normal);",
        "        throughput *= material.color;",
        "        ray.origin = hit.point + hit.normal * EPSILON;",
        "        ray.direction = new_direction;",
        "    }",
        "    return color;",
        "}",
        "",
        "void main() {",
        "    uvec2 pixel = gl_GlobalInvocationID.xy;",
        "    if (pixel.x >= params.width || pixel.y >= params.height) return;",
        "    rng_state = wang_hash(pixel.y * params.width + pixel.x + params.frame * 719393);",
        "    vec3 color = vec3(0.0);",
        "    for (uint s = 0u; s < params.sample_count; s++) {",
        "        vec2 jitter = vec2(random(), random()) - 0.5;",
        "        vec2 uv = (vec2(pixel) + jitter) / vec2(params.width, params.height);",
        "        uv = uv * 2.0 - 1.0; uv.x *= camera.aspect;",
        "        float focal_length = 1.0 / tan(camera.fov * 0.5);",
        "        vec3 forward = normalize(camera.look_at - camera.position);",
        "        vec3 right = normalize(cross(forward, camera.up));",
        "        vec3 up = cross(right, forward);",
        "        vec3 direction = normalize(uv.x * right + uv.y * up + focal_length * forward);",
        "        Ray ray; ray.origin = camera.position; ray.direction = direction;",
        "        color += trace_ray(ray);",
        "    }",
        "    color /= float(params.sample_count);",
        "    color = pow(color, vec3(1.0 / 2.2));",
        "    uint index = pixel.y * params.width + pixel.x;",
        "    output_data[index] = vec4(color, 1.0);",
        "}"
    ];
}

function createTeapotShader() {
    const header = getShaderHeader();
    const geometryCode = [
        "float sdTeapot(vec3 p) {",
        "    vec3 bodyPos = p;",
        "    float body = length(bodyPos / vec3(0.8, 0.6, 0.8)) - 0.5;",
        "    vec3 spoutPos = p - vec3(0.7, 0.0, 0.0);",
        "    float spout = length(spoutPos) - 0.1;",
        "    spout = max(spout, -(spoutPos.x + 0.2));",
        "    vec3 handlePos = p - vec3(-0.5, 0.0, 0.0);",
        "    float handle = abs(length(handlePos.yz) - 0.3) - 0.05;",
        "    handle = max(handle, abs(handlePos.x) - 0.1);",
        "    handle = max(handle, handlePos.y + 0.1);",
        "    vec3 lidPos = p - vec3(0.0, 0.4, 0.0);",
        "    float lid = length(lidPos / vec3(0.6, 0.1, 0.6)) - 0.4;",
        "    return min(min(min(body, spout), handle), lid);",
        "}",
        "",
        "HitInfo intersect_procedural(Ray ray) {",
        "    HitInfo hit; hit.hit = false; hit.t = 1e30;",
        "    float t = 0.0;",
        "    for (int i = 0; i < 100; i++) {",
        "        vec3 p = ray.origin + ray.direction * t;",
        "        float d = sdTeapot(p);",
        "        if (d < EPSILON) {",
        "            hit.hit = true; hit.t = t; hit.point = p;",
        "            vec2 eps = vec2(EPSILON, 0.0);",
        "            hit.normal = normalize(vec3(",
        "                sdTeapot(p + eps.xyy) - sdTeapot(p - eps.xyy),",
        "                sdTeapot(p + eps.yxy) - sdTeapot(p - eps.yxy),",
        "                sdTeapot(p + eps.yyx) - sdTeapot(p - eps.yyx)",
        "            ));",
        "            hit.material_id = 2; break;",
        "        }",
        "        t += d; if (t > 20.0) break;",
        "    }",
        "    return hit;",
        "}"
    ];
    
    const intersectionCode = [
        "HitInfo intersect_scene(Ray ray) {",
        "    HitInfo closest_hit; closest_hit.hit = false; closest_hit.t = 1e30;",
        "    HitInfo proc_hit = intersect_procedural(ray);",
        "    if (proc_hit.hit && proc_hit.t < closest_hit.t) closest_hit = proc_hit;",
        "    for (int i = 0; i < spheres.length(); i++) {",
        "        HitInfo hit = intersect_sphere(ray, spheres[i]);",
        "        if (hit.hit && hit.t < closest_hit.t) closest_hit = hit;",
        "    }",
        "    for (int i = 0; i < triangles.length(); i++) {",
        "        HitInfo hit = intersect_triangle(ray, triangles[i]);",
        "        if (hit.hit && hit.t < closest_hit.t) closest_hit = hit;",
        "    }",
        "    return closest_hit;",
        "}"
    ];
    
    return [
        ...header,
        ...geometryCode,
        ...getSphereIntersection(),
        ...intersectionCode,
        ...getMainLoop()
    ];
}

function createDragonShader() {
    const header = getShaderHeader();
    const geometryCode = [
        "float noise(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 45.164))) * 43758.5453); }",
        "",
        "float sdDragon(vec3 p) {",
        "    vec3 bodyPos = p;",
        "    float body = length(bodyPos / vec3(1.2, 0.6, 0.8)) - 0.4;",
        "    vec3 headPos = p - vec3(0.8, 0.1, 0.0);",
        "    float head = length(headPos / vec3(0.5, 0.4, 0.4)) - 0.25;",
        "    vec3 tailPos = p - vec3(-1.0, 0.0, 0.0);",
        "    tailPos.y += sin(tailPos.x * 3.0) * 0.2;",
        "    float tail = length(tailPos / vec3(0.8, 0.2, 0.2)) - 0.15;",
        "    vec3 wingPos1 = abs(p) - vec3(0.2, 0.3, 0.6);",
        "    float wing = max(max(wingPos1.x, wingPos1.y), wingPos1.z);",
        "    wing = max(wing, -(length(p.yz) - 0.8));",
        "    float scales = 0.02 * noise(p * 15.0);",
        "    return min(min(min(body, head), tail), wing) + scales;",
        "}",
        "",
        "HitInfo intersect_procedural(Ray ray) {",
        "    HitInfo hit; hit.hit = false; hit.t = 1e30;",
        "    float t = 0.0;",
        "    for (int i = 0; i < 100; i++) {",
        "        vec3 p = ray.origin + ray.direction * t;",
        "        float d = sdDragon(p);",
        "        if (d < EPSILON) {",
        "            hit.hit = true; hit.t = t; hit.point = p;",
        "            vec2 eps = vec2(EPSILON, 0.0);",
        "            hit.normal = normalize(vec3(",
        "                sdDragon(p + eps.xyy) - sdDragon(p - eps.xyy),",
        "                sdDragon(p + eps.yxy) - sdDragon(p - eps.yxy),",
        "                sdDragon(p + eps.yyx) - sdDragon(p - eps.yyx)",
        "            ));",
        "            hit.material_id = 2; break;",
        "        }",
        "        t += d; if (t > 20.0) break;",
        "    }",
        "    return hit;",
        "}"
    ];
    
    const intersectionCode = [
        "HitInfo intersect_scene(Ray ray) {",
        "    HitInfo closest_hit; closest_hit.hit = false; closest_hit.t = 1e30;",
        "    HitInfo proc_hit = intersect_procedural(ray);",
        "    if (proc_hit.hit && proc_hit.t < closest_hit.t) closest_hit = proc_hit;",
        "    for (int i = 0; i < spheres.length(); i++) {",
        "        HitInfo hit = intersect_sphere(ray, spheres[i]);",
        "        if (hit.hit && hit.t < closest_hit.t) closest_hit = hit;",
        "    }",
        "    return closest_hit;",
        "}"
    ];
    
    return [
        ...header,
        ...geometryCode,
        ...getSphereIntersection(),
        ...intersectionCode,
        ...getMainLoop()
    ];
}

function createSphereFieldShader() {
    const header = getShaderHeader();
    const geometryCode = [
        "float hash(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 45.164))) * 43758.5453); }",
        "",
        "float sdSphereField(vec3 p) {",
        "    float minDist = 1000.0;",
        "    for (int x = -3; x <= 3; x++) {",
        "        for (int z = -3; z <= 3; z++) {",
        "            vec3 spherePos = vec3(float(x) * 2.5, 0, float(z) * 2.5);",
        "            float h = hash(spherePos);",
        "            spherePos.y += sin(h * 20.0) * 0.5;",
        "            spherePos.x += sin(h * 13.0) * 0.3;",
        "            spherePos.z += cos(h * 17.0) * 0.3;",
        "            float radius = 0.4 + h * 0.3;",
        "            float dist = length(p - spherePos) - radius;",
        "            minDist = min(minDist, dist);",
        "        }",
        "    }",
        "    return minDist;",
        "}",
        "",
        "HitInfo intersect_procedural(Ray ray) {",
        "    HitInfo hit; hit.hit = false; hit.t = 1e30;",
        "    float t = 0.0;",
        "    for (int i = 0; i < 80; i++) {",
        "        vec3 p = ray.origin + ray.direction * t;",
        "        float d = sdSphereField(p);",
        "        if (d < EPSILON) {",
        "            hit.hit = true; hit.t = t; hit.point = p;",
        "            vec2 eps = vec2(EPSILON, 0.0);",
        "            hit.normal = normalize(vec3(",
        "                sdSphereField(p + eps.xyy) - sdSphereField(p - eps.xyy),",
        "                sdSphereField(p + eps.yxy) - sdSphereField(p - eps.yxy),",
        "                sdSphereField(p + eps.yyx) - sdSphereField(p - eps.yyx)",
        "            ));",
        "            hit.material_id = 2; break;",
        "        }",
        "        t += d; if (t > 30.0) break;",
        "    }",
        "    return hit;",
        "}",
        "",
        "bool intersectGround(Ray ray, out HitInfo hit) {",
        "    float t = (-2.0 - ray.origin.y) / ray.direction.y;",
        "    if (t > EPSILON && t < hit.t) {",
        "        hit.hit = true; hit.t = t;",
        "        hit.point = ray.origin + ray.direction * t;",
        "        hit.normal = vec3(0, 1, 0); hit.material_id = 0;",
        "        return true;",
        "    }",
        "    return false;",
        "}"
    ];
    
    const intersectionCode = [
        "HitInfo intersect_scene(Ray ray) {",
        "    HitInfo closest_hit; closest_hit.hit = false; closest_hit.t = 1e30;",
        "    HitInfo proc_hit = intersect_procedural(ray);",
        "    if (proc_hit.hit && proc_hit.t < closest_hit.t) closest_hit = proc_hit;",
        "    intersectGround(ray, closest_hit);",
        "    for (int i = 0; i < spheres.length(); i++) {",
        "        HitInfo hit = intersect_sphere(ray, spheres[i]);",
        "        if (hit.hit && hit.t < closest_hit.t) closest_hit = hit;",
        "    }",
        "    return closest_hit;",
        "}"
    ];
    
    return [
        ...header,
        ...geometryCode,
        ...getSphereIntersection(),
        ...intersectionCode,
        ...getMainLoop()
    ];
}

async function main() {
    const args = process.argv.slice(2);
    
    if (args.length < 2) {
        console.log('Usage: node create-working-shader.js <type> <scene-name>');
        console.log('');
        console.log('Types:');
        console.log('  teapot       - Procedural Utah teapot');
        console.log('  dragon       - Procedural dragon');
        console.log('  sphere-field - Field of procedural spheres');
        console.log('');
        console.log('Creates WORKING embedded shaders with correct interface!');
        process.exit(1);
    }
    
    const type = args[0];
    const sceneName = args[1];
    
    let shaderLines, cameraPos, materials, spheres, description;
    
    if (type === 'teapot') {
        shaderLines = createTeapotShader();
        cameraPos = [0, 1.5, 4];
        materials = [
            { name: "ground", color: [0.8, 0.8, 0.8], emission: [0, 0, 0], roughness: 0.9, metallic: 0.0 },
            { name: "light", color: [1.0, 1.0, 1.0], emission: [15, 12, 8], roughness: 0.0, metallic: 0.0 },
            { name: "teapot", color: [0.9, 0.8, 0.7], emission: [0, 0, 0], roughness: 0.2, metallic: 0.0 }
        ];
        spheres = [{ center: [3, 3, 2], radius: 0.5, material_id: 1 }];
        description = "Procedural Utah teapot with proper camera positioning";
    } else if (type === 'dragon') {
        shaderLines = createDragonShader();
        cameraPos = [0, 2, 5];
        materials = [
            { name: "ground", color: [0.3, 0.3, 0.3], emission: [0, 0, 0], roughness: 0.8, metallic: 0.0 },
            { name: "light", color: [1.0, 1.0, 1.0], emission: [10, 8, 6], roughness: 0.0, metallic: 0.0 },
            { name: "dragon", color: [0.2, 0.6, 0.3], emission: [0, 0, 0], roughness: 0.3, metallic: 0.8 }
        ];
        spheres = [{ center: [4, 4, 3], radius: 0.5, material_id: 1 }];
        description = "Procedural dragon with metallic scales";
    } else if (type === 'sphere-field') {
        shaderLines = createSphereFieldShader();
        cameraPos = [0, 6, 12];
        materials = [
            { name: "ground", color: [0.3, 0.3, 0.3], emission: [0, 0, 0], roughness: 0.0, metallic: 1.0 },
            { name: "light", color: [1.0, 1.0, 1.0], emission: [8, 6, 4], roughness: 0.0, metallic: 0.0 },
            { name: "spheres", color: [0.8, 0.6, 0.4], emission: [0, 0, 0], roughness: 0.2, metallic: 0.7 }
        ];
        spheres = [{ center: [5, 5, 5], radius: 0.3, material_id: 1 }];
        description = "Field of procedural spheres with mirror ground";
    } else {
        console.error('Unknown type. Use: teapot, dragon, or sphere-field');
        process.exit(1);
    }
    
    const scene = {
        camera: {
            position: cameraPos,
            pitch: -15,
            yaw: 180,
            fov: 45
        },
        sky: { color: [0.5, 0.7, 1.0], brightness: 1.0 },
        render: { width: 800, height: 600, samples: 100, bounces: 8 },
        materials: materials,
        spheres: spheres,
        triangles: [],
        shader: shaderLines,
        metadata: { type: "working_embedded_shader", description: description }
    };
    
    const sceneFile = `../scenes/${sceneName}.json`;
    fs.writeFileSync(sceneFile, JSON.stringify(scene, null, 2));
    
    console.log(`✅ Working shader scene created!`);
    console.log(`📄 Scene: ${sceneFile}`);
    console.log(`📦 Shader: ${shaderLines.length} lines`);
    console.log(`🎨 Type: ${type}`);
    console.log(`📝 ${description}`);
    console.log(``);
    console.log(`Next: ./pathtracer ${sceneName}`);
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main();
} 