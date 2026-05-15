#pragma once

#include "datatype.h"
#include <SDL.h>

// returns the color of an edge type
SDL_Color edge_type_color(EdgeType type);
// returns the label of an edge type
const char *edge_type_label(EdgeType type);
