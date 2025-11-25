#!/usr/bin/env node

import fs from 'fs';

function generateChunkedTriangleShader(triangles, chunkSize = 64) {
    console.log(`🔥 Baking ${triangles.length} triangles into chunked shader (${chunkSize} per chunk)...`);
    
    const chunks = [];
    for (let i = 0; i < triangles.length; i += chunkSize) {
        chunks.push(triangles.slice(i, i + chunkSize));
    }
    
    console.log(`Created ${chunks.length} chunks of ~${chunkSize} triangles each`);
    
    let code = [];
    
    // Generate chunk data arrays
    for (let chunkIdx = 0; chunkIdx < chunks.length; chunkIdx++) {
        const chunk = chunks[chunkIdx];
        code.push(`// Chunk ${chunkIdx}: ${chunk.length} triangles`);
        code.push(`const vec3 chunk${chunkIdx}_v0[${chunk.length}] = vec3[${chunk.length}](`);
        for (let i = 0; i < chunk.length; i++) {
            const tri = chunk[i];
            const comma = i < chunk.length - 1 ? ',' : '';
            code.push(`    vec3(${tri.vertices[0].map(v => v.toFixed(6)).join(', ')})${comma}`);
        }
        code.push(`);`);
        
        code.push(`const vec3 chunk${chunkIdx}_v1[${chunk.length}] = vec3[${chunk.length}](`);
        for (let i = 0; i < chunk.length; i++) {
            const tri = chunk[i];
            const comma = i < chunk.length - 1 ? ',' : '';
            code.push(`    vec3(${tri.vertices[1].map(v => v.toFixed(6)).join(', ')})${comma}`);
        }
        code.push(`);`);
        
        code.push(`const vec3 chunk${chunkIdx}_v2[${chunk.length}] = vec3[${chunk.length}](`);
        for (let i = 0; i < chunk.length; i++) {
            const tri = chunk[i];
            const comma = i < chunk.length - 1 ? ',' : '';
            code.push(`    vec3(${tri.vertices[2].map(v => v.toFixed(6)).join(', ')})${comma}`);
        }
        code.push(`);`);
        
        code.push(`const int chunk${chunkIdx}_materials[${chunk.length}] = int[${chunk.length}](`);
        for (let i = 0; i < chunk.length; i++) {
            const tri = chunk[i];
            const comma = i < chunk.length - 1 ? ',' : '';
            code.push(`    ${tri.material}${comma}`);
        }
        code.push(`);`);
        code.push(``);
    }
    
    // Generate Möller-Trumbore function
    code.push("bool intersectTriangleMT(Ray ray, vec3 v0, vec3 v1, vec3 v2, int material_id, out HitInfo hit) {");
    code.push("    vec3 edge1 = v1 - v0;");
    code.push("    vec3 edge2 = v2 - v0;");
    code.push("    vec3 h = cross(ray.direction, edge2);");
    code.push("    float a = dot(edge1, h);");
    code.push("    if (a > -0.00001 && a < 0.00001) return false;");
    code.push("    float f = 1.0 / a;");
    code.push("    vec3 s = ray.origin - v0;");
    code.push("    float u = f * dot(s, h);");
    code.push("    if (u < 0.0 || u > 1.0) return false;");
    code.push("    vec3 q = cross(s, edge1);");
    code.push("    float v = f * dot(ray.direction, q);");
    code.push("    if (v < 0.0 || u + v > 1.0) return false;");
    code.push("    float t = f * dot(edge2, q);");
    code.push("    if (t > 0.001) {");
    code.push("        hit.hit = true;");
    code.push("        hit.t = t;");
    code.push("        hit.point = ray.origin + ray.direction * t;");
    code.push("        hit.normal = normalize(cross(edge1, edge2));");
    code.push("        hit.material_id = material_id;");
    code.push("        return true;");
    code.push("    }");
    code.push("    return false;");
    code.push("}");
    code.push("");
    
    // Generate chunk testing functions
    for (let chunkIdx = 0; chunkIdx < chunks.length; chunkIdx++) {
        const chunk = chunks[chunkIdx];
        code.push(`bool testChunk${chunkIdx}(Ray ray, out HitInfo hit) {`);
        code.push(`    hit.hit = false;`);
        code.push(`    hit.t = 1e30;`);
        code.push(`    HitInfo temp_hit;`);
        code.push(`    for (int i = 0; i < ${chunk.length}; i++) {`);
        code.push(`        if (intersectTriangleMT(ray, chunk${chunkIdx}_v0[i], chunk${chunkIdx}_v1[i], chunk${chunkIdx}_v2[i], chunk${chunkIdx}_materials[i], temp_hit)) {`);
        code.push(`            if (temp_hit.t < hit.t) hit = temp_hit;`);
        code.push(`        }`);
        code.push(`    }`);
        code.push(`    return hit.hit;`);
        code.push(`}`);
        code.push(``);
    }
    
    // Calculate chunk bounding boxes for BVH
    const chunkBounds = chunks.map(chunk => {
        let bounds = {
            min: [Infinity, Infinity, Infinity],
            max: [-Infinity, -Infinity, -Infinity]
        };
        
        for (const tri of chunk) {
            for (const vertex of tri.vertices) {
                for (let i = 0; i < 3; i++) {
                    bounds.min[i] = Math.min(bounds.min[i], vertex[i]);
                    bounds.max[i] = Math.max(bounds.max[i], vertex[i]);
                }
            }
        }
        
        return bounds;
    });
    
    // Generate main intersection function with BVH for chunks
    code.push("bool intersectHardcodedTriangles(Ray ray, out HitInfo hit) {");
    code.push("    hit.hit = false;");
    code.push("    hit.t = 1e30;");
    code.push("    HitInfo temp_hit;");
    code.push("");
    
    // Simple BVH: test chunks based on ray direction
    if (chunks.length <= 8) {
        // Small number of chunks - test all
        for (let i = 0; i < chunks.length; i++) {
            code.push(`    if (testChunk${i}(ray, temp_hit)) {`);
            code.push(`        if (temp_hit.t < hit.t) hit = temp_hit;`);
            code.push(`    }`);
        }
    } else {
        // Large number of chunks - use spatial subdivision
        code.push("    vec3 ray_abs = abs(ray.direction);");
        code.push("    int primary_axis = (ray_abs.x > ray_abs.y && ray_abs.x > ray_abs.z) ? 0 : (ray_abs.y > ray_abs.z) ? 1 : 2;");
        code.push("");
        
        // Generate BVH tree for chunks
        function generateChunkBVH(chunkIndices, depth) {
            if (chunkIndices.length <= 4) {
                // Leaf - test all chunks
                for (const idx of chunkIndices) {
                    code.push(`    if (testChunk${idx}(ray, temp_hit)) {`);
                    code.push(`        if (temp_hit.t < hit.t) hit = temp_hit;`);
                    code.push(`    }`);
                }
                return;
            }
            
            // Split chunks by spatial median
            const axis = depth % 3;
            const sortedChunks = chunkIndices.map(idx => ({
                idx,
                center: [
                    (chunkBounds[idx].min[0] + chunkBounds[idx].max[0]) / 2,
                    (chunkBounds[idx].min[1] + chunkBounds[idx].max[1]) / 2,
                    (chunkBounds[idx].min[2] + chunkBounds[idx].max[2]) / 2
                ]
            })).sort((a, b) => a.center[axis] - b.center[axis]);
            
            const mid = Math.floor(sortedChunks.length / 2);
            const leftChunks = sortedChunks.slice(0, mid).map(c => c.idx);
            const rightChunks = sortedChunks.slice(mid).map(c => c.idx);
            const splitPoint = sortedChunks[mid].center[axis];
            
            const axisName = ['x', 'y', 'z'][axis];
            code.push(`    if (ray.origin.${axisName} + ray.direction.${axisName} * hit.t < ${splitPoint.toFixed(3)}) {`);
            generateChunkBVH(leftChunks, depth + 1);
            code.push(`    } else {`);
            generateChunkBVH(rightChunks, depth + 1);
            code.push(`    }`);
        }
        
        const allChunkIndices = Array.from({length: chunks.length}, (_, i) => i);
        generateChunkBVH(allChunkIndices, 0);
    }
    
    code.push("    return hit.hit;");
    code.push("}");
    
    return code.join('\n');
}

