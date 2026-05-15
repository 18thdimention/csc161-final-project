#include <SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "camera/camera.h"
#include "drawing/edge.h"
#include "drawing/line.h"
#include "calculations/flow.h"

// TEXT (BITMAP)

// Using 5x7 bitmap font
typedef struct BitmapGlyph {
    char character;
    uint8_t rows[7];
} BitmapGlyph;

// This is the glyph that I use to render the text on the program
// This was the post that helped me most: https://www.eevblog.com/forum/projects/5x7-or-7x9-dot-matrix-font-files-in-cc/
static const BitmapGlyph BITMAP_FONT[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
};

// Get the bitmap rows for a specific character
static const uint8_t *bitmap_font_rows(char character) {
    // Convert lowercase letters to uppercase
    if (character >= 'a' && character <= 'z') {
        // Convert to uppercase
        character = (char)(character - 'a' + 'A');
    }
    // Search for the character in the bitmap font
    for (size_t i = 0; i < sizeof(BITMAP_FONT) / sizeof(BITMAP_FONT[0]); i++) {
        if (BITMAP_FONT[i].character == character) {
            // Found matching character
            return BITMAP_FONT[i].rows;
        }
    }
    // No matching character found
    return BITMAP_FONT[0].rows;
}

// Calculate the width in pixels of text rendered with the bitmap font
static int bitmap_text_width(const char *text, int scale) {
    // Return 0 if text is NULL, empty, or scale is invalid
    if (!text || !text[0] || scale <= 0) {
        return 0;
    }
    // Count the number of characters in the text
    int char_count = 0;
    for (const char *c = text; *c; c++) {
        char_count++;
    }
    if (char_count <= 0) {
        return 0;
    }
    return char_count * 5 * scale + (char_count - 1) * scale;
}

// Render text using the bitmap font at a specific position
static void render_bitmap_text(SDL_Renderer *renderer, const char *text, int x, int y, int scale, SDL_Color color) {
    // Return if text is NULL, empty, or scale is invalid
    if (!renderer || !text || scale <= 0) {
        return;
    }
    // Set the render draw color
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    const int glyph_width  = 5;
    const int glyph_height = 7;
    const int spacing = scale;
    int cursor_x = x;

    // Render each character in the text
    for (const char *cursor = text; *cursor; cursor++) {
        const uint8_t *rows = bitmap_font_rows(*cursor);
        for (int row = 0; row < glyph_height; row++) {
            for (int col = 0; col < glyph_width; col++) {
                // Skip pixels that are not set in the bitmap
                if ((rows[row] & (uint8_t)(1U << (glyph_width - 1 - col))) == 0) {
                    continue;
                }
                SDL_Rect pixel_rect = {
                    cursor_x + col * scale,
                    y + row * scale,
                    scale,
                    scale
                };
                SDL_RenderFillRect(renderer, &pixel_rect);
            }
        }
        cursor_x += glyph_width * scale + spacing;
    }
}

// Render text centered within a rectangle
static void render_bitmap_text_centered(SDL_Renderer *renderer, const char *text, const SDL_Rect *rect, int scale, SDL_Color color) {
    // Return if text or rect is NULL
    if (!rect || !text) {
        return;
    }
    // Calculate text width and height, then render centered within the rect
    const int text_w = bitmap_text_width(text, scale);
    const int text_h = 7 * scale;
    render_bitmap_text(renderer, text,
        rect->x + (rect->w - text_w) / 2,
        rect->y + (rect->h - text_h) / 2,
        scale, color);
}

// UTILITIES

