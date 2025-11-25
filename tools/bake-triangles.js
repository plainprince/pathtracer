#!/usr/bin/env node

import fs from 'fs';

function bakeTrianglesIntoShader(triangles) {
    console.log(`🔥 Baking ${triangles.length} triangles into compute shader with BVH...`);
    
    // Read base shader template
    const baseShader = fs.readFileSync('../shaders/pathtracer.comp', 'utf8');
    
    // Generate individual triangle functions (outside of any other function)
    let triangleFunctions = [];
    
    // Add standard Möller-Trumbore implementation first
    triangleFunctions.push("bool intersectTriangleMT(Ray ray, vec3 v0, vec3 v1, vec3 v2, int material_id, out HitInfo hit) {");
    triangleFunctions.push("    vec3 edge1 = v1 - v0;");
    triangleFunctions.push("    vec3 edge2 = v2 - v0;");
    triangleFunctions.push("    vec3 h = cross(ray.direction, edge2);");
    triangleFunctions.push("    float a = dot(edge1, h);");
    triangleFunctions.push("    if (a > -0.00001 && a < 0.00001) return false;");
    triangleFunctions.push("    float f = 1.0 / a;");
    triangleFunctions.push("    vec3 s = ray.origin - v0;");
    triangleFunctions.push("    float u = f * dot(s, h);");
    triangleFunctions.push("    if (u < 0.0 || u > 1.0) return false;");
    triangleFunctions.push("    vec3 q = cross(s, edge1);");
    triangleFunctions.push("    float v = f * dot(ray.direction, q);");
    triangleFunctions.push("    if (v < 0.0 || u + v > 1.0) return false;");
    triangleFunctions.push("    float t = f * dot(edge2, q);");
    triangleFunctions.push("    if (t > 0.001) {");
    triangleFunctions.push("        hit.hit = true;");
    triangleFunctions.push("        hit.t = t;");
    triangleFunctions.push("        hit.point = ray.origin + ray.direction * t;");
    triangleFunctions.push("        hit.normal = normalize(cross(edge1, edge2));");
    triangleFunctions.push("        hit.material_id = material_id;");
    triangleFunctions.push("        return true;");
    triangleFunctions.push("    }");
    triangleFunctions.push("    return false;");
    triangleFunctions.push("}");
    triangleFunctions.push("");
    
    // Generate individual triangle intersection functions
    for (let i = 0; i < triangles.length; i++) {
        const tri = triangles[i];
        triangleFunctions.push(`bool intersectTriangle_${i}(Ray ray, out HitInfo hit) {`);
        triangleFunctions.push(`    vec3 v0 = vec3(${tri.vertices[0].map(v => v.toFixed(6)).join(', ')});`);
        triangleFunctions.push(`    vec3 v1 = vec3(${tri.vertices[1].map(v => v.toFixed(6)).join(', ')});`);
        triangleFunctions.push(`    vec3 v2 = vec3(${tri.vertices[2].map(v => v.toFixed(6)).join(', ')});`);
        triangleFunctions.push(`    return intersectTriangleMT(ray, v0, v1, v2, ${tri.material}, hit);`);
        triangleFunctions.push(`}`);
        triangleFunctions.push("");
    }
    
    // Generate simple BVH traversal function
    let bvhCode = [];
    bvhCode.push("bool intersectHardcodedTriangles(Ray ray, out HitInfo hit) {");
    bvhCode.push("    hit.hit = false;");
    bvhCode.push("    hit.t = 1e30;");
    bvhCode.push("    HitInfo temp_hit;");
    bvhCode.push("");
    
    // Simple linear traversal for small triangle counts
    for (let i = 0; i < triangles.length; i++) {
        bvhCode.push(`    if (intersectTriangle_${i}(ray, temp_hit)) {`);
        bvhCode.push(`        if (temp_hit.t < hit.t) hit = temp_hit;`);
        bvhCode.push(`    }`);
    }
    
    bvhCode.push("    return hit.hit;");
    bvhCode.push("}");
    
    // Insert triangle functions before intersect_scene()
    const withTriangleFunctions = baseShader.replace(
        'HitInfo intersect_scene(Ray ray) {',
        triangleFunctions.join('\n') + '\n' + bvhCode.join('\n') + '\n\nHitInfo intersect_scene(Ray ray) {'
    );
    
    // Replace triangle intersection in shader
    const finalShader = withTriangleFunctions.replace(
        /\/\/ Simple BVH-like spatial culling for triangles[\s\S]*?^    return closest_hit;/m,
        `// Test hardcoded triangles with BVH
    if (intersectHardcodedTriangles(ray, closest_hit)) {
        // Triangle hit found
    }
    
    return closest_hit;`
    );
    
    return finalShader.split('\n');
}

function main() {
    const args = process.argv.slice(2);
    if (args.length < 2) {
        console.log('Usage: node bake-triangles.js <input-scene.json> <output-scene.json>');
        console.log('Example: node bake-triangles.js test-simple-triangles.json test-baked.json');
        process.exit(1);
    }
    
    const inputFile = args[0];
    const outputFile = args[1];
    
    console.log(`Converting ${inputFile} to baked shader...`);
    
    const scene = JSON.parse(fs.readFileSync(inputFile, 'utf8'));
    
    if (!scene.triangles || scene.triangles.length === 0) {
        console.error('No triangles found in scene!');
        return;
    }
    
    // Bake triangles into shader
    const bakedShader = bakeTrianglesIntoShader(scene.triangles);
    
    // Create new scene with embedded shader and no triangles
    const newScene = {
        ...scene,
        triangles: [], // Remove triangle data
        shader: bakedShader, // Embedded compute shader with hardcoded triangles
        metadata: {
            ...scene.metadata,
            type: 'baked_shader',
            original_triangles: scene.triangles.length,
            description: `Baked ${scene.triangles.length} triangles into compute shader`
        }
    };
    
    fs.writeFileSync(outputFile, JSON.stringify(newScene, null, 2));
    console.log(`✅ Baked shader scene saved: ${outputFile}`);
    console.log(`Original: ${scene.triangles.length} triangles, ${(fs.statSync(inputFile).size / 1024).toFixed(1)}KB`);
    console.log(`Baked: 0 triangles, ${(fs.statSync(outputFile).size / 1024 / 1024).toFixed(1)}MB`);
}

main(); 