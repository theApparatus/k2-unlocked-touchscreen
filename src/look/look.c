/* The new look: colors, shared controls, navigation and status pages. */
#define _DEFAULT_SOURCE
#define LOOK_OWN_PALETTE
#include "../screen.h"
#include "../location.h"
#include "../status_screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Already on the grid, so look_finish() leaves it alone. */
#define PLACED LV_OBJ_FLAG_USER_3

static bool starts(const char *text, const char *start) {
    return !strncmp(text, start, strlen(start));
}

/* How strongly surfaces are shaded from top to bottom: 0 is flat. */
enum { GRADIENT = 50 };
/* The light line along the top edge of every surface, 0 to 255. */
enum { TOP_EDGE = 28 };

/* A surface and its shades at full strength. */
typedef struct {
    unsigned color, top, end;
} Surface;
static const Surface surfaces[] = {
    {LOOK_PANEL, 0x262b30, 0x171a1d},
    {LOOK_TILE, 0x475059, 0x333a41},
    {LOOK_ACCENT, 0x7ccaff, 0x4fadf5},
};

static lv_color_t rgb(unsigned value) {
    return lv_color_hex(value);
}

/* Depth, from the color a surface has at this moment: lit from above, with one
 * bright line along its top edge. */
static void surface(lv_event_t *event) {
    lv_obj_t *object = lv_event_get_target(event);
    if (lv_obj_get_height(object) < 40 || lv_obj_get_height(object) >= HEIGHT)
        return; /* Too small to shade, or the whole screen. */
    if (lv_event_get_code(event) == LV_EVENT_DRAW_PART_BEGIN) {
        lv_obj_draw_part_dsc_t *part = lv_event_get_draw_part_dsc(event);
        if (part->part != LV_PART_MAIN || !part->rect_dsc)
            return;
        lv_draw_rect_dsc_t *look = part->rect_dsc;
        for (unsigned i = 0; i < sizeof(surfaces) / sizeof(surfaces[0]); i++) {
            lv_color_t color = rgb(surfaces[i].color);
            if (look->bg_color.full != color.full)
                continue;
            const lv_opa_t strength = GRADIENT * 255 / 100;
            look->bg_grad.dir = LV_GRAD_DIR_VER;
            look->bg_grad.stops_count = 2;
            look->bg_grad.stops[0] =
                (lv_gradient_stop_t){lv_color_mix(rgb(surfaces[i].top), color, strength), 0};
            look->bg_grad.stops[1] =
                (lv_gradient_stop_t){lv_color_mix(rgb(surfaces[i].end), color, strength), 255};
            if (look->border_width && look->border_color.full == color.full)
                look->border_opa = 0;
            return;
        }
        return;
    }
    if (lv_obj_get_style_bg_opa(object, 0) < LV_OPA_50)
        return;
    lv_draw_rect_dsc_t line;
    lv_draw_rect_dsc_init(&line);
    line.bg_opa = 0;
    line.radius = lv_obj_get_style_radius(object, 0);
    line.border_width = 1;
    line.border_side = LV_BORDER_SIDE_TOP;
    line.border_color = lv_color_white();
    line.border_opa = lv_obj_has_state(object, LV_STATE_DISABLED) ? TOP_EDGE / 2 : TOP_EDGE;
    lv_area_t area;
    lv_obj_get_coords(object, &area);
    lv_draw_rect(lv_event_get_draw_ctx(event), &line, &area);
}

/* ---- Colors ---- */

static const struct {
    unsigned original, look;
} palette[] = {
    {0x07090c, LOOK_BACK},
    {0x0b1016, LOOK_BACK},
    {0x10151c, LOOK_BACK},
    {0x10171e, LOOK_PANEL},
    {0x111820, LOOK_BACK},
    {0x161b22, LOOK_BACK},
    {0x252c36, LOOK_BACK},
    {0x151a22, LOOK_PANEL},
    {0x222832, LOOK_PANEL},
    {0x30343c, LOOK_PANEL},
    {0x363e49, LOOK_LIGHT},
    {0x9ba4b1, LOOK_LIGHT},
    {0x9099a8, LOOK_LIGHT},
    {0x253344, LOOK_TRACK},
    {0x293440, LOOK_TRACK},
    {0x29313d, LOOK_TRACK},
    {0x333d4a, LOOK_TRACK},
    {0x343e4b, LOOK_TRACK},
    {0x384656, LOOK_TRACK},
    {0x454f5c, LOOK_TRACK},
    {0x556170, LOOK_OFF},
    {0x596371, 0x69717a},
    {0x596471, LOOK_TRACK},
    {0x667381, LOOK_OFF},
    {0x6a7685, LOOK_OFF},
    {0x73909c, LOOK_GRAY},
    {0xa4aebb, LOOK_GRAY},
    {0xb5bfcb, LOOK_GRAY},
    {0xf0f3f7, LOOK_LIGHT},
    {0xf2f4f7, LOOK_LIGHT},
    /* Warnings stand out by brightness, shape and words instead of hue. */
    {0xe35d6a, LOOK_LIGHT},
    {0xe6a75e, LOOK_LIGHT},
    {0xe44747, LOOK_LIGHT},
    {0xe5ad42, LOOK_LIGHT},
    {0xe56969, LOOK_LIGHT},
    {0xe8ae69, LOOK_LIGHT},
    {0xee7272, LOOK_LIGHT},
    {0xf27676, LOOK_LIGHT},
    {0x77bfa8, LOOK_LIGHT},
    {0x70c5b2, LOOK_LIGHT},
    {0x233b42, LOOK_TILE},
    /* Pictures of the printer: grays, and white for what they point at. */
    {0x10162a, 0x14171a},
    {0x1c2130, 0x1a1d20},
    {0x262a35, 0x262a2e},
    {0x343946, 0x30353a},
    {0x4a4f5d, 0x4b5259},
    {0x7a4a18, LOOK_OFF},
    {0x8d92a0, 0x8d949b},
    {0xe4e6ec, 0xc9ced3},
    {0xff8a00, 0xffffff},
    {0xff5c5c, LOOK_LIGHT},
    {0x7d8794, LOOK_OFF},
    {0x6d3030, 0x30353a}, /* The sock */
    {0xd9a0a0, LOOK_OFF},
    {0xb9bec9, 0xb9bfc5},
    {0xd9a520, LOOK_LIGHT}, /* The brush */
    {0xa9743a, LOOK_OFF},
    /* Now in progress. */
    {0x74aaff, LOOK_ACCENT},
    {0x5ba6ff, LOOK_ACCENT},
};

lv_color_t look_color(uint32_t original) {
    for (unsigned i = 0; i < sizeof(palette) / sizeof(palette[0]); i++)
        if (palette[i].original == original)
            return rgb(palette[i].look);
    return rgb(original);
}