// Clamp a value to be within min and max bounds
static float clampf(float value, float min_value, float max_value) {
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

// Check if a point (x, y) is inside a rectangle
static bool point_in_rect(int x, int y, const SDL_Rect *rect) {
    return (x >= rect->x && x < rect->x + rect->w && y >= rect->y && y < rect->y + rect->h);
}

// Create a rectangle from two corner points
static SDL_Rect rect_from_points(int x0, int y0, int x1, int y1) {
    SDL_Rect rect = {
        x0 < x1 ? x0 : x1,
        y0 < y1 ? y0 : y1,
        abs(x1 - x0),
        abs(y1 - y0)
    };
    return rect;
}

// MODES AND STRUCTS

// Editor mode enum for the main application
typedef enum EditorMode {
    MODE_DRAWING   = 0,
    MODE_EDITING   = 1,
    MODE_SPECTATING = 2
} EditorMode;

// Selection box struct for selecting lines or edges
typedef struct SelectionBox {
    bool active;
    bool additive;
    int start_x, start_y;
    int current_x, current_y;
} SelectionBox;

// Property target type enum for selecting which property to edit
typedef enum PropertyTargetType {
    PROPERTY_TARGET_NONE = 0,
    PROPERTY_TARGET_LINE = 1,
    PROPERTY_TARGET_EDGE = 2
} PropertyTargetType;

// Property sidebar layout struct for managing the sidebar UI
typedef struct PropertySidebarLayout {
    SDL_Rect rect;
    bool line_controls_visible;
    bool edge_controls_visible;
    SDL_Rect line_length_minus_rect;
    SDL_Rect line_length_plus_rect;
    SDL_Rect line_length_value_rect;
    SDL_Rect line_diameter_minus_rect;
    SDL_Rect line_diameter_plus_rect;
    SDL_Rect line_diameter_value_rect;
    SDL_Rect edge_type_button_rects[EDGE_TYPE_COUNT];
    SDL_Rect outlet_capacity_value_rect;
} PropertySidebarLayout;

// Line property input field enum for selecting which property to edit
typedef enum LinePropertyInputField {
    LINE_PROPERTY_INPUT_NONE = 0,
    LINE_PROPERTY_INPUT_LENGTH = 1,
    LINE_PROPERTY_INPUT_DIAMETER = 2
} LinePropertyInputField;

// Line property input state struct for managing the input state of a line property
typedef struct LinePropertyInputState {
    LinePropertyInputField field;
    char text[32];
} LinePropertyInputState;

// Edge property input field enum for selecting which property to edit (capacity)
typedef enum EdgePropertyInputField {
    EDGE_PROPERTY_INPUT_NONE = 0,
    EDGE_PROPERTY_INPUT_CAPACITY = 1
} EdgePropertyInputField;

// Edge property input state struct for managing the input state of an edge property
typedef struct EdgePropertyInputState {
    EdgePropertyInputField field;
    char text[32];
} EdgePropertyInputState;

// SIDEBAR

// Build the layout for the property sidebar based on viewport size and target type
static PropertySidebarLayout build_property_sidebar_layout(int viewport_w, int viewport_h, int sidebar_width, PropertyTargetType target_type) {
    // Initialize the layout struct
    PropertySidebarLayout layout = {0};
    layout.rect.x = viewport_w - sidebar_width;
    layout.rect.y = 0;
    layout.rect.w = sidebar_width;
    layout.rect.h = viewport_h;

    // Return the layout if the sidebar width or viewport height is invalid
    if (sidebar_width <= 0 || viewport_h <= 0) {
        return layout;
    }

    // Calculate the inner dimensions and positions for the layout
    const int margin = 12;
    const int inner_x = layout.rect.x + margin;
    const int inner_w = sidebar_width - margin * 2;
    const int control_h = 34;
    const int button_w = 34;
    const int meter_gap = 10;
    const int row_gap = 26;
    int y = 46;

    // Configure line controls if targeting a line
    if (target_type == PROPERTY_TARGET_LINE) {
        layout.line_controls_visible = true;
        layout.line_length_minus_rect = (SDL_Rect){inner_x, y, button_w, control_h};
        layout.line_length_plus_rect = (SDL_Rect){inner_x + inner_w - button_w, y, button_w, control_h};
        layout.line_length_value_rect = (SDL_Rect){inner_x + button_w + meter_gap, y, inner_w - (button_w * 2 + meter_gap * 2), control_h};
        y += control_h + row_gap;
        layout.line_diameter_minus_rect = (SDL_Rect){inner_x, y, button_w, control_h};
        layout.line_diameter_plus_rect = (SDL_Rect){inner_x + inner_w - button_w, y, button_w, control_h};
        layout.line_diameter_value_rect = (SDL_Rect){inner_x + button_w + meter_gap, y, inner_w - (button_w * 2 + meter_gap * 2), control_h};
    } else if (target_type == PROPERTY_TARGET_EDGE) {
        // Configure edge controls if targeting an edge
        layout.edge_controls_visible = true;
        const int button_h  = 44;
        const int button_gap = 10;
        for (int i = 0; i < EDGE_TYPE_COUNT; i++) {
            layout.edge_type_button_rects[i] = (SDL_Rect){inner_x, y, inner_w, button_h};
            y += button_h + button_gap;
        }
        layout.outlet_capacity_value_rect = (SDL_Rect){inner_x, y + 16, inner_w, control_h};
    }
    return layout;
}

// Clear the line property input state
static void clear_line_property_input(LinePropertyInputState *state) {
    if (!state) {
        return;
    }
    state->field = LINE_PROPERTY_INPUT_NONE;
    state->text[0] = '\\0';
}

// Begin editing a line property (length or diameter)
static void begin_line_property_input(LinePropertyInputState *state, const LineStore *store, size_t line_index, LinePropertyInputField field) {
    // Check if the state is valid
    if (!state) {
        return;
    }
    // Check if the line exists
    if (!line_store_line_exists(store, line_index)) {
        clear_line_property_input(state);
        return;
    }
    // Get the value of the line property based on the field
    float value = 0.0f;
    if (field == LINE_PROPERTY_INPUT_LENGTH) {
        value = get_line_length_world(store, line_index);
    }
    else if (field == LINE_PROPERTY_INPUT_DIAMETER) {
        value = store->lines[line_index].diameter;
    }
    else {
        clear_line_property_input(state);
        return;
    }
    state->field = field;
    snprintf(state->text, sizeof(state->text), "%.1f", value);
}

// Commit the line property input, validating and applying the change
static bool commit_line_property_input(
    const LinePropertyInputState *state,
    LineStore *store, size_t line_index,
    float min_line_length, float max_line_length,
    float min_line_diameter, float max_line_diameter
) {
    if (!state || state->field == LINE_PROPERTY_INPUT_NONE) {
        return false;
    }
    if (!line_store_line_exists(store, line_index)) {
        return false;
    }
    if (!state->text[0]) {
        return false;
    }
    // Parse the input text as a float
    char *end = NULL;
    const float parsed = strtof(state->text, &end);
    if (end == state->text || !end || end[0] != '\\0' || !isfinite(parsed)) {
        return false;
    }
    // Apply the parsed value based on which field is being edited
    if (state->field == LINE_PROPERTY_INPUT_LENGTH) {
        return set_line_length_world(store, line_index, clampf(parsed, min_line_length, max_line_length));
    }
    if (state->field == LINE_PROPERTY_INPUT_DIAMETER) {
        store->lines[line_index].diameter = clampf(parsed, min_line_diameter, max_line_diameter);
        return true;
    }
    return false;
}

// Append text characters to the line property input (digits and decimal point only)
static void append_line_property_input_text(LinePropertyInputState *state, const char *input_text) {
    if (!state || state->field == LINE_PROPERTY_INPUT_NONE || !input_text) {
        return;
    }
    size_t length  = strlen(state->text);
    bool has_decimal = strchr(state->text, '.') != NULL;
    // Add valid characters (digits and decimal) to the input
    for (const char *c = input_text; *c; c++) {
        const bool is_digit = *c >= '0' && *c <= '9';
        const bool is_decimal = *c == '.';
        if (!is_digit && !is_decimal) {
            continue;
        }
        if (is_decimal && has_decimal) {
            continue;
        }
        if (length >= sizeof(state->text) - 1) {
            break;
        }
        state->text[length++] = *c;
        state->text[length] = '\\0';
        if (is_decimal) {
            has_decimal = true;
        }
    }
}

// Delete the last character from the line property input
static void delete_last_line_property_input_char(LinePropertyInputState *state) {
    if (!state || state->field == LINE_PROPERTY_INPUT_NONE) return;
    const size_t length = strlen(state->text);
    if (length == 0) return;
    state->text[length - 1] = '\0';
}

// Clear the edge property input state
static void clear_edge_property_input(EdgePropertyInputState *state) {
    if (!state) return;
    state->field = EDGE_PROPERTY_INPUT_NONE;
    state->text[0] = '\0';
}

// Begin editing an edge property (outlet capacity)
static void begin_edge_property_input(EdgePropertyInputState *state, const Edge *edge) {
    if (!state || !edge) return;
    state->field = EDGE_PROPERTY_INPUT_CAPACITY;
    snprintf(state->text, sizeof(state->text), "%.1f", edge->capacity);
}

// Commit the edge property input, validating and applying the change
static bool commit_edge_property_input(const EdgePropertyInputState *state, Edge *edge) {
    if (!state || state->field == EDGE_PROPERTY_INPUT_NONE || !edge) return false;
    if (!state->text[0]) return false;
    // Parse the input text as a float
    char *end = NULL;
    const float parsed = strtof(state->text, &end);
    if (end == state->text || !end || end[0] != '\0' || !isfinite(parsed)) return false;
    edge->capacity = parsed < 0.0f ? 0.0f : parsed;
    return true;
}

// Append text characters to the edge property input (digits and decimal point only)
static void append_edge_property_input_text(EdgePropertyInputState *state, const char *input_text) {
    if (!state || state->field == EDGE_PROPERTY_INPUT_NONE || !input_text) return;
    size_t length = strlen(state->text);
    bool has_decimal = strchr(state->text, '.') != NULL;
    // Add valid characters (digits and decimal) to the input
    for (const char *c = input_text; *c; c++) {
        const bool is_digit = *c >= '0' && *c <= '9';
        const bool is_decimal = *c == '.';
        if (!is_digit && !is_decimal) continue;
        if (is_decimal && has_decimal) continue;
        if (length >= sizeof(state->text) - 1) break;
        state->text[length++] = *c;
        state->text[length] = '\0';
        if (is_decimal) has_decimal = true;
    }
}

// Delete the last character from the edge property input
static void delete_last_edge_property_input_char(EdgePropertyInputState *state) {
    if (!state || state->field == EDGE_PROPERTY_INPUT_NONE) return;
    const size_t length = strlen(state->text);
    if (length == 0) return;
    state->text[length - 1] = '\0';
}

// Normalize spectating positions to fit within viewport with proper scaling
static void normalize_spectating_positions(const LineStore *store, Point2f *positions) {
    if (!store || !positions || store->edge_count == 0) return;
    // Find the bounding box of all positions
    float min_x = 0, max_x = 0, min_y = 0, max_y = 0;
    bool found = false;
    for (size_t i = 0; i < store->edge_count; i++) {
        if (!line_store_edge_exists(store, (int)i)) continue;
        const Point2f p = positions[i];
        if (!found) { min_x = max_x = p.x; min_y = max_y = p.y; found = true; }
        else {
            if (p.x < min_x) min_x = p.x; if (p.x > max_x) max_x = p.x;
            if (p.y < min_y) min_y = p.y; if (p.y > max_y) max_y = p.y;
        }
    }
    if (!found) return;
    // Calculate scale to fit within 540x360 viewport
    const float cw = max_x - min_x, ch = max_y - min_y;
    float scale = 1.0f;
    if (cw > 0.001f && ch > 0.001f) { scale = fminf(540.0f / cw, 360.0f / ch); }
    else if (cw > 0.001f) { scale = 540.0f / cw; }
    else if (ch > 0.001f) { scale = 360.0f / ch; }
    // Transform positions to center and scale them
    const float cx = (min_x + max_x) * 0.5f, cy = (min_y + max_y) * 0.5f;
    for (size_t i = 0; i < store->edge_count; i++) {
        positions[i].x = (positions[i].x - cx) * scale;
        positions[i].y = (positions[i].y - cy) * scale;
    }
}

// MAIN APPLICATION

// Main application loop and initialization
int main(void) {
    // Define application constants and configuration
    const int initial_window_w = 1600;
    const int initial_window_h = 900;
    const int menu_width = 120;
    const int property_sidebar_width = 220;
    const int drag_handle_height = 0;
    const int button_margin_x = 8;
    const int button_height = 42;
    const int button_gap = 10;
    const float min_line_length = 8.0f;
    const float max_line_length = 1200.0f;
    const float line_length_step = 12.0f;
    const float min_line_diameter = 1.0f;
    const float max_line_diameter = 400.0f;
    const float line_diameter_step = 1.0f;
    const float min_zoom = 0.10f;
    const float max_zoom = 32.0f;
    const float zoom_step = 1.15f;
    const float zoom_smoothness = 14.0f;

    // Initialize SDL video subsystem
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    // Create the main window
    SDL_Window *window = SDL_CreateWindow(
        "SDL2 Smooth Zoom Canvas",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        initial_window_w, initial_window_h,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    // Create the renderer for the window
    SDL_Renderer *renderer = SDL_CreateRenderer(
        window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC
    );
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    SDL_StartTextInput();

    // Create and set crosshair cursor
    SDL_Cursor *crosshair_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_CROSSHAIR);
    if (crosshair_cursor) SDL_SetCursor(crosshair_cursor);

    // Initialize camera for world-to-screen transformations
    Camera camera = {
        -(float)initial_window_w * 0.5f,
        -(float)initial_window_h * 0.5f,
        1.0f, 1.0f
    };

    // Initialize line store for drawing data
    LineStore lines;
    if (!line_store_init(&lines, 64, 64)) {
        SDL_Log("Failed to allocate line store.");
        if (crosshair_cursor) SDL_FreeCursor(crosshair_cursor);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Initialize clipboard for copy/paste operations
    LineStore clipboard;
    if (!line_store_init(&clipboard, 32, 32)) {
        SDL_Log("Failed to allocate clipboard line store.");
        line_store_destroy(&lines);
        if (crosshair_cursor) SDL_FreeCursor(crosshair_cursor);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Initialize state variables
    bool running = true;
    bool pan_with_right = false;
    bool pan_with_left = false;
    bool moving_selection = false;
    bool clipboard_has_data = false;
    int  menu_x = 0;
    int  last_pan_mouse_x = 0;
    int  last_pan_mouse_y = 0;
    int  last_move_mouse_x = 0;
    int  last_move_mouse_y = 0;

    PropertyTargetType property_target_type = PROPERTY_TARGET_NONE;
    size_t property_target_line_index = SIZE_MAX;
    int property_target_edge_id = -1;
    LinePropertyInputState line_property_input = {LINE_PROPERTY_INPUT_NONE, {0}};
    EdgePropertyInputState edge_property_input = {EDGE_PROPERTY_INPUT_NONE, {0}};
    float animation_time = 0.0f;

    EditorMode mode = MODE_DRAWING;
    SelectionBox selection_box = {false, false, 0, 0, 0, 0};
    bool drawing_has_anchor = false;
    int  drawing_anchor_edge_id = -1;
    Point2f drawing_preview_world = {0.0f, 0.0f};
    LinePointCandidate drawing_hover_candidate = {false, SIZE_MAX, {0.0f, 0.0f}, 0.0f};

    Uint64 prev_counter = SDL_GetPerformanceCounter();

    // MAIN LOOP
    while (running) {
        // Calculate frame time delta for smooth animations
        Uint64 current_counter = SDL_GetPerformanceCounter();
        float dt = (float)(current_counter - prev_counter) / (float)SDL_GetPerformanceFrequency();
        prev_counter = current_counter;
        if (dt > 0.05f) dt = 0.05f;

        // Calculate layout and viewport dimensions
        int viewport_w = 0, viewport_h = 0;
        SDL_GetRendererOutputSize(renderer, &viewport_w, &viewport_h);

        SDL_Rect menu_rect = {menu_x, 0, menu_width, viewport_h};
        SDL_Rect draw_mode_button_rect = {
            menu_rect.x + button_margin_x,
            drag_handle_height + 12,
            menu_rect.w - button_margin_x * 2,
            button_height
        };
        SDL_Rect edit_mode_button_rect = {
            draw_mode_button_rect.x,
            draw_mode_button_rect.y + button_height + button_gap,
            draw_mode_button_rect.w, button_height
        };
        SDL_Rect spectate_mode_button_rect = {
            edit_mode_button_rect.x,
            edit_mode_button_rect.y + button_height + button_gap,
            edit_mode_button_rect.w, button_height
        };

        // Validate property targets based on current mode
        if (property_target_type == PROPERTY_TARGET_LINE &&
            !line_store_line_exists(&lines, property_target_line_index)) {
            property_target_type = PROPERTY_TARGET_NONE;
            property_target_line_index = SIZE_MAX;
        }
        if (property_target_type == PROPERTY_TARGET_EDGE &&
            !line_store_edge_exists(&lines, property_target_edge_id)) {
            property_target_type = PROPERTY_TARGET_NONE;
            property_target_edge_id = -1;
        }
        // Clear property targets when not in edit mode
        if (mode != MODE_EDITING) {
            property_target_type = PROPERTY_TARGET_NONE;
            property_target_line_index = SIZE_MAX;
            property_target_edge_id = -1;
        }

        // Build sidebar layout for editing mode
        PropertySidebarLayout property_sidebar_layout = {0};
        if (mode == MODE_EDITING) {
            property_sidebar_layout = build_property_sidebar_layout(
                viewport_w, viewport_h, property_sidebar_width, property_target_type);
        }
        // Clear line property input if conditions are no longer met
        if (line_property_input.field != LINE_PROPERTY_INPUT_NONE &&
            (mode != MODE_EDITING ||
             property_target_type != PROPERTY_TARGET_LINE ||
             !line_store_line_exists(&lines, property_target_line_index))) {
            clear_line_property_input(&line_property_input);
        }
        // Clear edge property input if conditions are no longer met
        if (edge_property_input.field != EDGE_PROPERTY_INPUT_NONE &&
            (mode != MODE_EDITING ||
             property_target_type != PROPERTY_TARGET_EDGE ||
             !line_store_edge_exists(&lines, property_target_edge_id) ||
             lines.edges[property_target_edge_id].type != EDGE_TYPE_OUTLET)) {
            clear_edge_property_input(&edge_property_input);
        }

        // HANDLE EVENTS
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            // Handle quit event
            if (event.type == SDL_QUIT) {
                running = false;
            // Handle mouse wheel zoom
            } else if (event.type == SDL_MOUSEWHEEL) {
                float scale = 1.0f;
                if (event.wheel.y > 0) {
                    for (int i = 0; i < event.wheel.y;  i++) scale *= zoom_step;
                } else if (event.wheel.y < 0) {
                    for (int i = 0; i < -event.wheel.y; i++) scale /= zoom_step;
                }
                camera.target_zoom = clampf(camera.target_zoom * scale, min_zoom, max_zoom);
            // Handle right mouse button pan start
            } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_RIGHT) {
                pan_with_right    = true;
                last_pan_mouse_x  = event.button.x;
                last_pan_mouse_y  = event.button.y;
            // Handle right mouse button pan end
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_RIGHT) {
                pan_with_right = false;
            // Handle left mouse button release
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                pan_with_left = false;

                // Snap selected edges after moving in edit mode
                if (mode == MODE_EDITING && moving_selection) {
                    snap_selected_edges_to_existing(&lines, 10.0f / camera.zoom);
                    moving_selection = false;
                }
                // Apply selection box in edit mode
                if (mode == MODE_EDITING && selection_box.active) {
                    SDL_Rect select_rect = rect_from_points(
                        selection_box.start_x, selection_box.start_y,
                        selection_box.current_x, selection_box.current_y);
                    const float wx0 = screen_to_world_x((float)select_rect.x, &camera);
                    const float wy0 = screen_to_world_y((float)select_rect.y, &camera);
                    const float wx1 = screen_to_world_x((float)(select_rect.x + select_rect.w), &camera);
                    const float wy1 = screen_to_world_y((float)(select_rect.y + select_rect.h), &camera);
                    apply_selection_box_to_lines(
                        &lines,
                        fminf(wx0, wx1), fmaxf(wx0, wx1),
                        fminf(wy0, wy1), fmaxf(wy0, wy1),
                        selection_box.additive);
                    selection_box.active = false;
                    property_target_line_index = find_first_selected_line(&lines);
                    property_target_edge_id = -1;
                    property_target_type  = (property_target_line_index != SIZE_MAX)
                        ? PROPERTY_TARGET_LINE : PROPERTY_TARGET_NONE;
                }
            // Handle left mouse button press
            } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                const int mouse_x = event.button.x;
                const int mouse_y = event.button.y;

                // Commit active line property input if clicking elsewhere
                if (line_property_input.field != LINE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_LINE &&
                    line_store_line_exists(&lines, property_target_line_index)) {
                    bool on_input = (
                        (line_property_input.field == LINE_PROPERTY_INPUT_LENGTH   && point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_length_value_rect)) ||
                        (line_property_input.field == LINE_PROPERTY_INPUT_DIAMETER && point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_diameter_value_rect))
                    );
                    if (!on_input) {
                        commit_line_property_input(&line_property_input, &lines, property_target_line_index,
                            min_line_length, max_line_length, min_line_diameter, max_line_diameter);
                        clear_line_property_input(&line_property_input);
                    }
                }
                // Commit active edge property input if clicking elsewhere
                if (edge_property_input.field != EDGE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_EDGE &&
                    line_store_edge_exists(&lines, property_target_edge_id) &&
                    lines.edges[property_target_edge_id].type == EDGE_TYPE_OUTLET) {
                    if (!point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.outlet_capacity_value_rect)) {
                        commit_edge_property_input(&edge_property_input, &lines.edges[property_target_edge_id]);
                        clear_edge_property_input(&edge_property_input);
                    }
                }

                // Check if mode buttons were clicked
                if (point_in_rect(mouse_x, mouse_y, &draw_mode_button_rect)) {
                    mode = MODE_DRAWING;
                    drawing_has_anchor = false; drawing_anchor_edge_id = -1;
                    selection_box.active = false; moving_selection = false; pan_with_left = false;
                    property_target_type = PROPERTY_TARGET_NONE;
                    property_target_line_index = SIZE_MAX; property_target_edge_id = -1;
                } else if (point_in_rect(mouse_x, mouse_y, &edit_mode_button_rect)) {
                    mode = MODE_EDITING;
                    drawing_has_anchor = false; drawing_anchor_edge_id = -1;
                    moving_selection = false; selection_box.active = false; pan_with_left = false;
                    property_target_type = PROPERTY_TARGET_NONE;
                    property_target_line_index = SIZE_MAX; property_target_edge_id = -1;
                } else if (point_in_rect(mouse_x, mouse_y, &spectate_mode_button_rect)) {
                    mode = MODE_SPECTATING;
                    drawing_has_anchor = false; drawing_anchor_edge_id = -1;
                    moving_selection = false; selection_box.active = false;
                    property_target_type = PROPERTY_TARGET_NONE;
                    property_target_line_index = SIZE_MAX; property_target_edge_id = -1;
                } else if (mode == MODE_DRAWING) {
                    // Handle drawing mode interactions
                    const Point2f click_world = {
                        screen_to_world_x((float)mouse_x, &camera),
                        screen_to_world_y((float)mouse_y, &camera)
                    };
                    const float edge_snap_world = 10.0f / camera.zoom;
                    const float line_point_snap_world = 16.0f / camera.zoom;

                    if (!drawing_has_anchor) {
                        // Start a new line by placing the first anchor point
                        Point2f effective_click_world = click_world;
                        int anchor_edge_id = -1;
                        const LinePointCandidate hover_candidate =
                            find_line_point_candidate(&lines, click_world, line_point_snap_world);

                        // Try to snap to an existing line point
                        if (hover_candidate.found) {
                            effective_click_world = apply_gravitation_to_point(
                                click_world, hover_candidate.point,
                                hover_candidate.distance, line_point_snap_world);
                            anchor_edge_id = line_store_split_line(
                                &lines, hover_candidate.line_index,
                                hover_candidate.point, 2.0f / camera.zoom);
                        }
                        // Try to snap to an existing edge
                        if (anchor_edge_id < 0)
                            anchor_edge_id = line_store_find_nearest_edge(&lines, effective_click_world, edge_snap_world, -1);
                        // Create a new edge if no snapping occurred
                        if (anchor_edge_id < 0)
                            anchor_edge_id = line_store_add_edge(&lines, effective_click_world);

                        if (anchor_edge_id >= 0) {
                            drawing_has_anchor = true;
                            drawing_anchor_edge_id  = anchor_edge_id;
                            drawing_preview_world = line_store_get_edge_position(&lines, drawing_anchor_edge_id);
                        }
                    } else if (line_store_edge_exists(&lines, drawing_anchor_edge_id)) {
                        // Complete the line by placing the second point
                        const Point2f anchor_world = line_store_get_edge_position(&lines, drawing_anchor_edge_id);
                        Point2f snapped_end = snap_to_isometric_axis(anchor_world, click_world);
                        const float dx = snapped_end.x - anchor_world.x;
                        const float dy = snapped_end.y - anchor_world.y;
                        if (fabsf(dx) > 0.0001f || fabsf(dy) > 0.0001f) {
                            int end_edge_id = line_store_find_nearest_edge(&lines, snapped_end, edge_snap_world, drawing_anchor_edge_id);
                            if (end_edge_id < 0) {
                                end_edge_id = line_store_add_edge(&lines, snapped_end);
                            } else {
                                snapped_end = line_store_get_edge_position(&lines, end_edge_id);
                            }
                            if (end_edge_id >= 0 && end_edge_id != drawing_anchor_edge_id) {
                                if (line_store_add_line(&lines, drawing_anchor_edge_id, end_edge_id)) {
                                    drawing_anchor_edge_id = end_edge_id;
                                    drawing_preview_world  = snapped_end;
                                }
                            }
                        }
                    }
                } else if (mode == MODE_EDITING) {
                    // Handle editing mode interactions
                    if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.rect)) {
                        // Click on property sidebar
                        if (property_target_type == PROPERTY_TARGET_LINE &&
                            line_store_line_exists(&lines, property_target_line_index)) {
                            // Handle line property controls
                            if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_length_value_rect)) {
                                begin_line_property_input(&line_property_input, &lines, property_target_line_index, LINE_PROPERTY_INPUT_LENGTH);
                            } else if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_diameter_value_rect)) {
                                begin_line_property_input(&line_property_input, &lines, property_target_line_index, LINE_PROPERTY_INPUT_DIAMETER);
                            } else if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_length_minus_rect)) {
                                set_line_length_world(&lines, property_target_line_index,
                                    clampf(get_line_length_world(&lines, property_target_line_index) - line_length_step, min_line_length, max_line_length));
                            } else if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_length_plus_rect)) {
                                set_line_length_world(&lines, property_target_line_index,
                                    clampf(get_line_length_world(&lines, property_target_line_index) + line_length_step, min_line_length, max_line_length));
                            } else if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_diameter_minus_rect)) {
                                lines.lines[property_target_line_index].diameter = clampf(
                                    lines.lines[property_target_line_index].diameter - line_diameter_step,
                                    min_line_diameter, max_line_diameter);
                            } else if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.line_diameter_plus_rect)) {
                                lines.lines[property_target_line_index].diameter = clampf(
                                    lines.lines[property_target_line_index].diameter + line_diameter_step,
                                    min_line_diameter, max_line_diameter);
                            }
                        } else if (property_target_type == PROPERTY_TARGET_EDGE &&
                                   line_store_edge_exists(&lines, property_target_edge_id)) {
                            // Handle edge property controls
                            for (int et = 0; et < EDGE_TYPE_COUNT; et++) {
                                if (point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.edge_type_button_rects[et])) {
                                    lines.edges[property_target_edge_id].type = (EdgeType)et;
                                    if ((EdgeType)et != EDGE_TYPE_OUTLET) clear_edge_property_input(&edge_property_input);
                                    break;
                                }
                            }
                            if (lines.edges[property_target_edge_id].type == EDGE_TYPE_OUTLET &&
                                point_in_rect(mouse_x, mouse_y, &property_sidebar_layout.outlet_capacity_value_rect)) {
                                begin_edge_property_input(&edge_property_input, &lines.edges[property_target_edge_id]);
                            }
                        }
                    } else {
                        // Click on canvas (not in sidebar)
                        const bool shift_pressed = (SDL_GetModState() & KMOD_SHIFT) != 0;
                        const Point2f mouse_world = {
                            screen_to_world_x((float)mouse_x, &camera),
                            screen_to_world_y((float)mouse_y, &camera)
                        };
                        // Start additive selection box if shift is pressed
                        if (shift_pressed) {
                            property_target_type = PROPERTY_TARGET_NONE;
                            property_target_line_index = SIZE_MAX;
                            property_target_edge_id  = -1;
                            selection_box = (SelectionBox){true, true, mouse_x, mouse_y, mouse_x, mouse_y};
                        } else {
                            // Check if an edge was hit
                            const int hit_edge = line_store_find_nearest_edge(&lines, mouse_world, 10.0f / camera.zoom, -1);
                            if (hit_edge >= 0) {
                                line_store_clear_selection(&lines);
                                moving_selection = false;
                                selection_box.active = false;
                                property_target_type = PROPERTY_TARGET_EDGE;
                                property_target_line_index = SIZE_MAX;
                                property_target_edge_id  = hit_edge;
                            } else {
                                // Check if a line was hit
                                const size_t hit_line = find_line_at_world_point(&lines, mouse_world, 8.0f / camera.zoom);
                                if (hit_line != SIZE_MAX) {
                                    if (!lines.lines[hit_line].selected) {
                                        line_store_clear_selection(&lines);
                                        line_store_set_line_selected(&lines, hit_line, true);
                                    }
                                    property_target_type = PROPERTY_TARGET_LINE;
                                    property_target_line_index = hit_line;
                                    property_target_edge_id = -1;
                                    moving_selection  = line_store_selected_count(&lines) > 0;
                                    last_move_mouse_x = mouse_x;
                                    last_move_mouse_y = mouse_y;
                                } else {
                                    // No hit: start a regular selection box
                                    property_target_type = PROPERTY_TARGET_NONE;
                                    property_target_line_index = SIZE_MAX;
                                    property_target_edge_id = -1;
                                    line_store_clear_selection(&lines);
                                    selection_box = (SelectionBox){true, false, mouse_x, mouse_y, mouse_x, mouse_y};
                                }
                            }
                        }
                    }
                } else if (mode == MODE_SPECTATING) {
                    // Start panning in spectating mode
                    pan_with_left = true;
                    last_pan_mouse_x = event.button.x;
                    last_pan_mouse_y = event.button.y;
                }
            // Handle mouse motion
            } else if (event.type == SDL_MOUSEMOTION) {
                // Update pan position for both right and left button panning
                if (pan_with_right || pan_with_left) {
                    const int dx = event.motion.x - last_pan_mouse_x;
                    const int dy = event.motion.y - last_pan_mouse_y;
                    camera.x -= (float)dx / camera.zoom;
                    camera.y -= (float)dy / camera.zoom;
                    last_pan_mouse_x = event.motion.x;
                    last_pan_mouse_y = event.motion.y;
                }
                // Update drawing preview while anchored in drawing mode
                if (mode == MODE_DRAWING && drawing_has_anchor &&
                    line_store_edge_exists(&lines, drawing_anchor_edge_id)) {
                    const Point2f anchor_world = line_store_get_edge_position(&lines, drawing_anchor_edge_id);
                    if (!point_in_rect(event.motion.x, event.motion.y, &menu_rect)) {
                        const Point2f mouse_world = {
                            screen_to_world_x((float)event.motion.x, &camera),
                            screen_to_world_y((float)event.motion.y, &camera)
                        };
                        drawing_preview_world = snap_to_isometric_axis(anchor_world, mouse_world);
                    } else {
                        drawing_preview_world = anchor_world;
                    }
                }
                // Update hover candidate for line points in drawing mode
                if (mode == MODE_DRAWING && !drawing_has_anchor) {
                    if (!point_in_rect(event.motion.x, event.motion.y, &menu_rect)) {
                        const Point2f mouse_world = {
                            screen_to_world_x((float)event.motion.x, &camera),
                            screen_to_world_y((float)event.motion.y, &camera)
                        };
                        drawing_hover_candidate = find_line_point_candidate(&lines, mouse_world, 16.0f / camera.zoom);
                    } else {
                        drawing_hover_candidate.found = false;
                    }
                }
                // Update selection box or move selected edges in editing mode
                if (mode == MODE_EDITING) {
                    if (moving_selection) {
                        const Point2f delta_world = {
                            (float)(event.motion.x - last_move_mouse_x) / camera.zoom,
                            (float)(event.motion.y - last_move_mouse_y) / camera.zoom
                        };
                        translate_selected_edges(&lines, delta_world);
                        last_move_mouse_x = event.motion.x;
                        last_move_mouse_y = event.motion.y;
                    } else if (selection_box.active) {
                        selection_box.current_x = event.motion.x;
                        selection_box.current_y = event.motion.y;
                    }
                }
            // Handle keyboard input
            } else if (event.type == SDL_KEYDOWN) {
                const SDL_Keymod mods = SDL_GetModState();
                const bool command_pressed = (mods & KMOD_CTRL) || (mods & KMOD_GUI);
                const SDL_Keycode sym = event.key.keysym.sym;

                // Handle line property input keys
                if (line_property_input.field != LINE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_LINE &&
                    line_store_line_exists(&lines, property_target_line_index)) {
                    if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
                        commit_line_property_input(&line_property_input, &lines, property_target_line_index,
                            min_line_length, max_line_length, min_line_diameter, max_line_diameter);
                        clear_line_property_input(&line_property_input);
                        continue;
                    }
                    if (sym == SDLK_ESCAPE) { clear_line_property_input(&line_property_input); continue; }
                    if (sym == SDLK_BACKSPACE || sym == SDLK_DELETE) {
                        delete_last_line_property_input_char(&line_property_input);
                        continue;
                    }
                }
                // Handle edge property input keys
                if (edge_property_input.field != EDGE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_EDGE &&
                    line_store_edge_exists(&lines, property_target_edge_id) &&
                    lines.edges[property_target_edge_id].type == EDGE_TYPE_OUTLET) {
                    if (sym == SDLK_RETURN || sym == SDLK_KP_ENTER) {
                        commit_edge_property_input(&edge_property_input, &lines.edges[property_target_edge_id]);
                        clear_edge_property_input(&edge_property_input);
                        continue;
                    }
                    if (sym == SDLK_ESCAPE) { clear_edge_property_input(&edge_property_input); continue; }
                    if (sym == SDLK_BACKSPACE || sym == SDLK_DELETE) {
                        delete_last_edge_property_input_char(&edge_property_input);
                        continue;
                    }
                }

                // Handle global keyboard shortcuts
                if (sym == SDLK_ESCAPE) {
                    // Cancel all current operations
                    drawing_has_anchor = false; drawing_anchor_edge_id = -1;
                    moving_selection = false; selection_box.active = false; pan_with_left = false;
                    property_target_type = PROPERTY_TARGET_NONE;
                    property_target_line_index = SIZE_MAX; property_target_edge_id = -1;
                } else if (mode == MODE_EDITING && (sym == SDLK_BACKSPACE || sym == SDLK_DELETE)) {
                    // Delete selected lines
                    line_store_delete_selected_lines(&lines);
                    moving_selection = false; selection_box.active = false;
                    property_target_type = PROPERTY_TARGET_NONE;
                    property_target_line_index = SIZE_MAX; property_target_edge_id = -1;
                } else if (mode == MODE_EDITING && command_pressed && sym == SDLK_c) {
                    // Copy selected lines to clipboard
                    clipboard_has_data = copy_selected_lines_to_clipboard(&lines, &clipboard);
                } else if (mode == MODE_EDITING && command_pressed && sym == SDLK_v && clipboard_has_data) {
                    // Paste clipboard into store
                    const Point2f paste_offset = {28.0f / camera.zoom, 28.0f / camera.zoom};
                    if (paste_clipboard_into_store(&lines, &clipboard, paste_offset)) {
                        snap_selected_edges_to_existing(&lines, 10.0f / camera.zoom);
                        property_target_line_index = find_first_selected_line(&lines);
                        property_target_edge_id = -1;
                        property_target_type = (property_target_line_index != SIZE_MAX)
                            ? PROPERTY_TARGET_LINE : PROPERTY_TARGET_NONE;
                    }
                }
            // Handle text input for property fields
            } else if (event.type == SDL_TEXTINPUT) {
                if (line_property_input.field != LINE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_LINE &&
                    line_store_line_exists(&lines, property_target_line_index)) {
                    append_line_property_input_text(&line_property_input, event.text.text);
                }
                if (edge_property_input.field != EDGE_PROPERTY_INPUT_NONE &&
                    mode == MODE_EDITING &&
                    property_target_type == PROPERTY_TARGET_EDGE &&
                    line_store_edge_exists(&lines, property_target_edge_id) &&
                    lines.edges[property_target_edge_id].type == EDGE_TYPE_OUTLET) {
                    append_edge_property_input_text(&edge_property_input, event.text.text);
                }
            }
        }

        // UPDATE STATE
        if (mode == MODE_EDITING) {
            property_sidebar_layout = build_property_sidebar_layout(
                viewport_w, viewport_h, property_sidebar_width, property_target_type);
        }

        int mouse_x = 0, mouse_y = 0;
        SDL_GetMouseState(&mouse_x, &mouse_y);

        // Update camera zoom smoothly
        camera_update_zoom(&camera, mouse_x, mouse_y, dt, zoom_smoothness, min_zoom, max_zoom);
        // Update animation time for spectating mode flow visualization
        if (mode == MODE_SPECTATING)
            animation_time = fmodf(animation_time + dt, 600.0f);

        // Update drawing hover candidate
        drawing_hover_candidate.found = false;
        if (mode == MODE_DRAWING && !drawing_has_anchor &&
            !point_in_rect(mouse_x, mouse_y, &menu_rect)) {
            const Point2f mouse_world = {
                screen_to_world_x((float)mouse_x, &camera),
                screen_to_world_y((float)mouse_y, &camera)
            };
            drawing_hover_candidate = find_line_point_candidate(&lines, mouse_world, 16.0f / camera.zoom);
        }

        // Compute spectating mode positions if needed
        Point2f *spectating_edge_positions = NULL;
        if (mode == MODE_SPECTATING && lines.edge_count > 0) {
            spectating_edge_positions = (Point2f *)malloc(lines.edge_count * sizeof(Point2f));
            if (spectating_edge_positions) {
                compute_spectating_edge_positions(&lines, spectating_edge_positions);
                normalize_spectating_positions(&lines, spectating_edge_positions);
            }
        }

        // RENDER
        SDL_SetRenderDrawColor(renderer, 8, 8, 12, 255);
        SDL_RenderClear(renderer);

        // Render crosshair under cursor
        SDL_SetRenderDrawColor(renderer, 175, 230, 75, 255);
        render_dotted_crosshair(renderer, viewport_w, viewport_h, mouse_x, mouse_y);

        // Render canvas outline
        SDL_SetRenderDrawColor(renderer, 125, 180, 255, 255);
        render_canvas_outline(renderer, &camera);

        // Render lines in spectating mode or drawing mode
        if (mode == MODE_SPECTATING && spectating_edge_positions) {
            // Base pipe lines
            SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
            for (size_t i = 0; i < lines.line_count; i++) {
                if (!line_store_line_exists(&lines, i)) continue;
                const LineSegment *seg = &lines.lines[i];
                if (!line_store_edge_exists(&lines, seg->start_edge_id)) continue;
                if (!line_store_edge_exists(&lines, seg->end_edge_id))   continue;
                render_world_line(renderer, &camera,
                    spectating_edge_positions[seg->start_edge_id],
                    spectating_edge_positions[seg->end_edge_id]);
            }
            // Animated flow dots
            const float outlet_cap = flow_find_outlet_capacity(&lines);
            if (outlet_cap > 0.0f) {
                const float dot_len    = 6.0f;
                const float dot_period = 20.0f;
                SDL_SetRenderDrawColor(renderer, 80, 160, 255, 255);
                for (size_t i = 0; i < lines.line_count; i++) {
                    if (!line_store_line_exists(&lines, i)) continue;
                    const LineSegment *seg = &lines.lines[i];
                    if (!line_store_edge_exists(&lines, seg->start_edge_id)) continue;
                    if (!line_store_edge_exists(&lines, seg->end_edge_id))   continue;
                    const Point2f A = spectating_edge_positions[seg->start_edge_id];
                    const Point2f B = spectating_edge_positions[seg->end_edge_id];
                    const float ddx = B.x - A.x, ddy = B.y - A.y;
                    const float slen = sqrtf(ddx * ddx + ddy * ddy);
                    if (slen < 0.001f) continue;
                    const float ux = ddx / slen, uy = ddy / slen;
                    const float vel   = flow_velocity(outlet_cap, seg->diameter);
                    const float speed = fminf(fmaxf(vel * 10.0f, 0.5f), 800.0f);
                    const float phase = fmodf(animation_time * speed, dot_period);
                    for (float t = -phase; t < slen; t += dot_period) {
                        float t0 = t < 0.0f ? 0.0f : t;
                        float t1 = t + dot_len;
                        if (t1 < 0.0f || t0 >= slen) continue;
                        if (t1 > slen) t1 = slen;
                        const Point2f ps = {A.x + ux * t0, A.y + uy * t0};
                        const Point2f pe = {A.x + ux * t1, A.y + uy * t1};
                        render_world_line(renderer, &camera, ps, pe);
                    }
                }
            }
        } else {
            // Render all lines in drawing and editing modes
            for (size_t i = 0; i < lines.line_count; i++) {
                if (!line_store_line_exists(&lines, i)) continue;
                Point2f rs = {0.0f, 0.0f}, re = {0.0f, 0.0f};
                if (!get_line_points(&lines, i, &rs, &re)) continue;
                SDL_SetRenderDrawColor(renderer,
                    (mode == MODE_EDITING && lines.lines[i].selected) ? 255 : 255,
                    (mode == MODE_EDITING && lines.lines[i].selected) ? 255 : 255,
                    (mode == MODE_EDITING && lines.lines[i].selected) ?   0 : 255,
                    255);
                render_world_line(renderer, &camera, rs, re);
            }
        }
        free(spectating_edge_positions);

        // Render edges in editing mode
        if (mode == MODE_EDITING) {
            for (size_t i = 0; i < lines.edge_count; i++) {
                if (!line_store_edge_exists(&lines, (int)i)) continue;
                const Point2f edge_world = line_store_get_edge_position(&lines, (int)i);
                const int edge_x = (int)lroundf(world_to_screen_x(edge_world.x, &camera));
                const int edge_y = (int)lroundf(world_to_screen_y(edge_world.y, &camera));
                SDL_Color edge_color = edge_type_color(lines.edges[i].type);
                // Highlight selected edge
                if (property_target_type == PROPERTY_TARGET_EDGE && property_target_edge_id == (int)i) {
                    SDL_Rect er = {edge_x - 5, edge_y - 5, 10, 10};
                    SDL_SetRenderDrawColor(renderer, 255, 226, 156, 255);
                    SDL_RenderFillRect(renderer, &er);
                    SDL_SetRenderDrawColor(renderer, 36, 40, 50, 255);
                    SDL_RenderDrawRect(renderer, &er);
                } else {
                    SDL_Rect er = {edge_x - 3, edge_y - 3, 6, 6};
                    SDL_SetRenderDrawColor(renderer, edge_color.r, edge_color.g, edge_color.b, 255);
                    SDL_RenderFillRect(renderer, &er);
                }
            }
        }

        // Render drawing preview line and anchor in drawing mode
        if (mode == MODE_DRAWING && drawing_has_anchor &&
            line_store_edge_exists(&lines, drawing_anchor_edge_id)) {
            const Point2f anchor_world = line_store_get_edge_position(&lines, drawing_anchor_edge_id);
            SDL_SetRenderDrawColor(renderer, 255, 198, 98, 255);
            render_world_line(renderer, &camera, anchor_world, drawing_preview_world);
            const int ax = (int)lroundf(world_to_screen_x(anchor_world.x, &camera));
            const int ay = (int)lroundf(world_to_screen_y(anchor_world.y, &camera));
            SDL_Rect anchor_rect = {ax - 3, ay - 3, 6, 6};
            SDL_RenderFillRect(renderer, &anchor_rect);
        }
        // Render hover point indicator in drawing mode
        if (mode == MODE_DRAWING && !drawing_has_anchor && drawing_hover_candidate.found) {
            const int hx = (int)lroundf(world_to_screen_x(drawing_hover_candidate.point.x, &camera));
            const int hy = (int)lroundf(world_to_screen_y(drawing_hover_candidate.point.y, &camera));
            SDL_Rect hover_rect = {hx - 4, hy - 4, 8, 8};
            SDL_SetRenderDrawColor(renderer, 255, 72, 72, 255);
            SDL_RenderFillRect(renderer, &hover_rect);
        }

        // Render selection box in editing mode
        if (mode == MODE_EDITING && selection_box.active) {
            const SDL_Rect select_rect = rect_from_points(
                selection_box.start_x, selection_box.start_y,
                selection_box.current_x, selection_box.current_y);
            SDL_SetRenderDrawColor(renderer, 255, 204, 112, 255);
            SDL_RenderDrawRect(renderer, &select_rect);
        }

        // RENDER MENU AND SIDEBAR UI
        SDL_Rect menu_draw_rect = {menu_x, 0, menu_width, viewport_h};
        SDL_Rect draw_mode_btn  = {menu_draw_rect.x + button_margin_x, drag_handle_height + 12, menu_draw_rect.w - button_margin_x * 2, button_height};
        SDL_Rect edit_mode_btn  = {draw_mode_btn.x, draw_mode_btn.y + button_height + button_gap, draw_mode_btn.w, button_height};
        SDL_Rect spec_mode_btn  = {edit_mode_btn.x, edit_mode_btn.y + button_height + button_gap, edit_mode_btn.w, button_height};

        // Render menu background
        SDL_SetRenderDrawColor(renderer, 24, 26, 34, 255);
        SDL_RenderFillRect(renderer, &menu_draw_rect);

        // Render mode buttons
        SDL_SetRenderDrawColor(renderer, mode == MODE_DRAWING   ? 65 : 62, mode == MODE_DRAWING   ? 122 : 66, mode == MODE_DRAWING   ? 87 : 78, 255);
        SDL_RenderFillRect(renderer, &draw_mode_btn);
        SDL_SetRenderDrawColor(renderer, mode == MODE_EDITING   ? 65 : 62, mode == MODE_EDITING   ? 122 : 66, mode == MODE_EDITING   ? 87 : 78, 255);
        SDL_RenderFillRect(renderer, &edit_mode_btn);
        SDL_SetRenderDrawColor(renderer, mode == MODE_SPECTATING ? 65 : 62, mode == MODE_SPECTATING ? 122 : 66, mode == MODE_SPECTATING ? 87 : 78, 255);
        SDL_RenderFillRect(renderer, &spec_mode_btn);

        // Render mode button borders
        SDL_SetRenderDrawColor(renderer, 178, 184, 202, 255);
        SDL_RenderDrawRect(renderer, &draw_mode_btn);
        SDL_RenderDrawRect(renderer, &edit_mode_btn);
        SDL_RenderDrawRect(renderer, &spec_mode_btn);

        // Render mode button labels
        render_bitmap_text_centered(renderer, "1", &draw_mode_btn, 3, (SDL_Color){224, 230, 238, 255});
        render_bitmap_text_centered(renderer, "2", &edit_mode_btn, 3, (SDL_Color){224, 230, 238, 255});
        render_bitmap_text_centered(renderer, "3", &spec_mode_btn, 3, (SDL_Color){224, 230, 238, 255});

        // Render menu/sidebar separator line
        SDL_SetRenderDrawColor(renderer, 42, 46, 58, 255);
        SDL_RenderDrawLine(renderer, menu_draw_rect.x + menu_draw_rect.w, 0, menu_draw_rect.x + menu_draw_rect.w, viewport_h);

        // Render property sidebar in editing mode
        if (mode == MODE_EDITING) {
            // Render sidebar background
            SDL_SetRenderDrawColor(renderer, 24, 26, 34, 255);
            SDL_RenderFillRect(renderer, &property_sidebar_layout.rect);
            // Render sidebar/canvas separator line
            SDL_SetRenderDrawColor(renderer, 42, 46, 58, 255);
            SDL_RenderDrawLine(renderer, property_sidebar_layout.rect.x, 0, property_sidebar_layout.rect.x, viewport_h);

            // Render line property controls
            if (property_target_type == PROPERTY_TARGET_LINE &&
                line_store_line_exists(&lines, property_target_line_index)) {
                const float line_length = get_line_length_world(&lines, property_target_line_index);
                const float diameter = lines.lines[property_target_line_index].diameter;
                char line_length_text[32] = {0}, diameter_text[32] = {0};
                snprintf(line_length_text, sizeof(line_length_text), "%.1f", line_length);
                snprintf(diameter_text, sizeof(diameter_text), "%.1f", diameter);
                const bool editing_length = line_property_input.field == LINE_PROPERTY_INPUT_LENGTH;
                const bool editing_diameter = line_property_input.field == LINE_PROPERTY_INPUT_DIAMETER;
                const char *len_display  = editing_length   ? line_property_input.text : line_length_text;
                const char *diam_display = editing_diameter ? line_property_input.text : diameter_text;

                // Render control buttons
                SDL_SetRenderDrawColor(renderer, 62, 66, 78, 255);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_length_minus_rect);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_length_plus_rect);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_diameter_minus_rect);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_diameter_plus_rect);
                // Render value fields
                SDL_SetRenderDrawColor(renderer, editing_length   ? 45 : 31, editing_length   ? 56 : 35, editing_length   ? 73 : 46, 255);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_length_value_rect);
                SDL_SetRenderDrawColor(renderer, editing_diameter ? 45 : 31, editing_diameter ? 56 : 35, editing_diameter ? 73 : 46, 255);
                SDL_RenderFillRect(renderer, &property_sidebar_layout.line_diameter_value_rect);

                // Render borders
                SDL_SetRenderDrawColor(renderer, 178, 184, 202, 255);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_length_minus_rect);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_length_plus_rect);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_diameter_minus_rect);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_diameter_plus_rect);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_length_value_rect);
                SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_diameter_value_rect);
                if (editing_length) {
                    SDL_SetRenderDrawColor(renderer, 255, 226, 156, 255);
                    SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_length_value_rect);
                }
                if (editing_diameter) {
                    SDL_SetRenderDrawColor(renderer, 255, 226, 156, 255);
                    SDL_RenderDrawRect(renderer, &property_sidebar_layout.line_diameter_value_rect);
                }

                // Render labels and values
                const int label_scale = 2;
                const int label_height = 7 * label_scale;
                const int label_gap = 4;
                const int row_left  = property_sidebar_layout.line_length_minus_rect.x;
                const int row_right = property_sidebar_layout.line_length_plus_rect.x + property_sidebar_layout.line_length_plus_rect.w;
                const int row_width = row_right - row_left;
                SDL_Rect len_label_rect = {row_left, property_sidebar_layout.line_length_minus_rect.y   - (label_height + label_gap), row_width, label_height};
                SDL_Rect diam_label_rect = {row_left, property_sidebar_layout.line_diameter_minus_rect.y - (label_height + label_gap), row_width, label_height};
                render_bitmap_text_centered(renderer, "LENGTH",   &len_label_rect,  label_scale, (SDL_Color){178, 184, 202, 255});
                render_bitmap_text_centered(renderer, "DIAMETER", &diam_label_rect, label_scale, (SDL_Color){178, 184, 202, 255});
                render_bitmap_text_centered(renderer, len_display,  &property_sidebar_layout.line_length_value_rect,   2, (SDL_Color){224, 230, 238, 255});
                render_bitmap_text_centered(renderer, diam_display, &property_sidebar_layout.line_diameter_value_rect, 2, (SDL_Color){224, 230, 238, 255});

                // Render +/- symbols
                const int lmcx = property_sidebar_layout.line_length_minus_rect.x + property_sidebar_layout.line_length_minus_rect.w / 2;
                const int lmcy = property_sidebar_layout.line_length_minus_rect.y + property_sidebar_layout.line_length_minus_rect.h / 2;
                const int lpcx = property_sidebar_layout.line_length_plus_rect.x + property_sidebar_layout.line_length_plus_rect.w / 2;
                const int lpcy = property_sidebar_layout.line_length_plus_rect.y + property_sidebar_layout.line_length_plus_rect.h / 2;
                const int dmcx = property_sidebar_layout.line_diameter_minus_rect.x + property_sidebar_layout.line_diameter_minus_rect.w / 2;
                const int dmcy = property_sidebar_layout.line_diameter_minus_rect.y + property_sidebar_layout.line_diameter_minus_rect.h / 2;
                const int dpcx = property_sidebar_layout.line_diameter_plus_rect.x + property_sidebar_layout.line_diameter_plus_rect.w / 2;
                const int dpcy = property_sidebar_layout.line_diameter_plus_rect.y + property_sidebar_layout.line_diameter_plus_rect.h / 2;
                SDL_SetRenderDrawColor(renderer, 224, 230, 238, 255);
                SDL_RenderDrawLine(renderer, lmcx - 8, lmcy, lmcx + 8, lmcy);
                SDL_RenderDrawLine(renderer, dmcx - 8, dmcy, dmcx + 8, dmcy);
                SDL_RenderDrawLine(renderer, lpcx - 8, lpcy, lpcx + 8, lpcy);
                SDL_RenderDrawLine(renderer, lpcx, lpcy - 8, lpcx, lpcy + 8);
                SDL_RenderDrawLine(renderer, dpcx - 8, dpcy, dpcx + 8, dpcy);
                SDL_RenderDrawLine(renderer, dpcx, dpcy - 8, dpcx, dpcy + 8);

            } else if (property_target_type == PROPERTY_TARGET_EDGE &&
                       line_store_edge_exists(&lines, property_target_edge_id)) {
                // Render edge property controls
                const int heading_scale  = 2;
                const int heading_height = 7 * heading_scale;
                SDL_Rect edge_heading_rect = {
                    property_sidebar_layout.edge_type_button_rects[0].x,
                    property_sidebar_layout.edge_type_button_rects[0].y - (heading_height + 6),
                    property_sidebar_layout.edge_type_button_rects[0].w,
                    heading_height
                };
                render_bitmap_text_centered(renderer, "EDGE TYPE", &edge_heading_rect, heading_scale, (SDL_Color){178, 184, 202, 255});
                // Render edge type buttons
                for (int et = 0; et < EDGE_TYPE_COUNT; et++) {
                    const SDL_Rect btn  = property_sidebar_layout.edge_type_button_rects[et];
                    SDL_Color col  = edge_type_color((EdgeType)et);
                    const bool  sel  = lines.edges[property_target_edge_id].type == (EdgeType)et;
                    if (sel) {
                        SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
                        SDL_RenderFillRect(renderer, &btn);
                        SDL_SetRenderDrawColor(renderer, 36, 40, 50, 255);
                        SDL_RenderDrawRect(renderer, &btn);
                    } else {
                        SDL_SetRenderDrawColor(renderer, 62, 66, 78, 255);
                        SDL_RenderFillRect(renderer, &btn);
                        SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
                        SDL_RenderDrawRect(renderer, &btn);
                    }
                    SDL_Color text_color = sel ? (SDL_Color){24, 26, 34, 255} : (SDL_Color){224, 230, 238, 255};
                    render_bitmap_text_centered(renderer, edge_type_label((EdgeType)et), &btn, 2, text_color);
                }
                // Render capacity input (only for OUTLET type edges)
                if (lines.edges[property_target_edge_id].type == EDGE_TYPE_OUTLET) {
                    const int ls = 2;
                    const int lh= 7 * ls;
                    const SDL_Rect cap_lbl  = {
                        property_sidebar_layout.outlet_capacity_value_rect.x,
                        property_sidebar_layout.outlet_capacity_value_rect.y - (lh + 4),
                        property_sidebar_layout.outlet_capacity_value_rect.w, lh
                    };
                    const bool editing_cap = edge_property_input.field == EDGE_PROPERTY_INPUT_CAPACITY;
                    char cap_text[32];
                    snprintf(cap_text, sizeof(cap_text), "%.1f", lines.edges[property_target_edge_id].capacity);
                    const char *cap_display = editing_cap ? edge_property_input.text : cap_text;
                    render_bitmap_text_centered(renderer, "CAPACITY", &cap_lbl, ls, (SDL_Color){178, 184, 202, 255});
                    SDL_SetRenderDrawColor(renderer, editing_cap ? 45 : 31, editing_cap ? 56 : 35, editing_cap ? 73 : 46, 255);
                    SDL_RenderFillRect(renderer, &property_sidebar_layout.outlet_capacity_value_rect);
                    SDL_SetRenderDrawColor(renderer, editing_cap ? 255 : 178, editing_cap ? 226 : 184, editing_cap ? 156 : 202, 255);
                    SDL_RenderDrawRect(renderer, &property_sidebar_layout.outlet_capacity_value_rect);
                    render_bitmap_text_centered(renderer, cap_display, &property_sidebar_layout.outlet_capacity_value_rect, 2, (SDL_Color){224, 230, 238, 255});
                }
            }
        }

        SDL_RenderPresent(renderer);
    }

    // CLEANUP
    SDL_StopTextInput();
    line_store_destroy(&clipboard);
    line_store_destroy(&lines);
    if (crosshair_cursor) SDL_FreeCursor(crosshair_cursor);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
