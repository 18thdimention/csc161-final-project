#include "line.h"

#include <math.h>
#include <stdlib.h>

// PRIVATE HELPERS

// Clamp a value to stay within min and max bounds
static float clampf(float value, float min_value, float max_value) {
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

// Calculate squared distance between two points
static float point_distance_sq(Point2f a, Point2f b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

// Calculate distance between two points
static float point_distance(Point2f a, Point2f b) {
    return sqrtf(point_distance_sq(a, b));
}

// Ensure the edge array has enough capacity for the requested count
static bool ensure_edge_capacity(LineStore *store, size_t needed_count) {
    if (store->edge_capacity >= needed_count) {
        return true;
    }
    size_t new_capacity = store->edge_capacity == 0 ? 32 : store->edge_capacity;
    while (new_capacity < needed_count) new_capacity *= 2;
    Edge *new_edges = (Edge *)realloc(store->edges, new_capacity * sizeof(Edge));
    if (!new_edges) {
        return false;
    }
    store->edges = new_edges;
    store->edge_capacity = new_capacity;
    return true;
}

// Ensure the line array has enough capacity for the requested count
static bool ensure_line_capacity(LineStore *store, size_t needed_count) {
    if (store->line_capacity >= needed_count) {
        return true;
    }
    size_t new_capacity = store->line_capacity == 0 ? 32 : store->line_capacity;
    while (new_capacity < needed_count) new_capacity *= 2;
    LineSegment *new_lines = (LineSegment *)realloc(store->lines, new_capacity * sizeof(LineSegment));
    if (!new_lines) {
        return false;
    }
    store->lines = new_lines;
    store->line_capacity = new_capacity;
    return true;
}

// Remove edges that are not referenced by any active lines
static void prune_unused_edges(LineStore *store) {
    if (!store || store->edge_count == 0) {
        return;
    }
    bool *used = (bool *)calloc(store->edge_count, sizeof(bool));
    if (!used) {
        return;
    }
    // Mark all edges that are referenced by active lines
    for (size_t i = 0; i < store->line_count; i++) {
        if (!store->lines[i].active) continue;
        const int s = store->lines[i].start_edge_id;
        const int e = store->lines[i].end_edge_id;
        if (s >= 0 && (size_t)s < store->edge_count) used[s] = true;
        if (e >= 0 && (size_t)e < store->edge_count) used[e] = true;
    }
    // Deactivate unreferenced edges
    for (size_t i = 0; i < store->edge_count; i++) {
        if (!used[i]) store->edges[i].active = false;
    }
    free(used);
}

// GEOMETRY HELPERS

// Calculate orientation of ordered triplet (a, b, c)
// Positive: counterclockwise, Negative: clockwise, Zero: collinear
static float orientation(Point2f a, Point2f b, Point2f c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

// Check if point lies on segment ab
static bool point_on_segment(Point2f a, Point2f b, Point2f point) {
    const float epsilon = 0.0001f;
    if (fabsf(orientation(a, b, point)) > epsilon) {
        return false;
    }
    return (
        point.x >= fminf(a.x, b.x) - epsilon &&
        point.x <= fmaxf(a.x, b.x) + epsilon &&
        point.y >= fminf(a.y, b.y) - epsilon &&
        point.y <= fmaxf(a.y, b.y) + epsilon
    );
}

// Check if two line segments (a1,a2) and (b1,b2) intersect
static bool segments_intersect(Point2f a1, Point2f a2, Point2f b1, Point2f b2) {
    const float o1 = orientation(a1, a2, b1);
    const float o2 = orientation(a1, a2, b2);
    const float o3 = orientation(b1, b2, a1);
    const float o4 = orientation(b1, b2, a2);
    const float eps = 0.0001f;
    // Check for general intersection
    if (
        ((o1 > eps && o2 < -eps) || (o1 < -eps && o2 > eps)) &&
        ((o3 > eps && o4 < -eps) || (o3 < -eps && o4 > eps))
    ) {
        return true;
    }
    // Check for collinear cases
    if (fabsf(o1) <= eps && point_on_segment(a1, a2, b1)) {
        return true;
    }
    if (fabsf(o2) <= eps && point_on_segment(a1, a2, b2)) {
        return true;
    }
    if (fabsf(o3) <= eps && point_on_segment(b1, b2, a1)) {
        return true;
    }
    if (fabsf(o4) <= eps && point_on_segment(b1, b2, a2)) {
        return true;
    }
    return false;
}

// Check if a line segment intersects an axis-aligned rectangle
static bool line_intersects_world_rect(
    Point2f line_start, Point2f line_end,
    float left, float right, float top, float bottom
) {
    // Check if either endpoint is inside the rectangle
    const bool si = (line_start.x >= left && line_start.x <= right &&
                     line_start.y >= top && line_start.y <= bottom);
    const bool ei = (line_end.x >= left && line_end.x <= right &&
                     line_end.y >= top && line_end.y <= bottom);
    if (si || ei) {
        return true;
    }
    // Check if line intersects any of the rectangle's four sides
    const Point2f ra = {left, top};
    const Point2f rb = {right, top};
    const Point2f rc = {right, bottom};
    const Point2f rd = {left, bottom};
    if (segments_intersect(line_start, line_end, ra, rb)) {
        return true;
    }
    if (segments_intersect(line_start, line_end, rb, rc)) {
        return true;
    }
    if (segments_intersect(line_start, line_end, rc, rd)) {
        return true;
    }
    if (segments_intersect(line_start, line_end, rd, ra)) {
        return true;
    }
    return false;
}

// Collect IDs of edges that are endpoints of selected lines
static size_t collect_selected_edge_ids(const LineStore *store, int *edge_ids, size_t max_ids) {
    size_t count = 0;
    if (!store || !edge_ids) {
        return 0;
    }
    // Iterate through all lines and collect unique endpoint edge IDs
    for (size_t i = 0; i < store->line_count; i++) {
        if (!line_store_line_exists(store, i)) continue;
        if (!store->lines[i].selected) continue;
        const int candidate_ids[2] = {
            store->lines[i].start_edge_id,
            store->lines[i].end_edge_id
        };
        // Add each endpoint edge ID if not already in list
        for (int k = 0; k < 2; k++) {
            const int edge_id = candidate_ids[k];
            if (!line_store_edge_exists(store, edge_id)) continue;
            // Check if this edge ID is already in the collection
            bool exists = false;
            for (size_t j = 0; j < count; j++) {
                if (edge_ids[j] == edge_id) {
                    exists = true;
                    break;
                }
            }
            if (exists) continue;
            if (count >= max_ids) break;
            edge_ids[count++] = edge_id;
        }
    }
    return count;
}

// Get the unit direction vector of a line segment
static Point2f line_reference_unit_direction(const LineStore *store, size_t line_index) {
    const Point2f fallback = {1.0f, 0.0f};
    if (!line_store_line_exists(store, line_index)) {
        return fallback;
    }
    const LineSegment *line = &store->lines[line_index];
    if (!line_store_edge_exists(store, line->start_edge_id)) {
        return fallback;
    }
    if (!line_store_edge_exists(store, line->end_edge_id)) {
        return fallback;
    }
    const Point2f start = line_store_get_edge_position(store, line->start_edge_id);
    const Point2f end = line_store_get_edge_position(store, line->end_edge_id);
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len <= 0.0001f) {
        return fallback;
    }
    Point2f unit = {dx / len, dy / len};
    return unit;
}

// LINESTORE LIFECYCLE

// Initialize a line store with initial capacity
bool line_store_init(LineStore *store, size_t initial_line_capacity, size_t initial_edge_capacity) {
    if (!store) {
        return false;
    }
    if (initial_line_capacity == 0) {
        initial_line_capacity = 32;
    }
    if (initial_edge_capacity == 0) {
        initial_edge_capacity = 32;
    }
    // Allocate arrays for lines and edges
    store->lines = (LineSegment *)calloc(initial_line_capacity, sizeof(LineSegment));
    store->edges = (Edge *)calloc(initial_edge_capacity, sizeof(Edge));
    if (!store->lines || !store->edges) {
        free(store->lines);
        free(store->edges);
        store->lines = NULL;
        store->edges = NULL;
        store->line_count = store->edge_count = 0;
        store->line_capacity = store->edge_capacity = 0;
        return false;
    }
    store->line_count = store->edge_count = 0;
    store->line_capacity = initial_line_capacity;
    store->edge_capacity = initial_edge_capacity;
    return true;
}

// Destroy a line store and free all memory
void line_store_destroy(LineStore *store) {
    if (!store) {
        return;
    }
    free(store->lines);
    free(store->edges);
    store->lines = NULL;
    store->edges = NULL;
    store->line_count = store->edge_count = 0;
    store->line_capacity = store->edge_capacity = 0;
}

// EDGE OPERATIONS

// Check if an edge exists and is active
bool line_store_edge_exists(const LineStore *store, int edge_id) {
    return (
        store &&
        edge_id >= 0 &&
        (size_t)edge_id < store->edge_count &&
        store->edges[edge_id].active
    );
}

// Add a new edge at the end of the edge array
int line_store_add_edge(LineStore *store, Point2f position) {
    return line_store_insert_edge(store, store ? store->edge_count : 0, position);
}

// Insert a new edge at a specific index, shifting existing edges
int line_store_insert_edge(LineStore *store, size_t insert_index, Point2f position) {
    if (!store) {
        return -1;
    }
    if (!ensure_edge_capacity(store, store->edge_count + 1)) {
        return -1;
    }
    // Clamp insert_index to valid range
    if (insert_index > store->edge_count) {
        // Clamp to valid range
        insert_index = store->edge_count;
    }
    // Shift existing edges to make room
    for (size_t i = store->edge_count; i > insert_index; i--) {
        store->edges[i] = store->edges[i - 1];
    }
    store->edge_count++;
    // Initialize new edge
    store->edges[insert_index].position = position;
    store->edges[insert_index].type = EDGE_TYPE_ELBOW;
    store->edges[insert_index].active = true;
    // Update line references to account for shifted edge IDs
    for (size_t i = 0; i < store->line_count; i++) {
        if (!store->lines[i].active) continue;
        if (store->lines[i].start_edge_id >= (int)insert_index) store->lines[i].start_edge_id++;
        if (store->lines[i].end_edge_id >= (int)insert_index) store->lines[i].end_edge_id++;
    }
    return (int)insert_index;
}

// Get the position of an edge
Point2f line_store_get_edge_position(const LineStore *store, int edge_id) {
    if (!line_store_edge_exists(store, edge_id)) {
        Point2f zero = {0.0f, 0.0f};
        return zero;
    }
    return store->edges[edge_id].position;
}

// Set the position of an edge
void line_store_set_edge_position(LineStore *store, int edge_id, Point2f position) {
    if (!line_store_edge_exists(store, edge_id)) {
        return;
    }
    store->edges[edge_id].position = position;
}

// Find the nearest edge to a point within a maximum distance
int line_store_find_nearest_edge(const LineStore *store, Point2f point, float max_distance, int ignore_edge_id) {
    if (!store || max_distance < 0.0f) {
        return -1;
    }
    const float max_dist_sq = max_distance * max_distance;
    float best_dist_sq = max_dist_sq;
    int best_id = -1;
    // Iterate through all edges to find the nearest one
    for (size_t i = 0; i < store->edge_count; i++) {
        if (!store->edges[i].active) continue;
        if ((int)i == ignore_edge_id) continue;
        const float dx = store->edges[i].position.x - point.x;
        const float dy = store->edges[i].position.y - point.y;
        const float dist_sq = dx * dx + dy * dy;
        if (dist_sq <= best_dist_sq) {
            best_dist_sq = dist_sq;
            best_id = (int)i;
        }
    }
    return best_id;
}

// Merge two edges by redirecting all references from one edge to another
void line_store_merge_edges(LineStore *store, int from_edge_id, int into_edge_id) {
    if (!store || from_edge_id == into_edge_id) {
        return;
    }
    if (!line_store_edge_exists(store, from_edge_id)) {
        return;
    }
    if (!line_store_edge_exists(store, into_edge_id)) {
        return;
    }
    // Redirect all references from from_edge to point to into_edge
    for (size_t i = 0; i < store->line_count; i++) {
        if (!store->lines[i].active) continue;
        if (store->lines[i].start_edge_id == from_edge_id) {
            // Update line to reference into_edge instead
            store->lines[i].start_edge_id = into_edge_id;
        }
        if (store->lines[i].end_edge_id == from_edge_id) {
            // Update line to reference into_edge instead
            store->lines[i].end_edge_id = into_edge_id;
        }
        // Deactivate self-loops
        if (store->lines[i].start_edge_id == store->lines[i].end_edge_id) {
            // Invalid self-loop after merge
            store->lines[i].active = false;
            store->lines[i].selected = false;
        }
    }
    store->edges[from_edge_id].active = false;
}

// LINE OPERATIONS

// Check if a line exists and is active
bool line_store_line_exists(const LineStore *store, size_t line_index) {
    return (
        store &&
        line_index < store->line_count &&
        store->lines[line_index].active
    );
}

// Add a new line at the end of the line array
bool line_store_add_line(LineStore *store, int start_edge_id, int end_edge_id) {
    return line_store_insert_line(store, store ? store->line_count : 0, start_edge_id, end_edge_id);
}

// Insert a new line at a specific index
bool line_store_insert_line(LineStore *store, size_t insert_index, int start_edge_id, int end_edge_id) {
    if (!store) {
        return false;
    }
    if (start_edge_id == end_edge_id) {
        return false;
    }
    if (!line_store_edge_exists(store, start_edge_id)) {
        return false;
    }
    if (!line_store_edge_exists(store, end_edge_id)) {
        return false;
    }
    if (!ensure_line_capacity(store, store->line_count + 1)) {
        return false;
    }
    // Clamp insert_index to valid range
    if (insert_index > store->line_count) {
        // Clamp to valid range
        insert_index = store->line_count;
    }
    // Shift existing lines to make room
    for (size_t i = store->line_count; i > insert_index; i--) {
        store->lines[i] = store->lines[i - 1];
    }
    store->line_count++;
    // Initialize new line
    store->lines[insert_index].start_edge_id = start_edge_id;
    store->lines[insert_index].end_edge_id = end_edge_id;
    store->lines[insert_index].length = 10.0f;
    store->lines[insert_index].diameter = 100.0f;
    store->lines[insert_index].selected = false;
    store->lines[insert_index].active = true;
    return true;
}

// Split a line at a given point, creating a new edge and two lines
int line_store_split_line(LineStore *store, size_t line_index, Point2f split_point, float endpoint_epsilon) {
    if (!line_store_line_exists(store, line_index)) {
        return -1;
    }
    if (endpoint_epsilon < 0.0f) {
        // Use default epsilon value
        endpoint_epsilon = 0.0f;
    }

    const int original_start = store->lines[line_index].start_edge_id;
    const int original_end = store->lines[line_index].end_edge_id;
    if (!line_store_edge_exists(store, original_start)) {
        return -1;
    }
    if (!line_store_edge_exists(store, original_end)) {
        return -1;
    }

    const Point2f start_pos = line_store_get_edge_position(store, original_start);
    const Point2f end_pos = line_store_get_edge_position(store, original_end);
    const float eps_sq = endpoint_epsilon * endpoint_epsilon;

    // If split point is very close to an endpoint, return that endpoint
    if (point_distance_sq(split_point, start_pos) <= eps_sq) {
        return original_start;
    }
    if (point_distance_sq(split_point, end_pos) <= eps_sq) {
        return original_end;
    }

    // Insert new edge at appropriate position
    const int high = original_start < original_end ? original_end : original_start;
    const int insert_edge_id = line_store_insert_edge(store, (size_t)high, split_point);
    if (insert_edge_id < 0) {
        return -1;
    }

    // Recheck line validity after potential array reallocation
    if (!line_store_line_exists(store, line_index)) {
        return -1;
    }
    // Store original line properties
    const bool was_selected = store->lines[line_index].selected;
    const float original_length = store->lines[line_index].length;
    const float original_diameter = store->lines[line_index].diameter;
    const int updated_start = store->lines[line_index].start_edge_id;
    const int updated_end = store->lines[line_index].end_edge_id;
    const int stable_start = updated_start <= updated_end ? updated_start : updated_end;
    const int stable_end = updated_start <= updated_end ? updated_end : updated_start;

    // Calculate proportional lengths for the two new line segments
    const float s2split = point_distance(start_pos, split_point);
    const float split2e = point_distance(split_point, end_pos);
    const float total = s2split + split2e;
    float first_len = s2split;
    float second_len = split2e;
    if (total > 0.0001f) {
        // Scale line lengths to preserve original total length
        const float scale = original_length / total;
        first_len *= scale;
        second_len *= scale;
    }

    // Update original line to go from start to split point
    store->lines[line_index].start_edge_id = stable_start;
    store->lines[line_index].end_edge_id = insert_edge_id;
    store->lines[line_index].length = first_len;
    store->lines[line_index].diameter = original_diameter;

    // Insert new line from split point to end
    if (!line_store_insert_line(store, line_index + 1, insert_edge_id, stable_end)) {
        return insert_edge_id;
    }
    store->lines[line_index + 1].selected = was_selected;
    store->lines[line_index + 1].length = second_len;
    store->lines[line_index + 1].diameter = original_diameter;
    return insert_edge_id;
}

// Delete all selected lines from the store
void line_store_delete_selected_lines(LineStore *store) {
    if (!store) {
        return;
    }
    // Compact array by removing selected lines
    size_t write = 0;
    for (size_t read = 0; read < store->line_count; read++) {
        if (!store->lines[read].active) continue;
        if (store->lines[read].selected) continue;
        if (write != read) store->lines[write] = store->lines[read];
        store->lines[write].selected = false;
        store->lines[write].active = true;
        write++;
    }
    store->line_count = write;
    prune_unused_edges(store);
}

// SELECTION

// Clear selection on all lines
void line_store_clear_selection(LineStore *store) {
    if (!store) {
        return;
    }
    for (size_t i = 0; i < store->line_count; i++) {
        if (!store->lines[i].active) continue;
        store->lines[i].selected = false;
    }
}

// Set selection state of a specific line
void line_store_set_line_selected(LineStore *store, size_t line_index, bool selected) {
    if (!line_store_line_exists(store, line_index)) {
        return;
    }
    store->lines[line_index].selected = selected;
}

// Count the number of selected lines
size_t line_store_selected_count(const LineStore *store) {
    if (!store) {
        return 0;
    }
    size_t count = 0;
    for (size_t i = 0; i < store->line_count; i++) {
        if (store->lines[i].active && store->lines[i].selected) count++;
    }
    return count;
}

// SNAPPING

// Snap a point to the nearest isometric axis
Point2f snap_to_isometric_axis(Point2f start, Point2f raw_end) {
    const float dx = raw_end.x - start.x;
    const float dy = raw_end.y - start.y;
    if (fabsf(dx) + fabsf(dy) < 0.0001f) {
        return start;
    }

    // Three isometric axes
    static const Point2f axes[3] = {
        {0.0f, 1.0f},
        {0.9486832980505138f, 0.31622776601683794f},
        {0.9486832980505138f, -0.31622776601683794f},
    };

    // Find axis with largest projection
    int best = 0;
    float best_proj = 0.0f;
    float best_abs = -1.0f;
    for (int i = 0; i < 3; i++) {
        const float proj = dx * axes[i].x + dy * axes[i].y;
        const float abs_proj = fabsf(proj);
        if (abs_proj > best_abs) {
            best_abs = abs_proj;
            best_proj = proj;
            best = i;
        }
    }
    Point2f snapped = {
        start.x + axes[best].x * best_proj,
        start.y + axes[best].y * best_proj
    };
    return snapped;
}

// GEOMETRY

// Get the start and end positions of a line segment
bool get_line_points(const LineStore *store, size_t line_index, Point2f *start, Point2f *end) {
    if (!line_store_line_exists(store, line_index)) {
        return false;
    }
    const LineSegment *line = &store->lines[line_index];
    if (!line_store_edge_exists(store, line->start_edge_id)) {
        return false;
    }
    if (!line_store_edge_exists(store, line->end_edge_id)) {
        return false;
    }
    *start = line_store_get_edge_position(store, line->start_edge_id);
    *end = line_store_get_edge_position(store, line->end_edge_id);
    return true;
}

// Find the closest point on a line segment to a given point
Point2f closest_point_on_segment(Point2f point, Point2f start, Point2f end, float *out_t) {
    const float vx = end.x - start.x;
    const float vy = end.y - start.y;
    const float wx = point.x - start.x;
    const float wy = point.y - start.y;
    const float seg_len_sq = vx * vx + vy * vy;
    // Handle degenerate case where start and end are the same
    if (seg_len_sq < 0.0000001f) {
        if (out_t) {
            *out_t = 0.0f;
        }
        return start;
    }
    // Project point onto segment and clamp to [0, 1]
    float t = (wx * vx + wy * vy) / seg_len_sq;
    t = clampf(t, 0.0f, 1.0f);
    if (out_t) {
        *out_t = t;
    }
    Point2f projected = {start.x + t * vx, start.y + t * vy};
    return projected;
}

// Calculate distance from a point to a line segment
float point_to_segment_distance(Point2f point, Point2f start, Point2f end) {
    const Point2f proj = closest_point_on_segment(point, start, end, NULL);
    const float dx = point.x - proj.x;
    const float dy = point.y - proj.y;
    return sqrtf(dx * dx + dy * dy);
}

// Find the line closest to a point within a threshold distance
size_t find_line_at_world_point(const LineStore *store, Point2f world_point, float threshold_world) {
    size_t best_index = SIZE_MAX;
    float best_dist = threshold_world;
    for (size_t i = 0; i < store->line_count; i++) {
        Point2f start = {0.0f, 0.0f}, end = {0.0f, 0.0f};
        if (!get_line_points(store, i, &start, &end)) continue;
        const float dist = point_to_segment_distance(world_point, start, end);
        if (dist <= best_dist) {
            best_dist = dist;
            best_index = i;
        }
    }
    return best_index;
}

// Find the best point on a line near a given world point
LinePointCandidate find_line_point_candidate(const LineStore *store, Point2f world_point, float threshold_world) {
    LinePointCandidate candidate = {false, SIZE_MAX, {0.0f, 0.0f}, threshold_world};
    if (!store || threshold_world < 0.0f) {
        return candidate;
    }
    // Iterate through all lines to find closest point
    for (size_t i = 0; i < store->line_count; i++) {
        Point2f start = {0.0f, 0.0f}, end = {0.0f, 0.0f};
        if (!get_line_points(store, i, &start, &end)) continue;
        const Point2f proj = closest_point_on_segment(world_point, start, end, NULL);
        const float dx = proj.x - world_point.x;
        const float dy = proj.y - world_point.y;
        const float dist = sqrtf(dx * dx + dy * dy);
        if (dist <= candidate.distance) {
            candidate.found = true;
            candidate.line_index = i;
            candidate.point = proj;
            candidate.distance = dist;
        }
    }
    return candidate;
}

// Pull a point toward a target point based on distance and radius
Point2f apply_gravitation_to_point(Point2f raw_point, Point2f target_point, float distance, float radius) {
    if (radius <= 0.0001f) {
        return raw_point;
    }
    const float normalized = clampf(distance / radius, 0.0f, 1.0f);
    const float pull = (1.0f - normalized) * 0.40f;
    Point2f result = {
        raw_point.x + (target_point.x - raw_point.x) * pull,
        raw_point.y + (target_point.y - raw_point.y) * pull
    };
    return result;
}

// MANIPULATION

// Select all lines that intersect with a selection box
void apply_selection_box_to_lines(
    LineStore *store,
    float left, float right, float top, float bottom,
    bool additive
) {
    // Ensure proper selection state before checking intersections
    if (!additive) {
        // Clear existing selection
        line_store_clear_selection(store);
    }
    // Check if bounds are valid
    if (left >= right || top >= bottom) {
        return;
    }
    // Check each line to see if it intersects the selection box
    for (size_t i = 0; i < store->line_count; i++) {
        Point2f ls = {0.0f, 0.0f}, le = {0.0f, 0.0f};
        if (!get_line_points(store, i, &ls, &le)) continue;
        if (line_intersects_world_rect(ls, le, left, right, top, bottom)) {
            // Mark line as selected
            line_store_set_line_selected(store, i, true);
        }
    }
}

// Translate all selected edges by a delta offset
void translate_selected_edges(LineStore *store, Point2f delta_world) {
    if (!store || store->edge_count == 0) {
        return;
    }
    int *edge_ids = (int *)malloc(store->edge_count * sizeof(int));
    if (!edge_ids) {
        return;
    }
    const size_t count = collect_selected_edge_ids(store, edge_ids, store->edge_count);
    // Move each selected edge
    for (size_t i = 0; i < count; i++) {
        const int eid = edge_ids[i];
        if (!line_store_edge_exists(store, eid)) continue;
        Point2f pos = line_store_get_edge_position(store, eid);
        pos.x += delta_world.x;
        pos.y += delta_world.y;
        line_store_set_edge_position(store, eid, pos);
    }
    free(edge_ids);
}

// Snap selected edges to nearby existing edges within a threshold
void snap_selected_edges_to_existing(LineStore *store, float snap_distance_world) {
    if (!store || store->edge_count == 0 || snap_distance_world < 0.0f) {
        return;
    }
    int *sel_ids = (int *)malloc(store->edge_count * sizeof(int));
    bool *sel_mask = (bool *)calloc(store->edge_count, sizeof(bool));
    if (!sel_ids || !sel_mask) {
        free(sel_ids);
        free(sel_mask);
        return;
    }

    const size_t sel_count = collect_selected_edge_ids(store, sel_ids, store->edge_count);
    const float snap_sq = snap_distance_world * snap_distance_world;

    // Mark which edges are selected
    for (size_t i = 0; i < sel_count; i++) {
        const int id = sel_ids[i];
        if (id >= 0 && (size_t)id < store->edge_count) sel_mask[id] = true;
    }
    // For each selected edge, find and snap to nearby unselected edges
    for (size_t i = 0; i < sel_count; i++) {
        const int src = sel_ids[i];
        if (!line_store_edge_exists(store, src)) continue;
        const Point2f src_pos = line_store_get_edge_position(store, src);
        int best_id = -1;
        float best_dist_sq = snap_sq;
        // Find nearest unselected edge within snap distance
        for (size_t t = 0; t < store->edge_count; t++) {
            if (!store->edges[t].active || sel_mask[t]) continue;
            const float dx = store->edges[t].position.x - src_pos.x;
            const float dy = store->edges[t].position.y - src_pos.y;
            const float dist_sq = dx * dx + dy * dy;
            if (dist_sq <= best_dist_sq) {
                best_dist_sq = dist_sq;
                best_id = (int)t;
            }
        }
        // Snap to the found edge if one exists
        if (best_id >= 0) {
            line_store_set_edge_position(store, src, line_store_get_edge_position(store, best_id));
            line_store_merge_edges(store, src, best_id);
        }
    }
    free(sel_ids);
    free(sel_mask);
}

// Find the first selected line in the store
size_t find_first_selected_line(const LineStore *store) {
    if (!store) {
        return SIZE_MAX;
    }
    for (size_t i = 0; i < store->line_count; i++) {
        if (line_store_line_exists(store, i) && store->lines[i].selected) {
            return i;
        }
    }
    return SIZE_MAX;
}

// Get the length of a line in world coordinates
float get_line_length_world(const LineStore *store, size_t line_index) {
    if (!line_store_line_exists(store, line_index)) {
        return 0.0f;
    }
    const float stored = store->lines[line_index].length;
    if (stored > 0.0f) {
        // Return stored length if valid
        return stored;
    }
    // If no stored length, calculate from edge positions
    Point2f start = {0.0f, 0.0f}, end = {0.0f, 0.0f};
    if (!get_line_points(store, line_index, &start, &end)) {
        return 0.0f;
    }
    const float dx = end.x - start.x;
    const float dy = end.y - start.y;
    return sqrtf(dx * dx + dy * dy);
}

// Set the stored length of a line
bool set_line_length_world(LineStore *store, size_t line_index, float target_length) {
    if (!line_store_line_exists(store, line_index)) {
        return false;
    }
    if (target_length < 0.0f) {
        target_length = 0.0f;
    }
    store->lines[line_index].length = target_length;
    return true;
}

// Compute spectating mode edge positions using constraint-based layout
void compute_spectating_edge_positions(const LineStore *store, Point2f *edge_positions) {
    if (!store || !edge_positions) {
        return;
    }
    // Initialize with actual edge positions
    for (size_t i = 0; i < store->edge_count; i++) {
        edge_positions[i] = line_store_edge_exists(store, (int)i)
            ? line_store_get_edge_position(store, (int)i)
            : (Point2f){0.0f, 0.0f};
    }
    if (store->edge_count == 0 || store->line_count == 0) {
        return;
    }

    // Allocate temporary arrays for constraint solving
    bool *visited = (bool *)calloc(store->edge_count, sizeof(bool));
    bool *pinned = (bool *)calloc(store->edge_count, sizeof(bool));
    int *queue = (int *)malloc(store->edge_count * sizeof(int));
    if (!visited || !pinned || !queue) {
        free(queue);
        free(pinned);
        free(visited);
        return;
    }

    // Mark edges as pinned using flood fill (connected components)
    for (size_t i = 0; i < store->edge_count; i++) {
        if (!line_store_edge_exists(store, (int)i) || visited[i]) continue;
        pinned[i] = visited[i] = true;
        size_t qr = 0, qw = 0;
        queue[qw++] = (int)i;
        // BFS to find all connected edges
        while (qr < qw) {
            const int eid = queue[qr++];
            for (size_t li = 0; li < store->line_count; li++) {
                if (!line_store_line_exists(store, li)) continue;
                const LineSegment *seg = &store->lines[li];
                int connected = -1;
                // Check if edge is start or end of this line
                if (seg->start_edge_id == eid) {
                    // This line starts at eid, connected is the end
                    connected = seg->end_edge_id;
                }
                else if (seg->end_edge_id == eid) {
                    // This line ends at eid, connected is the start
                    connected = seg->start_edge_id;
                }
                else continue;
                if (!line_store_edge_exists(store, connected) || visited[connected]) continue;
                visited[connected] = true;
                queue[qw++] = connected;
            }
        }
    }

    // Iteratively apply constraints to fix edge positions
    for (int iter = 0; iter < 48; iter++) {
        for (size_t li = 0; li < store->line_count; li++) {
            if (!line_store_line_exists(store, li)) continue;
            const LineSegment *line = &store->lines[li];
            const int s = line->start_edge_id;
            const int e = line->end_edge_id;
            if (!line_store_edge_exists(store, s) || !line_store_edge_exists(store, e)) continue;

            // Calculate target positions based on line length constraint
            const Point2f unit = line_reference_unit_direction(store, li);
            const float tgt_len = get_line_length_world(store, li) * 5.0f;
            const Point2f cs = edge_positions[s], ce = edge_positions[e];
            const Point2f sol_e = {cs.x + unit.x * tgt_len, cs.y + unit.y * tgt_len};
            const Point2f sol_s = {ce.x - unit.x * tgt_len, ce.y - unit.y * tgt_len};

            // Update positions based on pinning constraints
            if (pinned[s] && pinned[e]) {
                // Both pinned: do nothing
                continue;
            } else if (pinned[s] && !pinned[e]) {
                // Start pinned, end free: move end
                edge_positions[e] = sol_e;
            } else if (!pinned[s] && pinned[e]) {
                // End pinned, start free: move start
                edge_positions[s] = sol_s;
            } else {
                // Neither pinned: move both toward solution
                edge_positions[s].x = (cs.x + sol_s.x) * 0.5f;
                edge_positions[s].y = (cs.y + sol_s.y) * 0.5f;
                edge_positions[e].x = (ce.x + sol_e.x) * 0.5f;
                edge_positions[e].y = (ce.y + sol_e.y) * 0.5f;
            }
        }
        // Restore pinned positions to original values
        for (size_t ei = 0; ei < store->edge_count; ei++) {
            if (pinned[ei]) edge_positions[ei] = line_store_get_edge_position(store, (int)ei);
        }
    }

    free(queue);
    free(pinned);
    free(visited);
}

// Copy all selected lines to a clipboard store
bool copy_selected_lines_to_clipboard(const LineStore *source, LineStore *clipboard) {
    if (!source || !clipboard) {
        return false;
    }
    if (source->line_count == 0 || source->edge_count == 0) {
        return false;
    }

    clipboard->line_count = clipboard->edge_count = 0;
    int *edge_map = (int *)malloc(source->edge_count * sizeof(int));
    if (!edge_map) {
        return false;
    }
    // Initialize edge map to indicate no mapping
    for (size_t i = 0; i < source->edge_count; i++) {
        edge_map[i] = -1;
    }

    bool copied_any = false;
    // Copy each selected line and its edges
    for (size_t i = 0; i < source->line_count; i++) {
        if (!line_store_line_exists(source, i) || !source->lines[i].selected) continue;
        const int src_edges[2] = {source->lines[i].start_edge_id, source->lines[i].end_edge_id};
        int dst_edges[2] = {-1, -1};
        // Copy or map endpoint edges
        for (int k = 0; k < 2; k++) {
            const int sid = src_edges[k];
            if (!line_store_edge_exists(source, sid)) continue;
            // Create new edge in clipboard if not already copied
            if (edge_map[sid] < 0) {
                const int cid = line_store_add_edge(clipboard, line_store_get_edge_position(source, sid));
                if (cid < 0) {
                    free(edge_map);
                    clipboard->line_count = clipboard->edge_count = 0;
                    return false;
                }
                clipboard->edges[cid].type = source->edges[sid].type;
                edge_map[sid] = cid;
            }
            dst_edges[k] = edge_map[sid];
        }
        // Create line in clipboard using mapped edge IDs
        if (dst_edges[0] >= 0 && dst_edges[1] >= 0) {
            const size_t clidx = clipboard->line_count;
            if (!line_store_add_line(clipboard, dst_edges[0], dst_edges[1])) {
                free(edge_map);
                clipboard->line_count = clipboard->edge_count = 0;
                return false;
            }
            clipboard->lines[clidx].length = source->lines[i].length;
            clipboard->lines[clidx].diameter = source->lines[i].diameter;
            copied_any = true;
        }
    }

    free(edge_map);
    if (!copied_any) {
        // Clear clipboard if no lines were copied
        clipboard->line_count = clipboard->edge_count = 0;
    }
    return copied_any;
}

// Paste clipboard lines into the main store with an offset
bool paste_clipboard_into_store(LineStore *store, const LineStore *clipboard, Point2f world_offset) {
    if (!store || !clipboard) {
        return false;
    }
    if (clipboard->line_count == 0 || clipboard->edge_count == 0) {
        return false;
    }

    int *edge_map = (int *)malloc(clipboard->edge_count * sizeof(int));
    if (!edge_map) {
        return false;
    }
    // Initialize edge map to indicate no mapping
    for (size_t i = 0; i < clipboard->edge_count; i++) {
        edge_map[i] = -1;
    }

    // Copy all edges with offset applied
    for (size_t i = 0; i < clipboard->edge_count; i++) {
        if (!clipboard->edges[i].active) continue;
        Point2f pos = {
            clipboard->edges[i].position.x + world_offset.x,
            clipboard->edges[i].position.y + world_offset.y
        };
        edge_map[i] = line_store_add_edge(store, pos);
        if (edge_map[i] < 0) {
            free(edge_map);
            return false;
        }
        store->edges[edge_map[i]].type = clipboard->edges[i].type;
    }

    // Copy all lines using mapped edge IDs, and select them
    line_store_clear_selection(store);
    bool pasted_any = false;
    for (size_t i = 0; i < clipboard->line_count; i++) {
        if (!line_store_line_exists(clipboard, i)) continue;
        const int ss = clipboard->lines[i].start_edge_id;
        const int se = clipboard->lines[i].end_edge_id;
        if (ss < 0 || se < 0) {
            // Skip if edge IDs are invalid
            continue;
        }
        if ((size_t)ss >= clipboard->edge_count || (size_t)se >= clipboard->edge_count) {
            // Skip if edge IDs are out of bounds
            continue;
        }
        if (edge_map[ss] < 0 || edge_map[se] < 0) {
            // Skip if edge mapping failed
            continue;
        }
        const size_t ni = store->line_count;
        if (!line_store_add_line(store, edge_map[ss], edge_map[se])) {
            // Failed to add line
            continue;
        }
        store->lines[ni].length = clipboard->lines[i].length;
        store->lines[ni].diameter = clipboard->lines[i].diameter;
        line_store_set_line_selected(store, ni, true);
        pasted_any = true;
    }

    free(edge_map);
    return pasted_any;
}