lv_color_t look_named_color(lv_color_t given, const char *hex, const char *source) {
    if (*hex == '#')
        hex++;
    unsigned value = strtoul(hex, NULL, 16);
    char written[16];
    snprintf(written, sizeof(written), "\"%.8s\"", hex);
    return strstr(source, written) ? look_color(value) : given;
}

/* The original blue is only the preset's default, so it becomes the new default.
 * The other highlight colors stay available. */
lv_color_t look_accent(const char *preference) {
    if (strlen(preference) != 7 || !strcmp(preference, "#3d8bfd"))
        return rgb(LOOK_ACCENT);
    return rgb(strtoul(preference + 1, NULL, 16));
}

void look_init(void) {
    app.accent = rgb(LOOK_ACCENT);
}

static bool light(lv_color_t color) {
    return lv_color_brightness(color) > 120;
}

/* ---- Words ---- */

const char *look_words(const char *original) {
#define SAY(from, to) {from, to, false},
#define SAY_PART(from, to) {from, to, true},
    static const struct {
        const char *from, *to;
        bool part;
    } words[] = {
#include "words.def"
    };
    static char result[2048];
    if (!original || !*original)
        return original;
    for (unsigned i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (!words[i].part) {
            if (*original == *words[i].from && !strcmp(original, words[i].from))
                return words[i].to;
            continue;
        }
        const char *found = strstr(original, words[i].from);
        if (found) {
            snprintf(result, sizeof(result), "%.*s%s%s", (int)(found - original), original,
                     words[i].to, found + strlen(words[i].from));
            return result;
        }
    }
    return original;
}

static int text_lines(const lv_font_t *font, const char *value, int width) {
    lv_point_t size;
    lv_txt_get_size(&size, value, font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return size.y / font->line_height;
}

/* Small notes in the drawings grow as far as they still take the same lines. */
const lv_font_t *look_font(const lv_font_t *font, const char *value, int width) {
    static const lv_font_t *const sizes[] = {&font_ui_12, &font_ui_13, &font_ui_14, &font_ui_15,
                                             &font_ui_16, &font_ui_17, &font_ui_18};
    int now = 0, best = 6;
    while (now < 6 && sizes[now] != font)
        now++;
    if ((strcmp(app.route, "parts") && strcmp(app.route, "printer_status")) || now == 6 || !value ||
        !*value)
        return font;
    value = look_words(value);
    int lines = text_lines(font, value, width);
    while (best > now && text_lines(sizes[best], value, width) > lines)
        best--;
    return sizes[best];
}

/* The gray version of a picture, if build.py made one. */
const char *look_image(const char *path) {
    static char other[1400];
    const char *name = strrchr(path, '/');
    if (!name || !(starts(name, "/status-") || starts(name, "/package-delivery")))
        return path;
    snprintf(other, sizeof(other), "%.*s/look-%s", (int)(name - path), path, name + 1);
    return access(other, R_OK) ? path : other;
}

/* ---- Shared controls ---- */

/* What lies on a panel needs its own shade; what lies on the page is a panel itself. */
static bool on_panel(lv_obj_t *object) {
    for (lv_obj_t *o = lv_obj_get_parent(object); o && o != app.content && o != app.overlay;
         o = lv_obj_get_parent(o))
        if (lv_obj_get_style_bg_opa(o, 0) > LV_OPA_50)
            return true;
    return false;
}

/* Marks the chosen item. It leaves the contents in place; a border moves them. */
static void outline(lv_obj_t *object) {
    lv_obj_set_style_outline_width(object, 3, 0);
    lv_obj_set_style_outline_pad(object, -3, 0);
    lv_obj_set_style_outline_color(object, rgb(LOOK_LIGHT), 0);
}

void look_box(lv_obj_t *object, bool selected) {
    lv_obj_add_event_cb(object, surface, LV_EVENT_DRAW_PART_BEGIN, NULL);
    lv_obj_add_event_cb(object, surface, LV_EVENT_DRAW_MAIN_END, NULL);
    if (selected)
        outline(object);
    lv_obj_set_style_radius(object, 14, 0);
    /* The width stays: it is part of every child's position. */
    lv_color_t shade = rgb(on_panel(object) ? LOOK_TILE : LOOK_PANEL);
    lv_obj_set_style_border_color(object, shade, 0);
    lv_obj_set_style_bg_color(object, shade, 0);
    int size = lv_obj_get_style_width(object, 0);
    if (size == 32 && size == lv_obj_get_style_height(object, 0)) /* An empty checkbox */
        lv_obj_set_style_border_color(object, rgb(LOOK_GRAY), 0);
    /* Unavailable controls stay readable. */
    lv_obj_set_style_opa(object, 140, LV_STATE_DISABLED);
}

/* What "selected" means depends on the control: the main button of a page, one
 * of several choices, or the item that the buttons below act on. */
typedef enum { MAIN_BUTTON, CHOICE, ITEM, PLAIN } Selection;
static Selection selection(const char *action) {
    static const char *const items[] = {"slot:", "mapping_set:", "part:", "timezone_pick:"};
    static const char *const choices[] = {
        "step:",  "filter:",   "temp_draft:", "unit:",
        "parts:", "key_shift", "skip_pick:",  "{\"action\":\"preference\""};
    for (unsigned i = 0; i < sizeof(items) / sizeof(items[0]); i++)
        if (starts(action, items[i]))
            return ITEM;
    for (unsigned i = 0; i < sizeof(choices) / sizeof(choices[0]); i++)
        if (starts(action, choices[i]))
            return CHOICE;
    if (!strcmp(action, "usb_format")) /* Erases the drive: not the obvious thing to tap. */
        return PLAIN;
    return MAIN_BUTTON;
}

static void recolor(lv_obj_t *object, lv_color_t color) {
    if (lv_obj_check_type(object, &lv_img_class))
        lv_obj_set_style_img_recolor(object, color, 0);
    else if (lv_obj_check_type(object, &lv_label_class))
        lv_obj_set_style_text_color(object, color, 0);
}

/* Captions as large as fits in the button. */
static void enlarge(lv_obj_t *button) {
    lv_obj_t *caption = lv_obj_get_child(button, 0);
    int room = lv_obj_get_style_width(button, 0) - 20, height = lv_obj_get_style_height(button, 0);
    if (!caption || !lv_obj_check_type(caption, &lv_label_class) || height < 50)
        return;
    const char *words = lv_label_get_text(caption);
    if (!*words || strchr(words, '\n'))
        return;
    const lv_font_t *const fonts[] = {&font_ui_22, &font_ui_20, &font_ui_18};
    for (int i = height < 60; i < 3; i++)
        if (lv_txt_get_width(words, strlen(words), fonts[i], 0, LV_TEXT_FLAG_NONE) <= room) {
            lv_obj_set_style_text_font(caption, fonts[i], 0);
            return;
        }
}

static bool in_dialog(lv_obj_t *object) {
    for (; object; object = lv_obj_get_parent(object))
        if (app.overlay && object == app.overlay)
            return true;
    return false;
}

/* A locked answer in a dialog: words that can still be read, in an outline. */
static void hollow(lv_obj_t *button) {
    lv_obj_set_style_bg_color(button, rgb(LOOK_PANEL), LV_STATE_DISABLED);
    lv_obj_set_style_opa(button, LV_OPA_COVER, LV_STATE_DISABLED);
    lv_obj_set_style_outline_width(button, 2, LV_STATE_DISABLED);
    lv_obj_set_style_outline_pad(button, -2, LV_STATE_DISABLED);
    lv_obj_set_style_outline_color(button, rgb(LOOK_OFF), LV_STATE_DISABLED);
}

static void fill(lv_obj_t *button, lv_color_t color) {
    lv_obj_set_style_bg_color(button, color, 0);
    lv_obj_set_style_border_color(button, color, 0);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(button); i++)
        recolor(lv_obj_get_child(button, i), rgb(light(color) ? LOOK_BACK : LOOK_LIGHT));
    if (light(color)) {
        /* Fading dark words on a light button would make them unreadable. */
        lv_obj_set_style_opa(button, 140, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(button, rgb(LOOK_PANEL), LV_STATE_DISABLED);
        if (in_dialog(button))
            hollow(button);
    }
    lv_obj_set_style_bg_color(button, lv_color_mix(lv_color_white(), color, 90), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, lv_color_mix(lv_color_white(), color, 90),
                                  LV_STATE_PRESSED);
}

/* The words of a light button follow its lock: dark on the light fill, light on
 * the dark one it has while locked. */
void look_blocked(lv_obj_t *button) {
    lv_style_value_t locked;
    if (lv_obj_get_local_style_prop(button, LV_STYLE_BG_COLOR, &locked,
                                    LV_PART_MAIN | LV_STATE_DISABLED) != LV_RES_OK)
        return;
    bool blocked = lv_obj_has_state(button, LV_STATE_DISABLED);
    lv_color_t ink = rgb(blocked ? in_dialog(button) ? LOOK_GRAY : LOOK_LIGHT
                         : light(lv_obj_get_style_bg_color(button, 0)) ? LOOK_BACK
                                                                       : LOOK_LIGHT);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(button); i++) {
        lv_obj_t *child = lv_obj_get_child(button, i);
        lv_color_t now = lv_obj_check_type(child, &lv_img_class)
                             ? lv_obj_get_style_img_recolor(child, 0)
                             : lv_obj_get_style_text_color(child, 0);
        if (now.full != ink.full)
            recolor(child, ink);
    }
}

