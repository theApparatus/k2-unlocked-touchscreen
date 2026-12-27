/* The new look. Built with SCREEN_LOOK; without it every hook below does
 * nothing and the original look remains, which keeps upstream's tests useful.
 *
 * Rule for this folder: it only draws. Actions, locks, confirmations and
 * printer state stay with the original code and are asked for, never copied. */
#ifndef LOOK_H
#define LOOK_H

#ifdef SCREEN_LOOK
#include "../presentation_policy.h"
struct StatusScreen;

enum {
    LOOK_BACK = 0x050607,
    LOOK_PANEL = 0x1c2024,
    LOOK_TILE = 0x3b434b,
    LOOK_TRACK = 0x32383f,
    LOOK_OFF = 0x6b737b,
    LOOK_GRAY = 0xb6bdc4, /* Second lines of text */
    LOOK_DIM = 0x98a0a8,  /* Small marks that explain something */
    LOOK_ICON = 0xe4e8ec,
    LOOK_LIGHT = 0xffffff,
    LOOK_ACCENT = 0x63bcff
};
/* One grid for every page, in screen pixels: margins and gaps of 12, a left
 * block, a right block and a row of buttons at the bottom. */
enum {
    GRID_LEFT = 96,
    GRID_WIDTH = 692,
    GRID_LEFT_WIDTH = 340,
    GRID_RIGHT = 448,
    GRID_RIGHT_WIDTH = 340,
    GRID_TOP = 12,
    GRID_HEAD = 64,
    GRID_BODY = 88,
    GRID_BODY_HEIGHT = 276,
    GRID_FULL_HEIGHT = 380, /* Without a row of tiles below */
    GRID_ROW = 376,
    GRID_ROW_HEIGHT = 92,
    GRID_GAP = 12,
    GRID_HALF = 340,
    WIZARD_LEFT = 12, /* Without the navigation */
    WIZARD_WIDTH = 776,
    LOOK_ROW = 84
};
#ifndef LOOK_OWN_PALETTE
/* Fixed colors in the original code. Colors that arrive as data, such as
 * filament, never pass through here. Files without any of those define
 * LOOK_FIXED_COLORS, so that colors chosen at run time count as fixed too. */
lv_color_t look_color(uint32_t original);
#ifdef LOOK_FIXED_COLORS
#define lv_color_hex(value) look_color(value)
#else
#define lv_color_hex(value)                                                                        \
    (__builtin_constant_p(value) ? look_color(value) : (lv_color_hex)(value))
#endif
/* For views.c, where fixed and filament colors share one function: only a
 * value written out in the source is a fixed color. */
lv_color_t look_named_color(lv_color_t given, const char *hex, const char *source);
#endif

LV_FONT_DECLARE(font_look_60);
LV_FONT_DECLARE(font_look_84);

/* Wording, from words.def. The result is valid until the next call. */
const char *look_words(const char *original);
#ifndef LOOK_OWN_PALETTE
#define lv_label_set_text(label, value) lv_label_set_text(label, look_words(value))
#endif

/* Hooks, in the order of ui.c. */
const lv_font_t *look_font(const lv_font_t *font, const char *value, int width);
const char *look_image(const char *path);
#define look_keeps_objects() true
#define look_on() true
void look_init(void);
lv_color_t look_accent(const char *preference);
#define look_gap(original) GRID_GAP /* Between rows of a list */
void look_touch_area(cJSON *item, lv_obj_t *object);
void look_box(lv_obj_t *object, bool selected);
void look_button(lv_obj_t *button, const char *action, bool selected);
lv_color_t look_ink(lv_obj_t *parent, lv_color_t color);
bool look_icon_path(char *path, size_t size, const char *name, int pixels);
void look_blocked(lv_obj_t *button);
void look_loses(lv_obj_t *button);
void look_keep_visible(lv_obj_t *row, const char *key);
void look_header_note(lv_obj_t *label);
bool look_empty(lv_obj_t *list, const char *words);
void look_confirm(const char *kind, const char *command);
bool look_boot_question(const char *id, const char *name);
void look_toggle(lv_obj_t *track, lv_obj_t *thumb, bool enabled);
void look_segment(lv_obj_t *track, int chosen, bool available);
void look_solid(lv_obj_t *object);
void look_scroll(lv_obj_t *area);
bool look_header(const char *title);
bool look_tabs(const char *items[][3], int count, const char *selected, bool control);
/* Plain pages and dialogs, in controls.c. */
lv_obj_t *look_setting(lv_obj_t *parent, int y, const SettingsItem *item);
bool look_setting_pair(lv_obj_t *parent, int y, const SettingsItem *left,
                       const SettingsItem *right);
bool look_list_row(lv_obj_t *parent, int y, const char *label, const char *value,
                   const char *detail, const char *action, lv_obj_t **subtitle);
bool look_choices(lv_obj_t *parent, int y, const char *title, const SettingsChoice *options,
                  int count);
lv_obj_t *look_bottom_button(lv_obj_t *parent, const char *label, int y, int height,
                             const char *action, bool selected);
bool look_message(const char *title, const char *detail, const char *label, const char *action);
bool look_question(const char *title, const char *detail, const char *left, const char *left_action,
                   const char *right, const char *right_action);
bool look_waiting(const char *title, const char *detail);
void look_modal(lv_obj_t *frame, lv_obj_t *label, const char *title, bool critical);
bool look_modal_message(const char *message);
void look_modal_note(lv_obj_t *note, lv_obj_t *button);
void look_notes(lv_obj_t *page);
void look_modal_label(lv_obj_t *label);
void look_refresh_row(lv_obj_t *row);
bool look_number_pad(lv_obj_t **value, lv_obj_t **set);
const char *look_visible_page(const char *route);
void look_nav(void);
const char *look_fault_title(const char *title, bool klipper, bool restart);
const char *look_keep(void);
/* Faults where a person has to look at the printer first: a plain title and what
 * to do, with the original text below. False leaves both as they are. */
