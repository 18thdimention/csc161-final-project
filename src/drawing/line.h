#pragma once

#include "datatype.h"

// Things here are used for editing and drawing

// represents a candidate point on a line for snapping
typedef struct LinePointCandidate {
    bool found;
    size_t line_index;
    Point2f point;
    float distance;
} LinePointCandidate;

// initializes a line store with the given line and edge capacities
bool line_store_init(LineStore *store, size_t initial_line_capacity, size_t initial_edge_capacity);
// frees the memory used by the line store
void line_store_destroy(LineStore *store);

// adds an edge to the line store at the given position
int line_store_add_edge(LineStore *store, Point2f position);
// inserts an edge at the given index in the line store
int line_store_insert_edge(LineStore *store, size_t insert_index, Point2f position);
// returns whether the edge with the given id exists in the line store
bool line_store_edge_exists(const LineStore *store, int edge_id);
// returns the position of the edge with the given id
Point2f line_store_get_edge_position(const LineStore *store, int edge_id);
// sets the position of the edge with the given id
void line_store_set_edge_position(LineStore *store, int edge_id, Point2f position);
// returns the nearest edge to the given point, within the given max distance, ignoring the given edge id
int line_store_find_nearest_edge(const LineStore *store, Point2f point, float max_distance, int ignore_edge_id);
// merges the edge with the given id into the edge with the given id
void line_store_merge_edges(LineStore *store, int from_edge_id, int into_edge_id);

// adds a line to the line store, connecting the given edge ids
bool line_store_add_line(LineStore *store, int start_edge_id, int end_edge_id);
// inserts a line at the given index, connecting the given edge ids
bool line_store_insert_line(LineStore *store, size_t insert_index, int start_edge_id, int end_edge_id);
// splits the line at the given index, inserting a new edge at the given point
int line_store_split_line(LineStore *store, size_t line_index, Point2f split_point, float endpoint_epsilon);
// deletes the selected lines from the line store
void line_store_delete_selected_lines(LineStore *store);
// returns true if the line at the given index exists
bool line_store_line_exists(const LineStore *store, size_t line_index);

// clears the selection of the line store
void line_store_clear_selection(LineStore *store);
// sets the selected state of the line at the given index
void line_store_set_line_selected(LineStore *store, size_t line_index, bool selected);
// returns the number of selected lines in the line store
size_t line_store_selected_count(const LineStore *store);

// snaps the raw end point to the nearest isometric axis
Point2f snap_to_isometric_axis(Point2f start, Point2f raw_end);

// returns the start and end points of the line at the given index
bool get_line_points(const LineStore *store, size_t line_index, Point2f *start, Point2f *end);
// returns the closest point on the segment to the given point
Point2f closest_point_on_segment(Point2f point, Point2f start, Point2f end, float *out_t);
// returns the distance from the given point to the segment
float point_to_segment_distance(Point2f point, Point2f start, Point2f end);
// returns the index of the line at the given world point, or -1 if no line is found
size_t find_line_at_world_point(const LineStore *store, Point2f world_point, float threshold_world);
// returns a candidate point on the line at the given world point, or a point off the line if no candidate is found
LinePointCandidate find_line_point_candidate(const LineStore *store, Point2f world_point, float threshold_world);
// applies gravitation to the given point, pushing it towards the target point
Point2f apply_gravitation_to_point(Point2f raw_point, Point2f target_point, float distance, float radius);

// applies a selection box to the lines in the store, either adding or subtracting from the selection
void apply_selection_box_to_lines(LineStore *store, float left, float right, float top, float bottom, bool additive);
// translates the selected edges in the store by the given delta in world space
void translate_selected_edges(LineStore *store, Point2f delta_world);
// snaps the selected edges in the store to the nearest existing edge within the given distance
void snap_selected_edges_to_existing(LineStore *store, float snap_distance_world);
// finds the index of the first selected line in the store
size_t find_first_selected_line(const LineStore *store);
// returns the length of the line at the given index in world space
float get_line_length_world(const LineStore *store, size_t line_index);
// sets the length of the line at the given index to the target length in world space
bool set_line_length_world(LineStore *store, size_t line_index, float target_length);
// computes the positions of the spectating edges in the store
void compute_spectating_edge_positions(const LineStore *store, Point2f *edge_positions);
// copies the selected lines from the source store to the clipboard store
bool copy_selected_lines_to_clipboard(const LineStore *source, LineStore *clipboard);
// pastes the clipboard store into the target store at the given world offset
bool paste_clipboard_into_store(LineStore *store, const LineStore *clipboard, Point2f world_offset);
