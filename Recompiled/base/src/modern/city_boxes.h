#pragma once

// Draws the simplified city (thousands of plain boxes in place of distant buildings) in a few large draws.
extern void city_boxes_patch();

// Boxes collected since the last call, for the measurements
extern int city_boxes_count();
