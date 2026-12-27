/* The keyboard and the temperature dialog of the new look. Part of views.c,
 * which keeps what was typed and what every key does. */
#ifdef SCREEN_LOOK
enum { KEY_HEIGHT = 86, KEY_PITCH = 92, KEY_TOP = 100, KEY_GAP = 6, KEYS_WIDTH = 776 };
static lv_obj_t *keyboard_input;
static bool keyboard_symbols, keyboard_shift, keyboard_caps;
static int symbol_page; /* The second page of symbols */

static lv_obj_t *look_key(const char *label, const char *action, int x, int row, int width,
                          bool main) {
    lv_obj_t *key = button_fixed(app.body, "", x, KEY_TOP + row * KEY_PITCH, width, KEY_HEIGHT,
                                 action, main);
    lv_obj_set_style_border_width(key, 0, 0);
    lv_obj_set_ext_click_area(key, KEY_GAP / 2);
    if (!strncmp(label, "icon:", 5))
        look_symbol(key, label + 5, width / 2, KEY_HEIGHT / 2, 34, LOOK_LIGHT);
    else {
        const lv_font_t *font = strlen(label) == 1 ? &font_ui_30 : look_fitting(label, width - 8, 22);
        look_text(key, label, 0, (KEY_HEIGHT - font->line_height) / 2, width, font, LOOK_LIGHT,
                  LV_TEXT_ALIGN_CENTER);
    }
    return key;
}

/* Off: a hollow arrow on a normal key. Next letter: a solid arrow and an
 * outline. Locked: a white key whose arrow stands on a bar. */
static void look_shift_key(int width) {
    lv_obj_t *key = look_key(keyboard_caps    ? "icon:caps-lock"
                             : keyboard_shift ? "icon:shift-next"
                                              : "icon:arrow-big-up",
                             "key_shift", 12, 2, width, false);
    if (keyboard_caps) {
        lv_obj_set_style_bg_color(key, lv_color_hex(LOOK_LIGHT), 0);
        lv_obj_set_style_img_recolor(lv_obj_get_child(key, -1), lv_color_hex(LOOK_BACK), 0);
    } else if (keyboard_shift) {
        lv_obj_set_style_outline_width(key, 3, 0);
        lv_obj_set_style_outline_pad(key, -3, 0);
        lv_obj_set_style_outline_color(key, lv_color_hex(LOOK_LIGHT), 0);
    }
}

static void look_key_row(const char *characters, int row, int first, int width) {
    int count = strlen(characters);
    for (int i = 0; i < count; i++) {
        char caption[2] = {characters[i], 0}, action[20];
        if (!keyboard_symbols && keyboard_shift && islower((unsigned char)caption[0]))
            caption[0] = toupper((unsigned char)caption[0]);
        snprintf(action, sizeof(action), "key:%s", caption);
        look_key(caption, action, first + i * (width + KEY_GAP), row, width, false);
    }
}

