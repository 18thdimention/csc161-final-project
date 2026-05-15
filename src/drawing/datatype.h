#pragma once

#include <stdbool.h>
#include <stddef.h>

// represents a 2D point with x and y coordinates
typedef struct Point2f {
    float x;
    float y;
} Point2f;

// represents the type of an edge (y-valve, elbow, outlet, exit, or reducer)
typedef enum EdgeType {
    EDGE_TYPE_Y_VALVE = 0,
    EDGE_TYPE_ELBOW = 1,
    EDGE_TYPE_OUTLET = 2,
    EDGE_TYPE_EXIT = 3,
    EDGE_TYPE_REDUCER = 4,
    EDGE_TYPE_COUNT = 5
} EdgeType;

// represents an edge in the drawing, including its position, type, capacity, and active status
typedef struct Edge {
    Point2f position;
    EdgeType type;
    float capacity;
    bool active;
} Edge;

// represents a line segment in the drawing, including its start and end edge IDs, length, diameter, and active status
typedef struct LineSegment {
    int start_edge_id;
    int end_edge_id;
    float length;
    float diameter;
    bool selected;
    bool active;
} LineSegment;

// includes arrays of edges and line segments and sizes/capacities for each
typedef struct LineStore {
    Edge *edges;
    size_t edge_count;
    size_t edge_capacity;
    LineSegment *lines;
    size_t line_count;
    size_t line_capacity;
} LineStore;