function bakeChunkedShader(triangles) {
    // Read base shader template
    const baseShader = fs.readFileSync('../shaders/pathtracer.comp', 'utf8');
    
    // Generate chunked triangle code
    const chunkedCode = generateChunkedTriangleShader(triangles);
    
    // Insert before intersect_scene()
    const withChunkedCode = baseShader.replace(
        'HitInfo intersect_scene(Ray ray) {',
        chunkedCode + '\n\nHitInfo intersect_scene(Ray ray) {'
    );
    
    // Replace triangle intersection in shader
    const finalShader = withChunkedCode.replace(
        /\/\/ Simple BVH-like spatial culling for triangles[\s\S]*?^    return closest_hit;/m,
        `// Test chunked triangles with BVH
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
        console.log('Usage: node chunked-shader-baker.js <input-scene.json> <output-scene.json> [chunk-size]');
        console.log('Example: node chunked-shader-baker.js ../scenes/damaged-helmet.json ../scenes/damaged-helmet-chunked.json 64');
        process.exit(1);
    }
    
    const inputFile = args[0];
    const outputFile = args[1];
    const chunkSize = args[2] ? parseInt(args[2]) : 64;
    
    console.log(`Converting ${inputFile} to chunked shader (chunk size: ${chunkSize})...`);
    
    const scene = JSON.parse(fs.readFileSync(inputFile, 'utf8'));
    
    if (!scene.triangles || scene.triangles.length === 0) {
        console.error('No triangles found in scene!');
        return;
    }
    
    // Bake triangles into chunked shader
    const bakedShader = bakeChunkedShader(scene.triangles);
    
    // Create new scene with embedded shader and no triangles
    const newScene = {
        ...scene,
        triangles: [], // Remove triangle data
        shader: bakedShader,
        metadata: {
            ...scene.metadata,
            type: 'chunked_baked_shader',
            original_triangles: scene.triangles.length,
            chunk_size: chunkSize,
            description: `Baked ${scene.triangles.length} triangles into chunked shader (${chunkSize} per chunk)`
        }
    };
    
    fs.writeFileSync(outputFile, JSON.stringify(newScene, null, 2));
    console.log(`✅ Chunked shader scene saved: ${outputFile}`);
    console.log(`Original: ${scene.triangles.length} triangles, ${(fs.statSync(inputFile).size / 1024 / 1024).toFixed(1)}MB`);
    console.log(`Chunked: ${Math.ceil(scene.triangles.length / chunkSize)} chunks, ${(fs.statSync(outputFile).size / 1024 / 1024).toFixed(1)}MB`);
}

main(); 