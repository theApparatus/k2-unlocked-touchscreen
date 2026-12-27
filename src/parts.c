/* Where the printer's fans and sensors are and what they are doing.
 *
 * The backend supplies the parts and their states; nothing here is specific to
 * one part. Every state has its own words and icon, never only a colour. */
#define LOOK_FIXED_COLORS
#include "parts.h"
#include "location.h"
#include "print_head.h"
#include <stdio.h>
#include <string.h>

enum { MARKED = 0xff8a00, FAILED = 0xff5c5c, BRIGHT = 0xf0f3f7, DIM = 0x7d8794 };
enum { MARKER = 30, CLOSE_MARKER = 44, ICON = 24, ROW = 52 };

static char selected[32], group[16] = "fans";

static const cJSON *find(const char *id) {
    cJSON *part;
    cJSON_ArrayForEach(part, J("parts")) if (!strcmp(jstr(part, "id", ""), id)) return part;
    return NULL;
}

static const cJSON *state_of(const char *id) {
    return cJSON_GetObjectItemCaseSensitive(J("part_states"), id);
}

/* A few steps a second look like turning and redraw far less than every frame. */
static void turn(void *image, int32_t angle) {
    lv_img_set_angle(image, angle / 300 * 300);
}

static void state_icon(lv_obj_t *parent, const cJSON *part, const cJSON *state, int x, int y) {
    const char *name = jstr(state, "state", "unknown");
    bool failed = !strcmp(name, "failed"), on = !strcmp(name, "on");
    const char *kind = jstr(part, "kind", "fan");
    const char *image_name = failed                         ? "warning"
                             : !strcmp(kind, "temperature") ? "thermometer"
                             : !strcmp(kind, "filament")    ? "disc-3"
                                                            : "fan";
    bool live = on || !strcmp(name, "reading");
    icon(parent, image_name, x, y, ICON, lv_color_hex(failed ? FAILED : live ? BRIGHT : DIM));
    /* Do not show a fan turning when its own sensor does not. */
    if (!on || (jbool(part, "measured", false) && !jbool(state, "turning", false)))
        return;
    lv_obj_t *image = lv_obj_get_child(parent, -1);
    lv_anim_t spin;
    lv_anim_init(&spin);
    lv_anim_set_var(&spin, image);
    lv_anim_set_exec_cb(&spin, turn);
    lv_anim_set_values(&spin, 0, 3600);
    lv_anim_set_time(&spin, 1500);
    lv_anim_set_repeat_count(&spin, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&spin);
}

