#!/usr/bin/env node

import fs from 'fs';
import path from 'path';

function escapeShaderCode(code) {
    return code
        .replace(/\\/g, '\\\\')
        .replace(/"/g, '\\"')
        .replace(/\n/g, '\\n')
        .replace(/\r/g, '\\r')
        .replace(/\t/g, '\\t');
}

function createTeapotShader() {
    const geometryShader = `
// Procedural Utah Teapot using distance functions
float sdTeapot(vec3 p) {
    // Teapot body using revolution of profile
    vec2 h = vec2(length(p.xz), p.y);
    
    // Teapot profile curve (simplified)
    float body = abs(h.x - 0.5) - 0.3 + 0.1 * sin(h.y * 6.0);
    body = max(body, abs(h.y) - 0.4);
    
    // Teapot spout
    vec3 spoutPos = p - vec3(0.8, 0.1, 0.0);
    float spout = length(spoutPos) - 0.1;
    
    // Teapot handle
    vec3 handlePos = p - vec3(-0.6, 0.0, 0.0);
    float handle = abs(length(handlePos.xy) - 0.3) - 0.05;
    handle = max(handle, abs(handlePos.z) - 0.05);
    
    return min(min(body, spout), handle);
}

bool intersectTeapot(vec3 ro, vec3 rd, out float t, out vec3 normal) {
    t = 0.0;
    for(int i = 0; i < 100; i++) {
        vec3 p = ro + rd * t;
        float d = sdTeapot(p);
        if(d < 0.001) {
            // Calculate normal using gradient
            vec2 eps = vec2(0.001, 0.0);
            normal = normalize(vec3(
                sdTeapot(p + eps.xyy) - sdTeapot(p - eps.xyy),
                sdTeapot(p + eps.yxy) - sdTeapot(p - eps.yxy),
                sdTeapot(p + eps.yyx) - sdTeapot(p - eps.yyx)
            ));
            return true;
        }
        t += d;
        if(t > 20.0) break;
    }
    return false;
}`;

    const materialShader = `
vec3 getTeapotMaterial(vec3 pos, vec3 normal) {
    // Procedural ceramic material
    vec3 baseColor = vec3(0.9, 0.8, 0.7);
    
    // Add some variation based on position
    float pattern = sin(pos.x * 10.0) * sin(pos.y * 10.0) * sin(pos.z * 10.0);
    baseColor += 0.1 * pattern;
    
    return baseColor;
}

float getTeapotRoughness(vec3 pos) {
    return 0.2; // Smooth ceramic
}

float getTeapotMetallic(vec3 pos) {
    return 0.0; // Non-metallic
}`;

    return { geometryShader, materialShader };
}

function createDragonShader() {
    const geometryShader = `
// Procedural Dragon using fractal noise
float noise(vec3 p) {
    return fract(sin(dot(p, vec3(12.9898, 78.233, 45.164))) * 43758.5453);
}

float sdDragon(vec3 p) {
    // Dragon body (elongated sphere)
    vec3 bodyPos = p;
    float body = length(bodyPos * vec3(1.0, 0.6, 0.8)) - 0.5;
    
    // Dragon head
    vec3 headPos = p - vec3(0.7, 0.1, 0.0);
    float head = length(headPos * vec3(0.8, 0.7, 0.7)) - 0.3;
    
    // Dragon tail
    vec3 tailPos = p - vec3(-0.8, 0.0, 0.0);
    float tail = length(tailPos * vec3(1.5, 0.3, 0.3)) - 0.2;
    
    // Wings
    vec3 wingPos1 = p - vec3(0.0, 0.3, 0.5);
    float wing1 = max(length(wingPos1 * vec3(0.3, 2.0, 0.1)) - 0.4, abs(wingPos1.y) - 0.3);
    
    vec3 wingPos2 = p - vec3(0.0, 0.3, -0.5);
    float wing2 = max(length(wingPos2 * vec3(0.3, 2.0, 0.1)) - 0.4, abs(wingPos2.y) - 0.3);
    
    // Add scales using noise
    float scales = 0.02 * noise(p * 20.0);
    
    return min(min(min(min(body, head), tail), wing1), wing2) + scales;
}

bool intersectDragon(vec3 ro, vec3 rd, out float t, out vec3 normal) {
    t = 0.0;
    for(int i = 0; i < 100; i++) {
        vec3 p = ro + rd * t;
        float d = sdDragon(p);
        if(d < 0.001) {
            vec2 eps = vec2(0.001, 0.0);
            normal = normalize(vec3(
                sdDragon(p + eps.xyy) - sdDragon(p - eps.xyy),
                sdDragon(p + eps.yxy) - sdDragon(p - eps.yxy),
                sdDragon(p + eps.yyx) - sdDragon(p - eps.yyx)
            ));
            return true;
        }
        t += d;
        if(t > 20.0) break;
    }
    return false;
}`;

    const materialShader = `
vec3 getDragonMaterial(vec3 pos, vec3 normal) {
    // Metallic dragon scales
    vec3 baseColor = vec3(0.3, 0.6, 0.2); // Green dragon
    
    // Scale pattern
    float scalePattern = sin(pos.x * 15.0) * sin(pos.y * 15.0) * sin(pos.z * 15.0);
    baseColor += 0.2 * scalePattern;
    
    return baseColor;
}

float getDragonRoughness(vec3 pos) {
    return 0.4; // Slightly rough scales
}

float getDragonMetallic(vec3 pos) {
    return 0.7; // Metallic scales
}`;

    return { geometryShader, materialShader };
}

function createShaderScene(sceneName, shaderType) {
    let shaders;
    
    switch(shaderType) {
        case 'teapot':
            shaders = createTeapotShader();
            break;
        case 'dragon':
            shaders = createDragonShader();
            break;
        default:
            throw new Error(`Unknown shader type: ${shaderType}`);
    }

    const scene = {
        camera: {
            position: [0, 1, 3],
            pitch: -10,
            yaw: 180,
            fov: 45
        },
        sky: {
            color: [0.5, 0.7, 1.0],
            brightness: 1.0
        },
        render: {
            width: 800,
            height: 600,
            samples: 200,
            bounces: 12
        },
        shader_geometry: {
            type: "procedural",
            vsh: escapeShaderCode(shaders.geometryShader),
            name: `procedural_${shaderType}`
        },
        shader_material: {
            type: "procedural",
            fsh: escapeShaderCode(shaders.materialShader),
            name: `${shaderType}_material`
        },
        // Legacy spheres for ground and lighting
        materials: [
            {
                name: "ground",
                color: [0.8, 0.8, 0.8],
                emission: [0, 0, 0],
                roughness: 0.9,
                metallic: 0.0
            },
            {
                name: "warm_light",
                color: [1.0, 1.0, 1.0],
                emission: [20, 16, 10],
                roughness: 0.0,
                metallic: 0.0
            }
        ],
        spheres: [
            {
                center: [0, -1000.5, 0],
                radius: 1000,
                material: 0,
                name: "ground_plane"
            },
            {
                center: [3, 3, 2],
                radius: 0.5,
                material: 1,
                name: "light_source"
            }
        ],
        triangles: [], // Empty - using procedural geometry
        metadata: {
            type: "shader_scene",
            geometry_type: "procedural",
            created: new Date().toISOString()
        }
    };

    return scene;
}

async function main() {
    const args = process.argv.slice(2);
    
    if (args.length < 2) {
        console.log('Usage: node create-shader-scene.js <type> <scene-name>');
        console.log('');
        console.log('Types:');
        console.log('  teapot  - Procedural Utah teapot');
        console.log('  dragon  - Procedural dragon');
        console.log('');
        console.log('Examples:');
        console.log('  node create-shader-scene.js teapot shader-teapot');
        console.log('  node create-shader-scene.js dragon shader-dragon');
        process.exit(1);
    }
    
    const shaderType = args[0];
    const sceneName = args[1];
    const outputFile = `../scenes/${sceneName}.json`;
    
    try {
        console.log(`Creating shader-based ${shaderType} scene...`);
        const scene = createShaderScene(sceneName, shaderType);
        
        fs.writeFileSync(outputFile, JSON.stringify(scene, null, 2));
        
        console.log(`✅ Shader scene created: ${outputFile}`);
        console.log('');
        console.log('Features:');
        console.log(`  🎨 Procedural ${shaderType} geometry`);
        console.log(`  ⚡ No triangle buffer limitations`);
        console.log(`  🔧 Embedded shader code`);
        console.log('');
        console.log('Next step: Update pathtracer to support shader-based geometry');
        console.log(`Test with: ./pathtracer ${sceneName} --samples 100`);
        
    } catch (error) {
        console.error(`❌ Error: ${error.message}`);
        process.exit(1);
    }
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main();
} 