bool look_known_fault(const char *detail, const char **title, const char **words);
bool look_in_setup(void);
const char *look_lock(const char *action);
void look_reset(void);
void look_place(void);
void look_finish(void);
bool look_status(const struct StatusScreen *screen);
bool look_progress_screen(const char *title, const PresentationPolicy *policy);
bool look_remark(const char *words);
bool look_wait_screen(const char *title, const char *detail, const char *label, const char *action);
void look_brush_live(void);

/* Pages, in page_code.h. */
bool look_home(void);
void look_refresh(void);
bool look_command(const char *action);
void look_result(const cJSON *result);
void look_status_refresh(void);
bool look_brush_wait(void);

/* Building blocks for the pages. x and y are screen pixels. */
void look_page(void); /* Makes the content area start at the screen's corner. */
lv_obj_t *look_card(int x, int y, int width, int height);
void look_symbol(lv_obj_t *parent, const char *name, int center_x, int center_y, int size,
                 unsigned color);
lv_obj_t *look_text(lv_obj_t *parent, const char *value, int x, int y, int width,
                    const lv_font_t *font, unsigned color, lv_text_align_t align);
typedef enum { TILE_PLAIN, TILE_MAIN, TILE_LOSES } LookTile; /* LOSES: cannot be undone */
lv_obj_t *look_tile(const char *icon, const char *label, int x, int y, int width, int height,
                    const char *action, LookTile kind);
/* A tile in the bottom row. Columns are 84 wide, counted from the right edge. */
lv_obj_t *look_action(const char *icon, const char *label, int columns_left, int columns,
                      const char *action, LookTile kind);
lv_obj_t *look_spool(lv_obj_t *parent, int center_x, int center_y, int radius, lv_color_t color,
                     const char *letter);
void look_alert(lv_obj_t *card);
lv_obj_t *look_bar(lv_obj_t *parent, int x, int y, int width, int percent);
void look_placed(lv_obj_t *object); /* Already on the grid */
const lv_font_t *look_fitting(const char *words, int width, int largest);
lv_obj_t *look_row(lv_obj_t *parent, int x, int y, int width, const char *action);
int look_row_name(lv_obj_t *row, const char *icon_name, const char *name, const char *note,
                  int width);
void look_switch(lv_obj_t *row, int center_x, bool on, bool available);
void look_spinner(lv_obj_t *parent, int center_x, int center_y, int size);
lv_obj_t *look_wide_setting(lv_obj_t *parent, int x, int y, int width, const SettingsItem *item);
void look_steps_header(const char *title, int step, int count);
void look_step_marks(lv_obj_t *parent, int right, int center_y, int step, int count);
void look_steps_remark(const char *symbol, const char *words);
void look_step(lv_obj_t *parent, int y, int height, const char *label, const char *state);
void look_full_screen(const char *symbol, const char *title, const char *detail, bool waits,
                      const char *label, const char *action);
#else
static inline void look_nothing(void) {}
#define look_init() look_nothing()
#define look_accent(preference) (app.accent)
#define look_gap(original) (original)
#define look_touch_area(item, object) ((void)0)
#define look_box(object, selected) look_nothing()
#define look_button(button, action, selected) look_nothing()
#define look_ink(parent, color) (color)
#define look_icon_path(path, size, name, pixels) false
#define look_toggle(track, thumb, enabled) look_nothing()
#define look_segment(track, chosen, available) look_nothing()
#define look_solid(object) look_nothing()
#define look_scroll(area) look_nothing()
#define look_header(title) false
#define look_tabs(items, count, selected, control) false
#define look_setting(parent, y, item) NULL
#define look_setting_pair(parent, y, left, right) false
#define look_list_row(parent, y, label, value, detail, action, subtitle) ((void)(subtitle), false)
#define look_choices(parent, y, title, options, count) false
#define look_bottom_button(parent, label, y, height, action, selected) NULL
#define look_message(title, detail, label, action) false
#define look_blocked(button) look_nothing()
#define look_header_note(label) look_nothing()
#define look_empty(list, words) false
#define look_confirm(kind, command) look_nothing()
#define look_boot_question(id, name) false
#define look_modal_note(note, button) look_nothing()
#define look_notes(page) look_nothing()
#define look_modal_label(label) look_nothing()
#define look_refresh_row(row) look_nothing()
#define look_question(title, detail, left, left_action, right, right_action) false
#define look_waiting(title, detail) false
#define look_modal(frame, label, title, critical) look_nothing()
#define look_modal_message(message) false
#define look_number_pad(value, set) false
#define look_visible_page(route) (route)
#define look_nav() look_nothing()
#define look_fault_title(title, klipper, restart) (title)
#define look_known_fault(detail, title, words) false
#define look_in_setup() false
#define look_lock(action) (action)
#define look_reset() look_nothing()
#define look_place() look_nothing()
#define look_finish() look_nothing()
#define look_status(screen) false
#define look_progress_screen(title, policy) false
#define look_remark(words) ((void)(words), false)
#define look_wait_screen(title, detail, label, action) false
#define look_brush_live() look_nothing()
#define look_home() false
#define look_command(action) false
#define look_result(result) look_nothing()
#define look_keeps_objects() false
#define look_on() false
#define look_font(font, value, width) (font)
#define look_image(path) (path)
#endif
#endif
