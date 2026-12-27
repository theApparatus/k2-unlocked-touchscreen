/* Pages that needed more than the shared rows. Part of views.c, like
 * page_code.h: rules about slots, materials and locks are asked for there. */
#ifdef SCREEN_LOOK

/* ---- Small shared pieces ---- */

/* A panel at the bottom left with one remark. */
static void note_panel(const char *symbol, const char *words, int columns) {
    int width = columns * 88 - GRID_GAP;
    lv_obj_t *card = look_card(GRID_LEFT, GRID_ROW, width, GRID_ROW_HEIGHT);
    look_symbol(card, symbol, 42, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
    static const lv_font_t *const fonts[] = {&font_ui_20, &font_ui_18, &font_ui_16};
    int size = 0;
    lv_point_t used;
    do
        lv_txt_get_size(&used, look_words(words), fonts[size], 0, 0, width - 94, LV_TEXT_FLAG_NONE);
    while (used.y > GRID_ROW_HEIGHT - 12 && ++size < 2);
    lv_obj_t *label = text(card, words, 78, 0, width - 94, fonts[size], false);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 78, 0);
}

/* A panel with close lines, for text that is only read. */
enum { LINE = 52 };
static lv_obj_t *line_list(void) {
    look_card(GRID_LEFT, GRID_BODY, GRID_WIDTH, GRID_FULL_HEIGHT);
    lv_obj_t *list = scroll_area(GRID_BODY + 6, GRID_BODY + GRID_FULL_HEIGHT - 6);
    lv_obj_set_pos(list, GRID_LEFT, GRID_BODY + 6);
    lv_obj_set_size(list, GRID_WIDTH + 8, GRID_FULL_HEIGHT - 12);
    return list;
}

