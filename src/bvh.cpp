#include "bvh.h"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <limits>
#include <cmath>

BVH::BVH() : max_depth(0), build_time_ms(0.0f) {}

BVH::~BVH() {}

void BVH::build(const std::vector<Triangle>& triangles) {
    auto start_time = std::chrono::high_resolution_clock::now();
    
    std::cout << "Building BVH for " << triangles.size() << " triangles..." << std::endl;
    
    // Clear previous data
    nodes.clear();
    ordered_triangles.clear();
    bvh_triangles.clear();
    max_depth = 0;
    
    if (triangles.empty()) {
        build_time_ms = 0.0f;
        return;
    }
    
    // Prepare triangles with AABB and centroid data
    bvh_triangles.reserve(triangles.size());
    for (size_t i = 0; i < triangles.size(); i++) {
        BVHTriangle bvh_tri;
        bvh_tri.triangle = triangles[i];
        bvh_tri.original_index = i;
        calculateTriangleAABB(bvh_tri);
        bvh_triangles.push_back(bvh_tri);
    }
    
    // Build the tree recursively
    int root_index = buildRecursive(0, bvh_triangles.size(), 0);
    
    // Reorder triangles based on BVH leaf order
    orderTriangles();
    
    auto end_time = std::chrono::high_resolution_clock::now();
    build_time_ms = std::chrono::duration<float, std::milli>(end_time - start_time).count();
    
    std::cout << "BVH built: " << nodes.size() << " nodes, max depth: " << max_depth 
              << ", build time: " << build_time_ms << "ms" << std::endl;
}

void BVH::calculateTriangleAABB(BVHTriangle& tri) {
    const auto& t = tri.triangle;
    
    // Calculate AABB
    tri.min_x = std::min({t.v0.x, t.v1.x, t.v2.x});
    tri.min_y = std::min({t.v0.y, t.v1.y, t.v2.y});
    tri.min_z = std::min({t.v0.z, t.v1.z, t.v2.z});
    
    tri.max_x = std::max({t.v0.x, t.v1.x, t.v2.x});
    tri.max_y = std::max({t.v0.y, t.v1.y, t.v2.y});
    tri.max_z = std::max({t.v0.z, t.v1.z, t.v2.z});
    
    // Calculate centroid
    tri.centroid_x = (t.v0.x + t.v1.x + t.v2.x) / 3.0f;
    tri.centroid_y = (t.v0.y + t.v1.y + t.v2.y) / 3.0f;
    tri.centroid_z = (t.v0.z + t.v1.z + t.v2.z) / 3.0f;
}

