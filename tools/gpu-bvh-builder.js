#!/usr/bin/env node

import fs from 'fs';

// Compact BVH node for GPU (32 bytes)
class BVHNode {
    constructor() {
        this.min = [0, 0, 0];        // 12 bytes
        this.leftFirst = 0;          // 4 bytes (left child index OR first triangle index)
        this.max = [0, 0, 0];        // 12 bytes  
        this.triCount = 0;           // 4 bytes (triangle count for leaf, 0 for internal)
    }
    
    isLeaf() {
        return this.triCount > 0;
    }
}

class GPUBVHBuilder {
    constructor(triangles) {
        this.triangles = triangles;
        this.nodes = [];
        this.triIndices = [];
        this.rootNodeIdx = 0;
        
        // Prepare triangle data with bounding boxes
        this.triData = triangles.map((tri, idx) => {
            const bounds = this.calculateTriangleBounds(tri);
            return {
                idx,
                triangle: tri,
                centroid: [
                    (bounds.min[0] + bounds.max[0]) * 0.5,
                    (bounds.min[1] + bounds.max[1]) * 0.5,
                    (bounds.min[2] + bounds.max[2]) * 0.5
                ],
                bounds
            };
        });
    }
    
    calculateTriangleBounds(tri) {
        let min = [Infinity, Infinity, Infinity];
        let max = [-Infinity, -Infinity, -Infinity];
        
        for (const vertex of tri.vertices) {
            for (let i = 0; i < 3; i++) {
                min[i] = Math.min(min[i], vertex[i]);
                max[i] = Math.max(max[i], vertex[i]);
            }
        }
        
        return { min, max };
    }
    
    calculateBounds(triData) {
        let min = [Infinity, Infinity, Infinity];
        let max = [-Infinity, -Infinity, -Infinity];
        
        for (const tri of triData) {
            for (let i = 0; i < 3; i++) {
                min[i] = Math.min(min[i], tri.bounds.min[i]);
                max[i] = Math.max(max[i], tri.bounds.max[i]);
            }
        }
        
        return { min, max };
    }
    
    // SAH (Surface Area Heuristic) cost calculation
    calculateSAH(leftCount, rightCount, leftBounds, rightBounds, totalBounds) {
        const surfaceArea = (bounds) => {
            const dx = bounds.max[0] - bounds.min[0];
            const dy = bounds.max[1] - bounds.min[1];
            const dz = bounds.max[2] - bounds.min[2];
            return 2 * (dx * dy + dy * dz + dx * dz);
        };
        
        const totalSA = surfaceArea(totalBounds);
        if (totalSA === 0) return Infinity;
        
        const leftSA = surfaceArea(leftBounds);
        const rightSA = surfaceArea(rightBounds);
        
        return 1 + (leftCount * leftSA + rightCount * rightSA) / totalSA;
    }
    
    // Find best split using SAH
    findBestSplit(triData, bounds) {
        let bestCost = Infinity;
        let bestAxis = -1;
        let bestSplit = -1;
        
        const BUCKETS = 12;
        
        for (let axis = 0; axis < 3; axis++) {
            const min = bounds.min[axis];
            const max = bounds.max[axis];
            if (min === max) continue;
            
            // Initialize buckets
            const buckets = Array(BUCKETS).fill().map(() => ({
                count: 0,
                bounds: { min: [Infinity, Infinity, Infinity], max: [-Infinity, -Infinity, -Infinity] }
            }));
            
            // Distribute triangles into buckets
            for (const tri of triData) {
                let bucketIdx = Math.floor((tri.centroid[axis] - min) / (max - min) * BUCKETS);
                bucketIdx = Math.min(bucketIdx, BUCKETS - 1);
                
                buckets[bucketIdx].count++;
                for (let i = 0; i < 3; i++) {
                    buckets[bucketIdx].bounds.min[i] = Math.min(buckets[bucketIdx].bounds.min[i], tri.bounds.min[i]);
                    buckets[bucketIdx].bounds.max[i] = Math.max(buckets[bucketIdx].bounds.max[i], tri.bounds.max[i]);
                }
            }
            
            // Evaluate split positions
            for (let i = 0; i < BUCKETS - 1; i++) {
                let leftCount = 0, rightCount = 0;
                let leftBounds = { min: [Infinity, Infinity, Infinity], max: [-Infinity, -Infinity, -Infinity] };
                let rightBounds = { min: [Infinity, Infinity, Infinity], max: [-Infinity, -Infinity, -Infinity] };
                
                // Left side
                for (let j = 0; j <= i; j++) {
                    leftCount += buckets[j].count;
                    if (buckets[j].count > 0) {
                        for (let k = 0; k < 3; k++) {
                            leftBounds.min[k] = Math.min(leftBounds.min[k], buckets[j].bounds.min[k]);
                            leftBounds.max[k] = Math.max(leftBounds.max[k], buckets[j].bounds.max[k]);
                        }
                    }
                }
                
                // Right side  
                for (let j = i + 1; j < BUCKETS; j++) {
                    rightCount += buckets[j].count;
                    if (buckets[j].count > 0) {
                        for (let k = 0; k < 3; k++) {
                            rightBounds.min[k] = Math.min(rightBounds.min[k], buckets[j].bounds.min[k]);
                            rightBounds.max[k] = Math.max(rightBounds.max[k], buckets[j].bounds.max[k]);
                        }
                    }
                }
                
                if (leftCount === 0 || rightCount === 0) continue;
                
                const cost = this.calculateSAH(leftCount, rightCount, leftBounds, rightBounds, bounds);
                if (cost < bestCost) {
                    bestCost = cost;
                    bestAxis = axis;
                    bestSplit = i;
                }
            }
        }
        
        return { axis: bestAxis, split: bestSplit, cost: bestCost };
    }
    
