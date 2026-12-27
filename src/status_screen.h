#ifndef STATUS_SCREEN_H
#define STATUS_SCREEN_H
#include "brush_picture.h"
#include "cJSON.h"
#include "presentation_policy.h"
#include <stdbool.h>

typedef struct StatusScreen {
    const char *title;
    const char *detail;
    bool align_title_to_printer;
    const cJSON *place; /* Draw this instead of the plain printer. */
    BrushPicture brush; /* Draw this instead of the plain printer. */
    bool live_line;     /* Leave room for a changing value under the title. */
    const char *overlay;
    const char *toolhead_overlay;
    int overlay_x, overlay_y, overlay_width, overlay_height;
    const char *primary_label, *primary_action;
    const char *secondary_label, *secondary_action;
    const char *tertiary_label, *tertiary_action;
    bool no_main_button; /* None of the buttons is what solves the problem. */
} StatusScreen;

void status_screen_progress(const char *title, const PresentationPolicy *policy);
void status_screen_render(const StatusScreen *screen);

#endif
