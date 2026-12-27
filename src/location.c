/* "Show me where": draw a place in the printer as seen standing at its front.
 *
 * Positions use the view into the open printer, in the style of the status
 * artwork but looking further down, so that front and back are easy to tell
 * apart. Bed height uses the status artwork itself. Limits and landmarks come
 * from the printer's settings. */
#define LOOK_FIXED_COLORS
#include "location.h"
#include "parts.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ACTION "show_where:"

enum {
    ORANGE = 0xff8a00,
    OUTLINE = 0xe4e6ec,
    METAL = 0x4a4f5d,
    SHADE = 0x343946,
    CAVITY = 0x10162a,
    FLOOR = 0x1c2130,
    RAIL = 0x8d92a0,
    GLOW = 0x7a4a18
};

typedef struct {
    double x, y;
} Point;

typedef struct {
    bool known, head, bed, cutter, chute;
    double x, y, dx, dy, dz, radius;
} Place;

/* The bed as a trapezoid: front and back edges in fractions of the picture. */
typedef struct {
    double left, right, front, back; /* mm */
    lv_area_t area;
    double size, front_width, back_width, front_y, back_y;
} View;

static void look_down(View *view) {
    view->front_width = .73;
    view->back_width = .54;
    view->front_y = .78;
    view->back_y = .36;
}

/* From lower down the walls are easier to see, and the bed is not. */
static void look_ahead(View *view) {
    *view = (View){
        .right = 1, .back = 1, .front_width = .74, .back_width = .58, .front_y = .8, .back_y = .7};
}

static bool number(const cJSON *place, const char *path, double *value) {
    const cJSON *item = jget(place, path);
    if (!cJSON_IsNumber(item) || !isfinite(item->valuedouble))
        return false;
    *value = item->valuedouble;
    return true;
}

static bool read_limits(View *view) {
    double right = N("settings.stepper_x.position_max");
    /* The Y limit of the stepper can include the area behind the bed. */
    double back = jnum(app.data, "settings.extended_zone_transform.standard_y_max",
                       N("settings.stepper_y.position_max"));
    view->left = fmax(0, N("settings.stepper_x.position_min"));
    view->front = fmax(0, N("settings.stepper_y.position_min"));
    view->right = right;
    view->back = back;
    return right > view->left && back > view->front;
}

static bool read_place(const cJSON *json, Place *place) {
    memset(place, 0, sizeof(*place));
    if (!cJSON_IsObject(json))
        return false;
    const char *axis = jstr(json, "axes.0", ""), *zone = jstr(json, "zone", "");
    place->head = *axis == 'x' || *axis == 'y';
    place->bed = *axis == 'z';
    place->known = number(json, "position.0", &place->x) && number(json, "position.1", &place->y);
    place->cutter = !strcmp(zone, "cutter");
    place->chute = !strcmp(zone, "chute");
    place->radius = jnum(json, "radius", 0);
    number(json, "direction.0", &place->dx);
    number(json, "direction.1", &place->dy);
    number(json, "direction.2", &place->dz);
    if (place->bed)
        return fabs(place->dz) > .01;
    double length = hypot(place->dx, place->dy);
    if (length < .01)
        place->dx = place->dy = 0;
    else {
        place->dx /= length;
        place->dy /= length;
    }
    View view;
    return read_limits(&view) && (place->known || place->cutter || place->chute || length >= .01);
}

/* Perspective: equal distances on the bed look shorter towards the back. */
static double scale_at(const View *view, double y) {
    double t = (y - view->front) / (view->back - view->front);
    return 1 / ((1 - t) / view->front_width + t / view->back_width);
}

static Point project(const View *view, double x, double y) {
    double scale = scale_at(view, y);
    double across = (x - view->left) / (view->right - view->left) - .5;
    double down = view->front_y + (view->back_y - view->front_y) * (view->front_width - scale) /
                                      (view->front_width - view->back_width);
    return (Point){view->area.x1 + (.5 + across * scale) * view->size,
                   view->area.y1 + down * view->size};
}

static lv_point_t pixel(Point point) {
    return (lv_point_t){lround(point.x), lround(point.y)};
}

