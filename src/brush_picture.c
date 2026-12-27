/* The head follows the printer parts close-up. The heater and sensor wires leave
 * the top of the sock towards the right, seen from the front:
 * https://wiki.creality.com/en/k2-flagship-series/k2-plus/replace-hotend */
#define LOOK_FIXED_COLORS
#include "brush_picture.h"
#include <math.h>
#include <stdlib.h>

enum { OUTLINE = 0xe4e6ec, METAL = 0x4a4f5d, SHADE = 0x343946, DARK = 0x1c2130, RAIL = 0x8d92a0 };
enum { MARK = 0xff8a00, BLACK = 0x07090c, SOCK = 0x6d3030, DOTS = 0xd9a0a0, TIP = 0xb9bec9 };
enum { BRISTLE = 0xd9a520, WOOD = 0xa9743a, WHITE = 0xffffff, WIRE = 0xe5ad42 };

/* About 15 pictures a second is smooth enough and leaves the CPU to the printer. */
enum { LOOP_MS = 4000, FRAMES = 60, UNDER_END = 24, RIGHT_END = 42, ENTER = 2 };
enum { SOCK_BOTTOM = 49, TIP_BOTTOM = 63 };

typedef struct {
    BrushPicture kind;
    int frame;
} State;

/* Positions go from 0 to 100 across and down the picture. */
typedef struct {
    lv_draw_ctx_t *ctx;
    double left, top, scale;
} Pen;

typedef struct {
    double x, y;
} Spot;

typedef struct {
    double left, top, right, bottom;
} Area;

typedef enum { UNDER_TIP, RIGHT_SIDE, LEFT_SIDE } Side;

typedef struct {
    Side side;
    double stroke, lean, drop; /* Along the stroke, the bent bristles, and coming in from below. */
} Pose;

static Pose pose_at(int frame) {
    Pose pose = {.side = frame < UNDER_END   ? UNDER_TIP
                         : frame < RIGHT_END ? RIGHT_SIDE
                                             : LEFT_SIDE};
    int start = pose.side == UNDER_TIP ? 0 : pose.side == RIGHT_SIDE ? UNDER_END : RIGHT_END;
    int end = pose.side == UNDER_TIP ? UNDER_END : pose.side == RIGHT_SIDE ? RIGHT_END : FRAMES;
    int strokes = pose.side == UNDER_TIP ? 3 : 2, first = start + ENTER, last = end - ENTER;
    if (frame < first)
        pose.drop = (double)(first - frame) / ENTER;
    else if (frame > last)
        pose.drop = (double)(frame - last) / ENTER;
    else {
        double turn = 2 * M_PI * strokes * (frame - first) / (last - first);
        pose.stroke = sin(turn);
        pose.lean = cos(turn);
    }
    return pose;
}

static lv_point_t pixel(const Pen *pen, Spot at) {
    return (lv_point_t){lround(pen->left + at.x * pen->scale),
                        lround(pen->top + at.y * pen->scale)};
}

static void line(const Pen *pen, Spot from, Spot to, double width, unsigned color) {
    lv_draw_line_dsc_t look;
    lv_draw_line_dsc_init(&look);
    look.color = lv_color_hex(color);
    look.width = fmax(1, lround(width * pen->scale));
    look.round_start = look.round_end = look.width > 3;
    lv_point_t a = pixel(pen, from), b = pixel(pen, to);
    lv_draw_line(pen->ctx, &look, &a, &b);
}

static void block(const Pen *pen, Area area, double radius, unsigned color, unsigned border) {
    lv_draw_rect_dsc_t look;
    lv_draw_rect_dsc_init(&look);
    look.bg_color = lv_color_hex(color);
    look.radius = lround(radius * pen->scale);
    look.border_color = lv_color_hex(border);
    look.border_width = border == color ? 0 : 2;
    lv_point_t a = pixel(pen, (Spot){area.left, area.top});
    lv_point_t b = pixel(pen, (Spot){area.right, area.bottom});
    lv_area_t place = {a.x, a.y, b.x, b.y};
    lv_draw_rect(pen->ctx, &look, &place);
}

