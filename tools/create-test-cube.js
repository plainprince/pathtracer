#!/usr/bin/env node

import { Document, NodeIO, Material, Primitive, Mesh, Node } from '@gltf-transform/core';
import { KHRONOS_EXTENSIONS } from '@gltf-transform/extensions';

function createCubeGeometry(document) {
    // Cube vertices (8 corners)
    const positions = new Float32Array([
        // Front face
        -1, -1,  1,   1, -1,  1,   1,  1,  1,  -1,  1,  1,
        // Back face
        -1, -1, -1,  -1,  1, -1,   1,  1, -1,   1, -1, -1,
        // Top face
        -1,  1, -1,  -1,  1,  1,   1,  1,  1,   1,  1, -1,
        // Bottom face
        -1, -1, -1,   1, -1, -1,   1, -1,  1,  -1, -1,  1,
        // Right face
         1, -1, -1,   1,  1, -1,   1,  1,  1,   1, -1,  1,
        // Left face
        -1, -1, -1,  -1, -1,  1,  -1,  1,  1,  -1,  1, -1
    ]);

    // Normals for each face
    const normals = new Float32Array([
        // Front face
         0,  0,  1,   0,  0,  1,   0,  0,  1,   0,  0,  1,
        // Back face
         0,  0, -1,   0,  0, -1,   0,  0, -1,   0,  0, -1,
        // Top face
         0,  1,  0,   0,  1,  0,   0,  1,  0,   0,  1,  0,
        // Bottom face
         0, -1,  0,   0, -1,  0,   0, -1,  0,   0, -1,  0,
        // Right face
         1,  0,  0,   1,  0,  0,   1,  0,  0,   1,  0,  0,
        // Left face
        -1,  0,  0,  -1,  0,  0,  -1,  0,  0,  -1,  0,  0
    ]);

    // UV coordinates
    const uvs = new Float32Array([
        // Front face
        0, 0,  1, 0,  1, 1,  0, 1,
        // Back face
        1, 0,  1, 1,  0, 1,  0, 0,
        // Top face
        0, 1,  0, 0,  1, 0,  1, 1,
        // Bottom face
        1, 1,  0, 1,  0, 0,  1, 0,
        // Right face
        1, 0,  1, 1,  0, 1,  0, 0,
        // Left face
        0, 0,  1, 0,  1, 1,  0, 1
    ]);

    // Indices for triangles (2 triangles per face)
    const indices = new Uint16Array([
         0,  1,  2,   0,  2,  3,    // Front
         4,  5,  6,   4,  6,  7,    // Back
         8,  9, 10,   8, 10, 11,    // Top
        12, 13, 14,  12, 14, 15,    // Bottom
        16, 17, 18,  16, 18, 19,    // Right
        20, 21, 22,  20, 22, 23     // Left
    ]);

    // Create single buffer for all data
    const buffer = document.createBuffer();

    const positionAccessor = document.createAccessor()
        .setArray(positions)
        .setType('VEC3')
        .setBuffer(buffer);

    const normalAccessor = document.createAccessor()
        .setArray(normals)
        .setType('VEC3')
        .setBuffer(buffer);

    const uvAccessor = document.createAccessor()
        .setArray(uvs)
        .setType('VEC2')
        .setBuffer(buffer);

    const indexAccessor = document.createAccessor()
        .setArray(indices)
        .setType('SCALAR')
        .setBuffer(buffer);

    return { positionAccessor, normalAccessor, uvAccessor, indexAccessor };
}

function createTestCube() {
    const document = new Document();
    
    // Create materials
    const redMaterial = document.createMaterial('RedMaterial')
        .setBaseColorFactor([0.8, 0.2, 0.2, 1.0])
        .setMetallicFactor(0.1)
        .setRoughnessFactor(0.7);

    const blueMaterial = document.createMaterial('BlueMaterial')
        .setBaseColorFactor([0.2, 0.2, 0.8, 1.0])
        .setMetallicFactor(0.8)
        .setRoughnessFactor(0.2);

    const emissiveMaterial = document.createMaterial('LightMaterial')
        .setBaseColorFactor([1.0, 1.0, 1.0, 1.0])
        .setEmissiveFactor([2.0, 2.0, 2.0])
        .setMetallicFactor(0.0)
        .setRoughnessFactor(0.0);

    // Create geometry
    const { positionAccessor, normalAccessor, uvAccessor, indexAccessor } = createCubeGeometry(document);

    // Create primitives with different materials
    const redPrimitive = document.createPrimitive()
        .setIndices(indexAccessor)
        .setAttribute('POSITION', positionAccessor)
        .setAttribute('NORMAL', normalAccessor)
        .setAttribute('TEXCOORD_0', uvAccessor)
        .setMaterial(redMaterial);

    // Create meshes
    const cubeMesh = document.createMesh('TestCube')
        .addPrimitive(redPrimitive);

    // Create nodes
    const cubeNode = document.createNode('CubeNode')
        .setMesh(cubeMesh)
        .setTranslation([0, 0, 0]);

    // Create a smaller metallic cube
    const smallCubeNode = document.createNode('SmallMetallicCube')
        .setMesh(document.createMesh('SmallCube').addPrimitive(
            document.createPrimitive()
                .setIndices(indexAccessor)
                .setAttribute('POSITION', positionAccessor)
                .setAttribute('NORMAL', normalAccessor)
                .setAttribute('TEXCOORD_0', uvAccessor)
                .setMaterial(blueMaterial)
        ))
        .setTranslation([3, 0, 0])
        .setScale([0.5, 0.5, 0.5]);

    // Create light cube
    const lightNode = document.createNode('LightCube')
        .setMesh(document.createMesh('LightCube').addPrimitive(
            document.createPrimitive()
                .setIndices(indexAccessor)
                .setAttribute('POSITION', positionAccessor)
                .setAttribute('NORMAL', normalAccessor)
                .setAttribute('TEXCOORD_0', uvAccessor)
                .setMaterial(emissiveMaterial)
        ))
        .setTranslation([0, 4, 0])
        .setScale([0.3, 0.3, 0.3]);

    // Create scene
    const scene = document.createScene('MainScene')
        .addChild(cubeNode)
        .addChild(smallCubeNode)
        .addChild(lightNode);

    document.getRoot().setDefaultScene(scene);

    return document;
}

async function main() {
    console.log('Creating test cube GLB...');
    
    const document = createTestCube();
    const io = new NodeIO().registerExtensions(KHRONOS_EXTENSIONS);
    
    const outputFile = 'test-cube.glb';
    await io.write(outputFile, document);
    
    console.log(`✅ Test cube created: ${outputFile}`);
    console.log('');
    console.log('Test the converter:');
    console.log(`  cd .. && ./convert-glb.sh tools/${outputFile} cube-test`);
    console.log('  ./pathtracer cube-test --samples 100');
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main().catch(console.error);
} 