static void line_rule(lv_obj_t *list, int y) {
    lv_obj_t *rule = box(list, 20, y, GRID_WIDTH - 40, 1, false);
    lv_obj_clear_flag(rule, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_width(rule, 0, 0);
    lv_obj_set_style_radius(rule, 0, 0);
    lv_obj_set_style_bg_color(rule, lv_color_hex(LOOK_TRACK), 0);
}

/* A swatch as a spool without a letter. */
static void color_dot(lv_obj_t *parent, int center_x, int center_y, int radius, const char *hex) {
    look_spool(parent, center_x, center_y, radius, colour(hex), NULL);
}

/* ---- Tune ---- */

static void tune_row(int row, const char *symbol, const char *name, const char *note,
                     const char *value, const char *less, const char *input, const char *more,
                     const char *const *captions) {
    const int height = 116, key = 92, y = GRID_BODY + row * (height + GRID_GAP);
    lv_obj_t *card = look_card(GRID_LEFT, y, GRID_WIDTH, height);
    look_symbol(card, symbol, 42, height / 2, 34, LOOK_GRAY);
    int top = height / 2 - (note ? 26 : 14);
    look_text(card, name, 78, top, 210, &font_ui_22, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    if (note)
        look_text(card, note, 78, top + 30, 210, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *step = button_fixed(card, "", i ? GRID_WIDTH - 12 - key : 300, 12, key, key,
                                      i ? more : less, false);
        lv_obj_set_style_border_width(step, 0, 0);
        const lv_font_t *font = strlen(captions[i]) > 4 ? &font_ui_22 : &font_ui_36;
        look_text(step, captions[i], 0, (key - font->line_height) / 2, key, font, LOOK_LIGHT,
                  LV_TEXT_ALIGN_CENTER);
    }
    lv_obj_t *field =
        button_fixed(card, "", 300 + key, 12, GRID_WIDTH - 12 - 2 * key - 300, key, input, false);
    lv_obj_set_style_border_width(field, 0, 0);
    lv_obj_set_style_bg_opa(field, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(field, LV_OPA_COVER, LV_STATE_PRESSED);
    look_text(field, value, 0, (key - font_ui_30.line_height) / 2, GRID_WIDTH - 12 - 2 * key - 300,
              &font_ui_30, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
}

static bool tune_page(void) {
    if ((!app.printing && !app.paused) || !has("status.gcode_move.speed_factor") ||
        !has("status.gcode_move.extrude_factor") || !has("status.gcode_move.homing_origin"))
        return false; /* The original page says what it waits for. */
    look_page();
    ui_tabs(false, "tune");
    static const char *const
        names[] = {"Print speed", "Flow ratio"},
        *const keys[] = {"speed", "flow"}, *const symbols[] = {"gauge", "droplets"},
        *const paths[] = {"status.gcode_move.speed_factor", "status.gcode_move.extrude_factor"},
        *const signs[] = {"−", "+"}, *const small[] = {"−0.01", "+0.01"};
    for (int i = 0; i < 2; i++) {
        double value = jnum(app.data, paths[i], 1) * 100, step = i ? 1 : 10;
        char limit[80], less[60], more[60], input[60], shown[20];
        snprintf(limit, sizeof(limit), "tune_limits.%s.maximum", keys[i]);
        double maximum = jnum(app.data, limit, 200);
        snprintf(less, sizeof(less), "tune:%s:%g", keys[i], fmax(1, value - step));
        snprintf(more, sizeof(more), "tune:%s:%g", keys[i], fmin(maximum, value + step));
        snprintf(input, sizeof(input), "tune_input:%s", keys[i]);
        snprintf(shown, sizeof(shown), "%.0f%%", value);
        tune_row(i, symbols[i], names[i], NULL, shown, less, input, more, signs);
    }
    char offset[40];
    snprintf(offset, sizeof(offset), "%.3f mm", N("status.gcode_move.homing_origin.2"));
    tune_row(2, "offset", "Z offset", "Current print only", offset, "tune:z:-0.01",
             "tune_input:z_offset", "tune:z:0.01", small);
    return true;
}

/* ---- Calibrate ---- */

static bool calibration_page(void) {
    if (presentation_policy()->stage == PRESENTATION_PRINTING)
        return false; /* The original page explains why. */
    look_page();
    ui_tabs(false, "calibration");
    static const struct {
        const char *name, *action, *needs, *symbol;
        bool plus; /* Only on the K2 Plus */
    } entries[] = {
        {"Home all", "calibrate:home", NULL, "house", false},
        {"Z tilt Adjust", "calibrate:tilt", "settings.z_tilt", "tilt", true},
        {"Input shaping", "calibrate:shaper", "settings.resonance_tester", "wave", false},
        {"Belt tension", "calibrate:belt", "settings.k2_belt_tension", "belt", true},
        {"Cutter calibration", "calibrate:cutter", "settings.motor_control", "cut", false},
        {"Rerun first setup wizard", "calibrate:setup", NULL, "setup", false},
        {"Save configuration", "calibrate:save", NULL, "save", false},
        {"Clean nozzle by hand", "brush:open", "status.nozzle_brush.stage", "brush", false},
        {"Bed Screw Adjust (Beta)", "screw:open", "bed_screws", "screwdriver", false},
    };
    bool is_plus = !strcmp(S("platform.model"), "K2 Plus"), screws = bed_screw_wizard_enabled();
    lv_obj_t *list = scroll_area(GRID_BODY, HEIGHT - 12);
    lv_obj_set_pos(list, GRID_LEFT, GRID_BODY);
    lv_obj_set_width(list, GRID_WIDTH + 8);
    int shown = 0;
    for (unsigned i = 0; i < sizeof(entries) / sizeof(entries[0]); i++) {
        bool screw = !strcmp(entries[i].action, "screw:open");
        if ((entries[i].plus && !is_plus) || (screw ? !screws : false) ||
            (!screw && entries[i].needs && !has(entries[i].needs)))
            continue;
        lv_obj_t *key = look_row(list, shown % 2 * (GRID_HALF + GRID_GAP),
                                 shown / 2 * (LOOK_ROW + GRID_GAP), GRID_HALF, entries[i].action);
        look_row_name(key, entries[i].symbol, entries[i].name, NULL, GRID_HALF - 12);
        shown++;
    }
    return true;
}

/* ---- CFS options and refill order ---- */

static bool refill_page(void) {
    if (!fitted())
        return false;
    ui_header("CFS preferences");
    if (B("status.k2_cfs.release_supported")) {
        /* In the header, because the settings can fill the page and this is not one. */
        lv_obj_t *key =
            button(app.content, "", GRID_WIDTH - 248, GRID_TOP + 4, 244, 56, "release", false);
        look_placed(key);
        lv_obj_set_pos(key, GRID_WIDTH - 248, GRID_TOP + 4);
        lv_obj_set_size(key, 244, 56);
        lv_obj_set_ext_click_area(key, 11);
        lv_obj_set_style_border_width(key, 0, 0);
        lv_obj_set_style_radius(key, 11, 0);
        lv_obj_set_style_bg_color(key, lv_color_hex(LOOK_TILE), 0);
        look_symbol(key, "unload", 32, 28, 36, LOOK_LIGHT);
        look_text(key, "Release filament", 62, 28 - font_ui_22.line_height / 2, 170, &font_ui_22,
                  LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    }
    int y = GRID_BODY;
    static const char *const keys[] = {"cfs_auto_refill", "cfs_insertion_read", "cfs_startup_read"},
                             *const labels[] = {"Auto refill", "Read RFID on insertion",
                                                "Read RFID at startup"};
    for (int i = 0; i < 3; i++) {
        char path[64];
        snprintf(path, sizeof(path), "prefs.%s", keys[i]);
        if (!cJSON_IsBool(J(path)))
            continue;
        cfs_preference_switch(y, keys[i], labels[i], B(path));
        y += SETTINGS_ROW_PITCH;
    }
    setting_submenu(y, "Auto refill sequence", "route:refill_sequence", NULL, NULL);
    return true;
}

static bool refill_order_page(void) {
    ui_header("Auto refill sequence");
    if (!cJSON_GetArraySize(J("refill"))) {
        center_message("No matching spools",
                       "For automatic refill, load at least two spools\n"
                       "with the same material and color.",
                       NULL, NULL);
        return true;
    }
    lv_obj_t *list = scroll_area(GRID_BODY, HEIGHT - 12);
    const cJSON *group, *slot;
    int y = 0;
    cJSON_ArrayForEach(group, J("refill")) {
        const int in_line = 5;
        int count = cJSON_GetArraySize(group), index = 0;
        if (!count)
            continue;
        cJSON *first = slot_record(jstr(group, "0", ""));
        int height = LOOK_ROW + (count - 1) / in_line * 64;
        lv_obj_t *card = look_row(list, 0, y, GRID_WIDTH, NULL);
        lv_obj_set_height(card, height);
        const char *name = color_name(jstr(first, "color", "")),
                   *kind = jstr(first, "type", "Unknown");
        color_dot(card, 44, height / 2, 26, jstr(first, "color", "828b98"));
        look_text(card, *name ? name : kind, 84, height / 2 - (*name ? 28 : 14), 170, &font_ui_22,
                  LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        if (*name)
            look_text(card, kind, 84, height / 2 + 2, 170, &font_ui_18, LOOK_GRAY,
                      LV_TEXT_ALIGN_LEFT);
        cJSON_ArrayForEach(slot, group) {
            if (!cJSON_IsString(slot))
                continue;
            int x = 290 + index % in_line * 84, middle = 42 + index / in_line * 64;
            if (index)
                look_symbol(card, "chevron-right", x - 42, middle, 28, LOOK_GRAY);
            const char *id = slot->valuestring;
            look_spool(card, x, middle, 27, spool_color(slot_record(id)), spool_letter(id));
            index++;
        }
        y += height + GRID_GAP;
    }
    return true;
}

/* ---- Edit a spool ---- */

static bool edit_page(void) {
    cJSON *slot = slot_record(app.selected_slot);
    bool external = !strcmp(app.selected_slot, "E");
    if (!external && !slot)
        return false;
    bool identified = !external && jbool(slot, "rfid_identified", false);
    bool print_locked = slot_locked_for_print(app.selected_slot);
    bool read_only = identified || print_locked;
    if (!app.draft)
        app.draft = slot ? cJSON_Duplicate(slot, true) : cJSON_CreateObject();
    char title[80], temperature[30];
    if (external)
        snprintf(title, sizeof(title), "Spool holder");
    else
        snprintf(title, sizeof(title), "Slot %s", spool_letter(app.selected_slot));
    ui_header(title);
    cJSON *details = read_only ? slot : app.draft;
    const char *material = jstr(details, "name", ""), *hex = jstr(details, "color", "");
    double degrees = jnum(details, "nozzle_temp", 0);
    snprintf(temperature, sizeof(temperature), degrees > 0 ? "%.0f°C" : "—", degrees);
    static const char *const labels[] = {"Material", "Color", "Nozzle temp"},
                             *const symbols[] = {"cfs", "palette", "nozzle-heat"},
                             *const actions[] = {"route:materials", "route:colors",
                                                 "draft_temperature"};
    const char *name = *hex ? color_name(hex) : "";
    const char *values[] = {*material ? material : "Choose material",
                            *name  ? name
                            : *hex ? hex
                                   : "Choose color",
                            temperature};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = look_row(app.content, 0, GRID_BODY + i * (LOOK_ROW + GRID_GAP), GRID_WIDTH,
                                 read_only ? NULL : actions[i]);
        int right = GRID_WIDTH - 20;
        look_row_name(row, symbols[i], labels[i], NULL, 280);
        if (!read_only) {
            look_symbol(row, i == 2 ? "pencil" : "chevron-right", right - 12, LOOK_ROW / 2,
                        i == 2 ? 24 : 28, LOOK_GRAY);
            right -= 40;
        }
        if (i == 1 && *hex) {
            color_dot(row, right - 24, LOOK_ROW / 2, 24, hex);
            right -= 60;
        }
        const lv_font_t *font = look_fitting(values[i], right - 300, 22);
        look_text(row, values[i], 300, (LOOK_ROW - font->line_height) / 2, right - 300, font,
                  LOOK_LIGHT, LV_TEXT_ALIGN_RIGHT);
    }
    if (read_only) {
        if (print_locked || identified) {
            /* note_panel() counts in screen pixels. */
            lv_obj_t *card = look_card(0, GRID_ROW, 516, GRID_ROW_HEIGHT);
            look_symbol(card, "lock", 42, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
            lv_obj_t *label =
                text(card, print_locked ? ui_control_reason("save_slot") : "Read by RFID", 78, 0,
                     420, &font_ui_20, false);
            lv_obj_align(label, LV_ALIGN_LEFT_MID, 78, 0);
        }
        button_fixed(app.content, "Back", 0, GRID_ROW, 210, 64, "cancel_edit", false);
        return true;
    }
    button_fixed(app.content, "Cancel", 0, GRID_ROW, 210, 64, "cancel_edit", false);
    button_fixed(app.content, "Reset", 232, GRID_ROW, 210, 64, "reset_spool", false);
    /* The backend refuses a spool without a material or color. */
    lv_obj_t *save = button_fixed(app.content, "Save", 464, GRID_ROW, 210, 64,
                                  *material && *hex ? "save_slot" : NULL, true);
    look_blocked(save);
    return true;
}

static bool materials_page(void) {
    look_page();
    ui_header("Choose material");
    static const char *const filters[] = {"All", "PLA", "PETG", "ABS", "TPU", "Other"};
    lv_obj_t *bar = look_card(GRID_LEFT, GRID_BODY, GRID_WIDTH, 76);
    const int width = GRID_WIDTH / 6;
    for (int i = 0; i < 6; i++) {
        char action[40];
        snprintf(action, sizeof(action), "filter:%s", filters[i]);
        lv_obj_t *key = button_fixed(bar, "", i * width + 6, 6, width - 10, 64, action,
                                     !strcmp(filters[i], app.filter));
        lv_obj_set_style_border_width(key, 0, 0);
        lv_obj_set_style_radius(key, 11, 0);
        lv_obj_set_ext_click_area(key, 6);
        look_text(key, filters[i], 0, 32 - font_ui_22.line_height / 2, width - 10, &font_ui_22,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    }
    const int top = GRID_BODY + 88;
    lv_obj_t *list = scroll_area(top, HEIGHT - 12);
    lv_obj_set_pos(list, GRID_LEFT, top);
    lv_obj_set_width(list, GRID_WIDTH + 8);
    int shown = 0;
    const char *chosen = jstr(app.draft, "name", "");
    cJSON *material;
    cJSON_ArrayForEach(material, J("materials")) {
        const char *type = jstr(material, "type", ""), *name = jstr(material, "name", "");
        bool listed = !strcmp(app.filter, "All") || !strcmp(app.filter, type);
        if (!strcmp(app.filter, "Other")) {
            listed = true;
            for (int i = 1; i < 5; i++)
                listed &= strcmp(type, filters[i]) != 0;
        }
        if (!listed)
            continue;
        char *payload = encode(cJSON_Duplicate(material, true));
        size_t size = strlen(payload) + 16;
        char *action = malloc(size);
        snprintf(action, size, "material:%s", payload);
        lv_obj_t *key = look_row(list, shown % 2 * (GRID_HALF + GRID_GAP),
                                 shown / 2 * (LOOK_ROW + GRID_GAP), GRID_HALF, action);
        bool selected = !strcmp(name, chosen);
        look_row_name(key, NULL, name, type, GRID_HALF - (selected ? 60 : 16));
        if (selected)
            look_symbol(key, "check", GRID_HALF - 34, LOOK_ROW / 2, 30, LOOK_LIGHT);
        free(action);
        free(payload);
        shown++;
    }
    if (!shown)
        look_empty(list, "No matching materials");
    return true;
}

static bool colors_page(void) {
    look_page();
    ui_header("Choose color");
    static const char *const colors[] = {
        "000000", "808080", "C0C0C0", "FFFFFF", "D2B48C", "8B4513", "C12E1F", "FF0000", "FF8000",
        "FFD700", "FFFF00", "00FF00", "008000", "00FFFF", "0000FF", "0A2989", "800080", "9E007E",
    };
    const char *hex = jstr(app.draft, "color", "");
    hex += *hex == '#';
    const int width = (GRID_WIDTH - 5 * GRID_GAP) / 6, sample = 54;
    for (unsigned i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
        char action[16];
        snprintf(action, sizeof(action), "color:%s", colors[i]);
        lv_obj_t *key = button(
            app.content, "", GRID_LEFT + (int)(i % 6) * (GRID_WIDTH + GRID_GAP) / 6,
            GRID_BODY + (int)(i / 6) * (LOOK_ROW + GRID_GAP), width, LOOK_ROW, action, false);
        look_placed(key);
        lv_obj_set_style_border_width(key, 0, 0);
        lv_obj_set_ext_click_area(key, 6);
        lv_obj_t *patch = box(key, 5, 5, width - 10, sample - 4, false);
        lv_obj_clear_flag(patch, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(patch, 10, 0);
        lv_obj_set_style_border_width(patch, 0, 0);
        lv_obj_set_style_bg_color(patch, colour(colors[i]), 0);
        const char *name = color_name(colors[i]);
        look_text(key, name, 0, sample + 3, width,
                  lv_txt_get_width(name, strlen(name), &font_ui_18, 0, LV_TEXT_FLAG_NONE) >
                          width - 6
                      ? &font_ui_16
                      : &font_ui_18,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        if (!strcasecmp(hex, colors[i])) {
            lv_obj_set_style_outline_color(key, lv_color_hex(LOOK_LIGHT), 0);
            lv_obj_set_style_outline_width(key, 3, 0);
            color_check(key, width / 2 - 13, 17);
        }
    }
    lv_obj_t *custom = button(app.content, "", GRID_LEFT, GRID_ROW, GRID_HALF, GRID_ROW_HEIGHT,
                              "color_hex", false);
    look_placed(custom);
    lv_obj_set_style_border_width(custom, 0, 0);
    const char *name = color_name(hex);
    if (*hex)
        color_dot(custom, 48, GRID_ROW_HEIGHT / 2, 27, hex);
    else
        look_symbol(custom, "palette", 48, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
    look_text(custom, *name ? name : "Hex color", 90, *hex ? 18 : 33, 190, &font_ui_22, LOOK_LIGHT,
              LV_TEXT_ALIGN_LEFT);
    if (*hex)
        look_text(custom, hex, 90, 48, 190, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    look_symbol(custom, "pencil", GRID_HALF - 34, GRID_ROW_HEIGHT / 2, 24, LOOK_GRAY);
    look_action("check", "Done", 2, 2, "route:edit", TILE_MAIN);
    return true;
}

/* ---- Choose a spool for a print ---- */

static bool mapping_pick_page(void) {
    cJSON *filament = mapping_filament(), *record;
    look_page();
    const char *wanted = jstr(filament, "type", ""),
               *wanted_color = color_name(file_color(filament));
    char title[128];
    snprintf(title, sizeof(title), "Select filament%s%s%s%s", *wanted_color || *wanted ? ": " : "",
             wanted_color, *wanted_color && *wanted ? " " : "", wanted);
    ui_header(title);
    bool missing = mapping_color_missing(filament);
    lv_obj_t *list = scroll_area(GRID_BODY, missing ? GRID_ROW - 8 : HEIGHT - 12);
    lv_obj_set_pos(list, GRID_LEFT, GRID_BODY);
    lv_obj_set_width(list, GRID_WIDTH + 8);
    if (missing)
        note_panel("warning", "No loaded spool is close to this color", 8);
    int shown = 0;
    cJSON_ArrayForEach(record, J("slots")) {
        const char *slot = jstr(record, "slot", "");
        if (!known_slot(record) ||
            (!strcmp(slot, "E") && cJSON_GetArraySize(J("metadata.filaments")) > 1))
            continue;
        char action[64], source[80], detail[160];
        snprintf(action, sizeof(action), "mapping_set:%s", slot);
        source_label(source, sizeof(source), slot);
        bool compatible = compatible_material(filament, record), busy = filament_slot_busy(slot);
        bool selected = compatible && !strcmp(jstr(app.mapping, app.mapping_tool, ""), slot);
        lv_obj_t *key =
            button_fixed(list, "", shown % 2 * (GRID_HALF + GRID_GAP),
                         shown / 2 * (LOOK_ROW + GRID_GAP), GRID_HALF, LOOK_ROW, action, selected);
        look_placed(key);
        lv_obj_set_style_border_width(key, 0, 0);
        const char *type = jstr(record, "type", "Unknown material");
        const char *name = color_name(jstr(record, "color", ""));
        look_spool(key, 44, LOOK_ROW / 2, 28, spool_color(record), spool_letter(slot));
        snprintf(detail, sizeof(detail), "%s%s%s", *name ? type : "", *name ? " · " : "",
                 busy ? filament_activity_label() : source);
        look_text(key, *name ? name : type, 88, 13, 200, &font_ui_22, LOOK_LIGHT,
                  LV_TEXT_ALIGN_LEFT);
        look_text(key, compatible ? detail : "Other material", 88, 44, 240, &font_ui_18, LOOK_GRAY,
                  LV_TEXT_ALIGN_LEFT);
        if (busy)
            filament_spinner(key, GRID_HALF - 44, 14, 28);
        else if (selected)
            look_symbol(key, "check", GRID_HALF - 32, 30, 30, LOOK_LIGHT);
        if (!compatible) {
            lv_obj_add_state(key, LV_STATE_DISABLED);
            lv_obj_set_style_opa(key, 150, 0);
        }
        shown++;
    }
    if (!shown)
        center_message("No available filaments with known material and color.", "", NULL, NULL);
    return true;
}

/* ---- Time zone ---- */

static bool timezone_page(void) {
    look_page();
    ui_header("Time zone");
    const char *current = S("platform.timezone");
    const char *selection = *app.timezone_draft ? app.timezone_draft : current;
    char now[240];
    snprintf(now, sizeof(now), "Current: %s", *current ? current : "Not available");
    lv_obj_t *list = scroll_area(GRID_BODY, GRID_ROW - 8);
    lv_obj_set_pos(list, GRID_LEFT, GRID_BODY);
    lv_obj_set_width(list, GRID_WIDTH + 8);
    int y = 0, selected_y = 0;
    cJSON *zone;
    cJSON_ArrayForEach(zone, J("timezone_presets")) {
        const char *id = jstr(zone, "id", ""), *cities = jstr(zone, "cities", ""),
                   *label = jstr(zone, "label", ""), *name = jstr(zone, "name", label);
        bool selected = !strcmp(id, selection), active = !strcmp(id, current);
        /* What is about to change matters more than what is set now. */
        if (selected ? !active : active && !strcmp(selection, current))
            snprintf(now, sizeof(now), "%s: %s\n%s", active ? "Current" : "New", name, label);
        char action[160], detail[200];
        snprintf(action, sizeof(action), "timezone_pick:%s", id);
        snprintf(detail, sizeof(detail), *cities ? "%s · %s" : "%s", label, cities);
        lv_obj_t *row = button_fixed(list, "", 0, y, GRID_WIDTH, LOOK_ROW, action, selected);
        look_placed(row);
        lv_obj_set_style_border_width(row, 0, 0);
        look_row_name(row, NULL, name, detail, GRID_WIDTH - 180);
        if (selected) {
            char key[160];
            snprintf(key, sizeof(key), "timezone %s", id);
            look_keep_visible(row, key);
            selected_y = y;
            look_symbol(row, "check", GRID_WIDTH - 36, LOOK_ROW / 2, 30, LOOK_LIGHT);
        } else if (active)
            look_text(row, "Current", GRID_WIDTH - 160, (LOOK_ROW - font_ui_20.line_height) / 2,
                      140, &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
        y += LOOK_ROW + GRID_GAP;
    }
    if (!y) {
        center_message("Time zones unavailable", "", NULL, NULL);
        return true;
    }
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, LV_MAX(0, selected_y - LOOK_ROW - GRID_GAP), LV_ANIM_OFF);
    note_panel("globe", now, 6);
    lv_obj_t *apply = look_action("check", "Apply", 2, 2,
                                  strcmp(selection, current) ? "timezone_apply" : NULL, TILE_MAIN);
    lv_obj_clear_flag(apply, LV_OBJ_FLAG_PRESS_LOCK); /* Sliding off it does not count. */
    return true;
}

/* ---- Logs ---- */

static bool history_page(bool errors) {
    look_page();
    ui_log_tabs(errors);
    cJSON *events = J("events"), *operation;
    int shown = 0;
    for (int i = 0; i < cJSON_GetArraySize(events); i++)
        shown += jbool(cJSON_GetArrayItem(events, i), "fault", false) == errors;
    if (!shown && (errors || !cJSON_GetArraySize(J("operations")))) {
        center_message(errors ? "No errors recorded" : "No status messages yet", "", NULL, NULL);
        return true;
    }
    lv_obj_t *list;
    if (errors) {
        list = scroll_area(GRID_BODY, HEIGHT - 12);
        lv_obj_set_pos(list, GRID_LEFT, GRID_BODY);
        lv_obj_set_width(list, GRID_WIDTH + 8);
    } else
        list = line_list();
    int y = 0;
    if (!errors)
        cJSON_ArrayForEach(operation, J("operations")) {
            look_spinner(list, 38, y + LINE / 2, 28);
            look_text(list, jstr(operation, "label", "Operation in progress"), 116,
                      y + (LINE - font_ui_20.line_height) / 2, GRID_WIDTH - 136, &font_ui_20,
                      LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
            y += LINE;
            line_rule(list, y - 1);
        }
    for (int i = cJSON_GetArraySize(events) - 1; i >= 0; i--) {
        cJSON *event = cJSON_GetArrayItem(events, i);
        if (jbool(event, "fault", false) != errors)
            continue;
        time_t stamp = (time_t)jnum(event, "time", 0);
        struct tm tm;
        localtime_r(&stamp, &tm);
        char when[30];
        strftime(when, sizeof(when), errors ? "%H:%M" : "%H:%M:%S", &tm);
        const char *title = jstr(event, "title", "");
        if (!errors) {
            const int middle = y + (LINE - font_ui_20.line_height) / 2;
            look_text(list, when, 20, middle, 90, &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
            lv_obj_t *message = look_text(list, title, 116, middle, GRID_WIDTH - 136, &font_ui_20,
                                          LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
            ui_hold_label_scroll(message, message); /* A long one runs while held. */
            lv_obj_set_ext_click_area(message, (LINE - font_ui_20.line_height) / 2);
            y += LINE;
            line_rule(list, y - 1);
            continue;
        }
        const char *detail = jstr(event, "detail", "");
        char action[64], line[300];
        snprintf(action, sizeof(action), "error_event:%llu",
                 (unsigned long long)jnum(event, "id", 0));
        size_t first = strcspn(detail, "\r\n");
        snprintf(line, sizeof(line), "%.*s%s", (int)LV_MIN(first, 200), detail,
                 detail[first] ? "..." : "");
        lv_obj_t *row = look_row(list, 0, y, GRID_WIDTH, action);
        look_row_name(row, "warning", title, line, GRID_WIDTH - 140);
        look_text(row, when, GRID_WIDTH - 140, (LOOK_ROW - font_ui_20.line_height) / 2, 84,
                  &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
        look_symbol(row, "chevron-right", GRID_WIDTH - 32, LOOK_ROW / 2, 28, LOOK_GRAY);
        y += LOOK_ROW + GRID_GAP;
    }
    return true;
}

static bool installed_page(void) {
    look_page();
    ui_header("Installed software");
    lv_obj_t *list = line_list();
    int y = 0;
    for (int system = 1; system >= 0; system--) {
        look_text(list, system ? "System" : "K2 Unlocked packages", 20,
                  y + (LINE - font_ui_18.line_height) / 2 + 4, 600, &font_ui_18, LOOK_GRAY,
                  LV_TEXT_ALIGN_LEFT);
        y += LINE;
        int start = y;
        cJSON *entry;
        cJSON_ArrayForEach(entry, J("software.components")) {
            if (jbool(entry, "system", false) != system)
                continue;
            const int middle = y + (LINE - font_ui_20.line_height) / 2;
            line_rule(list, y - 1);
            look_text(list, jstr(entry, "name", ""), 20, middle, 330, &font_ui_20, LOOK_LIGHT,
                      LV_TEXT_ALIGN_LEFT);
            look_text(list, jstr(entry, "version", ""), 356, middle, GRID_WIDTH - 376, &font_ui_20,
                      LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
            y += LINE;
        }
        if (start == y) {
            line_rule(list, y - 1);
            look_text(list, system ? "Reading versions…" : "No K2 Unlocked packages installed", 20,
                      y + (LINE - font_ui_20.line_height) / 2, 640, &font_ui_20, LOOK_LIGHT,
                      LV_TEXT_ALIGN_LEFT);
            y += LINE;
        }
    }
    return true;
}

static bool plain_page(const char *route) {
    static const struct {
        const char *route;
        bool (*draw)(void);
    } pages[] = {{"tune", tune_page},           {"calibration", calibration_page},
                 {"refill", refill_page},       {"refill_sequence", refill_order_page},
                 {"edit", edit_page},           {"materials", materials_page},
                 {"colors", colors_page},       {"timezone", timezone_page},
                 {"installed", installed_page}, {"mapping_pick", mapping_pick_page}};
    for (unsigned i = 0; i < sizeof(pages) / sizeof(pages[0]); i++)
        if (!strcmp(route, pages[i].route))
            return pages[i].draw();
    if (!strcmp(route, "history") || !strcmp(route, "errors"))
        return history_page(!strcmp(route, "errors"));
    return false;
}
#endif
