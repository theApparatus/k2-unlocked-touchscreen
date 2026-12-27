#ifndef PRINT_HEAD_H
#define PRINT_HEAD_H
#include "screen.h"

/* A close-up of the print head with its front cover off, drawn from the side a
 * part is on: "left", "right", "back" or "front", as named when standing at the
 * front of the printer. Beside it are the whole printer and the head from above,
 * so it stays clear where the close-up is and which way it looks. */
lv_obj_t *print_head_view(lv_obj_t *parent, int x, int y, int size, const char *side);
/* Where a spot falls in the close-up. Across and down go from 0 to 1 as drawn. */
lv_point_t print_head_spot(int size, double across, double down);
/* The same spot in the small drawing from above. */
lv_point_t print_head_above(int size, const char *side, double across);
/* The width of the close-up itself, for labels. */
int print_head_width(int size);

#endif
