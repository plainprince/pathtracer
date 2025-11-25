#pragma once

#include <vector>
#include <memory>
#include "simple_scene.h"

// BVH Node for GPU (aligned for GLSL)
struct BVHNode {
    float min_x, min_y, min_z, max_x, max_y, max_z;  // AABB bounds
    int left_child;   // Index to left child (-1 if leaf)
    int right_child;  // Index to right child (-1 if leaf)
    int first_triangle; // Index of first triangle (if leaf)
    int triangle_count; // Number of triangles (if leaf)
    float padding1, padding2; // Align to 16 bytes
};

// Triangle with cached data for BVH building
struct BVHTriangle {
    Triangle triangle;
    float centroid_x, centroid_y, centroid_z; // Centroid for splitting
    float min_x, min_y, min_z; // AABB min
    float max_x, max_y, max_z; // AABB max
    int original_index; // Original index in triangle array
};

class BVH {
public:
    BVH();
    ~BVH();
    
    // Build BVH from triangles
    void build(const std::vector<Triangle>& triangles);
    
    // Get GPU-ready data
    const std::vector<BVHNode>& getNodes() const { return nodes; }
    const std::vector<Triangle>& getOrderedTriangles() const { return ordered_triangles; }
    
    // Statistics
    int getNodeCount() const { return nodes.size(); }
    int getMaxDepth() const { return max_depth; }
    float getBuildTime() const { return build_time_ms; }
    
private:
    std::vector<BVHNode> nodes;
    std::vector<Triangle> ordered_triangles;
    std::vector<BVHTriangle> bvh_triangles;
    
    int max_depth;
    float build_time_ms;
    
    // Building functions
    void calculateTriangleAABB(BVHTriangle& tri);
    int buildRecursive(int start, int end, int depth);
    void partitionTriangles(int start, int end, int axis, float split_pos, int& mid);
    float calculateSAH(int start, int end, int axis, float split_pos);
    void orderTriangles();
    
    // SAH (Surface Area Heuristic) parameters
    static constexpr float TRAVERSAL_COST = 1.0f;
    static constexpr float INTERSECTION_COST = 1.5f;
    static constexpr int MAX_TRIANGLES_PER_LEAF = 8;
    static constexpr int MAX_DEPTH = 24;
}; 