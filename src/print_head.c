/* The shapes follow the K2 Plus and K2 Pro manuals (section 1.2), which show the
 * same head, and the photos in Creality's repair guides. */
#define LOOK_FIXED_COLORS
#include "print_head.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { OUTLINE = 0xe4e6ec, METAL = 0x4a4f5d, SHADE = 0x343946, DARK = 0x1c2130, RAIL = 0x8d92a0 };
enum { MARKED = 0xff8a00 };

static const double CLOSE_W = .61, HEAD_TOP = .1, HEAD_BOTTOM = .9; /* the close-up */
static const double SIDE_X = .66, SIDE_W = .34;                     /* the two small drawings */
static const double ABOVE_Y = .58, ABOVE_H = .2;

int print_head_width(int size) {
    return lround(CLOSE_W * size);
}

lv_point_t print_head_spot(int size, double across, double down) {
    return (lv_point_t){lround(across * CLOSE_W * size),
                        lround((HEAD_TOP + down * (HEAD_BOTTOM - HEAD_TOP)) * size)};
}

lv_point_t print_head_above(int size, const char *side, double across) {
    /* The front is at the bottom, nearest to the person looking. */
    double x = across, y = 1;
    if (!strcmp(side, "left")) {
        x = 0;
        y = across;
    } else if (!strcmp(side, "right")) {
        x = 1;
        y = 1 - across;
    } else if (!strcmp(side, "back")) {
        x = 1 - across;
        y = 0;
    }
    return (lv_point_t){lround((SIDE_X + SIDE_W * (.2 + .6 * x)) * size),
                        lround((ABOVE_Y + ABOVE_H * y) * size)};
}

typedef struct {
    double left, top, right, bottom;
    unsigned color;
} Block;

