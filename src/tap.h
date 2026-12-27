#ifndef TAP_H
#define TAP_H
#include "lvgl.h"
#include <stdbool.h>

/* One rule for everything that can be tapped: a finger that moved this far was
 * scrolling, not tapping. 14 pixels are 1.6 mm on this screen. A fingertip that
 * rolls while it taps stays below that, and phones use about 1.3 to 1.6 mm.
 * Lists start to scroll at the same distance, so a wobbly tap moves nothing. */
enum { TAP_DISTANCE = 14 };

/* Every touch sample, before LVGL sees it. */
void tap_sample(lv_indev_t *input, lv_point_t point, bool down);
void tap_reset(void);
/* True when the touch that ends now was a tap. For click and release events. */
bool tap_accepted(const char *action);
/* A finger that went up or down over a slider did not mean to move it. That
 * stays so until it lifts, also when it comes back or turns sideways. */
bool tap_crossed(void);
#endif
