#ifndef PARTS_H
#define PARTS_H
#include "screen.h"

/* Named printer parts: fans and sensors. backend/parts.py lists them. */

/* The page that lists parts beside a picture of where they are. */
void parts_view(void);
/* A picture with one failed part marked, or NULL if its place is not known. */
lv_obj_t *parts_picture(lv_obj_t *parent, const char *id, int x, int y, int size);
/* What the part is for and where it sits, valid until the next call. */
const char *parts_purpose(const char *id);
/* A place for a driver message that says a part has failed, or NULL. */
const cJSON *parts_of_message(const char *message);
bool parts_action(const char *action);

#endif
