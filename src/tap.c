/* Tells a tap from a drag, see tap.h. LVGL only drops a click when something
 * scrolled: on a page that fits, for a sideways drag and for the touch that stops
 * a moving list it reports one, however far the finger went. */
#include "tap.h"
#include "screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct {
    bool down, drag, crossed;
    lv_point_t start, now;
} touch;

/* Typing is fast and nothing scrolls below the keys, so a key counts until the
 * finger leaves it. Done and Set are normal buttons. */
static bool still_on_key(lv_obj_t *object) {
    if (!object || !app.overlay || !(app.keyboard_visible || app.number_open))
        return false;
    const char *action = lv_obj_get_user_data(object);
    return action &&
           ((!strncmp(action, "key", 3) && strcmp(action, "key_done")) ||
            (!strncmp(action, "number:", 7) && strcmp(action, "number:Set"))) &&
           lv_obj_hit_test(object, &touch.now);
}

/* A list below the finger that moves. One beside it does not matter: Stop must
 * work while a long message still rolls. */
static bool on_moving_list(lv_indev_t *input, lv_obj_t *object) {
    lv_obj_t *moving = lv_indev_get_scroll_obj(input);
    for (; object; object = lv_obj_get_parent(object))
        if (object == moving ||
            (lv_obj_has_flag(object, LV_OBJ_FLAG_SCROLLABLE) && lv_anim_get(object, NULL)))
            return true;
    return false;
}

void tap_sample(lv_indev_t *input, lv_point_t point, bool down) {
    bool begins = down && !touch.down;
    if (!down && !touch.down)
        return;
    touch.now = point;
    touch.down = down;
    if (begins) {
        touch.start = point;
        touch.drag = on_moving_list(input, lv_indev_search_obj(lv_scr_act(), &point));
        touch.crossed = false;
        return;
    }
    int x = abs(point.x - touch.start.x), y = abs(point.y - touch.start.y);
    touch.crossed |= y >= TAP_DISTANCE && y > x;
    if (touch.drag)
        return;
    lv_obj_t *object = input->proc.types.pointer.act_obj;
    if (!on_moving_list(input, object) &&
        (x * x + y * y < TAP_DISTANCE * TAP_DISTANCE || still_on_key(object)))
        return;
    touch.drag = true;
    if (object && !lv_obj_check_type(object, &lv_slider_class))
        lv_obj_clear_state(object, LV_STATE_PRESSED); /* It will not be chosen any more. */
}

void tap_reset(void) {
    memset(&touch, 0, sizeof(touch));
}

bool tap_accepted(const char *action) {
    if (touch.drag)
        return false;
    if (*app.tap_record) {
        FILE *file = fopen(app.tap_record, "a");
        if (file) {
            fprintf(file, "%s\n", action);
            fclose(file);
        }
    }
    return true;
}

bool tap_crossed(void) {
    return touch.crossed;
}
