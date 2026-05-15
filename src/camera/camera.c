#include "camera.h"

#include <math.h>

// Clamp function to ensure values stay within a specified range
static float clampf(float value, float min_value, float max_value) {
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

// COORDINATE TRANSFORMS

// World to screen coordinate transforms
float world_to_screen_x(float world_x, const Camera *camera) {
    return (world_x - camera->x) * camera->zoom;
}

float world_to_screen_y(float world_y, const Camera *camera) {
    return (world_y - camera->y) * camera->zoom;
}

// Screen to world coordinate transforms
float screen_to_world_x(float screen_x, const Camera *camera) {
    return screen_x / camera->zoom + camera->x;
}

float screen_to_world_y(float screen_y, const Camera *camera) {
    return screen_y / camera->zoom + camera->y;
}

// ZOMM UPDATE

// Update the camera zoom level based on the target zoom and mouse position
void camera_update_zoom(Camera *camera, int mouse_x, int mouse_y, float dt, float zoom_smoothness, float min_zoom, float max_zoom) {
    // return if zoom is already at target
    if (fabsf(camera->target_zoom - camera->zoom) <= 0.0001f) {
        return;
    }
    // Smoothly interpolate towards the target zoom level
    const float anchor_world_x = screen_to_world_x((float)mouse_x, camera);
    const float anchor_world_y = screen_to_world_y((float)mouse_y, camera);
    const float alpha = 1.0f - expf(-zoom_smoothness * dt);
    camera->zoom = camera->zoom + (camera->target_zoom - camera->zoom) * alpha;
    camera->zoom = clampf(camera->zoom, min_zoom, max_zoom);
    camera->x = anchor_world_x - ((float)mouse_x / camera->zoom);
    camera->y = anchor_world_y - ((float)mouse_y / camera->zoom);
}

// VIEWPOINT (PERSPECTIVE)

// Render a dotted crosshair at the mouse position
void render_dotted_crosshair(SDL_Renderer *renderer, int viewport_w, int viewport_h, int mouse_x, int mouse_y) {
    // Return early if the mouse is outside the viewport
    if (mouse_x < 0 || mouse_x >= viewport_w || mouse_y < 0 || mouse_y >= viewport_h) {
        return;
    }
    // Draw vertical and horizontal dotted lines at the mouse position
    const int dot_len = 2;
    const int gap_len = 6;
    const int stride  = dot_len + gap_len;
    for (int y = 0; y < viewport_h; y += stride) {
        int y2 = y + dot_len - 1;
        if (y2 >= viewport_h) y2 = viewport_h - 1;
        SDL_RenderDrawLine(renderer, mouse_x, y, mouse_x, y2);
    }
    for (int x = 0; x < viewport_w; x += stride) {
        int x2 = x + dot_len - 1;
        if (x2 >= viewport_w) x2 = viewport_w - 1;
        SDL_RenderDrawLine(renderer, x, mouse_y, x2, mouse_y);
    }
}

// Render the canvas outline around the world space
void render_canvas_outline(SDL_Renderer *renderer, const Camera *camera) {
    SDL_FRect canvas_rect = {
        world_to_screen_x(-300.0f, camera),
        world_to_screen_y(-200.0f, camera),
        600.0f * camera->zoom,
        400.0f * camera->zoom
    };
    SDL_RenderDrawRectF(renderer, &canvas_rect);
}

// RENDER WORLD SPACE (CHANGING COORDINATES FOR SPECTATING VIEW)

// Render a line in the world space
void render_world_line(SDL_Renderer *renderer, const Camera *camera, Point2f start, Point2f end) {
    const int x1 = (int)lroundf(world_to_screen_x(start.x, camera));
    const int y1 = (int)lroundf(world_to_screen_y(start.y, camera));
    const int x2 = (int)lroundf(world_to_screen_x(end.x, camera));
    const int y2 = (int)lroundf(world_to_screen_y(end.y, camera));
    SDL_RenderDrawLine(renderer, x1, y1, x2, y2);
}