/* What cannot be undone looks different from every other button, whatever the
 * colors are: black with a white outline. It is never the bright one. */
void look_loses(lv_obj_t *button) {
    fill(button, rgb(LOOK_BACK));
    outline(button);
    lv_obj_set_style_opa(button, 140, LV_STATE_DISABLED);
    if (in_dialog(button))
        hollow(button);
}

/* Words at the right end of a page's title. */
void look_header_note(lv_obj_t *label) {
    lv_obj_add_flag(label, PLACED);
    lv_obj_set_x(label, GRID_WIDTH - 20 - lv_obj_get_style_width(label, 0));
    lv_obj_set_style_text_font(label, &font_ui_18, 0);
    lv_obj_set_y(label, GRID_TOP + (GRID_HEAD - font_ui_18.line_height) / 2);
}

void look_button(lv_obj_t *button, const char *action, bool selected) {
    fill(button, rgb(on_panel(button) ? LOOK_TILE : LOOK_PANEL));
    enlarge(button);
    if (action && !strcmp(action, "update_sections"))
        lv_obj_set_ext_click_area(button, 12);
    if (action && !strcmp(action, "update_check")) { /* It stands in the header. */
        lv_obj_set_pos(button, GRID_WIDTH - 72, GRID_TOP + 4);
        lv_obj_set_size(button, 68, 56);
        lv_obj_set_ext_click_area(button, GRID_TOP);
        lv_obj_set_style_border_width(button, 0, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_STATE_PRESSED);
        lv_obj_add_flag(button, PLACED);
        lv_obj_center(lv_obj_get_child(button, 0));
    }
    lv_obj_set_style_outline_width(button, 0, 0);
    if (!selected || lv_obj_get_parent(button) == app.nav)
        return;
    Selection meaning = selection(action ? action : "");
    if (meaning == ITEM)
        outline(button);
    else if (meaning != PLAIN)
        fill(button, meaning == CHOICE ? rgb(LOOK_LIGHT) : app.accent);
}

/* Text and icons are dark on anything light. */
lv_color_t look_ink(lv_obj_t *parent, lv_color_t color) {
    bool bright = lv_obj_get_style_bg_opa(parent, 0) > LV_OPA_50 &&
                  light(lv_obj_get_style_bg_color(parent, 0));
    return bright && light(color) ? rgb(LOOK_BACK) : color;
}

bool look_icon_path(char *path, size_t size, const char *name, int pixels) {
    if (pixels == 96) /* The place of a missing model picture. */
        name = "model";
    if (starts(name, "nav-"))
        pixels = 38;
    snprintf(path, size, "A:%s/look-%s-%d.png", app.assets, name, pixels);
    if (access(path + 2, R_OK)) /* tests/test_look.py checks that this never happens. */
        fprintf(stderr, "Missing icon: %s\n", path + 2);
    return true;
}

void look_toggle(lv_obj_t *track, lv_obj_t *thumb, bool enabled) {
    if (enabled)
        lv_obj_set_style_bg_color(thumb, rgb(light(app.accent) ? LOOK_BACK : LOOK_LIGHT), 0);
    else {
        /* Off is hollow, so the state does not depend on two similar shades. */
        lv_obj_set_style_bg_color(track, rgb(LOOK_PANEL), 0);
        lv_obj_set_style_outline_color(track, rgb(LOOK_OFF), 0);
        lv_obj_set_style_outline_width(track, 3, 0);
        lv_obj_set_style_outline_pad(track, -3, 0);
        lv_obj_set_style_bg_color(thumb, rgb(LOOK_OFF), 0);
        lv_obj_set_style_transform_width(thumb, -5, 0);
        lv_obj_set_style_transform_height(thumb, -5, 0);
    }
}

/* The two-part switch: a light half with dark words is the choice in effect. */
void look_segment(lv_obj_t *track, int chosen, bool available) {
    if (chosen < 0)
        return;
    lv_obj_set_style_bg_color(lv_obj_get_child(track, 0), rgb(available ? LOOK_LIGHT : LOOK_GRAY),
                              0);
    lv_obj_set_style_text_color(lv_obj_get_child(track, chosen + 1), rgb(LOOK_BACK), 0);
}

/* Disabled, but only because it is a label. */
void look_solid(lv_obj_t *object) {
    lv_obj_set_style_opa(object, LV_OPA_COVER, LV_STATE_DISABLED);
}