/* One marker. The chosen part gets a thick coloured ring. */
static void marker(lv_obj_t *picture, lv_point_t at, int across, const cJSON *part,
                   const cJSON *state, bool chosen) {
    lv_obj_t *plate = box(picture, at.x - across / 2, at.y - across / 2, across, across, false);
    lv_obj_clear_flag(plate, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(plate, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(plate, chosen ? 3 : 1, 0);
    lv_obj_set_style_border_color(plate, lv_color_hex(chosen ? MARKED : DIM), 0);
    int inset = (across - ICON) / 2 - (chosen ? 3 : 1);
    state_icon(plate, part, state, inset, inset);
    if (!chosen)
        lv_obj_set_style_opa(plate, LV_OPA_70, 0);
}

/* Below the marker, or above it near the bottom of the picture. */
static void name_tag(lv_obj_t *picture, const char *name, lv_point_t at, int across, int width) {
    if (look_on()) /* The list beside the drawing says it. */
        return;
    lv_point_t size;
    lv_txt_get_size(&size, name, &font_ui_15, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int w = size.x + 14, h = size.y + 6;
    bool low = at.y > lv_obj_get_style_height(picture, 0) * 7 / 10;
    int y = at.y + (low ? -across / 2 - h - 3 : across / 2 + 3);
    lv_obj_t *tag = box(picture, LV_CLAMP(0, at.x - w / 2, width - w), y, w, h, false);
    lv_obj_clear_flag(tag, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(tag, 6, 0);
    lv_obj_set_style_bg_color(tag, lv_color_hex(0x07090c), 0);
    lv_obj_set_style_border_color(tag, lv_color_hex(MARKED), 0);
    text(tag, name, 6, 2, size.x + 2, &font_ui_15, false);
}

static bool on_head(const cJSON *part) {
    return !strcmp(jstr(part, "spots.0.0", ""), "head");
}

static bool together(const cJSON *a, const cJSON *b) {
    return !strcmp(jstr(a, "group", ""), jstr(b, "group", ""));
}

/* The head, from the side where the chosen part is. Parts on its other sides
 * only show in the small drawing from above. */
static lv_obj_t *draw_head(lv_obj_t *parent, const cJSON *chosen, const cJSON *state, int x, int y,
                           int size) {
    const char *side = jstr(chosen, "spots.0.1", "");
    lv_obj_t *picture = print_head_view(parent, x, y, size, side);
    const cJSON *part;
    for (int top = 0; top < 2; top++) {
        cJSON_ArrayForEach(part, J("parts")) {
            if (!on_head(part) || !together(part, chosen) || (part == chosen) != top)
                continue;
            const char *its_side = jstr(part, "spots.0.1", "");
            double across = jnum(part, "spots.0.2", 0), down = jnum(part, "spots.0.3", 0);
            lv_point_t dot = print_head_above(size, its_side, across);
            int width = top ? 20 : 14;
            lv_obj_t *o = box(picture, dot.x - width / 2, dot.y - width / 2, width, width, false);
            lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_border_width(o, 2, 0);
            lv_obj_set_style_border_color(o, lv_color_hex(top ? BRIGHT : 0x07090c), 0);
            lv_obj_set_style_bg_color(o, lv_color_hex(top ? MARKED : DIM), 0);
            if (strcmp(side, its_side))
                continue;
            lv_point_t at = print_head_spot(size, across, down);
            marker(picture, at, CLOSE_MARKER, part, top ? state : state_of(jstr(part, "id", "")),
                   top);
            if (top)
                name_tag(picture, jstr(part, "name", ""), at, CLOSE_MARKER, print_head_width(size));
        }
    }
    return picture;
}

/* Things people can see, to find a part by. */
static lv_obj_t *draw_landmarks(lv_obj_t *parent, int x, int y, int size) {
    lv_obj_t *picture = location_inside(parent, x, y, size);
    const cJSON *part;
    cJSON_ArrayForEach(part, J("parts")) {
        lv_point_t a, b;
        if (strcmp(jstr(part, "kind", ""), "landmark") ||
            !location_spot(jget(part, "spots.0"), size, &a) ||
            !location_spot(jget(part, "spots.1"), size, &b))
            continue;
        lv_obj_t *shape = box(picture, a.x, a.y, b.x - a.x, b.y - a.y, false);
        lv_obj_clear_flag(shape, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(shape, 3, 0);
        lv_obj_set_style_bg_color(shape, lv_color_hex(0x343946), 0);
        lv_obj_set_style_border_color(shape, lv_color_hex(0xe4e6ec), 0);
        lv_obj_set_style_border_width(shape, 2, 0);
        lv_obj_t *name = text(picture, jstr(part, "name", ""), (a.x + b.x) / 2 - 30,
                              a.y - (look_on() ? 23 : 17), 60, &font_ui_13, false);
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    }
    return picture;
}

/* The whole printer. The chosen part goes on top, so nothing can cover it. */
static lv_obj_t *draw_printer(lv_obj_t *parent, const cJSON *chosen, const cJSON *state, int x,
                              int y, int size, bool others) {
    lv_obj_t *picture = draw_landmarks(parent, x, y, size);
    const cJSON *part, *spot;
    lv_point_t at;
    bool head = false;
    cJSON_ArrayForEach(part, J("parts")) {
        if (!others || part == chosen || !together(part, chosen) || (on_head(part) && head))
            continue;
        head |= on_head(part); /* These share one marker here. */
        cJSON_ArrayForEach(spot, jget(part, "spots")) if (location_spot(spot, size, &at))
            marker(picture, at, MARKER, part, state_of(jstr(part, "id", "")), false);
    }
    int count = 0, middle = 0, below = 0;
    cJSON_ArrayForEach(spot, jget(chosen, "spots")) {
        if (!location_spot(spot, size, &at))
            continue;
        marker(picture, at, MARKER, chosen, state, true);
        middle += at.x;
        below = LV_MAX(below, at.y);
        count++;
    }
    if (count)
        name_tag(picture, jstr(chosen, "name", ""), (lv_point_t){middle / count, below}, MARKER,
                 size);
    return picture;
}

static lv_obj_t *draw_unknown(lv_obj_t *parent, int x, int y, int size) {
    lv_obj_t *picture = draw_landmarks(parent, x, y, size);
    lv_obj_t *cover = box(picture, 0, 0, size, size, false);
    lv_obj_clear_flag(cover, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(cover, 0, 0);
    lv_obj_set_style_bg_color(cover, lv_color_hex(0x07090c), 0);
    lv_obj_set_style_bg_opa(cover, LV_OPA_60, 0);
    lv_obj_t *note = box(cover, 20, size / 2 - 44, size - 40, 88, false);
    lv_obj_clear_flag(note, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_color(note, lv_color_hex(BRIGHT), 0);
    lv_obj_set_style_border_width(note, 2, 0);
    lv_obj_t *words = text(note, "Location not\nknown yet", 0, 16, size - 44, &font_ui_24, false);
    lv_obj_set_style_text_align(words, LV_TEXT_ALIGN_CENTER, 0);
    return picture;
}

lv_obj_t *parts_picture(lv_obj_t *parent, const char *id, int x, int y, int size) {
    const cJSON *part = find(id);
    if (!cJSON_GetArraySize(jget(part, "spots")))
        return NULL;
    cJSON *failed = cJSON_CreateObject();
    cJSON_AddStringToObject(failed, "state", "failed");
    lv_obj_t *picture = on_head(part) ? draw_head(parent, part, failed, x, y, size)
                                      : draw_printer(parent, part, failed, x, y, size, false);
    cJSON_Delete(failed);
    return picture;
}

const char *parts_purpose(const char *id) {
    static char words[300];
    const cJSON *part = find(id);
    const char *where = jstr(part, "where", "");
    snprintf(words, sizeof(words), "%s\n%s", jstr(part, "does", ""),
             *where ? where : "Nobody has confirmed where it is yet.");
    return words;
}

const cJSON *parts_of_message(const char *message) {
    static cJSON *place;
    cJSON *part, *alert;
    cJSON_ArrayForEach(part, J("parts")) {
        cJSON_ArrayForEach(alert, jget(part, "alerts")) {
            if (!cJSON_IsString(alert) || !strstr(message, alert->valuestring))
                continue;
            char words[100];
            snprintf(words, sizeof(words), "%s has failed", jstr(part, "name", ""));
            cJSON_Delete(place);
            place = cJSON_CreateObject();
            cJSON_AddStringToObject(place, "part", jstr(part, "id", ""));
            cJSON_AddStringToObject(place, "where", words);
            return cJSON_GetArraySize(jget(part, "spots")) ? place : NULL;
        }
    }
    return NULL;
}

static void row_words(const cJSON *part, const cJSON *state, char *words, size_t size,
                      const char **note) {
    const char *name = jstr(state, "state", "unknown");
    *note = NULL;
    if (!strcmp(name, "failed")) {
        snprintf(words, size, "Failed");
        *note = "Told to run, not turning";
    } else if (!strcmp(name, "on")) {
        snprintf(words, size, "On, %d%%", (int)jnum(state, "percent", 0));
        *note = !jbool(part, "measured", false)  ? "Speed not measured"
                : jbool(state, "turning", false) ? "Turning"
                                                 : "No speed reading yet";
    } else if (!strcmp(name, "reading"))
        snprintf(words, size, "%s", jstr(state, "words", ""));
    else
        snprintf(words, size, "%s", !strcmp(name, "off") ? "Off" : "Not known");
}

static bool in_group(const cJSON *part) {
    return !strcmp(jstr(part, "group", ""), group);
}

/* One group at a time keeps the picture readable. */
static void group_tabs(void) {
    const char *ids[] = {"fans", "sensors"}, *captions[] = {"Fans", "Sensors"};
    for (int i = 0; i < 2; i++) {
        char action[32];
        snprintf(action, sizeof(action), "parts:%s", ids[i]);
        button_fixed(app.content, captions[i], 312 + i * 184, 15, 174, 56, action,
                     !strcmp(group, ids[i]));
    }
}

#include "look/parts_page.h"
void parts_view(void) {
    cJSON *parts = J("parts"), *part;
    if (!cJSON_GetArraySize(parts)) {
        center_message("No parts to show", "The printer has not reported its parts yet.", "Back",
                       "back");
        return;
    }
    if (!look_on())
        group_tabs();
    if (!in_group(find(selected))) {
        const cJSON *first = NULL;
        cJSON_ArrayForEach(part, parts) {
            bool failed = !strcmp(jstr(state_of(jstr(part, "id", "")), "state", ""), "failed");
            if (!in_group(part) || (first && !failed))
                continue;
            first = part;
            if (failed)
                break;
        }
        snprintf(selected, sizeof(selected), "%s", jstr(first, "id", ""));
    }
    if (look_parts())
        return;
    const int size = 296;
    const cJSON *chosen = find(selected), *chosen_state = state_of(selected);
    if (!cJSON_GetArraySize(jget(chosen, "spots")))
        draw_unknown(app.content, 0, 84, size);
    else if (on_head(chosen))
        draw_head(app.content, chosen, chosen_state, 0, 84, size);
    else
        draw_printer(app.content, chosen, chosen_state, 0, 84, size, true);
    text(app.content, parts_purpose(selected), 4, 388, 292, &font_ui_15, false);

    int y = 0;
    lv_obj_t *list = scroll_area(84, 468);
    lv_obj_set_pos(list, 312, 84);
    lv_obj_set_size(list, 362, 384);
    cJSON_ArrayForEach(part, parts) {
        if (!in_group(part))
            continue;
        const char *id = jstr(part, "id", ""), *note;
        const cJSON *state = state_of(id);
        char action[48], words[40];
        snprintf(action, sizeof(action), "part:%s", id);
        lv_obj_t *row = button_fixed(list, "", 0, y, 354, ROW, action, !strcmp(id, selected));
        lv_obj_set_pos(row, 0, y); /* Rows are close together: undo the minimum button height. */
        lv_obj_set_height(row, ROW);
        state_icon(row, part, state, 12, (ROW - ICON) / 2);
        row_words(part, state, words, sizeof(words), &note);
        text(row, jstr(part, "name", ""), 48, 16, 160, &font_ui_17, false);
        lv_obj_t *label = text(row, words, 196, note ? 7 : 16, 150, &font_ui_17, false);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
        if (note) {
            label = text(row, note, 186, 29, 160, &font_ui_13, true);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
        }
        y += ROW + 3;
    }
}

bool parts_action(const char *action) {
    if (!strncmp(action, "parts:", 6)) {
        snprintf(group, sizeof(group), "%s", action + 6);
        app.dirty = true;
        if (strcmp(app.route, "parts"))
            ui_route("parts", false);
        return true;
    }
    if (strncmp(action, "part:", 5))
        return false;
    snprintf(selected, sizeof(selected), "%s", action + 5);
    app.dirty = true;
    return true;
}
