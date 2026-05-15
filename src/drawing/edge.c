#include "edge.h"

// returns the color of an edge type
SDL_Color edge_type_color(EdgeType type) {
    switch (type) {
        case EDGE_TYPE_Y_VALVE: return (SDL_Color){245, 201,  99, 255};
        case EDGE_TYPE_ELBOW: return (SDL_Color){134, 176, 255, 255};
        case EDGE_TYPE_OUTLET: return (SDL_Color){115, 223, 151, 255};
        case EDGE_TYPE_EXIT: return (SDL_Color){255, 126, 126, 255};
        case EDGE_TYPE_REDUCER: return (SDL_Color){196, 148, 255, 255};
        default: return (SDL_Color){178, 184, 202, 255};
    }
}

// returns the label of an edge type
const char *edge_type_label(EdgeType type) {
    switch (type) {
        case EDGE_TYPE_Y_VALVE: return "Y VALVE";
        case EDGE_TYPE_ELBOW: return "ELBOW";
        case EDGE_TYPE_OUTLET: return "OUTLET";
        case EDGE_TYPE_EXIT: return "EXIT";
        case EDGE_TYPE_REDUCER: return "REDUCER";
        default: return "EDGE";
    }
}
