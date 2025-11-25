#!/usr/bin/env node

import { Document, NodeIO } from '@gltf-transform/core';
import { KHRONOS_EXTENSIONS } from '@gltf-transform/extensions';

function createTeapotGeometry(document) {
    // Simplified teapot using revolution of a profile curve
    const segments = 16;
    const rings = 12;
    
    // Define teapot profile points (from bottom to top)
    const profile = [
        [0.0, 0.0],      // Bottom center
        [0.3, 0.0],      // Bottom edge
        [0.8, 0.1],      // Bottom bulge
        [1.0, 0.3],      // Widest part
        [0.9, 0.5],      // Upper body
        [0.8, 0.7],      // Shoulder
        [0.4, 0.8],      // Neck
        [0.5, 0.9],      // Lid rim
        [0.3, 1.0],      // Lid top
        [0.1, 1.1],      // Lid knob base
        [0.05, 1.15],    // Lid knob
        [0.0, 1.2]       // Lid knob top
    ];

    const positions = [];
    const normals = [];
    const uvs = [];
    const indices = [];

    // Generate vertices by rotating profile around Y axis
    for (let ring = 0; ring < rings; ring++) {
        const y = profile[ring][1];
        const radius = profile[ring][0];
        
        for (let seg = 0; seg <= segments; seg++) {
            const angle = (seg / segments) * Math.PI * 2;
            const x = Math.cos(angle) * radius;
            const z = Math.sin(angle) * radius;
            
            positions.push(x, y, z);
            
            // Simple normal calculation
            const nx = x / (radius + 0.001);
            const nz = z / (radius + 0.001);
            normals.push(nx, 0, nz);
            
            // UV coordinates
            uvs.push(seg / segments, ring / (rings - 1));
        }
    }

    // Generate indices for triangles
    for (let ring = 0; ring < rings - 1; ring++) {
        for (let seg = 0; seg < segments; seg++) {
            const current = ring * (segments + 1) + seg;
            const next = current + segments + 1;
            
            // Two triangles per quad
            indices.push(current, next, current + 1);
            indices.push(next, next + 1, current + 1);
        }
    }

    // Create single buffer for all data
    const buffer = document.createBuffer();

    const positionAccessor = document.createAccessor()
        .setArray(new Float32Array(positions))
        .setType('VEC3')
        .setBuffer(buffer);

    const normalAccessor = document.createAccessor()
        .setArray(new Float32Array(normals))
        .setType('VEC3')
        .setBuffer(buffer);

    const uvAccessor = document.createAccessor()
        .setArray(new Float32Array(uvs))
        .setType('VEC2')
        .setBuffer(buffer);

    const indexAccessor = document.createAccessor()
        .setArray(new Uint16Array(indices))
        .setType('SCALAR')
        .setBuffer(buffer);

    return { positionAccessor, normalAccessor, uvAccessor, indexAccessor };
}

function createHandleGeometry(document, isSpout = false) {
    // Simple handle or spout
    const segments = 8;
    const positions = [];
    const normals = [];
    const uvs = [];
    const indices = [];

    if (isSpout) {
        // Spout - simple cone
        for (let i = 0; i <= segments; i++) {
            const t = i / segments;
            const radius = 0.05 * (1 - t * 0.8);
            const x = 1.2 + t * 0.5;
            const y = 0.6 + t * 0.1;
            
            for (let j = 0; j <= 8; j++) {
                const angle = (j / 8) * Math.PI * 2;
                positions.push(
                    x,
                    y + Math.cos(angle) * radius,
                    Math.sin(angle) * radius
                );
                normals.push(1, 0, 0);
                uvs.push(j / 8, t);
            }
        }
    } else {
        // Handle - torus section
        for (let i = 0; i <= segments; i++) {
            const angle = (i / segments) * Math.PI;
            const majorRadius = 0.6;
            const minorRadius = 0.03;
            
            for (let j = 0; j <= 6; j++) {
                const minorAngle = (j / 6) * Math.PI * 2;
                const x = -majorRadius - Math.cos(angle) * majorRadius;
                const y = 0.5 + Math.sin(angle) * majorRadius;
                const z = Math.cos(minorAngle) * minorRadius;
                
                positions.push(x, y, z);
                normals.push(-1, 0, 0);
                uvs.push(j / 6, i / segments);
            }
        }
    }

    // Generate indices
    for (let i = 0; i < segments; i++) {
        const ringSize = isSpout ? 9 : 7;
        for (let j = 0; j < ringSize - 1; j++) {
            const current = i * ringSize + j;
            const next = current + ringSize;
            
            indices.push(current, next, current + 1);
            indices.push(next, next + 1, current + 1);
        }
    }

    const buffer = document.createBuffer();

    const positionAccessor = document.createAccessor()
        .setArray(new Float32Array(positions))
        .setType('VEC3')
        .setBuffer(buffer);

    const normalAccessor = document.createAccessor()
        .setArray(new Float32Array(normals))
        .setType('VEC3')
        .setBuffer(buffer);

    const uvAccessor = document.createAccessor()
        .setArray(new Float32Array(uvs))
        .setType('VEC2')
        .setBuffer(buffer);

    const indexAccessor = document.createAccessor()
        .setArray(new Uint16Array(indices))
        .setType('SCALAR')
        .setBuffer(buffer);

    return { positionAccessor, normalAccessor, uvAccessor, indexAccessor };
}