int BVH::buildRecursive(int start, int end, int depth) {
    max_depth = std::max(max_depth, depth);
    
    int triangle_count = end - start;
    if (depth == 0) {
        std::cout << "BVH root: " << triangle_count << " triangles" << std::endl;
    }
    
    // Create node
    int node_index = nodes.size();
    nodes.emplace_back();
    
    // Calculate bounding box for this range (access by index to avoid invalidation)
    nodes[node_index].min_x = nodes[node_index].min_y = nodes[node_index].min_z = std::numeric_limits<float>::max();
    nodes[node_index].max_x = nodes[node_index].max_y = nodes[node_index].max_z = std::numeric_limits<float>::lowest();
    
    for (int i = start; i < end; i++) {
        const auto& tri = bvh_triangles[i];
        nodes[node_index].min_x = std::min(nodes[node_index].min_x, tri.min_x);
        nodes[node_index].min_y = std::min(nodes[node_index].min_y, tri.min_y);
        nodes[node_index].min_z = std::min(nodes[node_index].min_z, tri.min_z);
        nodes[node_index].max_x = std::max(nodes[node_index].max_x, tri.max_x);
        nodes[node_index].max_y = std::max(nodes[node_index].max_y, tri.max_y);
        nodes[node_index].max_z = std::max(nodes[node_index].max_z, tri.max_z);
    }
    
    triangle_count = end - start;
    
    // Create leaf if stopping criteria met
    if (triangle_count <= MAX_TRIANGLES_PER_LEAF || depth >= MAX_DEPTH) {
        if (depth == 0) {
            std::cout << "Creating root leaf: " << triangle_count << " triangles (max_leaf=" << MAX_TRIANGLES_PER_LEAF << ")" << std::endl;
        }
        // std::cout << "LEAF NODE " << node_index << ": depth=" << depth << ", triangles=" << triangle_count 
        //           << ", first_triangle=" << start << ", left=-1, right=-1" << std::endl;
        nodes[node_index].left_child = -1;
        nodes[node_index].right_child = -1;
        nodes[node_index].first_triangle = start;
        nodes[node_index].triangle_count = triangle_count;
        return node_index;
    }
    
    // Find best split using SAH
    float best_cost = std::numeric_limits<float>::max();
    int best_axis = 0;
    float best_split = 0.0f;
    
    for (int axis = 0; axis < 3; axis++) {
        // Try multiple split positions
        float min_centroid, max_centroid;
        if (axis == 0) {
            min_centroid = max_centroid = bvh_triangles[start].centroid_x;
            for (int i = start + 1; i < end; i++) {
                min_centroid = std::min(min_centroid, bvh_triangles[i].centroid_x);
                max_centroid = std::max(max_centroid, bvh_triangles[i].centroid_x);
            }
        } else if (axis == 1) {
            min_centroid = max_centroid = bvh_triangles[start].centroid_y;
            for (int i = start + 1; i < end; i++) {
                min_centroid = std::min(min_centroid, bvh_triangles[i].centroid_y);
                max_centroid = std::max(max_centroid, bvh_triangles[i].centroid_y);
            }
        } else {
            min_centroid = max_centroid = bvh_triangles[start].centroid_z;
            for (int i = start + 1; i < end; i++) {
                min_centroid = std::min(min_centroid, bvh_triangles[i].centroid_z);
                max_centroid = std::max(max_centroid, bvh_triangles[i].centroid_z);
            }
        }
        
        if (min_centroid == max_centroid) {
            if (depth == 0) std::cout << "No variation in axis " << axis << std::endl;
            continue; // No variation in this axis
        }
        
        // Try 8 candidate split positions
        for (int i = 1; i < 8; i++) {
            float split = min_centroid + (max_centroid - min_centroid) * i / 8.0f;
            float cost = calculateSAH(start, end, axis, split);
            if (cost < best_cost) {
                best_cost = cost;
                best_axis = axis;
                best_split = split;
            }
        }
    }
    
    // For now, always split if we have variation (ignore SAH)
    if (best_cost == std::numeric_limits<float>::max()) {
        // No valid splits found
        if (depth == 0) std::cout << "No valid splits found" << std::endl;
        nodes[node_index].left_child = -1;
        nodes[node_index].right_child = -1;
        nodes[node_index].first_triangle = start;
        nodes[node_index].triangle_count = triangle_count;
        return node_index;
    }
    
    // Partition triangles
    int mid;
    partitionTriangles(start, end, best_axis, best_split, mid);
    
    // If partition failed, create leaf
    if (mid == start || mid == end) {
        nodes[node_index].left_child = -1;
        nodes[node_index].right_child = -1;
        nodes[node_index].first_triangle = start;
        nodes[node_index].triangle_count = triangle_count;
        return node_index;
    }
    
    // Create children
    nodes[node_index].left_child = buildRecursive(start, mid, depth + 1);
    nodes[node_index].right_child = buildRecursive(mid, end, depth + 1);
    nodes[node_index].first_triangle = -1;
    nodes[node_index].triangle_count = 0;
    
    // std::cout << "INTERNAL NODE " << node_index << ": depth=" << depth << ", left=" << nodes[node_index].left_child 
    //           << ", right=" << nodes[node_index].right_child << ", first_triangle=-1, triangles=0" << std::endl;
    
    return node_index;
}

void BVH::partitionTriangles(int start, int end, int axis, float split_pos, int& mid) {
    auto partition_func = [axis, split_pos](const BVHTriangle& tri) {
        float centroid = (axis == 0) ? tri.centroid_x : 
                        (axis == 1) ? tri.centroid_y : tri.centroid_z;
        return centroid < split_pos;
    };
    
    auto it = std::partition(bvh_triangles.begin() + start, bvh_triangles.begin() + end, partition_func);
    mid = it - bvh_triangles.begin();
}

