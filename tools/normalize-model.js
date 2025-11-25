#!/usr/bin/env node

import fs from 'fs';
import path from 'path';

function printUsage() {
    console.log('Usage: node normalize-model.js <scene.json> [options]');
    console.log('');
    console.log('Options:');
    console.log('  --target-size <size>    Target size for largest dimension (default: 2.0)');
    console.log('  --center-y <y>          Y position to center model at (default: 0)');
    console.log('  --camera-distance <d>   Camera distance multiplier (default: 3.0)');
    console.log('  --output <file>         Output file name (default: normalized-<input>)');
    console.log('');
    console.log('Example:');
    console.log('  node normalize-model.js duck-scene.json --target-size 1.5 --camera-distance 4.0');
}

function calculateTriangleBounds(triangles) {
    if (triangles.length === 0) {
        return {
            min: [0, 0, 0],
            max: [0, 0, 0],
            center: [0, 0, 0],
            size: 0
        };
    }
    
    let min = [Infinity, Infinity, Infinity];
    let max = [-Infinity, -Infinity, -Infinity];
    
    for (const triangle of triangles) {
        // Check all three vertices
        const vertices = [triangle.v0, triangle.v1, triangle.v2];
        for (const vertex of vertices) {
            for (let i = 0; i < 3; i++) {
                min[i] = Math.min(min[i], vertex[i]);
                max[i] = Math.max(max[i], vertex[i]);
            }
        }
    }
    
    const center = [
        (min[0] + max[0]) / 2,
        (min[1] + max[1]) / 2,
        (min[2] + max[2]) / 2
    ];
    
    const size = Math.max(
        max[0] - min[0],
        max[1] - min[1],
        max[2] - min[2]
    );
    
    return { min, max, center, size };
}

function normalizeTriangles(triangles, currentBounds, targetSize, centerY) {
    if (triangles.length === 0) return triangles;
    
    const scale = targetSize / currentBounds.size;
    const offset = [
        -currentBounds.center[0] * scale,
        centerY - currentBounds.center[1] * scale,
        -currentBounds.center[2] * scale
    ];
    
    console.log(`Scaling by ${scale.toFixed(3)}`);
    console.log(`Translating by [${offset.map(x => x.toFixed(3)).join(', ')}]`);
    
    return triangles.map(triangle => ({
        ...triangle,
        v0: [
            triangle.v0[0] * scale + offset[0],
            triangle.v0[1] * scale + offset[1],
            triangle.v0[2] * scale + offset[2]
        ],
        v1: [
            triangle.v1[0] * scale + offset[0],
            triangle.v1[1] * scale + offset[1],
            triangle.v1[2] * scale + offset[2]
        ],
        v2: [
            triangle.v2[0] * scale + offset[0],
            triangle.v2[1] * scale + offset[1],
            triangle.v2[2] * scale + offset[2]
        ]
    }));
}

function generateOptimalCamera(bounds, cameraDistance) {
    const distance = bounds.size * cameraDistance;
    
    return {
        position: [0, bounds.center[1] + bounds.size * 0.3, distance],
        pitch: -10,
        yaw: 180,
        fov: 45
    };
}

function normalizeScene(inputFile, options = {}) {
    const {
        targetSize = 2.0,
        centerY = 0,
        cameraDistance = 3.0,
        outputFile = null
    } = options;
    
    console.log(`Loading scene: ${inputFile}`);
    
    if (!fs.existsSync(inputFile)) {
        throw new Error(`Scene file not found: ${inputFile}`);
    }
    
    const scene = JSON.parse(fs.readFileSync(inputFile, 'utf8'));
    
    if (!scene.triangles || scene.triangles.length === 0) {
        console.log('Warning: No triangles found in scene');
        return scene;
    }
    
    console.log(`Found ${scene.triangles.length} triangles`);
    
    // Calculate current bounds
    const currentBounds = calculateTriangleBounds(scene.triangles);
    console.log(`Current bounds: [${currentBounds.min.map(x => x.toFixed(3)).join(', ')}] to [${currentBounds.max.map(x => x.toFixed(3)).join(', ')}]`);
    console.log(`Current center: [${currentBounds.center.map(x => x.toFixed(3)).join(', ')}]`);
    console.log(`Current size: ${currentBounds.size.toFixed(3)}`);
    
    // Normalize triangles
    scene.triangles = normalizeTriangles(scene.triangles, currentBounds, targetSize, centerY);
    
    // Calculate new bounds
    const newBounds = calculateTriangleBounds(scene.triangles);
    console.log(`New bounds: [${newBounds.min.map(x => x.toFixed(3)).join(', ')}] to [${newBounds.max.map(x => x.toFixed(3)).join(', ')}]`);
    console.log(`New center: [${newBounds.center.map(x => x.toFixed(3)).join(', ')}]`);
    console.log(`New size: ${newBounds.size.toFixed(3)}`);
    
    // Update camera
    scene.camera = generateOptimalCamera(newBounds, cameraDistance);
    console.log(`Updated camera: position [${scene.camera.position.map(x => x.toFixed(3)).join(', ')}], distance ${(scene.camera.position[2]).toFixed(3)}`);
    
    // Update metadata
    if (!scene.metadata) scene.metadata = {};
    scene.metadata.normalized = true;
    scene.metadata.original_bounds = currentBounds;
    scene.metadata.normalization = {
        target_size: targetSize,
        center_y: centerY,
        camera_distance: cameraDistance,
        scale_factor: targetSize / currentBounds.size
    };
    
    // Save normalized scene
    const defaultOutput = `../scenes/normalized-${path.basename(inputFile)}`;
    const output = outputFile || defaultOutput;
    
    fs.writeFileSync(output, JSON.stringify(scene, null, 2));
    console.log(`Normalized scene saved: ${output}`);
    
    return scene;
}

function main() {
    const args = process.argv.slice(2);
    
    if (args.length === 0 || args.includes('--help') || args.includes('-h')) {
        printUsage();
        process.exit(0);
    }
    
    const inputFile = args[0];
    const options = {};
    
    for (let i = 1; i < args.length; i += 2) {
        const flag = args[i];
        const value = args[i + 1];
        
        switch (flag) {
            case '--target-size':
                options.targetSize = parseFloat(value);
                break;
            case '--center-y':
                options.centerY = parseFloat(value);
                break;
            case '--camera-distance':
                options.cameraDistance = parseFloat(value);
                break;
            case '--output':
                options.outputFile = value;
                break;
            default:
                console.error(`Unknown option: ${flag}`);
                process.exit(1);
        }
    }
    
    try {
        normalizeScene(inputFile, options);
        console.log('✅ Model normalization complete!');
    } catch (error) {
        console.error(`Error: ${error.message}`);
        process.exit(1);
    }
}

main(); 