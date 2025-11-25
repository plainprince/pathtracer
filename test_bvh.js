#!/usr/bin/env node

// Simple BVH traversal test to debug the algorithm

// Mock BVH structure (simplified version of a cube's BVH)
const bvh_nodes = [
    // Node 0 (root, internal)
    { min_x: -0.75, min_y: -0.75, min_z: -0.95, max_x: 0.75, max_y: 0.75, max_z: 0.75, 
      left_child: 1, right_child: 2, first_triangle: -1, triangle_count: 0 },
    
    // Node 1 (left child, leaf)
    { min_x: -0.75, min_y: -0.75, min_z: -0.95, max_x: 0.0, max_y: 0.75, max_z: 0.75, 
      left_child: -1, right_child: -1, first_triangle: 0, triangle_count: 6 },
      
    // Node 2 (right child, leaf)  
    { min_x: 0.0, min_y: -0.75, min_z: -0.95, max_x: 0.75, max_y: 0.75, max_z: 0.75, 
      left_child: -1, right_child: -1, first_triangle: 6, triangle_count: 6 }
];

// Test ray (from camera at (0,0,2) looking towards (0,0,0))
const test_ray = {
    origin: { x: 0, y: 0, z: 2 },
    direction: { x: 0, y: 0, z: -1 }  // Looking towards negative Z
};

// AABB intersection test (your corrected version)
function intersect_aabb(ray, min_x, min_y, min_z, max_x, max_y, max_z) {
    const aabbMin = { x: min_x, y: min_y, z: min_z };
    const aabbMax = { x: max_x, y: max_y, z: max_z };
    
    // Handle division by zero
    const eps = 1e-8;
    const invDir = {
        x: Math.abs(ray.direction.x) < eps ? 1e8 : 1.0 / ray.direction.x,
        y: Math.abs(ray.direction.y) < eps ? 1e8 : 1.0 / ray.direction.y,
        z: Math.abs(ray.direction.z) < eps ? 1e8 : 1.0 / ray.direction.z
    };
    
    const tMin = {
        x: (aabbMin.x - ray.origin.x) * invDir.x,
        y: (aabbMin.y - ray.origin.y) * invDir.y,
        z: (aabbMin.z - ray.origin.z) * invDir.z
    };
    
    const tMax = {
        x: (aabbMax.x - ray.origin.x) * invDir.x,
        y: (aabbMax.y - ray.origin.y) * invDir.y,
        z: (aabbMax.z - ray.origin.z) * invDir.z
    };

    const t1 = {
        x: Math.min(tMin.x, tMax.x),
        y: Math.min(tMin.y, tMax.y),
        z: Math.min(tMin.z, tMax.z)
    };
    
    const t2 = {
        x: Math.max(tMin.x, tMax.x),
        y: Math.max(tMin.y, tMax.y),
        z: Math.max(tMin.z, tMax.z)
    };

    const tNear = Math.max(Math.max(t1.x, t1.y), t1.z);
    const tFar = Math.min(Math.min(t2.x, t2.y), t2.z);

    if (tNear > tFar || tFar < 0.001) {
        return -1.0; // No hit
    }

    return Math.max(tNear, 0.001); // Hit distance
}

// BVH traversal test
function test_bvh_traversal(ray) {
    console.log("=== BVH TRAVERSAL TEST ===");
    console.log("Ray:", ray);
    
    const stack = [0]; // Start with root node
    let stack_ptr = 0;
    let iterations = 0;
    const MAX_ITERATIONS = 100;
    
    const hits = [];
    
    while (stack_ptr >= 0 && iterations < MAX_ITERATIONS) {
        iterations++;
        const node_index = stack[stack_ptr--];
        
        if (node_index < 0 || node_index >= bvh_nodes.length) {
            console.log(`Invalid node index: ${node_index}`);
            continue;
        }
        
        const node = bvh_nodes[node_index];
        console.log(`\nIteration ${iterations}: Testing node ${node_index}`);
        console.log(`  AABB: (${node.min_x}, ${node.min_y}, ${node.min_z}) to (${node.max_x}, ${node.max_y}, ${node.max_z})`);
        
        // Test AABB intersection
        const aabb_t = intersect_aabb(ray, node.min_x, node.min_y, node.min_z, node.max_x, node.max_y, node.max_z);
        console.log(`  AABB test result: ${aabb_t}`);
        
        if (aabb_t < 0.0) {
            console.log(`  ❌ No AABB hit, skipping node`);
            continue;
        }
        
        console.log(`  ✅ AABB hit at distance ${aabb_t}`);
        
        // Check if leaf node
        if (node.left_child === -1 && node.right_child === -1) {
            console.log(`  🍃 Leaf node: ${node.triangle_count} triangles starting at ${node.first_triangle}`);
            hits.push({ node_index, aabb_t, triangle_count: node.triangle_count });
        } else {
            console.log(`  🌳 Internal node: children [${node.left_child}, ${node.right_child}]`);
            
            // Add children to stack
            if (node.right_child >= 0) {
                stack[++stack_ptr] = node.right_child;
                console.log(`    Added right child ${node.right_child} to stack (ptr=${stack_ptr})`);
            }
            if (node.left_child >= 0) {
                stack[++stack_ptr] = node.left_child;
                console.log(`    Added left child ${node.left_child} to stack (ptr=${stack_ptr})`);
            }
        }
        
        console.log(`  Stack after: [${stack.slice(0, stack_ptr + 1).join(', ')}]`);
    }
    
    console.log(`\n=== RESULTS ===`);
    console.log(`Total iterations: ${iterations}`);
    console.log(`Leaf hits: ${hits.length}`);
    hits.forEach((hit, i) => {
        console.log(`  Hit ${i}: Node ${hit.node_index}, distance ${hit.aabb_t}, ${hit.triangle_count} triangles`);
    });
    
    return hits;
}

// Run test
test_bvh_traversal(test_ray); 