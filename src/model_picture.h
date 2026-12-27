#ifndef MODEL_PICTURE_H
#define MODEL_PICTURE_H
#include "screen.h"

/* The sliced model, from the slicer's thumbnail. The whole look is here, so a
 * new layout only edits these lines. */
typedef struct {
    int left, top, width, height;
    unsigned tint;
    int darkest;     /* Brightness of the darkest surface, as a percentage of the tint. */
    bool own_colors; /* Keep the file's colors unless they are too dark to see. */
} ModelLook;
#ifndef MODEL_TINT
#define MODEL_TINT 0xe8edf4
#endif
#ifndef MODEL_HOME
#define MODEL_HOME ((ModelLook){12, 27, 446, 212, MODEL_TINT, 50, false})
#endif
#ifndef MODEL_FILE
#define MODEL_FILE ((ModelLook){12, 31, 328, 337, MODEL_TINT, 50, true})
#endif

/* Centers the model in its box without stretching it. Returns NULL without a
 * readable thumbnail; the caller then draws its own placeholder. Coloring and
 * scaling run once per thumbnail and look, and later calls reuse the result. */
lv_obj_t *model_picture(lv_obj_t *parent, const char *thumbnail, ModelLook look);

/* Frees the kept pictures that no object shows. */
void model_picture_release(void);

#endif
