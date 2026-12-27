/* Shared parts of plain pages: setting rows, choices, the tiles at the bottom,
 * messages and dialogs. The original functions in ui.c hand over to these, so a
 * page that only uses them gets the new layout without a page of its own. */
#define _DEFAULT_SOURCE
#define LOOK_OWN_PALETTE
#include "../screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A tile or dialog button that shares its row with the others. */
#define IN_ROW LV_OBJ_FLAG_USER_4
#define MAIN_TILE LV_OBJ_FLAG_USER_2
enum { MARGIN = 12, DIALOG_BUTTON = 68, ANSWER_ICON = 38, RIGHT_EDGE = GRID_LEFT + GRID_WIDTH };

static bool same(const char *a, const char *b) {
    return a && b && !strcmp(a, b);
}

static bool starts(const char *value, const char *start) {
    return value && !strncmp(value, start, strlen(start));
}

static int width_of(const char *words, const lv_font_t *font) {
    words = look_words(words);
    return lv_txt_get_width(words, strlen(words), font, 0, LV_TEXT_FLAG_NONE);
}

/* The largest of these sizes in which the words fit on one line. */
const lv_font_t *look_fitting(const char *words, int width, int largest) {
    static const lv_font_t *const fonts[] = {&font_ui_24, &font_ui_22, &font_ui_20, &font_ui_18};
    int i = largest >= 24 ? 0 : largest >= 22 ? 1 : largest >= 20 ? 2 : 3;
    while (i < 3 && width_of(words, fonts[i]) > width)
        i++;
    return fonts[i];
}

static int height_of(const char *words, const lv_font_t *font, int width) {
    lv_point_t size;
    lv_txt_get_size(&size, look_words(words), font, 0, 0, width, LV_TEXT_FLAG_NONE);
    return size.y;
}

static void still(lv_obj_t *object) {
    lv_obj_clear_flag(object, LV_OBJ_FLAG_CLICKABLE);
}

/* Where the content area starts on the screen. */
static int origin(void) {
    return lv_obj_get_style_x(app.content, 0);
}

/* Guided steps use the whole width, because the navigation is hidden. */
static bool guided(void) {
    return !strcmp(app.route, "first_run") || !strcmp(app.route, "bed_screw") || look_in_setup();
}

/* ---- Icons for what a row, tile or message is about ---- */

static const char *row_icon(const char *label) {
    static const char *const icons[][2] = {
#define ROW_ICON(label, name) {label, name},
#include "icons.def"
#undef ROW_ICON
    };
    for (unsigned i = 0; label && i < sizeof(icons) / sizeof(icons[0]); i++)
        if (!strcmp(icons[i][0], label))
            return icons[i][1];
    return NULL;
}

static const char *tile_icon(const char *label, const char *action) {
    static const char *const icons[][2] = {
#define TILE_ICON(start, name) {start, name},
#include "icons.def"
#undef TILE_ICON
    };
    if (same(label, "Back"))
        return "back";
    if (same(label, "Cancel") || same(label, "Close"))
        return "close";
    if (same(label, "Save"))
        return "save";
    for (unsigned i = 0; action && i < sizeof(icons) / sizeof(icons[0]); i++)
        if (starts(action, icons[i][0]))
            return icons[i][1];
    return "check";
}

static const char *page_icon(void) {
    static const char *const icons[][2] = {
#define PAGE_ICON(route, name) {route, name},
#include "icons.def"
#undef PAGE_ICON
    };
    for (unsigned i = 0; i < sizeof(icons) / sizeof(icons[0]); i++)
        if (!strcmp(icons[i][0], app.route))
            return icons[i][1];
    return "information";
}

/* ---- Setting rows ---- */

/* The original pages start their rows a little higher or lower each time. */
static int settled(lv_obj_t *parent, int y) {
    const int pitch = LOOK_ROW + GRID_GAP;
    return parent == app.content && y >= 78 ? GRID_BODY + (y - 78) / pitch * pitch : y;
}

lv_obj_t *look_row(lv_obj_t *parent, int x, int y, int width, const char *action) {
    lv_obj_t *row = action ? button(parent, "", x, y, width, LOOK_ROW, action, false)
                           : box(parent, x, y, width, LOOK_ROW, false);
    lv_obj_set_style_border_width(row, 0, 0);
    if (!action)
        still(row);
    look_placed(row);
    return row;
}

