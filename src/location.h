#ifndef LOCATION_H
#define LOCATION_H
#include "screen.h"

/* "Show me where": a picture of a place in the printer.
 *
 * A place is JSON. Every field is optional:
 *   where      words to show beside the picture
 *   position   [x, y, z] in mm, null where unknown
 *   direction  [x, y, z] the head (or bed, for z) was moving
 *   zone       "cutter" or "chute": also draw and name that part
 *   axes       what stopped: ["x"] or ["y"] for the print head, ["z"] for the
 *              bed, which is shown from the front. Omit for a spot on the bed.
 *   radius     mm around the position to mark
 *   part       instead of all the above but "where": a part listed in
 *              backend/parts.py, by id
 *
 * Any button can open the full view with the action "show_where:" + JSON. */

/* Draw a place, or return NULL if there is nothing honest to draw. With
 * enlarges, a tap on the picture opens the full view. */
lv_obj_t *location_picture(lv_obj_t *parent, const cJSON *place, int x, int y, int width,
                           int height, bool enlarges);
/* The place belonging to a printer message, or NULL. */
const cJSON *location_of_message(const char *message);
/* Whether a message is the driver's latest motor fault, drawable or not. */
bool location_is_motor_fault(const char *message);
/* The message without the coordinates and direction the picture already shows.
 * The full view keeps them. The caller frees the result. */
char *location_short_message(const char *message);
/* A button that opens the full view, or NULL if there is nothing to draw. */
lv_obj_t *location_button(lv_obj_t *parent, const char *caption, const cJSON *place, int x, int y,
                          int width, int height);
/* Name a point on the bed as seen from the front, such as "front left". */
const char *location_name(double x, double y);
bool location_action(const char *action);

/* The printer from the front with its walls in view, and where a spot from
 * backend/parts.py falls in a picture of that size. */
lv_obj_t *location_inside(lv_obj_t *parent, int x, int y, int size);
bool location_spot(const cJSON *spot, int size, lv_point_t *point);

#endif