    // Recursively build BVH
    buildBVH(triData, depth = 0) {
        const node = new BVHNode();
        const nodeIdx = this.nodes.length;
        this.nodes.push(node);
        
        const bounds = this.calculateBounds(triData);
        node.min = bounds.min;
        node.max = bounds.max;
        
        // Leaf criteria
        if (triData.length <= 4 || depth > 20) {
            // Create leaf
            node.leftFirst = this.triIndices.length;
            node.triCount = triData.length;
            
            for (const tri of triData) {
                this.triIndices.push(tri.idx);
            }
            
            return nodeIdx;
        }
        
        // Find best split
        const split = this.findBestSplit(triData, bounds);
        
        if (split.axis === -1 || split.cost >= triData.length) {
            // Fallback to leaf
            node.leftFirst = this.triIndices.length;
            node.triCount = triData.length;
            
            for (const tri of triData) {
                this.triIndices.push(tri.idx);
            }
            
            return nodeIdx;
        }
        
        // Split triangles
        const axis = split.axis;
        const min = bounds.min[axis];
        const max = bounds.max[axis];
        const splitPos = min + (max - min) * (split.split + 1) / 12;
        
        const leftTris = [];
        const rightTris = [];
        
        for (const tri of triData) {
            if (tri.centroid[axis] < splitPos) {
                leftTris.push(tri);
            } else {
                rightTris.push(tri);
            }
        }
        
        // Ensure both sides have triangles
        if (leftTris.length === 0 || rightTris.length === 0) {
            // Fallback split
            const mid = Math.floor(triData.length / 2);
            triData.sort((a, b) => a.centroid[axis] - b.centroid[axis]);
            leftTris.push(...triData.slice(0, mid));
            rightTris.push(...triData.slice(mid));
        }
        
        // Build children
        node.leftFirst = this.buildBVH(leftTris, depth + 1);
        const rightIdx = this.buildBVH(rightTris, depth + 1);
        node.triCount = 0; // Internal node
        
        return nodeIdx;
    }
    
    build() {
        console.log(`Building BVH for ${this.triangles.length} triangles...`);
        this.rootNodeIdx = this.buildBVH(this.triData);
        
        console.log(`✅ BVH built: ${this.nodes.length} nodes, max depth ~${Math.ceil(Math.log2(this.nodes.length))}`);
        
        return {
            nodes: this.nodes,
            triIndices: this.triIndices,
            rootIdx: this.rootNodeIdx
        };
    }
    
    // Generate compact binary data for GPU
    generateGPUData() {
        const bvh = this.build();
        
        // Pack BVH nodes (8 floats per node)
        const nodeData = [];
        for (const node of bvh.nodes) {
            nodeData.push(
                node.min[0], node.min[1], node.min[2], node.leftFirst,
                node.max[0], node.max[1], node.max[2], node.triCount
            );
        }
        
        // Pack triangle data (12 floats + 1 int per triangle)
        const triangleData = [];
        for (let i = 0; i < this.triangles.length; i++) {
            const tri = this.triangles[i];
            // v0, v1, v2, material (13 values total)
            triangleData.push(
                ...tri.vertices[0], ...tri.vertices[1], ...tri.vertices[2], tri.material
            );
        }
        
        return {
            bvhNodes: nodeData,
            triangles: triangleData,
            triIndices: bvh.triIndices,
            stats: {
                nodeCount: bvh.nodes.length,
                triangleCount: this.triangles.length,
                maxDepth: Math.ceil(Math.log2(bvh.nodes.length))
            }
        };
    }
}

function main() {
    const args = process.argv.slice(2);
    if (args.length < 2) {
        console.log('Usage: node gpu-bvh-builder.js <input-scene.json> <output-scene.json>');
        console.log('Example: node gpu-bvh-builder.js ../scenes/damaged-helmet-regular.json ../scenes/damaged-helmet-bvh.json');
        process.exit(1);
    }
    
    const inputFile = args[0];
    const outputFile = args[1];
    
    console.log(`Converting ${inputFile} to GPU BVH scene...`);
    
    const scene = JSON.parse(fs.readFileSync(inputFile, 'utf8'));
    
    if (!scene.triangles || scene.triangles.length === 0) {
        console.error('No triangles found in scene!');
        return;
    }
    
    // Build BVH
    const builder = new GPUBVHBuilder(scene.triangles);
    const gpuData = builder.generateGPUData();
    
    // Create new scene with BVH data
    const newScene = {
        ...scene,
        triangles: [], // Remove triangle array
        bvh: {
            nodes: gpuData.bvhNodes,
            triangles: gpuData.triangles,
            indices: gpuData.triIndices,
            stats: gpuData.stats
        },
        metadata: {
            ...scene.metadata,
            type: 'gpu_bvh',
            bvh_nodes: gpuData.stats.nodeCount,
            max_depth: gpuData.stats.maxDepth,
            description: `GPU BVH with ${gpuData.stats.nodeCount} nodes, ${gpuData.stats.triangleCount} triangles`
        }
    };
    
    fs.writeFileSync(outputFile, JSON.stringify(newScene, null, 2));
    console.log(`✅ GPU BVH scene saved: ${outputFile}`);
    console.log(`BVH stats: ${gpuData.stats.nodeCount} nodes, depth ${gpuData.stats.maxDepth}`);
    console.log(`Data size: ${(gpuData.bvhNodes.length * 4 / 1024).toFixed(1)}KB nodes + ${(gpuData.triangles.length * 4 / 1024).toFixed(1)}KB triangles`);
}

main(); 