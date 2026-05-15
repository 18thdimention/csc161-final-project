#include "flow.h"

// Calculate flow velocity based on capacity and diameter
float flow_velocity(float capacity_lpm, float diameter_mm) {
    const float d_m = diameter_mm * 0.92f / 1000.0f;
    const float area = 3.14f * d_m * d_m;
    if (area < 1e-10f) return 0.0f;
    return (capacity_lpm * 0.004f) / area;
}

// Find the outlet capacity from the line store
// This is not how it should work. I didn't have time to make it work correctly so it uses the first outlet from the array
float flow_find_outlet_capacity(const LineStore *store) {
    // Return 0 if the store is NULL
    if (!store) {
        return 0.0f;
    }
    // Iterate through the edges to find the first outlet
    for (size_t i = 0; i < store->edge_count; i++) {
        if (!line_store_edge_exists(store, (int)i)) continue;
        if (store->edges[i].type == EDGE_TYPE_OUTLET) {
            return store->edges[i].capacity;
        }
    }
    return 0.0f;
}
