#ifndef BRUSH_PICTURE_H
#define BRUSH_PICTURE_H
#include "screen.h"

/* The print head from the front with its cover off, for cleaning the nozzle by
 * hand. BRUSH_STROKES plays a short loop until the picture is deleted. */
typedef enum { BRUSH_NONE, BRUSH_HEATING, BRUSH_STROKES, BRUSH_HANDS_CLEAR } BrushPicture;

lv_obj_t *brush_picture(lv_obj_t *parent, int x, int y, int size, BrushPicture kind);

#endif