static void shape(const Pen *pen, const Spot *corners, int count, unsigned color) {
    lv_point_t points[6];
    for (int i = 0; i < count; i++)
        points[i] = pixel(pen, corners[i]);
    lv_draw_rect_dsc_t look;
    lv_draw_rect_dsc_init(&look);
    look.bg_color = lv_color_hex(color);
    lv_draw_polygon(pen->ctx, &look, points, count);
    for (int i = 0; i < count; i++)
        line(pen, corners[i], corners[(i + 1) % count], 2 / pen->scale, OUTLINE);
}

static void dot(const Pen *pen, Spot at, double radius, unsigned color, unsigned border) {
    lv_draw_rect_dsc_t look;
    lv_draw_rect_dsc_init(&look);
    look.bg_color = lv_color_hex(color);
    look.radius = LV_RADIUS_CIRCLE;
    look.border_color = lv_color_hex(border);
    look.border_width = border == color ? 0 : 1;
    lv_point_t middle = pixel(pen, at);
    int r = lround(radius * pen->scale);
    lv_area_t place = {middle.x - r, middle.y - r, middle.x + r, middle.y + r};
    lv_draw_rect(pen->ctx, &look, &place);
}

static void ring(const Pen *pen, Spot at, double radius, double width, unsigned color) {
    lv_draw_arc_dsc_t look;
    lv_draw_arc_dsc_init(&look);
    look.color = lv_color_hex(color);
    look.width = lround(width * pen->scale);
    lv_point_t middle = pixel(pen, at);
    lv_draw_arc(pen->ctx, &look, &middle, lround((radius + width / 2) * pen->scale), 0, 360);
}

/* A crossed circle: a shape people know without relying on its color. */
static void keep_away(const Pen *pen, Spot at, double radius) {
    double d = radius * M_SQRT1_2;
    Spot from = {at.x - d, at.y - d}, to = {at.x + d, at.y + d};
    ring(pen, at, radius, 2.8, BLACK);
    line(pen, from, to, 2.1, BLACK);
    ring(pen, at, radius, 1.8, MARK);
    line(pen, from, to, 1.3, MARK);
}

static void arrow(const Pen *pen, Spot from, Spot to) {
    double angle = atan2(to.y - from.y, to.x - from.x);
    line(pen, from, to, 1.3, OUTLINE);
    for (int side = -1; side <= 1; side += 2) {
        double a = angle + side * .6, b = angle + M_PI + side * .6;
        line(pen, from, (Spot){from.x + 4 * cos(a), from.y + 4 * sin(a)}, 1.3, OUTLINE);
        line(pen, to, (Spot){to.x + 4 * cos(b), to.y + 4 * sin(b)}, 1.3, OUTLINE);
    }
}

static void draw_head(const Pen *pen) {
    block(pen, (Area){-4, -4, 104, 5}, 0, DARK, OUTLINE);
    block(pen, (Area){5.5, -6, 89, 25.6}, 1.5, METAL, OUTLINE);
    block(pen, (Area){28, -6, 72, 13}, 1.5, SHADE, OUTLINE);
    for (int i = 0; i < 4; i++)
        line(pen, (Spot){31, -1 + i * 3.6}, (Spot){69, -1 + i * 3.6}, .8, RAIL);
    block(pen, (Area){5.5, 25.6, 27.8, SOCK_BOTTOM}, 1.5, SHADE, OUTLINE);
    block(pen, (Area){72.2, 25.6, 94.5, SOCK_BOTTOM}, 1.5, SHADE, OUTLINE);
    static const Spot wires[2][4] = {{{63, 38}, {67, 37}, {68.5, 31}, {68, 20}},
                                     {{63, 42}, {69, 41}, {71, 33}, {70.5, 20}}};
    for (int wire = 0; wire < 2; wire++)
        for (int i = 0; i < 3; i++)
            line(pen, wires[wire][i], wires[wire][i + 1], 1.7, wire ? WIRE : OUTLINE);
    block(pen, (Area){38, 14, 62, 28}, 1.5, METAL, OUTLINE);
    static const Spot sock[] = {{36, 25},          {64, 25},          {64, 39},
                                {56, SOCK_BOTTOM}, {44, SOCK_BOTTOM}, {36, 39}};
    shape(pen, sock, 6, SOCK);
    for (int i = 0; i < 15; i++)
        dot(pen, (Spot){40 + i % 5 * 5, 29 + i / 5 * 4}, .5, DOTS, DOTS);
    static const Spot tip[] = {{45.5, SOCK_BOTTOM}, {54.5, SOCK_BOTTOM}, {54.5, 55},
                               {52, TIP_BOTTOM},    {48, TIP_BOTTOM},    {45.5, 55}};
    shape(pen, tip, 6, TIP);
}