static void look_input(void) {
    bool password = !strcmp(app.keyboard_kind, "wifi");
    const int left = 100, width = WIDTH - left - 12;
    keyboard_input = lv_textarea_create(app.body);
    lv_textarea_set_one_line(keyboard_input, true);
    lv_obj_t *input = keyboard_input;
    lv_obj_set_pos(input, left, 12);
    lv_obj_set_size(input, width, 76);
    lv_obj_set_style_text_font(input, &font_ui_25, 0);
    lv_obj_set_style_text_color(input, lv_color_hex(LOOK_LIGHT), 0);
    lv_obj_set_style_bg_color(input, lv_color_hex(LOOK_PANEL), 0);
    lv_obj_set_style_bg_opa(input, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(input, 0, 0);
    lv_obj_set_style_radius(input, 14, 0);
    lv_obj_set_style_pad_left(input, 20, 0);
    lv_obj_set_style_pad_right(input, password ? 84 : 20, 0);
    lv_obj_set_style_pad_top(input, 36, 0);
    lv_obj_set_style_pad_bottom(input, 6, 0);
    lv_obj_set_style_bg_opa(input, LV_OPA_TRANSP, LV_PART_CURSOR);
    lv_obj_set_style_border_side(input, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
    lv_obj_set_style_border_width(input, 2, LV_PART_CURSOR);
    lv_obj_set_style_border_color(input, lv_color_hex(LOOK_LIGHT), LV_PART_CURSOR);
    lv_obj_set_style_pad_left(input, 3, LV_PART_CURSOR); /* Clear of the first letter. */
    lv_obj_set_style_anim_time(input, 500, LV_PART_CURSOR);
    lv_obj_add_state(input, LV_STATE_FOCUSED);
    lv_textarea_set_password_mode(input, password && !app.password_visible);
    if (password) {
        lv_textarea_set_max_length(input, 63);
        lv_obj_set_style_text_color(input, lv_color_hex(LOOK_GRAY), LV_PART_TEXTAREA_PLACEHOLDER);
        lv_textarea_set_placeholder_text(input, "Password");
    }
    lv_textarea_set_text(input, app.keyboard_value);
    lv_textarea_set_cursor_pos(input, LV_TEXTAREA_CURSOR_LAST);
    /* The title goes into the field, above what is typed. */
    lv_obj_t *title = lv_obj_get_child(app.body, 0);
    lv_obj_move_foreground(title);
    lv_obj_set_pos(title, left + 20, 20);
    lv_obj_set_size(title, width - 120, font_ui_16.line_height);
    lv_obj_set_style_text_font(title, &font_ui_16, 0);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(LOOK_GRAY), 0);
    if (!password)
        return;
    lv_obj_t *eye = button_fixed(app.body, "", WIDTH - 12 - 76, 12, 76, 76, "key_eye", false);
    lv_obj_set_style_border_width(eye, 0, 0);
    lv_obj_set_style_bg_opa(eye, LV_OPA_TRANSP, 0);
    look_symbol(eye, app.password_visible ? "eye" : "eye-off", 38, 38, 34, LOOK_LIGHT);
}

static bool look_keyboard(void) {
    modal_frame(app.keyboard_title, 0, 0, WIDTH, HEIGHT, false);
    app.keyboard_visible = true;
    lv_obj_set_style_radius(app.body, 0, 0);
    lv_obj_set_style_bg_color(app.body, lv_color_hex(LOOK_BACK), 0);
    look_input();
    lv_obj_t *cancel = button_fixed(app.body, "", 12, 12, 76, 76, "close", false);
    lv_obj_set_style_border_width(cancel, 0, 0);
    look_symbol(cancel, "close", 38, 38, 34, LOOK_LIGHT);

    static const char *const letters[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    /* Two pages, so that every key is as large as a letter. */
    static const char *const symbols[2][3] = {{"1234567890", "@#$%&*-+=/", ".,?!:;'"},
                                              {"()[]{}<>^~", "_|\\`\"", ""}};
    const char *const *rows = keyboard_symbols ? symbols[symbol_page] : letters;
    const int width = (KEYS_WIDTH - 9 * KEY_GAP) / 10, side = width + width / 2;
    for (int row = 0; row < 3; row++) {
        int count = strlen(rows[row]);
        look_key_row(rows[row], row, (WIDTH - count * (width + KEY_GAP) + KEY_GAP) / 2, width);
    }
    if (keyboard_symbols)
        look_key(symbol_page ? "123" : "( ) [ ]", "key_more", 12, 2, side, false);
    else
        look_shift_key(side);
    look_key("icon:delete", "key_back", WIDTH - 12 - side, 2, side, false);
    look_key(keyboard_symbols ? "ABC" : "?123", "key_symbols", 12, 3, 150, false);
    look_key("Space", "key: ", 168, 3, 440, false);
    look_key(!strcmp(app.keyboard_kind, "wifi")        ? "Connect"
             : !strncmp(app.keyboard_kind, "mesh_", 5) ? "Save"
                                                       : "Set color",
             "key_done", 614, 3, 174, true);
    return true;
}

static bool look_key_action(const char *action) {
    if (!strcmp(action, "key_symbols"))
        symbol_page = 0;
    if (strcmp(action, "key_more"))
        return false;
    symbol_page = !symbol_page;
    keyboard_draw();
    return true;
}

/* ---- Temperature ---- */

static bool look_temperature(void) {
    modal_frame(temp_title, 100, 53, 600, 374, false);
    static const double nozzle[] = {0, 140, 220, 250}, bed[] = {0, 35, 60, 90},
                        chamber[] = {0, 35, 45, 50, 60}, filament[] = {200, 220, 250, 280};
    const double *presets = temp_draft_editor                 ? filament
                            : !strcmp(temp_key, "chamber")    ? chamber
                            : !strcmp(temp_key, "heater_bed") ? bed
                                                              : nozzle;
    char value[40];
    snprintf(value, sizeof(value), temp_value ? "%g°" : "Off", temp_value);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *step = button(app.body, "", i ? 480 : 24, 80, 96, 96,
                                i ? "temp_delta:5" : "temp_delta:-5", false);
        lv_obj_set_style_border_width(step, 0, 0);
        look_text(step, i ? "+5" : "−5", 0, 48 - font_ui_30.line_height / 2, 96, &font_ui_30,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    }
    lv_obj_t *window = button(app.body, "", 132, 80, 336, 96, "temp_input", false);
    lv_obj_set_style_border_width(window, 0, 0);
    lv_obj_set_style_bg_color(window, lv_color_hex(LOOK_BACK), 0);
    look_text(window, value, 40, 48 - font_look_60.line_height / 2, 256, &font_look_60, LOOK_LIGHT,
              LV_TEXT_ALIGN_CENTER);
    look_symbol(window, "pencil", 304, 48, 28, LOOK_GRAY);
    int all = presets == chamber ? 5 : 4, count = 0, shown = 0;
    for (int i = 0; i < all; i++)
        count += presets[i] >= temp_min && presets[i] <= temp_max;
    for (int i = 0; i < all; i++) {
        if (presets[i] < temp_min || presets[i] > temp_max)
            continue;
        int width = (552 - (count - 1) * 12) / count;
        char action[60], label[40];
        snprintf(action, sizeof(action), "temp_draft:%g", presets[i]);
        snprintf(label, sizeof(label), presets[i] ? "%g°" : "Off", presets[i]);
        lv_obj_t *key = button(app.body, "", 24 + shown++ * (width + 12), 192, width, 76, action,
                               temp_value == presets[i]);
        lv_obj_set_style_border_width(key, 0, 0);
        look_text(key, label, 0, 38 - font_ui_24.line_height / 2, width, &font_ui_24, LOOK_LIGHT,
                  LV_TEXT_ALIGN_CENTER);
    }
    button(app.body, "Cancel", 24, 312, 230, 56, "close", false);
    button(app.body, "Set temperature", 306, 312, 230, 56, "temp_set", true);
    return true;
}
#else
#define look_keyboard() false
#define look_temperature() false
#define look_key_action(action) false
#endif
