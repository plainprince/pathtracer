#!/usr/bin/env node

import fs from 'fs';

function decimateTriangles(triangles, targetCount) {
    if (triangles.length <= targetCount) {
        return triangles;
    }
    
    console.log(`Decimating ${triangles.length} triangles to ${targetCount}...`);
    
    // Simple decimation: take every Nth triangle
    const step = Math.floor(triangles.length / targetCount);
    const decimated = [];
    
    for (let i = 0; i < triangles.length; i += step) {
        if (decimated.length < targetCount) {
            decimated.push(triangles[i]);
        }
    }
    
    console.log(`Result: ${decimated.length} triangles`);
    return decimated;
}

function reduceScene(scenePath, maxTriangles = 1000) {
    console.log(`Loading scene: ${scenePath}`);
    const scene = JSON.parse(fs.readFileSync(scenePath, 'utf8'));
    
    const originalCount = scene.triangles.length;
    console.log(`Original triangles: ${originalCount}`);
    
    if (originalCount <= maxTriangles) {
        console.log('Scene already within limits, no reduction needed.');
        return;
    }
    
    // Reduce triangles
    scene.triangles = decimateTriangles(scene.triangles, maxTriangles);
    
    // Update render settings for faster testing
    scene.render.samples = Math.min(scene.render.samples, 100);
    scene.render.width = Math.min(scene.render.width, 800);
    scene.render.height = Math.min(scene.render.height, 600);
    
    // Create backup and save reduced version
    const backupPath = scenePath.replace('.json', '_original.json');
    fs.writeFileSync(backupPath, JSON.stringify(JSON.parse(fs.readFileSync(scenePath, 'utf8')), null, 2));
    fs.writeFileSync(scenePath, JSON.stringify(scene, null, 2));
    
    console.log(`✅ Scene reduced and saved`);
    console.log(`📁 Original backed up to: ${backupPath}`);
    console.log(`🔹 Triangles: ${originalCount} → ${scene.triangles.length}`);
    console.log(`🔹 Samples: ${scene.render.samples}`);
    console.log(`🔹 Resolution: ${scene.render.width}x${scene.render.height}`);
}

function main() {
    const args = process.argv.slice(2);
    
    if (args.length < 1) {
        console.log('Usage: node reduce-model.js <scene-name> [max-triangles]');
        console.log('');
        console.log('Examples:');
        console.log('  node reduce-model.js duck 1000');
        console.log('  node reduce-model.js damaged-helmet 500');
        console.log('');
        console.log('This reduces triangle count to avoid GPU memory issues.');
        process.exit(1);
    }
    
    const sceneName = args[0];
    const maxTriangles = args[1] ? parseInt(args[1]) : 1000;
    const scenePath = `../scenes/${sceneName}.json`;
    
    if (!fs.existsSync(scenePath)) {
        console.error(`❌ Scene not found: ${scenePath}`);
        process.exit(1);
    }
    
    try {
        reduceScene(scenePath, maxTriangles);
        console.log(`\nTest with: ./pathtracer ${sceneName} --samples 50`);
    } catch (error) {
        console.error(`❌ Error: ${error.message}`);
        process.exit(1);
    }
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main();
} 