static void fill(lv_draw_ctx_t *ctx, const Point *points, int count, unsigned color, lv_opa_t opa) {
    lv_point_t corners[14];
    for (int i = 0; i < count; i++)
        corners[i] = pixel(points[i]);
    lv_draw_rect_dsc_t face;
    lv_draw_rect_dsc_init(&face);
    face.bg_color = lv_color_hex(color);
    face.bg_opa = opa;
    lv_draw_polygon(ctx, &face, corners, count);
}

static void stroke(lv_draw_ctx_t *ctx, Point from, Point to, double width, unsigned color) {
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(color);
    line.width = fmax(1, lround(width));
    line.round_start = line.round_end = 1;
    lv_point_t a = pixel(from), b = pixel(to);
    lv_draw_line(ctx, &line, &a, &b);
}

static void outline(lv_draw_ctx_t *ctx, const Point *points, int count, double width,
                    unsigned color) {
    for (int i = 0; i < count; i++)
        stroke(ctx, points[i], points[(i + 1) % count], width, color);
}

/* A rounded panel in fractions of the picture. */
static void panel(lv_draw_ctx_t *ctx, const View *view, double x1, double y1, double x2, double y2,
                  double radius, unsigned color, unsigned border, double width) {
    lv_draw_rect_dsc_t face;
    lv_draw_rect_dsc_init(&face);
    face.bg_color = lv_color_hex(color);
    face.border_color = lv_color_hex(border);
    face.border_width = lround(width * view->size);
    face.radius = lround(radius * view->size);
    lv_area_t area = {
        view->area.x1 + lround(x1 * view->size), view->area.y1 + lround(y1 * view->size),
        view->area.x1 + lround(x2 * view->size) - 1, view->area.y1 + lround(y2 * view->size) - 1};
    lv_draw_rect(ctx, &face, &area);
}

