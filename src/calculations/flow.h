#pragma once

#include "../drawing/line.h"

// calculates the flow velocity based on capacity and diameter
float flow_velocity(float capacity_lpm, float diameter_mm);

// finds the capacity of the first (lowest-index) active OUTLET edge in the store, or 0.0 if none exists
float flow_find_outlet_capacity(const LineStore *store);
