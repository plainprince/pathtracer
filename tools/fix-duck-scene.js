#!/usr/bin/env node

import fs from 'fs';

async function fixDuckScene() {
    const sceneFile = '../scenes/duck.json';
    
    console.log('Loading duck scene...');
    const scene = JSON.parse(fs.readFileSync(sceneFile, 'utf8'));
    
    console.log('Original camera position:', scene.camera.position);
    console.log('Original materials:', scene.materials.map(m => ({ name: m.name, color: m.color })));
    
    // Fix camera position - much closer to the duck
    scene.camera.position = [20, 10, 25];
    scene.camera.pitch = -15;
    scene.camera.yaw = 225;
    
    // Fix render settings for faster testing
    scene.render.width = 800;
    scene.render.height = 600;
    scene.render.samples = 100;
    
    // Fix materials - the duck material was pure white
    for (let material of scene.materials) {
        if (material.name === 'blinn3-fx') {
            // Make the duck yellow like a rubber duck
            material.color = [0.9, 0.8, 0.2];
            material.roughness = 0.3;
            material.metallic = 0.0;
        }
    }
    
    // Add a light source
    scene.materials.push({
        name: "warm_light",
        color: [1.0, 1.0, 1.0],
        emission: [15, 12, 8],
        roughness: 0.0,
        metallic: 0.0
    });
    
    scene.spheres.push({
        center: [10, 30, 10],
        radius: 2.0,
        material: scene.materials.length - 1,
        name: "overhead_light"
    });
    
    console.log('Fixed camera position:', scene.camera.position);
    console.log('Fixed materials:', scene.materials.map(m => ({ name: m.name, color: m.color })));
    
    // Write the fixed scene
    fs.writeFileSync(sceneFile, JSON.stringify(scene, null, 2));
    console.log('✅ Duck scene fixed!');
    console.log('Test with: ./pathtracer duck --samples 50');
}

fixDuckScene().catch(console.error); 