static void brush_under(const Pen *pen, Pose pose) {
    double x = pose.stroke * 9, y = pose.drop * 14;
    for (int i = 0; i < 14; i++)
        line(pen, (Spot){x + 37 + i * 2, y + 74},
             (Spot){x + 37 + i * 2 - pose.lean * 1.8, y + TIP_BOTTOM}, 1, BRISTLE);
    block(pen, (Area){x + 60, y + 75, 125, y + 80}, 1, WOOD, OUTLINE);
    block(pen, (Area){x + 35, y + 73.5, x + 65, y + 81.5}, 1.5, WOOD, OUTLINE);
    if (pose.drop < .4) /* The brush would cover it while coming in or leaving. */
        arrow(pen, (Spot){36, 91}, (Spot){64, 91});
}

static void upright(const Pen *pen, int side, Area area) {
    double a = 50 + side * area.left, b = 50 + side * area.right;
    block(pen, (Area){fmin(a, b), area.top, fmax(a, b), area.bottom}, 1.5, WOOD, OUTLINE);
}

static void brush_beside(const Pen *pen, Pose pose) {
    int side = pose.side == LEFT_SIDE ? -1 : 1;
    double y = 60 + pose.stroke * 2.6 + pose.drop * 14;
    for (int i = 0; i < 6; i++)
        line(pen, (Spot){50 + side * 14, y - 3.6 + i * 1.45},
             (Spot){50 + side * 3.6, y - 3.6 + i * 1.45 - pose.lean * 1.2}, 1, BRISTLE);
    upright(pen, side, (Area){15.5, y + 3, 20.5, 120});
    upright(pen, side, (Area){13.5, y - 4.5, 21.5, y + 5.2});
    arrow(pen, (Spot){50 + side * 30, 55}, (Spot){50 + side * 30, 72});
}

/* Specks of plastic come off as they are brushed. */
static const struct {
    Spot at;
    double radius;
    int until;
} specks[] = {{{50, 63.6}, 1.9, 16}, {{54, 57}, 1.6, 35}, {{46, 57}, 1.6, 53}};

static void draw_strokes(const Pen *pen, int frame) {
    for (double x = 1; x < 99; x += 5.4)
        if (x < 42 || x > 57)
            line(pen, (Spot){x, 51.2}, (Spot){x + 3, 51.2}, 1.1, MARK);
    for (unsigned i = 0; i < sizeof(specks) / sizeof(specks[0]); i++)
        if (frame < specks[i].until)
            dot(pen, specks[i].at, specks[i].radius, WHITE, BLACK);
    Pose pose = pose_at(frame);
    if (pose.side == UNDER_TIP)
        brush_under(pen, pose);
    else
        brush_beside(pen, pose);
    keep_away(pen, (Spot){68.8, 33}, 10);
}

static void no_hand(const Pen *pen, Spot at, double scale, double radius) {
    static const double fingers[][2] = {{-4.5, -9}, {-1.3, -12}, {1.9, -11}, {5.1, -8}};
    line(pen, (Spot){at.x - 8.5 * scale, at.y + 3 * scale},
         (Spot){at.x - 4 * scale, at.y + 8 * scale}, 4 * scale, OUTLINE);
    for (int i = 0; i < 4; i++)
        line(pen, (Spot){at.x + fingers[i][0] * scale, at.y},
             (Spot){at.x + fingers[i][0] * scale, at.y + fingers[i][1] * scale}, 2.7 * scale,
             OUTLINE);
    block(pen, (Area){at.x - 6 * scale, at.y - scale, at.x + 6.5 * scale, at.y + 11 * scale},
          3 * scale, OUTLINE, OUTLINE);
    keep_away(pen, at, radius);
}

static void draw_heat(const Pen *pen) {
    for (int i = 0; i < 3; i++)
        for (int step = 0; step < 8; step++) {
            double x = 43 + i * 7, a = step / 8., b = (step + 1) / 8.;
            line(pen, (Spot){x - 1.2 * sin(2 * M_PI * a), 69 + 12 * a},
                 (Spot){x - 1.2 * sin(2 * M_PI * b), 69 + 12 * b}, 1.8, MARK);
        }
    no_hand(pen, (Spot){78, 80}, 1, 15);
}