/* Icon and name of a row; returns where the name ends. */
int look_row_name(lv_obj_t *row, const char *icon_name, const char *name, const char *note,
                  int width) {
    int left = 20;
    if (icon_name) {
        look_symbol(row, icon_name, 42, LOOK_ROW / 2, 34, LOOK_GRAY);
        left = 78;
    }
    bool two = note && *note;
    const lv_font_t *font = look_fitting(name, width - left, 22);
    int top = (LOOK_ROW - font->line_height - (two ? font_ui_18.line_height + 2 : 0)) / 2;
    look_text(row, name, left, top, width - left, font, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    if (two)
        look_text(row, note, left, top + font->line_height + 2, width - left, &font_ui_18,
                  LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    return left + LV_MIN(width - left, width_of(name, font));
}

void look_switch(lv_obj_t *row, int center_x, bool on, bool available) {
    lv_obj_t *track =
        box(row, center_x - 40, (lv_obj_get_style_height(row, 0) - 44) / 2, 80, 44, false);
    still(track);
    lv_obj_set_style_radius(track, 22, 0);
    /* On is a full bar with its handle at the right, off a hollow one. */
    lv_obj_set_style_bg_color(track, on ? app.accent : lv_color_hex(LOOK_PANEL), 0);
    lv_obj_set_style_border_width(track, on ? 0 : 3, 0);
    lv_obj_set_style_border_color(track, lv_color_hex(LOOK_OFF), 0);
    const int size = on ? 34 : 24;
    lv_obj_t *handle = box(track, 0, 0, size, size, false);
    still(handle);
    lv_obj_align(handle, on ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID, on ? -5 : 7, 0);
    lv_obj_set_style_radius(handle, size / 2, 0);
    lv_obj_set_style_border_width(handle, 0, 0);
    bool dark = on && lv_color_brightness(app.accent) > 120;
    lv_obj_set_style_bg_color(handle,
                              lv_color_hex(dark ? LOOK_BACK
                                           : on ? LOOK_LIGHT
                                                : LOOK_OFF),
                              0);
    if (!available)
        lv_obj_set_style_opa(track, 110, 0);
}

static void two_choices(lv_obj_t *row, int right, const SettingsItem *item) {
    const int width = 304, height = 60, half = width / 2;
    bool available = item->choice_actions[0] || item->choice_actions[1];
    lv_obj_t *track = box(row, right - width, (LOOK_ROW - height) / 2, width, height, false);
    still(track);
    lv_obj_set_style_radius(track, 13, 0);
    lv_obj_set_style_border_width(track, 0, 0);
    lv_obj_set_style_bg_color(track, lv_color_hex(LOOK_BACK), 0);
    for (int i = 0; i < 2; i++) {
        bool chosen = same(item->value, item->choices[i]);
        if (chosen) {
            lv_obj_t *mark = box(track, i * half + 4, 4, half - 8, height - 8, false);
            still(mark);
            lv_obj_set_style_radius(mark, 10, 0);
            lv_obj_set_style_border_width(mark, 0, 0);
            lv_obj_set_style_bg_color(mark, lv_color_hex(available ? LOOK_LIGHT : LOOK_OFF), 0);
        }
        const lv_font_t *font = look_fitting(item->choices[i], half - 14, 20);
        look_text(track, item->choices[i], i * half, (height - font->line_height) / 2, half, font,
                  chosen      ? LOOK_BACK
                  : available ? LOOK_LIGHT
                              : LOOK_GRAY,
                  LV_TEXT_ALIGN_CENTER);
        if (!item->choice_actions[i])
            continue;
        /* Each half can be tapped over the full height of the row. */
        lv_obj_t *target = button(row, "", right - width + i * half, 0, half, LOOK_ROW,
                                  item->choice_actions[i], false);
        lv_obj_set_style_border_width(target, 0, 0);
        lv_obj_set_style_bg_opa(target, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(target, 50, LV_STATE_PRESSED);
    }
}

static lv_obj_t *setting(lv_obj_t *parent, int x, int y, int width, const SettingsItem *item) {
    lv_obj_t *row = look_row(parent, x, settled(parent, y), width, item->action);
    int right = width - 20;
    const char *value = item->value;
    bool leads = item->kind == SETTINGS_ITEM_SUBMENU || item->kind == SETTINGS_ITEM_ACTION;
    if (leads) {
        const char *trailing = item->trailing_icon ? item->trailing_icon : "chevron-right";
        look_symbol(row, trailing, right - 12, LOOK_ROW / 2, item->trailing_icon ? 24 : 28,
                    LOOK_GRAY);
        right -= 40;
        if (item->accent_icon) {
            icon(row, item->accent_icon, right - 28, (LOOK_ROW - 28) / 2, 28, app.accent);
            right -= 40;
        }
        if (item->status_icon)
            value = "Connected";
    }
    int room = right;
    if (item->kind == SETTINGS_ITEM_TOGGLE) {
        look_switch(row, right - 40, item->enabled, item->action != NULL);
        room -= 96;
    } else if (item->kind == SETTINGS_ITEM_SELECTOR) {
        two_choices(row, right, item);
        room -= 320;
    }
    if (item->help_action)
        room -= 56;
    int end = look_row_name(row, item->leading_icon ? item->leading_icon : row_icon(item->label),
                            item->label, item->subtitle, room);
    if (item->help_action) {
        lv_obj_t *help = button(row, "", end + 2, 0, 60, LOOK_ROW, item->help_action, false);
        lv_obj_set_style_border_width(help, 0, 0);
        lv_obj_set_style_bg_opa(help, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(help, 50, LV_STATE_PRESSED);
        look_symbol(help, "question", 30, LOOK_ROW / 2, 28, LOOK_DIM);
        lv_obj_set_ext_click_area(help, 9);
        end += 60;
    }
    if (item->pending) {
        int words = width_of("Not applied", &font_ui_18) + 2;
        bool fits = end + 16 + words <= room;
        if (fits)
            look_text(row, "Not applied", end + 16, (LOOK_ROW - font_ui_18.line_height) / 2, words,
                      &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
        else
            look_symbol(row, "pending", end + 24, LOOK_ROW / 2, 24, LOOK_GRAY);
        end += fits ? words + 16 : 40;
    }
    if (value && !*value)
        value = "—";
    if (value && (leads || item->kind == SETTINGS_ITEM_VALUE)) {
        const lv_font_t *font = look_fitting(value, right - end - 16, leads ? 20 : 22);
        look_text(row, value, end + 16, (LOOK_ROW - font->line_height) / 2, right - end - 16, font,
                  LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
    }
    return row;
}

lv_obj_t *look_setting(lv_obj_t *parent, int y, const SettingsItem *item) {
    return setting(parent, 0, y, guided() ? WIZARD_WIDTH : GRID_WIDTH, item);
}

bool look_setting_pair(lv_obj_t *parent, int y, const SettingsItem *left,
                       const SettingsItem *right) {
    setting(parent, 0, y, GRID_HALF, left);
    setting(parent, GRID_HALF + GRID_GAP, y, GRID_HALF, right);
    return true;
}

/* A row of a list: "›" as its value means that it opens something. */
bool look_list_row(lv_obj_t *parent, int y, const char *label, const char *value,
                   const char *detail, const char *action, lv_obj_t **subtitle) {
    int width = lv_obj_get_style_width(parent, 0);
    width = parent == app.content || width > GRID_WIDTH - 40 ? GRID_WIDTH : width;
    if (app.overlay && parent != app.content)
        width = lv_obj_get_style_width(parent, 0) - 12;
    lv_obj_t *row = look_row(parent, 0, settled(parent, y), width, action);
    bool opens = same(value, "›");
    int right = width - 20;
    if (opens) {
        look_symbol(row, "chevron-right", right - 12, LOOK_ROW / 2, 28, LOOK_GRAY);
        right -= 40;
    } else if (value && *value) {
        int size = LV_MIN(right / 2, width_of(value, &font_ui_22) + 2);
        look_text(row, value, right - size, (LOOK_ROW - font_ui_22.line_height) / 2, size,
                  &font_ui_22, LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
        right -= size + 16;
    }
    bool two = detail && *detail;
    look_row_name(row, row_icon(label), label, detail, right);
    if (subtitle)
        *subtitle = two ? lv_obj_get_child(row, -1) : NULL;
    return true;
}

/* ---- A setting with several values ---- */

bool look_choices(lv_obj_t *parent, int y, const char *title, const SettingsChoice *options,
                  int count) {
    if (count <= 0)
        return true;
    /* Two of these fill a page. */
    const int height = 180, top = parent == app.content && y >= 150 ? GRID_BODY + 192 : GRID_BODY;
    lv_obj_t *card = box(parent, 0, top, GRID_WIDTH, height, false);
    still(card);
    lv_obj_set_style_border_width(card, 0, 0);
    look_placed(card);
    look_symbol(card, row_icon(title) ? row_icon(title) : "settings", 42, 36, 34, LOOK_GRAY);
    look_text(card, title, 78, 36 - font_ui_22.line_height / 2, 560, &font_ui_22, LOOK_LIGHT,
              LV_TEXT_ALIGN_LEFT);
    bool colors = !options[0].label;
    const int width = (GRID_WIDTH - 32 - GRID_GAP * (count - 1)) / count;
    for (int i = 0; i < count; i++) {
        const SettingsChoice *choice = &options[i];
        int x = 16 + i * (width + GRID_GAP);
        lv_obj_t *key = button(card, "", x, colors ? 62 : 68, width, colors ? 72 : 96,
                               choice->action, choice->selected);
        lv_obj_set_style_border_width(key, 0, 0);
        if (!colors) {
            const lv_font_t *font = look_fitting(choice->label, width - 12, 24);
            look_text(key, choice->label, 0, (96 - font->line_height) / 2, width, font, LOOK_LIGHT,
                      LV_TEXT_ALIGN_CENTER);
            continue;
        }
        lv_obj_set_style_bg_color(key, choice->color, 0);
        lv_obj_set_ext_click_area(key, 5);
        if (choice->selected) {
            lv_obj_set_style_outline_color(key, lv_color_hex(LOOK_LIGHT), 0);
            lv_obj_set_style_outline_width(key, 3, 0);
            lv_obj_set_style_outline_pad(key, 3, 0);
            color_check(key, width / 2 - 13, 23);
        }
        if (choice->name)
            look_text(card, choice->name, x - 5, 143, width + 10, &font_ui_18,
                      choice->selected ? LOOK_LIGHT : LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    }
    return true;
}

/* ---- Tiles at the bottom and buttons of a dialog ---- */

/* The message of the open dialog, and how high all of its text is. */
static struct {
    lv_obj_t *frame, *area;
    int words;
} modal_text;

/* The labels are too long for one row: one answer per line, below a message
 * that scrolls in the room that is left. */
static void stack_answers(lv_obj_t *frame, lv_obj_t **answers, int count) {
    enum { GAP = 8 }; /* With the touch margin that makes 76 pixels each. */
    const int top = 76, width = lv_obj_get_style_width(frame, 0) - 2 * MARGIN;
    const int below = 12 + count * (DIALOG_BUTTON + GAP) - GAP + MARGIN;
    int words = LV_MIN(modal_text.words, HEIGHT - 2 * MARGIN - top - below);
    int height = LV_MAX(230, top + words + below);
    lv_obj_set_height(modal_text.area, words);
    lv_obj_set_height(frame, height);
    lv_obj_set_y(frame, (HEIGHT - height) / 2);
    for (int i = 0; i < count; i++) {
        lv_obj_t *label = lv_obj_get_child(answers[i], 0);
        lv_obj_set_pos(answers[i], MARGIN,
                       height - MARGIN - (count - i) * (DIALOG_BUTTON + GAP) + GAP);
        lv_obj_set_width(answers[i], width);
        lv_obj_set_ext_click_area(answers[i], GAP / 2);
        const char *text = lv_label_get_text(label);
        lv_obj_set_style_text_font(label, look_fitting(text, width - 32, 22), 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(label, width - 32);
        lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    }
    lv_obj_update_layout(frame);
}

static void place_row(lv_obj_t *parent) {
    lv_obj_t *shown[8];
    int count = 0;
    for (unsigned i = 0; i < lv_obj_get_child_cnt(parent) && count < 8; i++)
        if (lv_obj_has_flag(lv_obj_get_child(parent, i), IN_ROW))
            shown[count++] = lv_obj_get_child(parent, i);
    if (parent == app.content) {
        int right = RIGHT_EDGE - origin();
        if (guided() && count > 1) /* Back or Cancel stands apart, at the left. */
            lv_obj_set_x(shown[0], WIZARD_LEFT - origin());
        else if (guided() && !lv_obj_has_flag(shown[0], MAIN_TILE))
            right = WIZARD_LEFT - origin() + lv_obj_get_style_width(shown[0], 0);
        for (int i = count - 1; i >= (guided() && count > 1); i--) {
            right -= lv_obj_get_style_width(shown[i], 0);
            lv_obj_set_x(shown[i], right);
            right -= GRID_GAP;
        }
        return;
    }
    int total = lv_obj_get_style_width(parent, 0) - 2 * MARGIN - (count - 1) * GRID_GAP;
    int least = 0;
    for (int i = 0; i < count; i++)
        least += width_of(lv_label_get_text(lv_obj_get_child(shown[i], 0)), &font_ui_18) + 16 +
                 (lv_obj_get_child_cnt(shown[i]) > 1 ? ANSWER_ICON : 0);
    if (least > total && modal_text.frame == parent && parent == app.body) {
        stack_answers(parent, shown, count);
        return;
    }
    int wanted[8], sum = 0;
    for (int i = 0; i < count; i++) {
        const char *words = lv_label_get_text(lv_obj_get_child(shown[i], 0));
        int symbol = lv_obj_get_child_cnt(shown[i]) > 1 ? ANSWER_ICON : 0;
        /* One button does not have to fill the dialog. */
        wanted[i] =
            LV_MAX(width_of(words, &font_ui_22) + symbol + 40, total / LV_MAX(count, 2) * 7 / 10);
        sum += wanted[i];
    }
    if (sum > total) { /* All labels fit when each one gets what it needs at the smallest size. */
        sum = 0;
        for (int i = 0; i < count; i++) {
            wanted[i] = width_of(lv_label_get_text(lv_obj_get_child(shown[i], 0)), &font_ui_18) +
                        16 + (lv_obj_get_child_cnt(shown[i]) > 1 ? ANSWER_ICON : 0);
            sum += wanted[i];
        }
    }
    int spare = count == 1 ? 0 : (total - sum) / LV_MAX(count, 1);
    int x =
        count == 1 ? lv_obj_get_style_width(parent, 0) - MARGIN - LV_MAX(wanted[0], 240) : MARGIN;
    for (int i = 0; i < count; i++) {
        int width = count == 1 ? LV_MAX(wanted[0], 240) : wanted[i] + spare;
        if (count > 1 && i == count - 1)
            width = lv_obj_get_style_width(parent, 0) - MARGIN - x;
        lv_obj_t *label = lv_obj_get_child(shown[i], 0);
        const char *words = lv_label_get_text(label);
        lv_obj_set_x(shown[i], x);
        lv_obj_set_width(shown[i], width);
        lv_obj_set_ext_click_area(shown[i], 5);
        lv_obj_t *symbol = lv_obj_get_child(shown[i], 1);
        const int room = width - (symbol ? ANSWER_ICON : 0) - 16;
        const lv_font_t *font = look_fitting(words, room, 22);
        lv_obj_set_width(label, room);
        lv_obj_set_style_text_font(label, font, 0);
        lv_obj_align(label, LV_ALIGN_CENTER, symbol ? ANSWER_ICON / 2 : 0, 0);
        if (symbol)
            lv_obj_align(symbol, LV_ALIGN_CENTER, -(LV_MIN(room, width_of(words, font)) + 10) / 2,
                         0);
        x += width + GRID_GAP;
    }
    lv_obj_update_layout(parent); /* A touch can arrive before the first frame. */
}

/* A double tap must not answer, whatever the question: its second tap lands where
 * the first one opened the dialog. If the answer is there, the dialog moves to the
 * top or bottom. */
static void answer_away(lv_obj_t *answer) {
    lv_indev_t *input = lv_indev_get_act();
    if (!input)
        return;
    lv_point_t tap;
    lv_indev_get_point(input, &tap);
    lv_obj_t *frame = lv_obj_get_parent(answer);
    const int places[] = {lv_obj_get_style_y(frame, 0), MARGIN,
                          HEIGHT - MARGIN - lv_obj_get_style_height(frame, 0)};
    int best = 0, most = -1;
    for (int i = 0; i < 3; i++) {
        int top = places[i] + lv_obj_get_style_y(answer, 0);
        int distance = tap.y < top ? top - tap.y : LV_MAX(0, tap.y - top - DIALOG_BUTTON);
        if (distance > most && (i == 0 || most < 24)) {
            best = i;
            most = distance;
        }
    }
    lv_obj_set_y(frame, places[best]);
}

/* What cannot be undone gets its own look and an icon. The bright button is the
 * one that changes nothing. */
static void answer_loses(lv_obj_t *answer, const char *symbol) {
    lv_obj_t *parent = lv_obj_get_parent(answer);
    look_symbol(answer, symbol, 14, 14, 28, LOOK_LIGHT);
    look_loses(answer);
    lv_obj_clear_flag(answer, MAIN_TILE);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(parent); i++) {
        lv_obj_t *other = lv_obj_get_child(parent, i);
        if (other == answer || !lv_obj_has_flag(other, IN_ROW))
            continue;
        look_button(other, lv_obj_get_user_data(other), true);
        lv_obj_add_flag(other, MAIN_TILE);
    }
    place_row(parent);
    answer_away(answer);
}

/* Buttons that pages put along the bottom edge become tiles there. Null for any
 * other button. */
lv_obj_t *look_bottom_button(lv_obj_t *parent, const char *label, int y, int height,
                             const char *action, bool selected) {
    if (!label || !*label || starts(label, "icon:") || app.keyboard_visible || app.number_open)
        return NULL;
    bool page = parent == app.content && y >= 340 && height >= 56;
    bool dialog = app.overlay && (parent == app.body || parent == app.release_list) && y >= 270;
    if (!page && !dialog)
        return NULL;
    lv_obj_t *key;
    if (page) {
        int columns = 2;
        while (columns < 8 && width_of(label, &font_ui_18) > columns * 88 - 24)
            columns++;
        /* Another scan is only the next step while there is nothing to choose. */
        if (same(action, "scan_wifi")) {
            bool networks = same(app.route, "networks");
            selected &= networks ? !cJSON_GetArraySize(J("wifi.networks")) : !*S("wifi.ssid");
            if (!networks && !selected)
                label = "Change network";
        }
        key = look_tile(tile_icon(label, action), label, 0, GRID_ROW, columns * 88 - GRID_GAP,
                        GRID_ROW_HEIGHT, action, selected ? TILE_MAIN : TILE_PLAIN);
    } else {
        int bottom = lv_obj_get_style_height(parent, 0) - MARGIN;
        key = button(parent, "", 0, bottom - DIALOG_BUTTON, 100, DIALOG_BUTTON, action, selected);
        lv_obj_set_style_border_width(key, 0, 0);
        lv_label_set_text(lv_obj_get_child(key, 0), look_words(label));
        lv_obj_align(lv_obj_get_child(key, 0), LV_ALIGN_CENTER, 0, 0);
    }
    bool several = false;
    for (unsigned i = 0; selected && i < lv_obj_get_child_cnt(parent); i++) {
        lv_obj_t *other = lv_obj_get_child(parent, i);
        if (other != key && lv_obj_has_flag(other, MAIN_TILE)) {
            several = true;
            look_button(other, lv_obj_get_user_data(other), false);
        }
    }
    if (several) /* A question from the printer does not say which one is the main answer. */
        look_button(key, action, false);
    if (same(action, "update_confirm")) {
        lv_obj_add_flag(key, IN_ROW);
        answer_loses(key, "circle-arrow-up");
        return key;
    }
    lv_obj_add_flag(key, selected ? IN_ROW | MAIN_TILE : IN_ROW);
    place_row(parent);
    look_blocked(key);
    return key;
}

/* ---- Pages with only a message ---- */

/* Everything centered on one panel. Without an icon it shows that it waits. */
static void message_panel(const char *symbol, const char *title, const char *detail, bool tiles) {
    /* Without a title above it the panel starts at the top. */
    const int top = guided() || lv_obj_get_child_cnt(app.content) ? GRID_BODY : GRID_TOP;
    const int height = (tiles ? GRID_BODY_HEIGHT : GRID_FULL_HEIGHT) + GRID_BODY - top;
    const int full = guided() ? WIZARD_WIDTH : GRID_WIDTH, width = full - 80;
    const int left = (guided() ? WIZARD_LEFT : GRID_LEFT) - origin();
    lv_obj_t *card = look_card(left, top, full, height);
    const lv_font_t *font = &font_ui_22;
    int room = height - 72 - 18 - font_ui_28.line_height - 10 - 32;
    if (height_of(detail, font, width) > room)
        font = &font_ui_18;
    int words = *detail ? LV_MIN(room, height_of(detail, font, width)) : 0;
    int heading = height_of(title, &font_ui_28, width);
    int y = (height - 72 - 18 - heading - (words ? words + 10 : 0)) / 2;
    if (symbol)
        look_symbol(card, symbol, full / 2, y + 36, 72, LOOK_GRAY);
    else
        look_spinner(card, full / 2, y + 36, 72);
    y += 72 + 18;
    lv_obj_t *label =
        look_text(card, title, 40, y, width, &font_ui_28, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_height(label, heading);
    if (!words)
        return;
    lv_obj_t *area = lv_obj_create(card);
    lv_obj_remove_style_all(area);
    lv_obj_set_pos(area, 40, y + heading + 10);
    lv_obj_set_size(area, width + 12, words);
    lv_obj_set_scroll_dir(area, LV_DIR_VER);
    look_scroll(area);
    label = text(area, detail, 0, 0, width, font, true);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
}

void look_spinner(lv_obj_t *parent, int center_x, int center_y, int size) {
    lv_obj_t *spinner = lv_spinner_create(parent, 1000, 60);
    lv_obj_set_pos(spinner, center_x - size / 2, center_y - size / 2);
    lv_obj_set_size(spinner, size, size);
    lv_obj_set_style_arc_width(spinner, size / 11, LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, size / 11, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(spinner, lv_color_hex(LOOK_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, app.accent, LV_PART_INDICATOR);
    still(spinner);
}

bool look_message(const char *title, const char *detail, const char *label, const char *action) {
    message_panel(page_icon(), title, detail, label != NULL);
    /* "Back to print" leads to Home, also when nothing prints. */
    if (label && same(action, "route:home") && !app.printing && !app.paused)
        label = "Home";
    if (label)
        look_bottom_button(app.content, label, GRID_ROW, 64, action, true);
    return true;
}

bool look_question(const char *title, const char *detail, const char *left, const char *left_action,
                   const char *right, const char *right_action) {
    message_panel(page_icon(), title, detail, true);
    bool home = same(left_action, "route:home"); /* "Back to print" is the usual way on. */
    look_bottom_button(app.content, left, GRID_ROW, 64, left_action, home);
    look_bottom_button(app.content, right, GRID_ROW, 64, right_action, !home);
    return true;
}

/* A list without entries says so in its middle. */
bool look_empty(lv_obj_t *list, const char *words) {
    lv_obj_t *label = text(list, words, 0, 0, LV_PCT(100), &font_ui_24, true);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    return true;
}

/* The title asks, both answers say what they do. "loses" is the icon of an
 * answer that cannot be undone. The text and the command stay the original's. */
/* This answer only closes the question: a paused print stays paused. */
const char *look_keep(void) {
    return app.paused ? "Keep paused" : "Keep printing";
}

void look_confirm(const char *kind, const char *command) {
    static const struct {
        const char *kind, *title, *stay, *go, *loses;
    } questions[] = {
        {"cancel", "Stop this print?", NULL, "Stop print", "square"},
        {"motors", "Turn motors off?", NULL, "Motors off", "motor-off"},
        {"slot_clear", NULL, NULL, NULL, "restart"},
        {"delete", NULL, NULL, "Delete", "trash-2"},
        {"delete_file", NULL, NULL, "Delete", "trash-2"},
        {"delete_recording", "Delete video?", NULL, "Delete", "trash-2"},
        {"bridge_delete", NULL, NULL, NULL, "trash-2"},
        {"usb_format", "Format USB drive?", NULL, "Format", "trash-2"},
        {"discard", "Discard changes?", "Keep editing", "Discard", "trash-2"},
        {"restart", "Restart Klipper?", NULL, NULL, "restart"},
        {"firmware_restart", "Restart firmware?", NULL, "Restart firmware", "restart"},
        {"system_reboot", "Reboot printer?", NULL, "Reboot", "power"},
        {"boot_set", "Change boot firmware?", NULL, "Change", NULL},
        {"calibrate", "Start calibration?", NULL, NULL, NULL},
        {"save_config", "Save configuration?", NULL, "Save", NULL},
        {"load", "Load from the spool holder?", NULL, "Load", NULL},
        {"wifi_join", "Join this network?", NULL, "Join", NULL},
        {"release", NULL, NULL, NULL, NULL},
    };
    cJSON *request = cJSON_Parse(command);
    if (same(kind, "mesh_profile"))
        kind = jstr(request, "operation", "");
    else if (!*kind)
        kind = command;
    for (unsigned i = 0; i < sizeof(questions) / sizeof(questions[0]); i++) {
        if (!same(kind, questions[i].kind))
            continue;
        const char *title = questions[i].title, *stay = questions[i].stay;
        if (same(kind, "cancel"))
            stay = look_keep();
        char named[160];
        if (same(kind, "wifi_join")) {
            snprintf(named, sizeof(named), "Join \"%s\"?", jstr(request, "ssid", ""));
            title = named;
        }
        if (same(kind, "release") && B("unload_failed") && B("status.k2_cfs.cut_unfinished"))
            title = "Last cut did not finish";
        if (title)
            lv_label_set_text(lv_obj_get_child(app.body, 0), title);
        lv_obj_t *go = NULL;
        for (unsigned j = 0; j < lv_obj_get_child_cnt(app.body); j++) {
            lv_obj_t *answer = lv_obj_get_child(app.body, j);
            const char *action = lv_obj_get_user_data(answer);
            if (!lv_obj_has_flag(answer, IN_ROW))
                continue;
            if (same(action, "confirmed"))
                go = answer;
            const char *words = same(action, "confirmed") ? questions[i].go
                                : same(action, "close")   ? stay
                                                          : NULL;
            if (words)
                lv_label_set_text(lv_obj_get_child(answer, 0), words);
        }
        place_row(app.body);
        if (go && questions[i].loses)
            answer_loses(go, questions[i].loses);
        break;
    }
    /* All answers are side by side, so this keeps every one of them away. */
    for (unsigned i = 0; i < lv_obj_get_child_cnt(app.body); i++)
        if (same(lv_obj_get_user_data(lv_obj_get_child(app.body, i)), "confirmed")) {
            answer_away(lv_obj_get_child(app.body, i));
            break;
        }
    cJSON_Delete(request);
}

/* It decides what starts next time, and one tap is easily made by mistake. */
bool look_boot_question(const char *id, const char *name) {
    char command[80], message[160];
    snprintf(command, sizeof(command), "{\"action\":\"boot_set\",\"id\":\"%s\"}", id);
    snprintf(message, sizeof(message),
             "%s starts the next time the printer is turned on or restarted.", name);
    ui_confirm(message, command);
    return true;
}

bool look_waiting(const char *title, const char *detail) {
    bool empty = !detail || same(detail, "Please wait…");
    message_panel(NULL, title, empty ? "" : detail, false);
    return true;
}

/* The whole screen, without the navigation. With an icon everything is centered
 * on one panel; otherwise the caller draws a picture on the left one. */
void look_full_screen(const char *symbol, const char *title, const char *detail, bool waits,
                      const char *label, const char *action) {
    look_page();
    const int left = symbol ? MARGIN : 364, width = WIDTH - left - MARGIN;
    const int height = label ? 352 : HEIGHT - 2 * MARGIN, room = LV_MIN(width - 60, 560);
    const lv_text_align_t align = symbol ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT;
    if (!symbol)
        look_card(MARGIN, MARGIN, 340, HEIGHT - 2 * MARGIN);
    lv_obj_t *card = look_card(left, MARGIN, width, height);
    int heading = height_of(title, &font_ui_30, room), words = height_of(detail, &font_ui_22, room);
    int x = symbol ? (width - room) / 2 : 30, center = symbol ? width / 2 : 60;
    int y = (height - (symbol ? 92 : 0) - (waits ? 84 : 0) - heading - 12 - words) / 2;
    if (symbol) {
        look_symbol(card, symbol, center, y + 36, 72, LOOK_GRAY);
        y += 92;
    } else if (waits) {
        look_spinner(card, center, y + 30, 60);
        y += 84;
    }
    lv_obj_t *line = look_text(card, title, x, y, room, &font_ui_30, LOOK_LIGHT, align);
    lv_label_set_long_mode(line, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(line, heading);
    lv_obj_set_style_text_align(text(card, detail, x, y + heading + 12, room, &font_ui_22, true),
                                align, 0);
    if (symbol && waits)
        look_spinner(card, center, y + heading + words + 60, 48);
    if (label)
        look_bottom_button(app.content, label, GRID_ROW, 64, action, true);
}

/* ---- Dialogs ---- */

static const char *dialog_icon(const char *title, bool critical) {
    if (strstr(title, "temperature") || strstr(title, "Temperature"))
        return "thermometer";
    if (!strncmp(title, "X offset", 8) || !strncmp(title, "Y offset", 8))
        return *title == 'X' ? "axis-x" : "axis-y";
    static const char *const subjects[][2] = {{"position", "move"},    {"peed", "gauge"},
                                              {"low", "droplets"},     {"offset", "offset"},
                                              {"ackage", "package"},   {"K2 Unlocked ", "package"},
                                              {"where", "mesh-center"}};
    for (unsigned i = 0; i < sizeof(subjects) / sizeof(subjects[0]); i++)
        if (strstr(title, subjects[i][0]))
            return subjects[i][1];
    static const char *const problems[] = {"fail", "stopped", "rror",        "navailable", " fault",
                                           "not ", "nvalid",  "ut of range", "attention"};
    for (unsigned i = 0; i < sizeof(problems) / sizeof(problems[0]); i++)
        if (strstr(title, problems[i]))
            return "warning";
    size_t length = strlen(title);
    if (!critical && ((length && title[length - 1] == '?') || same(title, "Confirm")))
        return "question";
    return "information";
}

static bool spare_line; /* The firmware dialog writes one below its message. */

void look_modal(lv_obj_t *frame, lv_obj_t *label, const char *title, bool critical) {
    lv_obj_set_style_radius(frame, 18, 0);
    lv_obj_set_style_border_width(frame, 0, 0);
    lv_obj_set_style_bg_opa(app.overlay, 205, 0);
    int width = lv_obj_get_style_width(frame, 0);
    if (width == WIDTH) /* A keyboard, which places everything itself. */
        return;
    modal_text.frame = NULL;
    spare_line = same(title, "Update firmware?");
    look_symbol(frame, dialog_icon(title, critical), 40, 40, 34, LOOK_GRAY);
    /* The widest dialogs put a way back in the place of the icon. */
    int left = width > 700 && width < 720 ? 88 : 70;
    lv_obj_set_pos(label, left, 40 - font_ui_25.line_height / 2);
    lv_obj_set_size(label, (app.number_open ? 312 : width) - 90, font_ui_25.line_height);
    lv_obj_set_style_text_font(label, &font_ui_25, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
    /* With one CFS its slots are A to D everywhere else. */
    static const char slot[] = "New filament in slot ";
    if (starts(title, slot) && title[sizeof(slot) - 1] == '1' && N("cfs_units") == 1) {
        char words[60];
        snprintf(words, sizeof(words), "%s%s", slot, title + sizeof(slot));
        lv_label_set_text(label, words);
    }
}

/* A line that explains a locked button, right above it. */
void look_modal_note(lv_obj_t *note, lv_obj_t *button) {
    lv_obj_set_y(note, lv_obj_get_style_y(button, 0) - 36);
    lv_obj_set_style_text_font(note, &font_ui_20, 0);
    lv_obj_set_style_text_color(note, lv_color_hex(LOOK_LIGHT), 0);
    lv_obj_set_style_opa(button, LV_OPA_COVER, LV_STATE_DISABLED); /* It has an outline. */
}

/* The notes of a release or package, in the sizes of the other dialogs. */
void look_notes(lv_obj_t *page) {
    lv_obj_t *title = lv_obj_get_child(page, 0), *body = lv_obj_get_child(page, -1);
    lv_obj_set_style_text_font(title, &font_ui_24, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(LOOK_LIGHT), 0);
    lv_obj_set_height(title, font_ui_24.line_height);
    lv_obj_set_style_text_font(body, &font_ui_22, 0);
}

/* Buttons that exist already move along with the lower edge. */
static void modal_height(lv_obj_t *frame, int height) {
    lv_obj_set_height(frame, height);
    lv_obj_set_y(frame, (HEIGHT - height) / 2);
    for (unsigned i = 0; i < lv_obj_get_child_cnt(frame); i++)
        if (lv_obj_has_flag(lv_obj_get_child(frame, i), IN_ROW))
            lv_obj_set_y(lv_obj_get_child(frame, i), height - MARGIN - DIALOG_BUTTON);
}

/* A short text that changes while the dialog is open. */
void look_modal_label(lv_obj_t *label) {
    modal_height(app.body, 230);
    lv_obj_set_pos(label, 24, 76);
    lv_obj_set_width(label, lv_obj_get_style_width(app.body, 0) - 48);
    lv_obj_set_style_text_font(label, &font_ui_22, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
}

/* The row above a list that is being refreshed, as wide as the list's rows. */
void look_refresh_row(lv_obj_t *row) {
    const int width = same(look_visible_page(app.route), "files") ? GRID_RIGHT_WIDTH : GRID_WIDTH;
    lv_obj_set_width(row, width);
    lv_obj_t *mark = lv_obj_get_child(row, 0), *label = lv_obj_get_child(row, 1);
    const char *files = S("files_refresh.error"), *videos = S("recordings_refresh.error");
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP); /* Brings back a shortened text. */
    const char *now = lv_label_get_text(label);
    if ((*files && !strcmp(now, files)) || (*videos && !strcmp(now, videos))) {
        lv_label_set_text(label, *files && !strcmp(now, files)
                                     ? "Files not read.\nPull down to retry."
                                     : "Videos not read.\nPull down to retry.");
        lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
        look_symbol(row, "warning", 48, lv_obj_get_style_height(row, 0) / 2, 34, LOOK_LIGHT);
    }
    lv_obj_set_x(mark, 48 - lv_obj_get_style_width(mark, 0) / 2);
    if (lv_obj_check_type(mark, &lv_img_class))
        lv_obj_set_x(mark, 48 - 14);
    int height = LV_MIN(2 * font_ui_20.line_height,
                        height_of(lv_label_get_text(label), &font_ui_20, width - 106));
    lv_obj_set_style_text_font(label, &font_ui_20, 0);
    lv_obj_set_pos(label, 90, (lv_obj_get_style_height(row, 0) - height) / 2);
    lv_obj_set_size(label, width - 106, height);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
}

/* The words of a dialog decide its height. */
bool look_modal_message(const char *message) {
    lv_obj_t *frame = app.body;
    char *shown = strdup(look_words(message));
    if (shown)
        message = shown;
    const int width = lv_obj_get_style_width(frame, 0) - 48, top = 76;
    const int below = 20 + DIALOG_BUTTON + MARGIN;
    static const lv_font_t *const fonts[] = {&font_ui_22, &font_ui_20, &font_ui_18};
    int size = 0, room = HEIGHT - 2 * MARGIN - top - below;
    while (size < 2 && height_of(message, fonts[size], width) > room)
        size++;
    int words = LV_MIN(room, height_of(message, fonts[size], width));
    int height = LV_MAX(230, top + words + below + (spare_line ? 42 : 0));
    modal_height(frame, height);
    lv_obj_t *area = lv_obj_create(frame);
    lv_obj_remove_style_all(area);
    lv_obj_set_pos(area, 24, top);
    lv_obj_set_size(area, width + 12, words);
    lv_obj_set_scroll_dir(area, LV_DIR_VER);
    look_scroll(area);
    text(area, message, 0, 0, width, fonts[size], false);
    modal_text.frame = frame;
    modal_text.area = area;
    modal_text.words = height_of(message, fonts[size], width);
    free(shown);
    return true;
}

/* ---- For the tests ---- */

/* Where a touch reaches a control: its own area with the margin around it, as
 * far as its parents reach. */
void look_touch_area(cJSON *item, lv_obj_t *object) {
    lv_area_t area, reach;
    lv_obj_get_click_area(object, &area);
    for (lv_obj_t *parent = lv_obj_get_parent(object); parent; parent = lv_obj_get_parent(parent)) {
        if (lv_obj_has_flag(parent, LV_OBJ_FLAG_OVERFLOW_VISIBLE))
            continue;
        lv_obj_get_coords(parent, &reach);
        if (!_lv_area_intersect(&area, &area, &reach))
            return;
    }
    const int values[] = {area.x1, area.y1, lv_area_get_width(&area), lv_area_get_height(&area)};
    cJSON_AddItemToObject(item, "touch", cJSON_CreateIntArray(values, 4));
}

/* ---- Number pad ---- */

/* The value and its limits on the left, the keys on the right. */
bool look_number_pad(lv_obj_t **value, lv_obj_t **set) {
    const char *kind = app.number_kind;
    bool offset = same(kind, "hardware_offset"), position = same(kind, "position");
    bool heat = same(kind, "temperature") || same(kind, "draft") || same(kind, "screw_temperature");
    modal_frame(app.number_title, 48, 12, 704, 456, false);
    app.number_open = true;
    lv_obj_t *window = box(app.body, 24, 84, 288, 148, false);
    still(window);
    lv_obj_set_style_border_width(window, 0, 0);
    lv_obj_set_style_bg_color(window, lv_color_hex(LOOK_BACK), 0);
    look_text(window,
              offset     ? "Coil offset"
              : position ? "Position"
                         : "Target",
              0, 14, 288, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    char words[60];
    snprintf(words, sizeof(words), "%s %s", app.number_text,
             offset || position                 ? "mm"
             : heat                             ? "°C"
             : same(app.number_key, "z_offset") ? "mm"
                                                : "%");
    *value = look_text(window, words, 0, 48, 288, &font_ui_36, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    if (!offset) {
        snprintf(words, sizeof(words), "%g – %g", app.number_min, app.number_max);
        look_text(window, words, 0, 106, 288, &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    }
    static const char *const keys[] = {"7", "8", "9", "4", "5", "6", "1",
                                       "2", "3", "±", "0", ".", "⌫"};
    for (int i = 0; i < 13; i++) {
        int row = LV_MIN(3, i / 3), column = i - row * 3;
        int width = row < 3 ? 112 : 82, height = 96;
        char action[20];
        snprintf(action, sizeof(action), "number:%s", keys[i]);
        lv_obj_t *key = button(app.body, "", 328 + column * (width + 8), 24 + row * 104, width,
                               height, action, false);
        lv_obj_set_style_border_width(key, 0, 0);
        if (i == 12)
            look_symbol(key, "delete", width / 2, height / 2, 34, LOOK_LIGHT);
        else
            look_text(key, keys[i], 0, (height - font_ui_30.line_height) / 2, width, &font_ui_30,
                      LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        if (i == 9 && app.number_min >= 0) {
            lv_obj_add_state(key, LV_STATE_DISABLED);
            lv_obj_set_style_opa(key, 100, 0);
        }
    }
    static const char *const labels[] = {"Cancel", "Set"};
    for (int i = 0; i < 2; i++) {
        char action[20];
        snprintf(action, sizeof(action), "number:%s", labels[i]);
        lv_obj_t *key = button(app.body, "", 24 + i * 150, 336, 138, 96, action, i);
        lv_obj_set_style_border_width(key, 0, 0);
        look_text(key, i && position ? "Move" : labels[i], 0, 48 - font_ui_24.line_height / 2, 138,
                  &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        *set = key;
    }
    return true;
}

/* One remark at the bottom left, beside the tiles. */
bool look_remark(const char *words) {
    if (!words || !*words)
        return true;
    if (guided()) {
        look_steps_remark("information", words);
        return true;
    }
    lv_obj_t *card = look_card(GRID_LEFT - origin(), GRID_ROW, GRID_HALF, GRID_ROW_HEIGHT);
    look_symbol(card, "information", 42, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
    const int width = GRID_HALF - 92;
    const lv_font_t *font =
        height_of(words, &font_ui_20, width) > GRID_ROW_HEIGHT - 12
            ? height_of(words, &font_ui_18, width) > GRID_ROW_HEIGHT - 8 ? &font_ui_16 : &font_ui_18
            : &font_ui_20;
    lv_obj_align(text(card, words, 78, 0, width, font, false), LV_ALIGN_LEFT_MID, 78, 0);
    return true;
}

/* Work on the hardware settings, and its failure. */
bool look_wait_screen(const char *title, const char *detail, const char *label,
                      const char *action) {
    look_full_screen(label ? "warning" : "settings", title, detail, !label, label, action);
    return true;
}

/* ---- Guided steps: first setup and bed screws ---- */

/* Title, and how far along this step is. */
void look_steps_header(const char *title, int step, int count) {
    lv_obj_t *bar = look_card(WIZARD_LEFT, GRID_TOP, WIZARD_WIDTH, GRID_HEAD);
    look_text(bar, title, 22, (GRID_HEAD - font_ui_25.line_height) / 2, 540, &font_ui_25,
              LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_step_marks(bar, WIZARD_WIDTH - 22, GRID_HEAD / 2, step, count);
}

/* Done is white, this one wide and in the highlight color, the rest dark. */
void look_step_marks(lv_obj_t *parent, int right, int center_y, int step, int count) {
    int x = right;
    for (int i = count - 1; i >= 0; i--) {
        int width = i == step ? 44 : 18;
        x -= width;
        lv_obj_t *mark = box(parent, x, center_y - 5, width, 10, false);
        still(mark);
        lv_obj_set_style_border_width(mark, 0, 0);
        lv_obj_set_style_radius(mark, 5, 0);
        lv_obj_set_style_bg_color(mark,
                                  i == step  ? app.accent
                                  : i < step ? lv_color_hex(LOOK_LIGHT)
                                             : lv_color_hex(LOOK_TILE),
                                  0);
        x -= 8;
    }
}

lv_obj_t *look_wide_setting(lv_obj_t *parent, int x, int y, int width, const SettingsItem *item) {
    return setting(parent, x, y, width, item);
}

/* Between "Back" at the left and the main tile at the right. */
void look_steps_remark(const char *symbol, const char *words) {
    const int width = 424;
    lv_obj_t *card = look_card(WIZARD_LEFT + 176 - origin(), GRID_ROW, width, GRID_ROW_HEIGHT);
    int left = 18;
    if (symbol) {
        look_symbol(card, symbol, 40, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
        left = 72;
    }
    static const lv_font_t *const fonts[] = {&font_ui_20, &font_ui_18, &font_ui_16};
    int size = 0;
    while (size < 2 && height_of(words, fonts[size], width - left - 14) > GRID_ROW_HEIGHT - 10)
        size++;
    lv_obj_align(text(card, words, left, 0, width - left - 14, fonts[size], false),
                 LV_ALIGN_LEFT_MID, left, 0);
}

/* One of several steps that the printer takes by itself. */
void look_step(lv_obj_t *parent, int y, int height, const char *label, const char *state) {
    bool done = same(state, "done"), now = same(state, "current"), failed = same(state, "failed");
    int middle = y + height / 2;
    if (now)
        look_spinner(parent, 40, middle, 26);
    else if (done || failed)
        look_symbol(parent, done ? "check" : "warning", 40, middle, 24, LOOK_LIGHT);
    else {
        lv_obj_t *dot = box(parent, 34, middle - 6, 12, 12, false);
        still(dot);
        lv_obj_set_style_radius(dot, 6, 0);
        lv_obj_set_style_border_width(dot, 2, 0);
        lv_obj_set_style_border_color(dot, lv_color_hex(LOOK_OFF), 0);
    }
    const lv_font_t *font = height >= 50 ? &font_ui_22 : &font_ui_20;
    const int width = lv_obj_get_style_width(parent, 0), right = failed ? 80 : 0;
    look_text(parent, label, 72, middle - font->line_height / 2, width - 92 - right, font,
              now || failed ? LOOK_LIGHT : LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    if (failed)
        look_text(parent, "Failed", width - 100, middle - font->line_height / 2, 80, font,
                  LOOK_LIGHT, LV_TEXT_ALIGN_RIGHT);
}