float BVH::calculateSAH(int start, int end, int axis, float split_pos) {
    // Count triangles on each side and calculate their bounding boxes
    int left_count = 0, right_count = 0;
    float left_min_x = std::numeric_limits<float>::max();
    float left_min_y = std::numeric_limits<float>::max();
    float left_min_z = std::numeric_limits<float>::max();
    float left_max_x = std::numeric_limits<float>::lowest();
    float left_max_y = std::numeric_limits<float>::lowest();
    float left_max_z = std::numeric_limits<float>::lowest();
    
    float right_min_x = std::numeric_limits<float>::max();
    float right_min_y = std::numeric_limits<float>::max();
    float right_min_z = std::numeric_limits<float>::max();
    float right_max_x = std::numeric_limits<float>::lowest();
    float right_max_y = std::numeric_limits<float>::lowest();
    float right_max_z = std::numeric_limits<float>::lowest();
    
    for (int i = start; i < end; i++) {
        const auto& tri = bvh_triangles[i];
        float centroid = (axis == 0) ? tri.centroid_x : 
                        (axis == 1) ? tri.centroid_y : tri.centroid_z;
        
        if (centroid < split_pos) {
            left_count++;
            left_min_x = std::min(left_min_x, tri.min_x);
            left_min_y = std::min(left_min_y, tri.min_y);
            left_min_z = std::min(left_min_z, tri.min_z);
            left_max_x = std::max(left_max_x, tri.max_x);
            left_max_y = std::max(left_max_y, tri.max_y);
            left_max_z = std::max(left_max_z, tri.max_z);
        } else {
            right_count++;
            right_min_x = std::min(right_min_x, tri.min_x);
            right_min_y = std::min(right_min_y, tri.min_y);
            right_min_z = std::min(right_min_z, tri.min_z);
            right_max_x = std::max(right_max_x, tri.max_x);
            right_max_y = std::max(right_max_y, tri.max_y);
            right_max_z = std::max(right_max_z, tri.max_z);
        }
    }
    
    if (left_count == 0 || right_count == 0) {
        return std::numeric_limits<float>::max(); // Invalid split
    }
    
    // Calculate surface areas
    auto surface_area = [](float min_x, float min_y, float min_z, 
                          float max_x, float max_y, float max_z) {
        float dx = max_x - min_x;
        float dy = max_y - min_y;
        float dz = max_z - min_z;
        return 2.0f * (dx * dy + dy * dz + dz * dx);
    };
    
    float left_area = surface_area(left_min_x, left_min_y, left_min_z,
                                  left_max_x, left_max_y, left_max_z);
    float right_area = surface_area(right_min_x, right_min_y, right_min_z,
                                   right_max_x, right_max_y, right_max_z);
    
    // SAH cost
    return TRAVERSAL_COST + (left_area * left_count + right_area * right_count) * INTERSECTION_COST;
}

void BVH::orderTriangles() {
    ordered_triangles.clear();
    ordered_triangles.reserve(bvh_triangles.size());
    
    // Create mapping from old indices to new indices
    std::vector<int> index_mapping(bvh_triangles.size());
    
    for (size_t i = 0; i < bvh_triangles.size(); i++) {
        ordered_triangles.push_back(bvh_triangles[i].triangle);
        index_mapping[i] = i; // New index is just the position in the ordered array
    }
    
    // Debug: Check triangle data integrity
    if (!ordered_triangles.empty()) {
        const auto& first = ordered_triangles[0];
        std::cout << "First BVH triangle: v0=(" << first.v0.x << "," << first.v0.y << "," << first.v0.z 
                  << ") material=" << first.material_id << std::endl;
    }
    
    // Update all leaf nodes to point to the correct indices in the ordered array
    for (auto& node : nodes) {
        if (node.left_child == -1 && node.right_child == -1) {
            // This is a leaf node - first_triangle is already correct since we're using
            // the same ordering as bvh_triangles
        }
    }
} 