static void draw(lv_event_t *event) {
    State *state = lv_event_get_user_data(event);
    lv_obj_t *picture = lv_event_get_target(event);
    lv_area_t place;
    lv_obj_get_coords(picture, &place);
    Pen pen = {lv_event_get_draw_ctx(event), place.x1, place.y1, lv_obj_get_width(picture) / 100.};
    draw_head(&pen);
    if (state->kind == BRUSH_STROKES)
        draw_strokes(&pen, state->frame);
    else if (state->kind == BRUSH_HEATING)
        draw_heat(&pen);
    else {
        arrow(&pen, (Spot){26, 72}, (Spot){74, 72});
        no_hand(&pen, (Spot){50, 87}, .72, 11);
    }
}

static void forget(lv_event_t *event) {
    free(lv_event_get_user_data(event));
}

static void redraw(lv_obj_t *picture, Area area) {
    lv_area_t place;
    lv_obj_get_coords(picture, &place);
    double scale = lv_obj_get_width(picture) / 100.;
    lv_area_t changed = {
        place.x1 + floor(area.left * scale) - 2, place.y1 + floor(area.top * scale) - 2,
        place.x1 + ceil(area.right * scale) + 2, place.y1 + ceil(area.bottom * scale) + 2};
    lv_obj_invalidate_area(picture, &changed);
}

static bool specks_change(int before, int after) {
    for (unsigned i = 0; i < sizeof(specks) / sizeof(specks[0]); i++)
        if ((before < specks[i].until) != (after < specks[i].until))
            return true;
    return false;
}

/* Only the part that changed is drawn again. */
static void show_frame(lv_obj_t *picture, State *state, int frame) {
    Pose before = pose_at(state->frame), after = pose_at(frame);
    bool still = before.side == after.side && before.drop == 0 && after.drop == 0;
    if (!still || specks_change(state->frame, frame))
        redraw(picture, (Area){0, SOCK_BOTTOM + 1, 100, 100});
    else if (after.side == UNDER_TIP)
        redraw(picture, (Area){34 + 9 * fmin(before.stroke, after.stroke), TIP_BOTTOM - 1,
                               67 + 9 * fmax(before.stroke, after.stroke), 82});
    else if (after.side == RIGHT_SIDE)
        redraw(picture, (Area){52, 52, 72, 69});
    else
        redraw(picture, (Area){28, 52, 48, 69});
    state->frame = frame;
}

/* Nobody can see it: the screen is off, or something covers the page. */
static bool hidden(lv_obj_t *picture) {
    if (!app.connected || B("platform.asleep"))
        return true;
    if (!app.overlay)
        return false;
    for (lv_obj_t *parent = picture; parent; parent = lv_obj_get_parent(parent))
        if (parent == app.overlay)
            return false;
    return true;
}

static void advance(void *picture, int32_t frame) {
    State *state = lv_obj_get_user_data(picture);
    frame %= FRAMES;
    if (frame != state->frame && !hidden(picture))
        show_frame(picture, state, frame);
}

lv_obj_t *brush_picture(lv_obj_t *parent, int x, int y, int size, BrushPicture kind) {
    lv_obj_t *picture = lv_obj_create(parent);
    lv_obj_remove_style_all(picture);
    lv_obj_set_pos(picture, x, y);
    lv_obj_set_size(picture, size, size);
    lv_obj_clear_flag(picture, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    State *state = calloc(1, sizeof(*state));
    if (!state)
        return picture;
    state->kind = kind;
    lv_obj_set_user_data(picture, state);
    lv_obj_add_event_cb(picture, draw, LV_EVENT_DRAW_MAIN, state);
    lv_obj_add_event_cb(picture, forget, LV_EVENT_DELETE, state);
    if (kind != BRUSH_STROKES)
        return picture;
    /* LVGL ends an object's animations when it deletes the object. */
    lv_anim_t loop;
    lv_anim_init(&loop);
    lv_anim_set_var(&loop, picture);
    lv_anim_set_exec_cb(&loop, advance);
    lv_anim_set_values(&loop, 0, FRAMES);
    lv_anim_set_time(&loop, LOOP_MS);
    lv_anim_set_repeat_count(&loop, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&loop);
    return picture;
}