function createTeapot() {
    const document = new Document();
    
    // Create materials
    const bodyMaterial = document.createMaterial('TeapotBody')
        .setBaseColorFactor([0.9, 0.8, 0.7, 1.0])
        .setMetallicFactor(0.1)
        .setRoughnessFactor(0.3);

    const handleMaterial = document.createMaterial('TeapotHandle')
        .setBaseColorFactor([0.8, 0.7, 0.6, 1.0])
        .setMetallicFactor(0.0)
        .setRoughnessFactor(0.8);

    // Create teapot body
    const bodyGeometry = createTeapotGeometry(document);
    const bodyPrimitive = document.createPrimitive()
        .setIndices(bodyGeometry.indexAccessor)
        .setAttribute('POSITION', bodyGeometry.positionAccessor)
        .setAttribute('NORMAL', bodyGeometry.normalAccessor)
        .setAttribute('TEXCOORD_0', bodyGeometry.uvAccessor)
        .setMaterial(bodyMaterial);

    const bodyMesh = document.createMesh('TeapotBody')
        .addPrimitive(bodyPrimitive);

    // Create handle
    const handleGeometry = createHandleGeometry(document, false);
    const handlePrimitive = document.createPrimitive()
        .setIndices(handleGeometry.indexAccessor)
        .setAttribute('POSITION', handleGeometry.positionAccessor)
        .setAttribute('NORMAL', handleGeometry.normalAccessor)
        .setAttribute('TEXCOORD_0', handleGeometry.uvAccessor)
        .setMaterial(handleMaterial);

    const handleMesh = document.createMesh('TeapotHandle')
        .addPrimitive(handlePrimitive);

    // Create spout
    const spoutGeometry = createHandleGeometry(document, true);
    const spoutPrimitive = document.createPrimitive()
        .setIndices(spoutGeometry.indexAccessor)
        .setAttribute('POSITION', spoutGeometry.positionAccessor)
        .setAttribute('NORMAL', spoutGeometry.normalAccessor)
        .setAttribute('TEXCOORD_0', spoutGeometry.uvAccessor)
        .setMaterial(handleMaterial);

    const spoutMesh = document.createMesh('TeapotSpout')
        .addPrimitive(spoutPrimitive);

    // Create nodes
    const bodyNode = document.createNode('TeapotBodyNode')
        .setMesh(bodyMesh)
        .setTranslation([0, 0, 0]);

    const handleNode = document.createNode('TeapotHandleNode')
        .setMesh(handleMesh)
        .setTranslation([0, 0, 0]);

    const spoutNode = document.createNode('TeapotSpoutNode')
        .setMesh(spoutMesh)
        .setTranslation([0, 0, 0]);

    // Create scene
    const scene = document.createScene('TeapotScene')
        .addChild(bodyNode)
        .addChild(handleNode)
        .addChild(spoutNode);

    document.getRoot().setDefaultScene(scene);

    return document;
}

async function main() {
    console.log('Creating teapot GLB...');
    
    const document = createTeapot();
    const io = new NodeIO().registerExtensions(KHRONOS_EXTENSIONS);
    
    const outputFile = '../models/teapot.glb';
    await io.write(outputFile, document);
    
    console.log(`✅ Teapot created: ${outputFile}`);
    console.log('');
    console.log('Convert and render:');
    console.log('  ./convert-glb.sh models/teapot.glb teapot');
    console.log('  ./pathtracer teapot --samples 100');
}

if (process.argv[1] === new URL(import.meta.url).pathname) {
    main().catch(console.error);
} 