static void label(lv_draw_ctx_t *ctx, const View *view, const char *words, Point center,
                  unsigned color) {
    const lv_font_t *font = view->size > 300 || look_on() ? &font_ui_18 : &font_ui_14;
    lv_point_t size;
    lv_txt_get_size(&size, words, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init(&text);
    text.font = font;
    text.color = lv_color_hex(color);
    lv_area_t area = {center.x - size.x / 2, center.y - size.y / 2, center.x + size.x / 2 + 1,
                      center.y + size.y / 2};
    lv_draw_label(ctx, &text, &area, words, NULL);
}

/* An arrow from tail to tip; across is half its width as a vector. */
static void arrow(lv_draw_ctx_t *ctx, const Point *shape, double border) {
    /* Shape: shaft corners 0-3, then head corners 4-6. */
    outline(ctx, shape, 4, border, CAVITY);
    outline(ctx, shape + 4, 3, border, CAVITY);
    fill(ctx, shape, 4, ORANGE, LV_OPA_COVER);
    fill(ctx, shape + 4, 3, ORANGE, LV_OPA_COVER);
}

static void bed_arrow(lv_draw_ctx_t *ctx, const View *view, Point tail, double dx, double dy,
                      double length, double width) {
    const double along[] = {0, 0, .62, .62, .55, .55, 1}, across[] = {-.4, .4, .4, -.4, -1, 1, 0};
    Point shape[7];
    for (int i = 0; i < 7; i++)
        shape[i] = project(view, tail.x + dx * along[i] * length - dy * across[i] * width,
                           tail.y + dy * along[i] * length + dx * across[i] * width);
    arrow(ctx, shape, view->size * .018);
}

/* The print head as drawn in the status artwork, with the nozzle at the tip.
 * The bar it travels on reaches from wall to wall. */
static void head(lv_draw_ctx_t *ctx, const View *view, Point tip, double left, double right) {
    double unit = view->size * .15;
    double x = (tip.x - view->area.x1) / view->size, y = (tip.y - view->area.y1) / view->size;
    double line = fmax(2, view->size * .009);
    for (int i = 0; i < 2; i++) {
        double rail = tip.y - view->size * (.145 - i * .035);
        stroke(ctx, (Point){left, rail}, (Point){right, rail}, line, RAIL);
    }
    panel(ctx, view, x - .075, y - .19, x + .075, y - .06, .022, METAL, OUTLINE, line / view->size);
    Point neck = {tip.x, tip.y - unit * .19};
    stroke(ctx, (Point){tip.x - unit * .24, tip.y - unit * .4}, neck, line, 0xffffff);
    stroke(ctx, (Point){tip.x + unit * .24, tip.y - unit * .4}, neck, line, 0xffffff);
    stroke(ctx, neck, tip, line, 0xffffff);
}

static void ring(lv_draw_ctx_t *ctx, const View *view, double x, double y, double radius) {
    /* LVGL applies one of its 16 masks per edge of a polygon. */
    enum { STEPS = 14 };
    for (int inner = 0; inner < 2; inner++) {
        Point points[STEPS];
        for (int i = 0; i < STEPS; i++) {
            double angle = i * 2 * M_PI / STEPS, size = inner ? radius * .68 : radius;
            points[i] = project(view, x + size * cos(angle), y + size * sin(angle));
        }
        fill(ctx, points, STEPS, inner ? GLOW : ORANGE, LV_OPA_COVER);
    }
}

static const double CAVITY_TOP = .085, CAVITY_BOTTOM = .86, CAVITY_SIDE = .085;

/* The walls meet the floor a little outside the bed. */
static void back_wall(const View *view, Point *left, Point *right) {
    double depth = view->back - view->front, margin = (view->right - view->left) * .1;
    *left = project(view, view->left - margin, view->back + depth * .2);
    *right = project(view, view->right + margin, view->back + depth * .2);
}

static void draw_printer(lv_draw_ctx_t *ctx, const View *view) {
    const double line = .0085, top = CAVITY_TOP, bottom = CAVITY_BOTTOM, side = CAVITY_SIDE;
    panel(ctx, view, .03, .03, .97, .97, .03, SHADE, 0x262a35, line);
    panel(ctx, view, .045, .045, .955, .955, .02, METAL, OUTLINE, line);
    panel(ctx, view, side, top, 1 - side, bottom, 0, CAVITY, CAVITY, 0);

    Point left, right;
    back_wall(view, &left, &right);
    double x1 = view->area.x1 + side * view->size, x2 = view->area.x1 + (1 - side) * view->size;
    double y1 = view->area.y1 + top * view->size, y2 = view->area.y1 + bottom * view->size;
    double ceiling = y1 + view->size * .035;
    const Point walls[][4] = {
        {{x1, y1}, {left.x, ceiling}, left, {x1, y2}},
        {{x2, y1}, {right.x, ceiling}, right, {x2, y2}},
    };
    for (int i = 0; i < 2; i++)
        fill(ctx, walls[i], 4, SHADE, LV_OPA_COVER);
    const Point floor[] = {left, right, {x2, y2}, {x1, y2}};
    fill(ctx, floor, 4, FLOOR, LV_OPA_COVER);
    const Point opening[] = {{x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}};
    outline(ctx, opening, 4, view->size * line, OUTLINE);

    /* The door is the front wall, below the view into the printer. */
    label(ctx, view, "FRONT DOOR",
          (Point){view->area.x1 + view->size / 2, view->area.y1 + view->size * .908}, 0xffffff);

    Point bed[] = {project(view, view->left, view->front), project(view, view->right, view->front),
                   project(view, view->right, view->back), project(view, view->left, view->back)};
    double lip = view->size * .03;
    Point edge[] = {bed[0], bed[1], {bed[1].x, bed[1].y + lip}, {bed[0].x, bed[0].y + lip}};
    fill(ctx, edge, 4, SHADE, LV_OPA_COVER);
    outline(ctx, edge, 4, view->size * line, OUTLINE);
    fill(ctx, bed, 4, METAL, LV_OPA_COVER);
    outline(ctx, bed, 4, view->size * line, OUTLINE);
}

/* Draw and name the cutter or purge chute. Without a head position, the ring
 * goes there instead. */
static void landmark(lv_draw_ctx_t *ctx, const View *view, const Place *place, double *x,
                     double *y) {
    double left, right, front, back;
    double depth = view->back - view->front;
    if (place->cutter) {
        double middle = jnum(app.data, "settings.box.cut_pos_y", *y);
        left = view->left - depth * .1;
        right = view->left - depth * .03;
        front = middle - depth * .13;
        back = middle + depth * .13;
    } else if (place->chute) {
        left = jnum(app.data, "settings.box.wastebin_pos_x", *x) - depth * .13;
        right = left + depth * .26;
        front = view->back + depth * .03;
        back = front + depth * .1;
    } else
        return;
    Point part[] = {project(view, left, front), project(view, right, front),
                    project(view, right, back), project(view, left, back)};
    fill(ctx, part, 4, 0xffffff, LV_OPA_COVER);
    if (!place->known) {
        *x = (left + right) / 2;
        *y = (front + back) / 2;
    }
    Point name = place->cutter ? project(view, view->left + depth * .2, front - depth * .13)
                               : project(view, right + depth * .36, back + depth * .02);
    label(ctx, view, place->cutter ? "Cutter" : "Purge chute", name, 0xffffff);
}

static void draw_place(lv_event_t *event) {
    lv_obj_t *object = lv_event_get_target(event);
    const Place *place = lv_event_get_user_data(event);
    View view;
    if (!read_limits(&view))
        return;
    look_down(&view);
    lv_obj_get_coords(object, &view.area);
    view.size = lv_obj_get_width(object);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    double depth = view.back - view.front;
    draw_printer(ctx, &view);
    double x = place->x, y = place->y;
    if (!place->known && !place->cutter && !place->chute) {
        /* Direction only: an arrow across the bed, not at a position. */
        double length = depth * .7;
        Point tail = {(view.left + view.right - place->dx * length) / 2,
                      (view.front + view.back - place->dy * length) / 2};
        bed_arrow(ctx, &view, tail, place->dx, place->dy, length, depth * .17);
        return;
    }
    landmark(ctx, &view, place, &x, &y);
    ring(ctx, &view, x, y, fmax(place->radius, depth * (place->head ? .085 : .095)));
    if (place->known && place->head) {
        double margin = (view.right - view.left) * .08;
        head(ctx, &view, project(&view, x, y), project(&view, view.left - margin, y).x,
             project(&view, view.right + margin, y).x);
    }
    if (place->dx || place->dy) {
        /* Point away from the ring, or towards it if there is no room or the head
         * would hide the arrow. */
        double gap = depth * .12, length = depth * .26, reach = gap + length;
        double end = x + place->dx * reach;
        bool leads = place->dy <= 0 && end >= view.left && end <= view.right &&
                     y + place->dy * reach >= view.front;
        double tail = leads ? gap : -reach;
        if (!leads && place->dy < -.4) /* Beside the head, which would hide it. */
            x += depth * (x > (view.left + view.right) / 2 ? -.3 : .3);
        bed_arrow(ctx, &view, (Point){x + place->dx * tail, y + place->dy * tail}, place->dx,
                  place->dy, length, depth * .075);
    }
}

/* Corners of the bed in status-printer-base.png, as fractions of that image. */
static void draw_bed_travel(lv_event_t *event) {
    lv_obj_t *image = lv_event_get_target(event);
    const Place *place = lv_event_get_user_data(event);
    lv_area_t area;
    lv_obj_get_coords(image, &area);
    double zoom = lv_img_get_zoom(image) / 256.;
    double width = lv_obj_get_width(image) * zoom, height = lv_obj_get_height(image) * zoom;
    const double bed[][2] = {{.085, .813}, {.914, .813}, {.78, .664}, {.221, .664}};
    Point corners[4];
    for (int i = 0; i < 4; i++)
        corners[i] = (Point){area.x1 + bed[i][0] * width, area.y1 + bed[i][1] * height};
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    fill(ctx, corners, 4, ORANGE, 90);
    outline(ctx, corners, 4, width * .013, ORANGE);
    bool down = place->dz > 0;
    double x = area.x1 + width * .5, half = width * .1;
    double tail = area.y1 + height * (down ? .39 : .74),
           tip = area.y1 + height * (down ? .74 : .39);
    double neck = tail + (tip - tail) * .55;
    const Point shape[] = {{x - half * .45, tail},
                           {x + half * .45, tail},
                           {x + half * .45, neck + (tip - tail) * .05},
                           {x - half * .45, neck + (tip - tail) * .05},
                           {x - half, neck},
                           {x + half, neck},
                           {x, tip}};
    arrow(ctx, shape, width * .018);
}

static void free_place(lv_event_t *event) {
    free(lv_event_get_user_data(event));
}

/* The action that opens this place in the full view. The caller frees it. */
static char *show_action(const cJSON *json) {
    char *place = cJSON_PrintUnformatted(json);
    size_t size = place ? sizeof(ACTION) + strlen(place) : 0;
    char *action = place ? malloc(size) : NULL;
    if (action)
        snprintf(action, size, ACTION "%s", place);
    cJSON_free(place);
    return action;
}

lv_obj_t *location_picture(lv_obj_t *parent, const cJSON *json, int x, int y, int width, int height,
                           bool enlarges) {
    Place found, *place = NULL;
    lv_obj_t *picture;
    int size = LV_MIN(width, height);
    const char *part = jstr(json, "part", "");
    if (*part) {
        picture =
            parts_picture(parent, part, x + (width - size) / 2, y + (height - size) / 2, size);
        if (!picture)
            return NULL;
    } else if (!read_place(json, &found) || !(place = malloc(sizeof(*place)))) {
        return NULL;
    } else if (*place = found, place->bed) {
        char path[1400];
        snprintf(path, sizeof(path), "%s/status-printer-base.png", app.assets);
        picture = ui_image_fit(parent, path, x, y, width, height);
        if (!picture) {
            free(place);
            return NULL;
        }
        lv_obj_add_event_cb(picture, draw_bed_travel, LV_EVENT_DRAW_MAIN_END, place);
    } else {
        picture = lv_obj_create(parent);
        lv_obj_remove_style_all(picture);
        lv_obj_set_pos(picture, x + (width - size) / 2, y + (height - size) / 2);
        lv_obj_set_size(picture, size, size);
        lv_obj_clear_flag(picture, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(picture, draw_place, LV_EVENT_DRAW_MAIN, place);
    }
    if (place)
        lv_obj_add_event_cb(picture, free_place, LV_EVENT_DELETE, place);
    char *action = enlarges ? show_action(json) : NULL;
    if (action) {
        lv_obj_add_flag(picture, LV_OBJ_FLAG_CLICKABLE);
        ui_button_action(picture, action);
        lv_obj_t *corner =
            box(parent, x + (width + size) / 2 - 42, y + (height + size) / 2 - 42, 40, 40, false);
        lv_obj_clear_flag(corner, LV_OBJ_FLAG_CLICKABLE);
        icon(corner, "maximize", 5, 5, 28, lv_color_white());
        free(action);
    }
    return picture;
}

/* The motor fault's words inside a message, or NULL. The driver writes the same
 * words into its message. Requiring them keeps an older fault's place away from
 * a newer or unrelated message. */
static const char *fault_words(const char *message) {
    const char *where = S("status.motor_control.last_fault.where");
    return *where ? strstr(message, where) : NULL;
}

bool location_is_motor_fault(const char *message) {
    return fault_words(message) != NULL;
}

const cJSON *location_of_message(const char *message) {
    const cJSON *place = J("status.motor_control.last_fault");
    Place found;
    return fault_words(message) && read_place(place, &found) ? place : parts_of_message(message);
}

char *location_short_message(const char *message) {
    char *copy = strdup(message);
    const char *words = fault_words(message);
    if (!copy || !words)
        return copy;
    size_t length = strlen(S("status.motor_control.last_fault.where"));
    size_t kept = strcspn(words, ",(");
    if (kept >= length)
        return copy;
    while (kept && words[kept - 1] == ' ')
        kept--;
    char *end = copy + (words - message) + kept;
    *end = '.';
    memmove(end + 1, words + length, strlen(words + length) + 1);
    return copy;
}

lv_obj_t *location_button(lv_obj_t *parent, const char *caption, const cJSON *json, int x, int y,
                          int width, int height) {
    Place place;
    bool drawable = *jstr(json, "part", "") || read_place(json, &place);
    char *action = drawable ? show_action(json) : NULL;
    if (!action)
        return NULL;
    lv_obj_t *control = button_fixed(parent, caption, x, y, width, height, action, false);
    free(action);
    return control;
}

static void location_show(const cJSON *json) {
    Place place;
    bool part = *jstr(json, "part", "") != 0;
    if (!read_place(json, &place) && !part)
        return;
    modal_frame("Show me where", 40, 16, 720, 448, false);
    location_picture(app.body, json, 20, 72, 356, 356, false);
    const char *words = jstr(json, "where", "");
    if (!strncmp(words, "Where: ", 7))
        words += 7;
    char sentence[400];
    snprintf(sentence, sizeof(sentence), "%s", words);
    if (*sentence >= 'a' && *sentence <= 'z')
        *sentence -= 'a' - 'A';
    const char *key =
        part                                     ? parts_purpose(jstr(json, "part", ""))
        : place.bed                              ? "The arrow shows which way the bed was moving."
        : !place.known && (place.dx || place.dy) ? "The arrow shows which way the print head was "
                                                   "moving. Its exact position is not known."
        : !place.known                           ? "The ring marks the place."
        : !place.head                            ? "The ring marks the spot on the bed."
        : place.dx || place.dy ? "The ring marks the print head. The arrow shows which way it "
                                 "was moving."
                               : "The ring marks the print head.";
    lv_obj_t *area = lv_obj_create(app.body);
    lv_obj_remove_style_all(area);
    lv_obj_set_pos(area, 400, 84);
    lv_obj_set_size(area, 296, 262);
    lv_obj_set_scroll_dir(area, LV_DIR_VER);
    lv_obj_set_flex_flow(area, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(area, 18, 0);
    text(area, sentence, 0, 0, 290, &font_ui_24, false);
    text(area, key, 0, 0, 290, &font_ui_18, true);
    button_fixed(app.body, "OK", 400, 364, 296, 64, "close", true);
}

bool location_action(const char *action) {
    if (strncmp(action, ACTION, sizeof(ACTION) - 1))
        return false;
    cJSON *place = cJSON_Parse(action + sizeof(ACTION) - 1);
    location_show(place);
    cJSON_Delete(place);
    return true;
}

/* To the right, away from the middle of the back wall, and with the nozzle just
 * above the purge chute, as when it is parked there. */
static const double HEAD_X = .76, HEAD_TIP = .317;

static void draw_inside(lv_event_t *event) {
    lv_obj_t *object = lv_event_get_target(event);
    View view;
    look_ahead(&view);
    lv_obj_get_coords(object, &view.area);
    view.size = lv_obj_get_width(object);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    draw_printer(ctx, &view);
    Point tip = {view.area.x1 + HEAD_X * view.size, view.area.y1 + HEAD_TIP * view.size};
    head(ctx, &view, tip, view.area.x1 + .13 * view.size, view.area.x1 + .87 * view.size);
}

lv_obj_t *location_inside(lv_obj_t *parent, int x, int y, int size) {
    lv_obj_t *picture = lv_obj_create(parent);
    lv_obj_remove_style_all(picture);
    lv_obj_set_pos(picture, x, y);
    lv_obj_set_size(picture, size, size);
    lv_obj_clear_flag(picture, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(picture, draw_inside, LV_EVENT_DRAW_MAIN, NULL);
    return picture;
}

bool location_spot(const cJSON *spot, int size, lv_point_t *point) {
    const char *surface = jstr(spot, "0", "");
    if (!strcmp(surface, "head")) {
        *point = (lv_point_t){lround(HEAD_X * size), lround((HEAD_TIP - .125) * size)};
        return true;
    }
    View view;
    look_ahead(&view);
    view.size = size;
    if (!strcmp(surface, "bed")) {
        *point = pixel(project(&view, .5, .5));
        return true;
    }
    double across, down;
    if (!number(spot, "1", &across) || !number(spot, "2", &down))
        return false;
    Point left, right;
    back_wall(&view, &left, &right);
    double ceiling = (CAVITY_TOP + .035) * size, x, y;
    if (!strcmp(surface, "back")) {
        x = left.x + across * (right.x - left.x);
        y = ceiling + down * (left.y - ceiling);
    } else {
        bool mirrored = !strcmp(surface, "right");
        if (!mirrored && strcmp(surface, "left"))
            return false;
        double front = CAVITY_SIDE * size;
        double top = CAVITY_TOP * size * (1 - across) + ceiling * across;
        double bottom = CAVITY_BOTTOM * size * (1 - across) + left.y * across;
        x = front + across * (left.x - front);
        x = mirrored ? size - x : x;
        y = top + down * (bottom - top);
    }
    *point = (lv_point_t){lround(x), lround(y)};
    return true;
}

const char *location_name(double x, double y) {
    static const char *names[3][3] = {{"front left", "front", "front right"},
                                      {"left side", "middle", "right side"},
                                      {"back left", "back", "back right"}};
    View view;
    if (!read_limits(&view))
        return "";
    int column = 3 * (x - view.left) / (view.right - view.left);
    int row = 3 * (y - view.front) / (view.back - view.front);
    return names[LV_CLAMP(0, row, 2)][LV_CLAMP(0, column, 2)];
}
