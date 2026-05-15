#pragma once

#include <SDL.h>
#include "../drawing/datatype.h"

// Camera struct for managing viewport and zoom
typedef struct Camera {
    float x;
    float y;
    float zoom;
    float target_zoom;
} Camera;

// TRANSFORM COORDINATES
float world_to_screen_x(float world_x, const Camera *camera);
float world_to_screen_y(float world_y, const Camera *camera);
float screen_to_world_x(float screen_x, const Camera *camera);
float screen_to_world_y(float screen_y, const Camera *camera);

// ZOOM UPDATE WITH EXPONENTIAL FACTOR
void camera_update_zoom(
    Camera *camera,
    int mouse_x, int mouse_y,
    float dt,
    float zoom_smoothness,
    float min_zoom, float max_zoom
);

// VIEWPORT RENDERING
void render_dotted_crosshair(SDL_Renderer *renderer, int viewport_w, int viewport_h, int mouse_x, int mouse_y);
void render_canvas_outline(SDL_Renderer *renderer, const Camera *camera);

// USE REAL WORLD COORDINATES FOR SCALING (SPECtAtiNG MODE)
void render_world_line(SDL_Renderer *renderer, const Camera *camera, Point2f start, Point2f end);