void look_scroll(lv_obj_t *area) {
    /* The original lists start and end at slightly different heights. */
    if (lv_obj_get_parent(area) == app.content) {
        int top = lv_obj_get_style_y(area, 0), bottom = top + lv_obj_get_style_height(area, 0);
        if (top >= 77 && (top - 77) % 96 < 23)
            top = GRID_BODY + (top - 77) / 96 * 96;
        bottom = bottom > 440 ? HEIGHT - 12 : bottom > 366 && bottom < 392 ? GRID_ROW - 8 : bottom;
        lv_obj_set_y(area, top);
        lv_obj_set_height(area, bottom - top);
    }
    lv_obj_set_style_width(area, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(area, rgb(LOOK_GRAY), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(area, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(area, 2, LV_PART_SCROLLBAR);
}

/* ---- Building blocks ---- */

void look_placed(lv_obj_t *object) {
    lv_obj_add_flag(object, PLACED);
}

void look_page(void) {
    lv_obj_set_pos(app.content, 0, 0);
    lv_obj_set_size(app.content, WIDTH, HEIGHT);
}

lv_obj_t *look_card(int x, int y, int width, int height) {
    lv_obj_t *card = box(app.content, x, y, width, height, false);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(card, PLACED);
    return card;
}

void look_symbol(lv_obj_t *parent, const char *name, int center_x, int center_y, int size,
                 unsigned color) {
    icon(parent, name, center_x - size / 2, center_y - size / 2, size,
         rgb(color == LOOK_GRAY ? LOOK_ICON : color));
}

lv_obj_t *look_text(lv_obj_t *parent, const char *value, int x, int y, int width,
                    const lv_font_t *font, unsigned color, lv_text_align_t align) {
    lv_obj_t *label = text(parent, value, x, y, width, font, false);
    lv_obj_set_style_text_color(label, look_ink(parent, rgb(color)), 0);
    lv_obj_set_style_text_align(label, align, 0);
    lv_obj_set_height(label, font->line_height);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    return label;
}

lv_obj_t *look_tile(const char *icon, const char *label, int x, int y, int width, int height,
                    const char *action, LookTile kind) {
    lv_obj_t *tile =
        button(app.content, "", x, y, width, height, action, kind == TILE_MAIN && action);
    lv_obj_set_style_border_width(tile, 0, 0);
    lv_obj_add_flag(tile, PLACED);
    lv_obj_set_ext_click_area(tile, 4);
    if (kind == TILE_LOSES)
        look_loses(tile);
    bool two_lines = height >= 80;
    if (icon)
        look_symbol(tile, icon, width / 2, two_lines ? height / 2 - 12 : height / 2, 38,
                    LOOK_LIGHT);
    if (label) {
        const lv_font_t *font = &font_ui_18;
        if (lv_txt_get_width(label, strlen(label), font, 0, LV_TEXT_FLAG_NONE) > width - 10)
            font = &font_ui_16;
        look_text(tile, label, 2, height - 31, width - 4, font, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    }
    return tile;
}

lv_obj_t *look_action(const char *icon, const char *label, int columns_left, int columns,
                      const char *action, LookTile kind) {
    return look_tile(icon, label, GRID_LEFT + GRID_WIDTH + 12 - columns_left * 88, GRID_ROW,
                     columns * 88 - 12, GRID_ROW_HEIGHT, action, kind);
}

lv_obj_t *look_spool(lv_obj_t *parent, int center_x, int center_y, int radius, lv_color_t color,
                     const char *letter) {
    lv_obj_t *spool =
        box(parent, center_x - radius, center_y - radius, radius * 2, radius * 2, false);
    lv_obj_clear_flag(spool, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(spool, radius, 0);
    lv_obj_set_style_bg_color(spool, color, 0);
    lv_obj_set_style_border_color(spool, rgb(LOOK_LIGHT), 0);
    lv_obj_set_style_border_width(spool, 2, 0);
    if (!letter)
        return spool;
    bool two = strlen(letter) > 1;
    int hub = two ? radius * 5 / 8 : radius / 2;
    lv_obj_t *center = box(spool, 0, 0, hub * 2, hub * 2, false);
    lv_obj_clear_flag(center, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(center);
    lv_obj_set_style_radius(center, hub, 0);
    lv_obj_set_style_bg_color(center, rgb(LOOK_BACK), 0);
    lv_obj_set_style_border_color(center, rgb(LOOK_LIGHT), 0);
    lv_obj_set_style_border_width(center, 2, 0);
    const lv_font_t *font = two && radius < 26 ? &font_ui_14
                            : two              ? &font_ui_18
                            : radius > 40      ? &font_ui_28
                            : radius > 28      ? &font_ui_20
                                               : &font_ui_16;
    lv_obj_t *label = text(center, letter, 0, 0, hub * 2, font, false);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    return spool;
}

lv_obj_t *look_bar(lv_obj_t *parent, int x, int y, int width, int percent) {
    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_set_pos(bar, x, y);
    lv_obj_set_size(bar, width, 12);
    for (unsigned part = LV_PART_MAIN; part <= LV_PART_INDICATOR; part += LV_PART_INDICATOR) {
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, part);
        lv_obj_set_style_radius(bar, 6, part);
    }
    lv_obj_set_style_bg_color(bar, rgb(LOOK_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, app.accent, LV_PART_INDICATOR);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_bar_set_value(bar, percent, LV_ANIM_OFF);
    return bar;
}

/* ---- Titles and tabs ---- */

/* The strip at the top. Its x position follows the content area. */
static lv_obj_t *strip(int height) {
    int offset = lv_obj_get_style_x(app.content, 0);
    if (look_in_setup())
        return look_card(WIZARD_LEFT - offset, GRID_TOP, WIZARD_WIDTH, height);
    return look_card(GRID_LEFT - offset, GRID_TOP, GRID_WIDTH, height);
}

static lv_obj_t *strip_button(lv_obj_t *bar, int x, int width, const char *action) {
    /* The margin for touches reaches past the strip, to 80 pixels. */
    lv_obj_add_flag(bar, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_t *target = button(bar, "", x, 4, width, 56, action, false);
    lv_obj_set_pos(target, x, 4);
    lv_obj_set_size(target, width, 56);
    lv_obj_set_ext_click_area(target, GRID_TOP);
    lv_obj_set_style_radius(target, 11, 0);
    lv_obj_set_style_border_width(target, 0, 0);
    return target;
}

bool look_header(const char *title) {
    const int height = GRID_HEAD;
    lv_obj_t *bar = strip(height);
    lv_obj_t *back = strip_button(bar, 2, 64, "back");
    lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(back, LV_OPA_COVER, LV_STATE_PRESSED);
    look_symbol(back, "back", 32, 28, 34, LOOK_LIGHT);
    look_text(bar, title, 76, (height - font_ui_25.line_height) / 2, GRID_WIDTH - 92, &font_ui_25,
              LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    if (look_in_setup()) /* Still the fifth of its six steps. */
        look_step_marks(bar, WIZARD_WIDTH - 22, height / 2, 4, 6);
    return true;
}

/* The open tab shows its icon and name, the others only their icon. With two
 * or three tabs there is room for every name. */
bool look_tabs(const char *items[][3], int count, const char *selected, bool control) {
    /* The print files share their page with the picture of the chosen one. */
    bool files = !strcmp(items[0][0], "files") && !strcmp(selected, "files");
    lv_obj_t *bar = files ? look_card(0, GRID_TOP, GRID_RIGHT_WIDTH, GRID_HEAD) : strip(GRID_HEAD);
    int total = files ? GRID_RIGHT_WIDTH : GRID_WIDTH;
    const lv_font_t *font = &font_ui_22;
    bool names = count < 4;
    int wide = names ? total / count : 192;
    int narrow = names ? wide : (total - wide) / (count - 1);
    int x = 0;
    for (int i = 0; i < count; i++) {
        const char **item = items[i];
        bool browser = !strcmp(items[0][0], "files");
        const char *caption = browser                    ? i ? "Videos" : "Prints"
                              : !strcmp(item[0], "heat") ? "Heat"
                                                         : item[1];
        bool active = !strcmp(item[0], selected);
        int width = active ? wide : narrow;
        char action[100];
        snprintf(action, sizeof(action), "route:%s", item[0]);
        bool blocked = *ui_control_reason(action);
        lv_obj_t *tab = strip_button(bar, x + 4, width - 8, action);
        if (!active)
            lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        lv_obj_set_style_opa(tab, LV_OPA_COVER, LV_STATE_DISABLED);
        const char *symbol = control && !strcmp(item[0], "filament") && !B("status.k2_cfs.fitted")
                                 ? "disc-3"
                             : !strcmp(item[0], "hardware") ? "chip"
                             : !strcmp(item[0], "system")   ? "information"
                             : browser && !i                ? "model"
                                                            : item[2];
        unsigned color = blocked ? LOOK_OFF : active ? LOOK_LIGHT : LOOK_GRAY;
        lv_point_t name = {0, 0};
        if (active || names)
            lv_txt_get_size(&name, caption, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        int start = (width - 8 - 34 - (name.x ? 10 + name.x : 0)) / 2;
        look_symbol(tab, symbol, start + 17, 28, 34, color);
        if (name.x)
            look_text(tab, caption, start + 44, (56 - font->line_height) / 2, name.x + 2, font,
                      color, LV_TEXT_ALIGN_LEFT);
        if (blocked) {
            lv_obj_t *badge = box(tab, start + 22, 28, 26, 26, false);
            lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_radius(badge, 13, 0);
            lv_obj_set_style_border_width(badge, 0, 0);
            look_symbol(badge, "lock", 13, 13, 22, LOOK_LIGHT);
        }
        x += width;
    }
    return true;
}

/* ---- Navigation ---- */

static const char *status_word(const char *caption) {
    static const char *const words[][2] = {
#define STATUS_WORD(caption, word) {caption, word},
#include "icons.def"
#undef STATUS_WORD
    };
    for (unsigned i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (!strcmp(words[i][0], caption))
            return words[i][1];
    return caption;
}

/* The page that a page opened from there belongs to; -1 for all others. */
static int nav_owner(void) {
    return starts(app.route, "refill")                                     ? 1
           : !strcmp(app.route, "history") || !strcmp(app.route, "errors") ? 0
                                                                           : -1;
}

/* navigation() has already chosen the pages, locks, status and its target. This
 * only redraws what it made: four pages, then at most one status. */
void look_nav(void) {
    if (!app.nav)
        return;
    if (look_in_setup()) { /* Setup has no other pages to go to, only its own Back. */
        lv_obj_del(app.nav);
        app.nav = NULL;
        return;
    }
    lv_obj_set_style_border_width(app.nav, 0, 0);
    lv_obj_set_style_bg_color(app.nav, rgb(LOOK_BACK), 0);
    lv_obj_set_style_bg_opa(app.nav, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(app.screen, rgb(LOOK_BACK), 0);
    static const char *const names[] = {"nav-house", "nav-printer-3d", "nav-folder-open",
                                        "nav-settings"};
    for (unsigned i = 0; i < 4 && i < lv_obj_get_child_cnt(app.nav); i++) {
        lv_obj_t *page = lv_obj_get_child(app.nav, i);
        bool open = nav_owner() < 0 ? lv_obj_get_style_bg_opa(page, 0) > 0 : nav_owner() == (int)i;
        lv_obj_set_style_bg_opa(page, open ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        bool locked = lv_obj_has_state(page, LV_STATE_DISABLED);
        lv_obj_set_pos(page, 10, 12 + i * 84);
        lv_obj_set_size(page, 64, 64);
        lv_obj_set_ext_click_area(page, 10);
        lv_obj_set_style_bg_color(page, rgb(LOOK_TILE), 0);
        lv_obj_set_style_opa(page, LV_OPA_COVER, LV_STATE_DISABLED);
        /* Every button starts with a caption, here an empty one, then the icon. */
        lv_obj_del(lv_obj_get_child(page, 1));
        look_symbol(page, names[i], 32, 32, 38, open ? LOOK_LIGHT : locked ? LOOK_OFF : LOOK_GRAY);
        if (locked && !open) {
            lv_obj_t *badge = box(page, 38, 38, 28, 28, false);
            lv_obj_clear_flag(badge, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_radius(badge, 14, 0);
            lv_obj_set_style_border_width(badge, 0, 0);
            look_symbol(badge, "lock", 14, 14, 22, LOOK_LIGHT);
        }
        if (i == 3 && ui_update_available()) {
            lv_obj_t *dot = lv_obj_get_child(page, 1);
            lv_obj_set_pos(dot, 46, 6);
            lv_obj_set_style_bg_color(dot, rgb(LOOK_LIGHT), 0);
            lv_obj_move_foreground(dot);
        }
    }
    if (lv_obj_get_child_cnt(app.nav) < 5)
        return;
    lv_obj_t *status = lv_obj_get_child(app.nav, 4);
    lv_obj_t *mark = lv_obj_get_child(status, 1), *caption = lv_obj_get_child(status, 2);
    bool problem = lv_obj_check_type(mark, &lv_img_class);
    lv_obj_set_pos(status, 4, 368);
    lv_obj_set_size(status, 76, 100);
    lv_obj_set_ext_click_area(status, 4);
    lv_obj_set_style_opa(status, LV_OPA_COVER, LV_STATE_DISABLED);
    if (problem) {
        /* The only white tile on a normal page. */
        lv_obj_set_style_bg_opa(status, LV_OPA_COVER, 0);
        fill(status, rgb(LOOK_LIGHT));
        lv_obj_del(mark);
        look_symbol(status, "warning", 38, 28, 40, LOOK_LIGHT);
    } else {
        lv_obj_set_pos(mark, 16, 4);
        lv_obj_set_size(mark, 44, 44);
        lv_obj_set_style_arc_width(mark, 4, LV_PART_MAIN);
        lv_obj_set_style_arc_width(mark, 4, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(mark, rgb(LOOK_LIGHT), LV_PART_INDICATOR);
        if (!strcmp(lv_label_get_text(caption), "Brushing\nnozzle"))
            look_symbol(status, "brush", 38, 26, 32, LOOK_LIGHT);
    }
    lv_label_set_long_mode(caption, LV_LABEL_LONG_CLIP); /* Brings back a shortened text. */
    const char *word = status_word(lv_label_get_text(caption));
    lv_obj_set_style_text_font(caption, &font_ui_18, 0);
    lv_obj_set_pos(caption, 0, 58);
    lv_obj_set_size(caption, 76, font_ui_18.line_height);
    lv_label_set_text(caption, word);
}

/* The open file is shown beside the list, which needs its small pictures and
 * updates just as on the page of the list alone. */
const char *look_visible_page(const char *route) {
    return strcmp(route, "file") ? route : "files";
}

/* ---- Page placement ---- */

/* Pages without their own layout were drawn 674 wide. */
enum { ORIGINAL_WIDTH = 674 };

/* "Clean and park" moves the head. Until it has been on the screen for a moment,
 * a tap there was meant for the page before it. */
static struct {
    bool shown;
    uint32_t since;
} hands_out;

bool look_brush_wait(void) {
    return hands_out.shown && lv_tick_elaps(hands_out.since) < 700;
}

/* First setup opens one page of the settings, which has no navigation then. */
bool look_in_setup(void) {
    return !strcmp(app.route, "cartographer") && app.history_count &&
           !strcmp(app.history[app.history_count - 1], "first_run");
}

void look_place(void) {
    if (strcmp(app.route, "nozzle_brush"))
        hands_out.shown = false;
    int left = look_in_setup() ? WIZARD_LEFT : GRID_LEFT;
    lv_obj_set_pos(app.content, left, 0);
    lv_obj_set_size(app.content, WIDTH - left, HEIGHT);
}

static int stretched(int value) {
    return (value * GRID_WIDTH + ORIGINAL_WIDTH / 2) / ORIGINAL_WIDTH;
}

/* A wider row keeps what is at its right edge at the right edge. */
static void widen(lv_obj_t *row, int extra) {
    int width = lv_obj_get_width(row);
    lv_obj_set_width(row, width + extra);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(row); i++) {
        lv_obj_t *child = lv_obj_get_child(row, i);
        if (lv_obj_get_style_align(child, 0) != LV_ALIGN_DEFAULT)
            continue;
        int x = lv_obj_get_style_x(child, 0), size = lv_obj_get_width(child);
        if (x > width / 2)
            lv_obj_set_x(child, x + extra);
        else if (size > width * 7 / 10 && !lv_obj_check_type(child, &lv_img_class))
            lv_obj_set_width(child, size + extra);
    }
}

static void stretch(lv_obj_t *parent) {
    for (unsigned i = 0; i < lv_obj_get_child_cnt(parent); i++) {
        lv_obj_t *child = lv_obj_get_child(parent, i);
        if (lv_obj_has_flag(child, PLACED) || lv_obj_get_style_align(child, 0) != LV_ALIGN_DEFAULT)
            continue;
        int x = lv_obj_get_style_x(child, 0), width = lv_obj_get_width(child);
        bool list = lv_obj_has_flag(child, LV_OBJ_FLAG_SCROLLABLE) &&
                    !lv_obj_check_type(child, &lv_slider_class) && lv_obj_get_child_cnt(child);
        if (width > ORIGINAL_WIDTH - 40) {
            if (list) {
                stretch(child);
                lv_obj_set_width(child, width + GRID_WIDTH - ORIGINAL_WIDTH + 8);
            } else
                widen(child, GRID_WIDTH - ORIGINAL_WIDTH);
            continue;
        }
        lv_obj_set_x(child, stretched(x));
        bool shape = lv_obj_check_type(child, &lv_obj_class);
        if (shape && lv_obj_has_flag(child, LV_OBJ_FLAG_CLICKABLE) && width > 60 &&
            lv_obj_get_height(child) != width)
            lv_obj_set_width(child, stretched(x + width) - stretched(x));
    }
}

/* A newly chosen row is moved into view. After that the list stays where the
 * finger leaves it, although the page may be drawn again. */
static struct {
    lv_obj_t *row;
    char key[120];
} keep;

void look_keep_visible(lv_obj_t *row, const char *key) {
    if (!strcmp(keep.key, key))
        return;
    snprintf(keep.key, sizeof(keep.key), "%s", key);
    keep.row = row;
}

void look_finish(void) {
    if (keep.row) {
        lv_obj_update_layout(app.content);
        lv_obj_scroll_to_view(keep.row, LV_ANIM_OFF);
    }
    keep.row = NULL;
    /* A page with its own layout starts at the screen's corner. */
    if (lv_obj_get_style_x(app.content, 0) != GRID_LEFT)
        return;
    lv_obj_update_layout(app.content);
    stretch(app.content);
}

/* ---- Status pages: faults, bed debris, print problems, nozzle cleaning ---- */

static const char *action_icon(const char *action) {
    static const char *const icons[][2] = {{"restart:", "restart"},
                                           {"brush:CANCEL", "close"},
                                           {"brush:REHEAT", "flame"},
                                           {"brush:DONE", "check"},
                                           {"brush:CLEAN", "check"},
                                           {"brush:START", "play"},
                                           {"route:objects", "skip-object"},
                                           {"cancel_print", "square"},
                                           {"failed_print_cancel", "square"},
                                           {"failed_print_continue", "play"},
                                           {"gcode_prompt_button:0", "restart"},
                                           {"gcode_prompt_button:", "close"},
                                           {"back", "check"}};
    for (unsigned i = 0; action && i < sizeof(icons) / sizeof(icons[0]); i++)
        if (starts(action, icons[i][0]))
            return icons[i][1];
    return "close";
}

static void status_action(const char *label, const char *action, int columns_left, bool main) {
    if (!label)
        return;
    const char *symbol = !strcmp(label, "Back") ? "back" : action_icon(action);
    look_action(symbol, label, columns_left, 2, action, main ? TILE_MAIN : TILE_PLAIN);
}

static lv_obj_t *status_picture(const char *name, int x, int y, int width, int height) {
    char path[1400];
    snprintf(path, sizeof(path), "%s/%s.png", app.assets, name);
    return ui_image_fit(app.content, path, x, y, width, height);
}

/* Klipper's own message is shown as it is, under a title that says what happened. */
/* The name between two pieces of a message. */
static bool named_between(const char *text, const char *before, const char *after, char *name,
                          size_t size) {
    const char *start = strstr(text, before);
    const char *end = start ? strstr(start + strlen(before), after) : NULL;
    if (!end)
        return false;
    start += strlen(before);
    snprintf(name, size, "%.*s", (int)(end - start), start);
    if (*name >= 'a' && *name <= 'z')
        *name -= 'a' - 'A';
    return *name;
}

bool look_known_fault(const char *detail, const char **title, const char **words) {
    static char heading[80], shown[1400];
    char fan[50];
    const char *advice;
    if (named_between(detail, "fan_feedback: ", " stalled — chamber heater emergency stop", fan,
                      sizeof(fan)) ||
        (strstr(detail, "turning off chamber heater") &&
         named_between(detail, "STALL on ", " for ", fan, sizeof(fan)))) {
        snprintf(heading, sizeof(heading), "%s stopped", fan);
        advice = "The chamber heater needs this fan.\n"
                 "1. Switch off the printer and let it cool.\n"
                 "2. Check that the fan turns freely.\n"
                 "3. Switch the printer on.";
    } else if (strstr(detail, " not heating at expected rate") ||
               strstr(detail, "ADC out of range")) {
        snprintf(heading, sizeof(heading), "Heater fault");
        advice = strstr(detail, "ADC out of range")
                     ? "A temperature is outside its limits.\n"
                       "1. Switch off the printer and let it cool.\n"
                       "2. Then check the heater, its sensor and the wiring.\n"
                       "3. Switch the printer on."
                     : "A heater does not heat as expected.\n"
                       "1. Switch off the printer and let it cool.\n"
                       "2. Then check the heater, its sensor and the wiring.\n"
                       "3. Switch the printer on.";
    } else
        return false;
    snprintf(shown, sizeof(shown), "%s\n\nDetails\n%s", advice, detail);
    *title = heading;
    *words = shown;
    return true;
}

const char *look_fault_title(const char *title, bool klipper, bool restart) {
    return restart                                           ? "Restart failed"
           : !klipper                                        ? title
           : !strcmp(S("status.webhooks.state"), "shutdown") ? "Printer stopped"
                                                             : "Printer error";
}

/* Hardware settings are kept until setup applies them, or sent right away. Then
 * the button follows the backend's own answer for that request. */
const char *look_lock(const char *action) {
    return !strcmp(action, "hardware_preview:apply") && !look_in_setup()
               ? "{\"action\":\"hardware_apply\"}"
               : action;
}

/* The bright form of a card, for faults. */
void look_alert(lv_obj_t *card) {
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    fill(card, rgb(LOOK_LIGHT));
    look_symbol(card, "warning", 48, lv_obj_get_style_height(card, 0) / 2, 40, LOOK_LIGHT);
}

/* Shows the words of a page as short pieces. Messages arrive as one text: what
 * happened, then perhaps numbered steps. Returns the height. */
static int status_words(lv_obj_t *area, const char *message, int width, bool steps, int smaller,
                        bool bullets) {
    char *copy = strdup(message), *rest = copy, *line;
    static const lv_font_t *const fonts[] = {&font_ui_28, &font_ui_24, &font_ui_22, &font_ui_20,
                                             &font_ui_18};
    const lv_font_t *title = fonts[smaller];
    const lv_font_t *body = steps ? fonts[smaller > 1 ? smaller + 1 : 3] : title;
    int y = 0;
    bool first = true, raw = false;
    while (copy && (line = strsep(&rest, "\n"))) {
        if (!*line) {
            y += first ? 0 : 10;
            continue;
        }
        if (first && steps && starts(line, "Stopped: ")) {
            line += 9; /* The title already says so. */
            if (*line >= 'a' && *line <= 'z')
                *line -= 'a' - 'A';
        }
        first = false;
        raw |= steps && !strcmp(line, "Details"); /* The original text of a fault, last. */
        bool step =
            steps && !raw && line[0] >= '1' && line[0] <= '9' && line[1] == '.' && line[2] == ' ';
        int left = step || bullets ? 28 : 0;
        if (step) {
            char number[2] = {*line, 0};
            y += 6;
            look_text(area, number, 0, y, 24, body, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
            line += 3;
        } else if (bullets) {
            lv_obj_t *dot = box(area, 6, y + body->line_height / 2 - 4, 8, 8, false);
            lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_radius(dot, 4, 0);
            lv_obj_set_style_bg_color(dot, rgb(LOOK_GRAY), 0);
            lv_obj_set_style_border_width(dot, 0, 0);
        }
        lv_obj_t *label = text(area, line, left, y, width - left,
                               raw              ? &font_ui_18
                               : steps && !step ? title
                                                : body,
                               raw);
        lv_obj_update_layout(label);
        y += lv_obj_get_height(label) + (bullets ? 8 : 0);
    }
    free(copy);
    return y;
}

static struct {
    lv_obj_t *hot, *clock;
} cleaning;

/* Brushing: the time left, what to do, and below it what else is possible. */
static void brushing_words(const char *message, int left, int width) {
    char *copy = strdup(message);
    char *note = copy ? strstr(copy, "\n\n") : NULL;
    if (note) {
        *note = 0;
        note += 2;
    }
    look_symbol(app.content, "pending", left + 40, GRID_BODY + 44, 40, LOOK_GRAY);
    cleaning.clock = look_text(app.content, "", left + 72, GRID_BODY + 6, 220, &font_look_60,
                               LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *area = scroll_area(GRID_BODY + 88, GRID_BODY + GRID_BODY_HEIGHT - 6);
    lv_obj_set_pos(area, left + 18, GRID_BODY + 88);
    lv_obj_set_size(area, width - 24, GRID_BODY_HEIGHT - 94);
    /* The white label at the top says that it is hot. */
    status_words(area, copy ? copy + (starts(copy, "HOT! ") ? 5 : 0) : message, width - 40, false,
                 3, true);
    if (note) {
        lv_obj_t *card = look_card(GRID_LEFT, GRID_ROW, GRID_LEFT_WIDTH, GRID_ROW_HEIGHT);
        look_symbol(card, "cool", 40, GRID_ROW_HEIGHT / 2, 36, LOOK_GRAY);
        lv_obj_t *label = text(card, note, 76, 0, GRID_LEFT_WIDTH - 88, &font_ui_20, false);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 76, 0);
    }
    free(copy);
}

bool look_status(const StatusScreen *screen) {
    bool hands = screen->brush == BRUSH_HANDS_CLEAR;
    if (hands && !hands_out.shown)
        hands_out.since = lv_tick_get();
    hands_out.shown = hands;
    look_page();
    memset(&cleaning, 0, sizeof(cleaning));
    /* Nozzle cleaning is a normal page; everything else here is a problem. */
    bool problem = !screen->live_line;
    lv_obj_t *head_strip = look_card(GRID_LEFT, GRID_TOP, GRID_WIDTH, GRID_HEAD);
    if (problem)
        look_alert(head_strip);
    look_text(head_strip, screen->title, problem ? 82 : 20,
              (GRID_HEAD - font_ui_30.line_height) / 2, problem ? GRID_WIDTH - 100 : 340,
              &font_ui_30, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);

    const int size = GRID_BODY_HEIGHT;
    if (!screen->brush)
        look_card(GRID_LEFT, GRID_BODY, size, size);
    bool located =
        location_picture(app.content, screen->place, GRID_LEFT, GRID_BODY, size, size, true);
    if (screen->brush) {
        look_card(GRID_LEFT, GRID_BODY, size, size);
        brush_picture(app.content, GRID_LEFT, GRID_BODY, size, screen->brush);
    } else if (!located) {
        /* The overlays belong to a 271 pixel picture at (-3, 71). */
        int left = GRID_LEFT + (size - 264) / 2 + 3, top = GRID_BODY + (size - 264) / 2 - 71;
        status_picture("status-printer-base", left - 3, top + 71, 264, 264);
        /* A broken chain only where the connection is the problem. */
        const char *state = S("status.webhooks.state");
        bool cable = presentation_cable_fault();
        if (screen->overlay && !cable && !strcmp(screen->overlay, "status-connection-overlay") &&
            (!strcmp(state, "error") || !strcmp(state, "shutdown")))
            look_symbol(app.content, "warning", left + 132, top + 71 + 142, 72, LOOK_LIGHT);
        else if (screen->overlay)
            status_picture(screen->overlay, left + screen->overlay_x * 264 / 271,
                           top + 2 + (screen->overlay_y - 12) * 264 / 271,
                           screen->overlay_width * 264 / 271, screen->overlay_height * 264 / 271);
        if (screen->toolhead_overlay)
            status_picture(screen->toolhead_overlay, left + 116, top + 107, 28, 30);
    }

    int left = GRID_LEFT + size + GRID_GAP, width = GRID_WIDTH - size - GRID_GAP;
    look_card(left, GRID_BODY, width, size);
    bool brushing = screen->brush == BRUSH_STROKES;
    if (brushing)
        brushing_words(screen->detail, left, width);
    else {
        lv_obj_t *area = scroll_area(GRID_BODY + 14, GRID_BODY + size - 14);
        lv_obj_set_pos(area, left + 18, GRID_BODY + 14);
        lv_obj_set_size(area, width - 24, size - 28);
        char *brief = located ? location_short_message(screen->detail) : NULL;
        const char *words = look_words(brief ? brief : screen->detail);
        char *shown = strdup(words);
        bool steps = shown && strstr(shown, "\n1. ");
        /* As large as fits; what does not fit at the smallest size scrolls. */
        for (int smaller = steps; shown && smaller < 4; smaller++) {
            lv_obj_clean(area);
            int height = status_words(area, shown, width - 40, steps, smaller, false);
            if (height > size - 28)
                continue;
            if (!steps) { /* A short message stands in the middle, next to the picture. */
                lv_obj_set_y(area, GRID_BODY + (size - height) / 2);
                lv_obj_set_height(area, height);
            }
            break;
        }
        free(shown);
        free(brief);
    }

    bool three = screen->tertiary_label != NULL;
    if (brushing) { /* One column each, next to the note on the left. */
        look_action(action_icon(screen->secondary_action), screen->secondary_label, 4, 1,
                    screen->secondary_action, TILE_PLAIN);
        look_action(action_icon(screen->tertiary_action), screen->tertiary_label, 3, 1,
                    screen->tertiary_action, TILE_PLAIN);
    } else {
        status_action(screen->secondary_label, screen->secondary_action, three ? 6 : 4, false);
        status_action(screen->tertiary_label, screen->tertiary_action, 4, false);
    }
    /* Stopping is always possible, but it is not the next step. */
    bool main = !screen->no_main_button &&
                !(screen->primary_action && !strcmp(screen->primary_action, "brush:CANCEL"));
    /* "Done" was at the right end a moment ago, so that place stays empty then. */
    status_action(screen->primary_label, screen->primary_action, hands ? 6 : 2, main);
    return true;
}

/* Updates and lost connections, without the navigation. */
bool look_progress_screen(const char *title, const PresentationPolicy *policy) {
    hands_out.shown = false;
    PresentationStage stage = policy->stage;
    bool complete = stage == PRESENTATION_PACKAGE_COMPLETE;
    bool logs = stage == PRESENTATION_LOG_EXPORT, reboot = stage == PRESENTATION_SYSTEM_REBOOT;
    look_full_screen(logs     ? "usb"
                     : reboot ? "power"
                              : NULL,
                     title, policy->detail, !complete, complete ? "OK" : NULL, "packages_ok");
    if (logs || reboot)
        return true;
    if (complete || stage == PRESENTATION_PACKAGE_UPDATE || stage == PRESENTATION_FIRMWARE_UPDATE) {
        status_picture("status-printer-base", 32, 90, 300, 300);
        if (complete)
            look_symbol(app.content, "check", 182, 262, 72, LOOK_LIGHT);
        else
            status_picture("package-delivery-136", 111, 234, 144, 83);
    } else {
        status_picture("status-touchscreen-base", 27, 148, 310, 183);
        status_picture("status-connection-overlay", 118, 204, 128, 72);
    }
    return true;
}

/* The temperature while cleaning by hand: dark on white, because the nozzle is
 * hot. The original's one-line label stays, hidden, for its own updates. */
void look_brush_live(void) {
    const char *stage = S("status.nozzle_brush.stage");
    lv_obj_add_flag(app.brush_live, LV_OBJ_FLAG_HIDDEN);
    if (strcmp(stage, "heating") && strcmp(stage, "brushing") && strcmp(stage, "hands_clear"))
        return;
    const int width = 200;
    lv_obj_t *pill =
        box(app.content, GRID_LEFT + GRID_WIDTH - width - 4, GRID_TOP + 4, width, 56, false);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(pill, 11, 0);
    lv_obj_set_style_border_width(pill, 0, 0);
    fill(pill, rgb(LOOK_LIGHT));
    look_symbol(pill, "flame", 28, 28, 30, LOOK_LIGHT);
    cleaning.hot = look_text(pill, "", 50, (56 - font_ui_24.line_height) / 2, width - 56,
                             &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_status_refresh();
}

static void show(lv_obj_t *label, const char *value) {
    if (label && strcmp(lv_label_get_text(label), value))
        lv_label_set_text(label, value);
}

void look_status_refresh(void) {
    if (!app.brush_live)
        return;
    char value[40];
    double now = N("status.extruder.temperature");
    int left = (int)N("status.nozzle_brush.remaining");
    if (!strcmp(S("status.nozzle_brush.stage"), "heating"))
        snprintf(value, sizeof(value), "%.0f° → %.0f°", now, N("status.nozzle_brush.target"));
    else
        snprintf(value, sizeof(value), "Hot %.0f°", now);
    show(cleaning.hot, value);
    snprintf(value, sizeof(value), "%d:%02d", left / 60, left % 60);
    show(cleaning.clock, value);
}