static lv_obj_t *block(lv_obj_t *picture, int size, Block shape, bool mirrored) {
    lv_point_t a = print_head_spot(size, mirrored ? 1 - shape.right : shape.left, shape.top);
    lv_point_t b = print_head_spot(size, mirrored ? 1 - shape.left : shape.right, shape.bottom);
    lv_obj_t *o = box(picture, a.x, a.y, b.x - a.x, b.y - a.y, false);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(o, 4, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(shape.color), 0);
    lv_obj_set_style_border_color(o, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_border_width(o, 2, 0);
    return o;
}

static void words(lv_obj_t *picture, const char *value, int x, int y, int width,
                  const lv_font_t *font, lv_text_align_t align, bool secondary) {
    lv_obj_set_style_text_align(text(picture, value, x, y, width, font, secondary), align, 0);
}

/* The cooling ribs show where the hotend is. */
static void ribs(lv_obj_t *parent) {
    lv_obj_update_layout(parent);
    for (int y = 5; y < lv_obj_get_height(parent) - 6; y += 7) {
        lv_obj_t *rib = box(parent, 3, y, lv_obj_get_width(parent) - 10, 2, false);
        lv_obj_clear_flag(rib, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(rib, 0, 0);
        lv_obj_set_style_border_width(rib, 0, 0);
        lv_obj_set_style_bg_color(rib, lv_color_hex(RAIL), 0);
    }
}

/* People first see the head with its cover on. */
static void cover_note(lv_obj_t *picture, int size, double left, double width, double top) {
    lv_point_t at = print_head_spot(size, left, top);
    if (width >= .5)
        at.y -= look_cover_lift; /* Larger letters there, right above the ribs. */
    words(picture, "Cover off", at.x, at.y, lround(width * CLOSE_W * size), &font_ui_13,
          LV_TEXT_ALIGN_CENTER, true);
}

static void from_the_side(lv_obj_t *picture, int size, bool mirrored) {
    /* As seen from the right, with the front of the printer to the left. */
    const Block shapes[] = {
        {.5, 0, .78, .1, SHADE},     /* cable holder */
        {.7, .5, .98, .88, METAL},   /* part cooling, at the back */
        {.3, .84, .9, .91, SHADE},   /* its air duct */
        {.42, .07, .98, .52, METAL}, /* motor housing */
        {.45, .56, .65, .74, DARK},  /* the beam, end on */
        {.06, .1, .42, .48, SHADE},  /* extruder */
        {.17, .74, .37, .93, METAL}, /* nozzle heater */
        {.24, .93, .3, 1, RAIL},     /* nozzle */
    };
    for (unsigned i = 0; i < sizeof(shapes) / sizeof(shapes[0]); i++)
        block(picture, size, shapes[i], mirrored);
    ribs(block(picture, size, (Block){.12, .5, .42, .74, SHADE}, mirrored));
    cover_note(picture, size, mirrored ? .58 : .06, .36, .14);
    lv_point_t beam = print_head_spot(size, mirrored ? .35 : .45, .61);
    words(picture, "Beam", beam.x, beam.y, lround(.2 * CLOSE_W * size), &font_ui_12,
          LV_TEXT_ALIGN_CENTER, true);
}

static void from_the_front(lv_obj_t *picture, int size) {
    const Block shapes[] = {
        {0, .55, 1, .69, DARK},                                  /* the beam, behind the head */
        {.2, .05, .8, .8, METAL},                                /* housing */
        {.4, 0, .46, .12, OUTLINE},                              /* filament tube */
        {.25, .1, .75, .47, SHADE},                              /* extruder */
        {.2, .8, .36, .93, SHADE},                               /* air ducts */
        {.68, .8, .84, .93, SHADE}, {.42, .73, .62, .93, METAL}, /* nozzle heater */
        {.49, .93, .55, 1, RAIL},                                /* nozzle */
    };
    for (unsigned i = 0; i < sizeof(shapes) / sizeof(shapes[0]); i++)
        block(picture, size, shapes[i], false);
    ribs(block(picture, size, (Block){.36, .5, .68, .73, SHADE}, false));
    cover_note(picture, size, .25, .5, .412);
}

static void from_the_back(lv_obj_t *picture, int size) {
    const Block shapes[] = {
        {0, .55, 1, .69, DARK},   /* the beam, on the far side */
        {.36, 0, .66, .1, SHADE}, /* cable holder */
        {.2, .07, .8, .5, METAL}, /* electronics cover */
        {.2, .5, .8, .92, SHADE}, /* part cooling */
    };
    for (unsigned i = 0; i < sizeof(shapes) / sizeof(shapes[0]); i++)
        block(picture, size, shapes[i], false);
}

static void small_drawings(lv_obj_t *picture, int size) {
    int x = lround(SIDE_X * size), width = lround(SIDE_W * size);
    char path[1400];
    snprintf(path, sizeof(path), "%s/status-printer-base.png", app.assets);
    ui_image_fit(picture, path, x, 0, width, width);
    /* The head in that image. */
    lv_obj_t *ring = box(picture, x + lround(.35 * width), lround(.09 * width), lround(.3 * width),
                         lround(.33 * width), false);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(ring, 0, 0);
    lv_obj_set_style_border_color(ring, lv_color_hex(MARKED), 0);
    lv_obj_set_style_border_width(ring, 3, 0);
    words(picture, "Print head", x, lround(.35 * size), width, &font_ui_14, LV_TEXT_ALIGN_CENTER,
          false);

    words(picture, "From above", x, lround(.47 * size), width, &font_ui_14, LV_TEXT_ALIGN_CENTER,
          true);
    lv_point_t back_left = print_head_above(size, "back", 1),
               front_right = print_head_above(size, "front", 1);
    lv_obj_t *head = box(picture, back_left.x, back_left.y, front_right.x - back_left.x,
                         front_right.y - back_left.y, false);
    lv_obj_clear_flag(head, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(head, 6, 0);
    lv_obj_set_style_bg_color(head, lv_color_hex(METAL), 0);
    lv_obj_set_style_border_color(head, lv_color_hex(OUTLINE), 0);
    lv_obj_set_style_border_width(head, 2, 0);
    words(picture, "FRONT", x, front_right.y + 9, width, &font_ui_13, LV_TEXT_ALIGN_CENTER, false);
}

lv_obj_t *print_head_view(lv_obj_t *parent, int x, int y, int size, const char *side) {
    lv_obj_t *picture = lv_obj_create(parent);
    lv_obj_remove_style_all(picture);
    lv_obj_set_pos(picture, x, y);
    lv_obj_set_size(picture, size, size);
    lv_obj_clear_flag(picture, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    bool left = !strcmp(side, "left"), right = !strcmp(side, "right"), back = !strcmp(side, "back");
    char title[40];
    snprintf(title, sizeof(title), "Seen from the %s", side);
    int width = print_head_width(size), bottom = lround(.925 * size);
    words(picture, title, 0, 0, width, &font_ui_17, LV_TEXT_ALIGN_CENTER, false);
    if (left || right)
        from_the_side(picture, size, left);
    else if (back)
        from_the_back(picture, size);
    else
        from_the_front(picture, size);
    /* Left and right are the printer's, so they swap when looking from the back. */
    words(picture,
          right  ? "FRONT"
          : left ? "BACK"
          : back ? "RIGHT"
                 : "LEFT",
          0, bottom, width / 2, &font_ui_14, LV_TEXT_ALIGN_LEFT, false);
    words(picture,
          right  ? "BACK"
          : left ? "FRONT"
          : back ? "LEFT"
                 : "RIGHT",
          width / 2, bottom, width / 2, &font_ui_14, LV_TEXT_ALIGN_RIGHT, false);
    small_drawings(picture, size);
    return picture;
}
