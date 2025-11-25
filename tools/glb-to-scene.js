#!/usr/bin/env node

import { NodeIO } from '@gltf-transform/core';
import { KHRONOS_EXTENSIONS } from '@gltf-transform/extensions';
import fs from 'fs';
import path from 'path';

function printUsage() {
    console.log('Usage: node glb-to-scene.js <input.glb> <output-scene-name>');
    console.log('');
    console.log('Examples:');
    console.log('  node glb-to-scene.js model.glb my-scene');
    console.log('  node glb-to-scene.js assets/car.glb car-scene');
    console.log('');
    console.log('Converts GLB files to pathtracer JSON scenes with extracted geometry.');
}

function vec3ToString(vec) {
    return `[${vec[0].toFixed(3)}, ${vec[1].toFixed(3)}, ${vec[2].toFixed(3)}]`;
}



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
    
    // Generate BVH traversal function
    const bvhCode = generateBVHTraversalCode(triangles);
    
    // Insert triangle functions before intersect_scene()
    const withTriangleFunctions = baseShader.replace(
        'HitInfo intersect_scene(Ray ray) {',
        triangleFunctions.join('\n') + '\n' + bvhCode + '\n\nHitInfo intersect_scene(Ray ray) {'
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

function generateBVHTraversalCode(triangles) {
    let code = [];
    
    code.push("bool intersectHardcodedTriangles(Ray ray, out HitInfo hit) {");
    code.push("    hit.hit = false;");
    code.push("    hit.t = 1e30;");
    code.push("    HitInfo temp_hit;");
    code.push("");
    
    function generateBVHNode(triangleIndices, depth, bounds) {
        if (triangleIndices.length <= 8 || depth >= 6) {
            // Leaf node - test all triangles
            code.push(`    // Leaf: ${triangleIndices.length} triangles`);
            for (const idx of triangleIndices) {
                code.push(`    if (intersectTriangle_${idx}(ray, temp_hit)) {`);
                code.push(`        if (temp_hit.t < hit.t) hit = temp_hit;`);
                code.push(`    }`);
            }
            return;
        }
        
        // Split triangles by bounding box
        const axis = depth % 3; // 0=x, 1=y, 2=z
        const midPoint = (bounds.min[axis] + bounds.max[axis]) / 2;
        
        const leftTriangles = [];
        const rightTriangles = [];
        
        for (const idx of triangleIndices) {
            const tri = triangles[idx];
            const center = [
                (tri.vertices[0][0] + tri.vertices[1][0] + tri.vertices[2][0]) / 3,
                (tri.vertices[0][1] + tri.vertices[1][1] + tri.vertices[2][1]) / 3,
                (tri.vertices[0][2] + tri.vertices[1][2] + tri.vertices[2][2]) / 3
            ];
            
            if (center[axis] < midPoint) {
                leftTriangles.push(idx);
            } else {
                rightTriangles.push(idx);
            }
        }
        
        // Ensure both sides have triangles
        if (leftTriangles.length === 0 || rightTriangles.length === 0) {
            // Fallback to splitting evenly
            const half = Math.floor(triangleIndices.length / 2);
            leftTriangles.length = 0;
            rightTriangles.length = 0;
            for (let i = 0; i < triangleIndices.length; i++) {
                if (i < half) leftTriangles.push(triangleIndices[i]);
                else rightTriangles.push(triangleIndices[i]);
            }
        }
        
        const axisName = ['x', 'y', 'z'][axis];
        code.push(`    // BVH split on ${axisName}-axis at ${midPoint.toFixed(3)}`);
        code.push(`    if (ray.origin.${axisName} + ray.direction.${axisName} * hit.t < ${midPoint.toFixed(3)}) {`);
        
        // Left subtree
        generateBVHNode(leftTriangles, depth + 1, bounds);
        
        code.push(`    } else {`);
        
        // Right subtree  
        generateBVHNode(rightTriangles, depth + 1, bounds);
        
        code.push(`    }`);
    }
    
    // Calculate overall bounds
    let bounds = {
        min: [Infinity, Infinity, Infinity],
        max: [-Infinity, -Infinity, -Infinity]
    };
    
    for (const tri of triangles) {
        for (const vertex of tri.vertices) {
            for (let i = 0; i < 3; i++) {
                bounds.min[i] = Math.min(bounds.min[i], vertex[i]);
                bounds.max[i] = Math.max(bounds.max[i], vertex[i]);
            }
        }
    }
    
    // Generate BVH traversal
    const triangleIndices = Array.from({length: triangles.length}, (_, i) => i);
    generateBVHNode(triangleIndices, 0, bounds);
    
    code.push("    return hit.hit;");
    code.push("}");
    
    return code.join('\n');
}

function extractMaterials(document) {
    const materials = [];
    
    // Add default ground material
    materials.push({
        name: "ground",
        color: [0.8, 0.8, 0.8],
        emission: [0, 0, 0],
        roughness: 0.9,
        metallic: 0.0
    });
    
    for (const material of document.getRoot().listMaterials()) {
        const baseColorFactor = material.getBaseColorFactor();
        const metallicFactor = material.getMetallicFactor();
        const roughnessFactor = material.getRoughnessFactor();
        const emissiveFactor = material.getEmissiveFactor();
        
        materials.push({
            name: material.getName() || `material_${materials.length}`,
            color: [baseColorFactor[0], baseColorFactor[1], baseColorFactor[2]],
            emission: [emissiveFactor[0] * 10, emissiveFactor[1] * 10, emissiveFactor[2] * 10], // Scale for pathtracer
            roughness: roughnessFactor,
            metallic: metallicFactor
        });
    }
    
    return materials;
}

function extractGeometry(document) {
    const triangles = [];
    let triangleCount = 0;
    
    for (const mesh of document.getRoot().listMeshes()) {
        for (const primitive of mesh.listPrimitives()) {
            const position = primitive.getAttribute('POSITION');
            const indices = primitive.getIndices();
            
            if (!position) continue;
            
            const positionArray = position.getArray();
            const materialIndex = primitive.getMaterial() ? 
                document.getRoot().listMaterials().indexOf(primitive.getMaterial()) + 1 : 0; // +1 for ground material
            
            if (indices) {
                const indexArray = indices.getArray();
                
                // Extract triangles from indexed geometry
                for (let i = 0; i < indexArray.length; i += 3) {
                    const i0 = indexArray[i] * 3;
                    const i1 = indexArray[i + 1] * 3;
                    const i2 = indexArray[i + 2] * 3;
                    
                    triangles.push({
                        vertices: [
                            [positionArray[i0], positionArray[i0 + 1], positionArray[i0 + 2]],
                            [positionArray[i1], positionArray[i1 + 1], positionArray[i1 + 2]],
                            [positionArray[i2], positionArray[i2 + 1], positionArray[i2 + 2]]
                        ],
                        material: materialIndex,
                        name: `${mesh.getName() || 'mesh'}_tri_${triangleCount++}`
                    });
                }
            } else {
                // Non-indexed geometry
                for (let i = 0; i < positionArray.length; i += 9) {
                    triangles.push({
                        vertices: [
                            [positionArray[i], positionArray[i + 1], positionArray[i + 2]],
                            [positionArray[i + 3], positionArray[i + 4], positionArray[i + 5]],
                            [positionArray[i + 6], positionArray[i + 7], positionArray[i + 8]]
                        ],
                        material: materialIndex,
                        name: `${mesh.getName() || 'mesh'}_tri_${triangleCount++}`
                    });
                }
            }
        }
    }
    
    return triangles;
}

function calculateBounds(triangles) {
    if (triangles.length === 0) {
        return {
            min: [-1, -1, -1],
            max: [1, 1, 1],
            center: [0, 0, 0],
            size: 2
        };
    }
    
    let minX = Infinity, minY = Infinity, minZ = Infinity;
    let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;
    
    for (const triangle of triangles) {
        for (const vertex of triangle.vertices) {
            minX = Math.min(minX, vertex[0]);
            minY = Math.min(minY, vertex[1]);
            minZ = Math.min(minZ, vertex[2]);
            maxX = Math.max(maxX, vertex[0]);
            maxY = Math.max(maxY, vertex[1]);
            maxZ = Math.max(maxZ, vertex[2]);
        }
    }
    
    const center = [(minX + maxX) / 2, (minY + maxY) / 2, (minZ + maxZ) / 2];
    const size = Math.max(maxX - minX, maxY - minY, maxZ - minZ);
    
    return {
        min: [minX, minY, minZ],
        max: [maxX, maxY, maxZ],
        center,
        size
    };
}

function normalizeTriangles(triangles, bounds, targetSize = 2.0) {
    if (triangles.length === 0 || bounds.size === 0) return triangles;
    
    const scale = targetSize / bounds.size;
    const offset = [
        -bounds.center[0] * scale,
        -bounds.center[1] * scale,
        -bounds.center[2] * scale
    ];
    
    console.log(`Auto-normalizing: scaling by ${scale.toFixed(3)}, centering at origin`);
    
    return triangles.map(triangle => ({
        ...triangle,
        vertices: triangle.vertices.map(vertex => [
            vertex[0] * scale + offset[0],
            vertex[1] * scale + offset[1],
            vertex[2] * scale + offset[2]
        ])
    }));
}

function generateOptimalCamera(bounds) {
    // After normalization, bounds should be ~2.0 units, so use fixed good camera position
    return {
        position: [0, 1, 3], // Standard good viewing position
        pitch: -10,
        yaw: 180,
        fov: 45
    };
}

async function convertGlbToScene(inputFile, sceneName) {
    try {
        console.log(`Loading GLB file: ${inputFile}`);
        
        const io = new NodeIO().registerExtensions(KHRONOS_EXTENSIONS);
        const document = await io.read(inputFile);
        
        console.log('Extracting materials...');
        const materials = extractMaterials(document);
        
        // Add default light material
        materials.push({
            name: "default_light",
            color: [1.0, 1.0, 1.0],
            emission: [15.0, 12.0, 8.0],
            roughness: 0.0,
            metallic: 0.0
        });
        
        console.log('Extracting geometry...');
        const triangles = extractGeometry(document);
        
        console.log(`Extracted ${triangles.length} triangles and ${materials.length} materials`);
        
        const originalBounds = calculateBounds(triangles);
        console.log(`Original model bounds: ${vec3ToString(originalBounds.min)} to ${vec3ToString(originalBounds.max)}`);
        console.log(`Original model center: ${vec3ToString(originalBounds.center)}, size: ${originalBounds.size.toFixed(2)}`);
        
        // Auto-normalize triangles to reasonable size
        const normalizedTriangles = normalizeTriangles(triangles, originalBounds);
        const bounds = calculateBounds(normalizedTriangles);
        const camera = generateOptimalCamera(bounds);
        
        console.log(`Normalized bounds: ${vec3ToString(bounds.min)} to ${vec3ToString(bounds.max)}`);
        console.log(`Normalized center: ${vec3ToString(bounds.center)}, size: ${bounds.size.toFixed(2)}`);
        
        const scene = {
            camera,
            sky: {
                color: [0.5, 0.7, 1.0],
                brightness: 1.0
            },
            render: {
                width: 800,
                height: 600,
                samples: 100,
                bounces: 8
            },
            materials,
            spheres: [
                {
                    center: [0, -100.5, 0],
                    radius: 100,
                    material: 0, // Ground material
                    name: "ground_plane"
                },
                {
                    center: [0, 2.5, 0],
                    radius: 0.3,
                    material: materials.length, // Light material (will be added below)
                    name: "default_light"
                }
            ],
            triangles: normalizedTriangles, // Keep triangles for processing
            metadata: {
                source_file: inputFile,
                triangle_count: normalizedTriangles.length,
                material_count: materials.length,
                original_bounds: {
                    min: originalBounds.min,
                    max: originalBounds.max,
                    center: originalBounds.center,
                    size: originalBounds.size
                },
                normalized_bounds: {
                    min: bounds.min,
                    max: bounds.max,
                    center: bounds.center,
                    size: bounds.size
                },
                auto_normalized: true,
                created: new Date().toISOString()
            }
        };
        
        return scene;
        
    } catch (error) {
        console.error(`Error parsing GLB file: ${error.message}`);
        throw error;
    }
}

async function main() {
    const args = process.argv.slice(2);
    
    if (args.length < 2) {
        printUsage();
        process.exit(1);
    }
    
    const inputGlb = args[0];
    const sceneName = args[1];
    const outputFile = `../scenes/${sceneName}.json`;
    
    // Check if input file exists
    if (!fs.existsSync(inputGlb)) {
        console.error(`Error: Input file '${inputGlb}' not found.`);
        process.exit(1);
    }
    
    // Check file extension
    if (!inputGlb.toLowerCase().endsWith('.glb') && !inputGlb.toLowerCase().endsWith('.gltf')) {
        console.error('Error: Input file must be a .glb or .gltf file.');
        process.exit(1);
    }
    
    // Check if scenes directory exists
    const scenesDir = '../scenes';
    if (!fs.existsSync(scenesDir)) {
        fs.mkdirSync(scenesDir, { recursive: true });
        console.log(`Created scenes directory: ${scenesDir}`);
    }
    
    try {
        console.log(`Converting ${inputGlb} to pathtracer scene...`);
        const scene = await convertGlbToScene(inputGlb, sceneName);
        
        // Write JSON file
        fs.writeFileSync(outputFile, JSON.stringify(scene, null, 2));
        
        console.log(`✅ Scene created: ${outputFile}`);
        console.log('');
        console.log('Conversion Summary:');
        console.log(`  📐 Triangles: ${scene.triangles.length}`);
        console.log(`  🎨 Materials: ${scene.materials.length}`);
        console.log(`  📷 Camera: positioned at ${vec3ToString(scene.camera.position)}`);
        console.log(`  🌍 Model size: ${scene.metadata.normalized_bounds.size.toFixed(2)} units`);
        console.log(`  💾 File size: ${(fs.statSync(outputFile).size / 1024 / 1024).toFixed(1)}MB`);
        console.log('');
        console.log(`To render: ./pathtracer ${sceneName}`);
        console.log(`For quick test: ./pathtracer ${sceneName} --samples 50`);
        
    } catch (error) {
        console.error(`❌ Conversion failed: ${error.message}`);
        process.exit(1);
    }
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main();
} 