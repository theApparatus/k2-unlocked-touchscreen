/* Pages of the new look. Part of views.c, so they can ask its functions about
 * slots, materials and locks instead of repeating those rules.
 *
 * Coordinates are screen pixels; see the grid in look.h. */
#ifdef SCREEN_LOOK

/* Labels that follow live values. look_reset() forgets them with the page. */
static struct {
    lv_obj_t *time, *fan, *goals[3], *targets[3], *bars[3], *moving[3];
    lv_obj_t *readings[4], *print;
    bool ready, tile, print_locked;
    char colors[256], activity[40];
} live;
static int list_scroll;

static const char *const heater_icons[] = {"nozzle-heat", "bed", "chamber"};

static int heater_kind(const char *key) {
    return !strcmp(key, "extruder") ? 0 : !strcmp(key, "heater_bed") ? 1 : 2;
}

/* The spool holder has no sensor for "loaded", so saved details are enough there. */
static lv_color_t spool_color(cJSON *record) {
    if (strcmp(jstr(record, "slot", ""), "E"))
        return printer_spool_colour(record);
    return slot_has_profile(record) ? colour(jstr(record, "color", "828b98"))
                                    : lv_color_hex(LOOK_PANEL);
}

/* ---- Home ---- */

/* The panel of the large picture. */
static void home_hero(void) {
    look_card(GRID_LEFT, GRID_TOP, GRID_LEFT_WIDTH, 456);
}

static void home_model(const char *path, const char *title, bool busy) {
    home_hero();
    ModelLook look = {GRID_LEFT + 2, 24, 336, *title ? 376 : 432, MODEL_TINT, 50, false};
    if (busy || !model_picture(app.content, path, look))
        preview_placeholder(app.content, look.left, look.top, look.width, look.height, busy);
    if (*title)
        look_text(app.content, title, GRID_LEFT + 14, 414, GRID_LEFT_WIDTH - 28, &font_ui_28,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
}

/* The printer at rest, with the spools of one CFS unit in their colors. The
 * original drawing is sized for a wider page, so this look has its own copy. */
static void home_printer(void) {
    model_picture_release();
    home_hero();
    char path[1400], unit[16];
    snprintf(path, sizeof(path), "%s/look-printer%s.png", app.assets, fitted() ? "-cfs" : "");
    lv_obj_t *base = ui_image_fit(app.content, path, GRID_LEFT, 40, GRID_LEFT_WIDTH, 400);
    if (!base || !fitted())
        return;
    home_unit(unit, sizeof(unit));
    bool known = B("status.k2_cfs.online") || presentation_cfs_startup() != CFS_NONE;
    for (int i = 0; i < 4; i++) {
        cJSON *record = NULL, *other;
        cJSON_ArrayForEach(other, J("slots")) {
            const char *slot = jstr(other, "slot", "");
            char group[16];
            slot_unit(slot, group, sizeof(group));
            if (*slot && slot[strlen(slot) - 1] == 'A' + i && !strcmp(group, unit))
                record = other;
        }
        char source[1410];
        snprintf(path, sizeof(path), "%s/look-printer-spool-%d.png", app.assets, i + 1);
        snprintf(source, sizeof(source), "A:%s", path);
        lv_obj_t *mask = lv_img_create(app.content);
        lv_img_set_src(mask, source);
        /* The masks are cut to the window of the CFS: WINDOW in assets/look/build.py. */
        lv_obj_set_pos(mask, lv_obj_get_style_x(base, 0) + 48, lv_obj_get_style_y(base, 0) + 38);
        /* A spool without a label is plain gray, an empty place is dark. */
        lv_color_t shade = !known || !jbool(record, "loaded", false) ? lv_color_hex(LOOK_BACK)
                           : *jstr(record, "color", "")              ? printer_spool_colour(record)
                                                                     : lv_color_hex(LOOK_GRAY);
        lv_obj_set_style_img_recolor(mask, shade, 0);
        lv_obj_set_style_img_recolor_opa(mask, LV_OPA_COVER, 0);
        lv_obj_clear_flag(mask, LV_OBJ_FLAG_CLICKABLE);
    }
}

static void home_progress(void) {
    lv_obj_t *status = button(app.content, "", GRID_RIGHT, GRID_TOP, GRID_RIGHT_WIDTH, 152,
                              "route:history", false);
    lv_obj_set_style_border_width(status, 0, 0);
    app.percent = look_text(status, "", 18, 8, 164, &font_look_60, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    /* The original page writes "1 h 12 min remaining" here; look_refresh()
     * shows the short form. */
    app.time_label = text(status, "", 0, 0, 10, &font_ui_18, false);
    lv_obj_add_flag(app.time_label, LV_OBJ_FLAG_HIDDEN);
    live.time = look_text(status, "", 176, 20, 146, &font_ui_22, LOOK_LIGHT, LV_TEXT_ALIGN_RIGHT);
    app.layer_label =
        look_text(status, "", 156, 50, 166, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
    app.status_label =
        look_text(status, "", 20, 90, 300, &font_ui_18, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    ui_hold_label_scroll(status, app.status_label);
    app.progress = look_bar(status, 20, 124, 300, 0);
}

/* What keeps the printer from being "Ready" although a file may be opened. */
static const char *home_activity(void) {
    if (presentation_policy()->stage == PRESENTATION_MOTORS)
        return "Initializing motors";
    if (nozzle_brush_active())
        return "Cleaning nozzle";
    static const char *const names[][2] = {{"home", "Homing"},
                                           {"calibrate", "Calibrating"},
                                           {"calibration_result", "Saving calibration"},
                                           {"load", "Loading filament"},
                                           {"unload", "Unloading filament"},
                                           {"release", "Releasing filament"},
                                           {"release_rest", "Releasing filament"},
                                           {"rfid_refresh", "Reading RFID"}};
    for (unsigned i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (active_operation(names[i][0]))
            return names[i][1];
    return "";
}

static void home_ready(bool printed) {
    lv_obj_t *card = look_card(GRID_RIGHT, GRID_TOP, GRID_RIGHT_WIDTH, 152);
    if (presentation_cable_fault()) {
        look_alert(card);
        look_text(card, "Cable fault", 88, 36, 240, &font_ui_30, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        text(card, "Switch off, wait 10 s,\nswitch on.", 88, 76, 240, &font_ui_20, false);
        return;
    }
    const char *activity = home_activity(), *state = S("status.print_stats.state");
    snprintf(live.activity, sizeof(live.activity), "%s", activity);
    const PresentationPolicy *policy = presentation_policy();
    const char *blocked = ui_control_reason("open_files");
    if (!strcmp(blocked, "Printer unavailable") || policy->stage != PRESENTATION_READY)
        ; /* That comes first. */
    else if (*activity)
        blocked = "";
    else if (presentation_cfs_startup() == CFS_ERROR && fitted()) {
        const char *error = S("status.box.startup_error");
        look_alert(card);
        error = *error ? error : "CFS initialization failed";
        lv_point_t size;
        lv_txt_get_size(&size, error, &font_ui_20, 0, 0, 240, LV_TEXT_FLAG_NONE);
        const int height = LV_MIN(size.y, 2 * font_ui_20.line_height), top = (112 - height) / 2;
        look_text(card, "CFS error", 88, top, 240, &font_ui_30, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *reason = text(card, error, 88, top + 40, 240, &font_ui_20, false);
        lv_label_set_long_mode(reason, LV_LABEL_LONG_DOT);
        lv_obj_set_height(reason, height);
        return;
    } else if (presentation_cfs_startup() == CFS_WAITING)
        activity = "Waiting for CFS";
    if (*blocked) {
        /* A fault is the brightest thing on the page. Waiting is not a fault. */
        bool warning = policy->surface == WARNING;
        if (warning)
            look_alert(card);
        if (policy->surface == PROGRESS)
            blocked = policy->title;
        lv_obj_t *reason = text(card, blocked, 0, 0, warning ? 224 : 288, &font_ui_28, false);
        if (!warning)
            lv_obj_set_style_text_align(reason, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(reason, LV_ALIGN_LEFT_MID, warning ? 88 : 26, 0);
        return;
    }
    if (*activity) {
        lv_obj_t *line = text(card, activity, 0, 0, 300, &font_ui_30, false);
        lv_obj_set_style_text_align(line, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(line, LV_ALIGN_CENTER, 0, 0);
        return;
    }
    /* How the last print ended, until the next one or a restart. */
    const char *words = "Ready", *symbol = "check";
    int size = 46;
    if (printed && !strcmp(state, "complete"))
        words = "Finished";
    else if (printed && !strcmp(state, "cancelled")) {
        words = "Stopped";
        symbol = "square";
        size = 38;
    } else if (printed && !strcmp(state, "error")) {
        words = "Failed";
        symbol = "warning";
        size = 40;
    }
    int width = lv_txt_get_width(words, strlen(words), &font_look_60, 0, LV_TEXT_FLAG_NONE);
    int left = (GRID_RIGHT_WIDTH - 60 - width) / 2;
    look_symbol(card, symbol, left + 23, 78, size, LOOK_LIGHT);
    look_text(card, words, left + 60, (152 - font_look_60.line_height) / 2, width + 4,
              &font_look_60, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
}

/* Dimmed like the tiles that cannot be tapped. */
static void home_locked(lv_obj_t *tile) {
    lv_obj_set_style_opa(tile, 140, 0);
}

static void home_readings(int top, int height) {
    look_card(GRID_RIGHT, top, GRID_RIGHT_WIDTH, height);
    const int width = GRID_RIGHT_WIDTH / 4;
    for (int i = 0; i < 4; i++) {
        cJSON *heater = i < 3 ? cJSON_GetArrayItem(J("heaters"), i) : NULL;
        char action[100] = "home_fans";
        if (i < 3)
            snprintf(action, sizeof(action), "temperature:%s", jstr(heater, "key", ""));
        bool usable = i == 3 || (heater && presentation_printer_ready());
        lv_obj_t *reading = button(app.content, "", GRID_RIGHT + i * width, top, width, height,
                                   usable ? action : NULL, false);
        lv_obj_set_style_border_width(reading, 0, 0);
        lv_obj_set_style_bg_opa(reading, 0, 0);
        const char *defaults[] = {"extruder", "heater_bed", "chamber"};
        const char *symbol =
            i == 3 ? "fan" : heater_icons[heater_kind(jstr(heater, "key", defaults[i]))];
        /* A locked button, but its number is what one reads while the printer moves. */
        lv_obj_set_style_opa(reading, LV_OPA_COVER, LV_STATE_DISABLED);
        look_symbol(reading, symbol, width / 2, 23, 28, LOOK_GRAY);
        lv_obj_t *value =
            look_text(reading, "", 0, 43, width, &font_ui_28, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        look_symbol(reading, "lock", width / 2 + 27, 23, 22, LOOK_GRAY);
        live.readings[i] = reading;
        if (i == 3) {
            live.fan = value;
            continue;
        }
        app.current[i] = value;
        live.goals[i] =
            look_text(reading, "", 0, 63, width, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    }
}

/* "2A" with several CFS units, "A" with one, "" for the spool holder. */
static const char *spool_letter(const char *slot) {
    static char letter[16];
    if (!strcmp(slot, "E"))
        return "";
    int units = 0;
    cJSON *record;
    char first[16] = "", unit[16];
    cJSON_ArrayForEach(record, J("slots")) {
        const char *other = jstr(record, "slot", "");
        if (!*other || !strcmp(other, "E"))
            continue;
        slot_unit(other, unit, sizeof(unit));
        if (strcmp(unit, first))
            units++;
        snprintf(first, sizeof(first), "%s", unit);
    }
    snprintf(letter, sizeof(letter), "%s", units > 1 || !*slot ? slot : slot + strlen(slot) - 1);
    return letter;
}

static void home_filament(int top, int height) {
    bool cfs = fitted();
    const char *action = cfs ? "home_filament_strip" : "route:filament";
    lv_obj_t *card =
        button(app.content, "", GRID_RIGHT, top, GRID_RIGHT_WIDTH, height, action, false);
    lv_obj_set_style_border_width(card, 0, 0);
    if (cfs && !B("status.k2_cfs.online") && presentation_cfs_startup() == CFS_NONE) {
        look_symbol(card, "cfs", 48, height / 2, 34, LOOK_GRAY);
        look_text(card, "CFS offline", 96, (height - font_ui_28.line_height) / 2, 220, &font_ui_28,
                  LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        return;
    }
    const char *shown = NULL;
    cJSON *record;
    cJSON_ArrayForEach(record, J("slots")) {
        const char *slot = jstr(record, "slot", "");
        if (*slot && (filament_slot_busy(slot) || (!shown && feeding_slot(slot))))
            shown = slot;
    }
    if (!cfs)
        shown = "E";
    if (shown) {
        record = slot_record(shown);
        bool busy = filament_slot_busy(shown);
        bool known = slot_has_profile(record);
        const char *letter = spool_letter(shown);
        lv_obj_t *spool = look_spool(card, 48, height / 2, 32, spool_color(record), letter);
        if (!known && !busy) {
            lv_obj_set_style_bg_color(spool, lv_color_hex(LOOK_PANEL), 0);
            lv_obj_set_style_border_color(spool, lv_color_hex(LOOK_OFF), 0);
        }
        if (busy)
            filament_spinner(card, 48 - 38, height / 2 - 38, 76);
        const char *name = known ? color_name(jstr(record, "color", "")) : "";
        const char *kind = known ? jstr(record, "type", "") : "";
        char detail[120];
        snprintf(detail, sizeof(detail), "%s%s%s", busy ? filament_activity_label() : kind,
                 !busy && !strcmp(shown, "E") && *kind ? " · " : "",
                 !busy && !strcmp(shown, "E") ? (*kind ? "Spool holder" : "Set details") : "");
        char slot_title[24];
        snprintf(slot_title, sizeof(slot_title), "Slot %s", letter);
        const char *title = *name                 ? name
                            : *kind               ? kind
                            : !strcmp(shown, "E") ? "Spool holder"
                                                  : slot_title;
        if (!known && !busy && strcmp(shown, "E"))
            snprintf(detail, sizeof(detail), "No label");
        look_text(card, title, 96, height / 2 - 34, 220, &font_ui_28, LOOK_LIGHT,
                  LV_TEXT_ALIGN_LEFT);
        bool identified = known && jbool(record, "rfid_identified", false);
        if (identified)
            icon(card, "rfid-identified", 97, height / 2 + 7, 16, lv_color_hex(LOOK_LIGHT));
        look_text(card, detail, identified ? 118 : 96, height / 2 + 5, identified ? 198 : 220,
                  &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
        return;
    }
    /* Nothing in the extruder: show the unit's spools instead. */
    char unit[16];
    home_unit(unit, sizeof(unit));
    int drawn = 0;
    cJSON_ArrayForEach(record, J("slots")) {
        const char *slot = jstr(record, "slot", "");
        char group[16];
        slot_unit(slot, group, sizeof(group));
        if (!*slot || !strcmp(slot, "E") || strcmp(group, unit) || drawn >= 4)
            continue;
        bool loaded = jbool(record, "loaded", false);
        const int width = GRID_RIGHT_WIDTH / 4, x = drawn * width;
        bool known = loaded && slot_has_profile(record);
        lv_obj_t *spool =
            look_spool(card, x + width / 2, 34, 25,
                       known ? spool_color(record) : lv_color_hex(LOOK_PANEL), spool_letter(slot));
        if (!known)
            lv_obj_set_style_border_color(spool, lv_color_hex(LOOK_OFF), 0);
        /* Two of the colors can look the same, so every spool has its name. */
        const char *name = known ? color_name(jstr(record, "color", "")) : "";
        name = !loaded ? "Empty" : *name ? name : known ? jstr(record, "type", "") : "No label";
        const lv_font_t *font = look_fitting(name, width - 4, 18);
        look_text(card, name, x + 2, 63, width - 4,
                  lv_txt_get_width(name, strlen(name), font, 0, LV_TEXT_FLAG_NONE) > width - 4
                      ? &font_ui_16
                      : font,
                  known ? LOOK_LIGHT : LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
        drawn++;
    }
    if (!drawn)
        look_text(card, "No filament", 20, (height - font_ui_28.line_height) / 2, 290, &font_ui_28,
                  LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
}

static void spool_colors(char *out, size_t size) {
    size_t used = 0;
    out[0] = 0;
    cJSON *record;
    cJSON_ArrayForEach(record, J("slots")) if (used < size) used +=
        snprintf(out + used, size - used, "%s%s%s;", jstr(record, "slot", ""),
                 jstr(record, "color", ""), jstr(record, "type", ""));
}

bool look_home(void) {
    look_page();
    bool starting = *S("platform.starting_file") != 0;
    bool printing = starting || app.printing || app.paused;
    const char *file = starting ? S("platform.starting_file") : S("status.print_stats.filename");
    char title[1024];
    file_title(title, sizeof(title), file);
    if (printing) {
        home_model(S("platform.thumbnail"), title, B("platform.print_preview_busy"));
        home_progress();
    } else {
        /* The last print stays in view until the next restart. */
        if (*S("platform.thumbnail") && *title)
            home_model(S("platform.thumbnail"), title, false);
        else
            home_printer();
        home_ready(*title != 0);
        live.ready = true;
    }
    home_readings(176, 88);
    home_filament(276, 88);
    bool lit = B("status.output_pin chamber_led.value");
    const char *light = lit ? "lightbulb" : "lightbulb-off";
    if (printing) {
        look_action("square", "Stop", 4, 1, starting ? NULL : "cancel_print", TILE_PLAIN);
        look_action("skip-object", "Skip", 3, 1, starting ? NULL : "route:objects", TILE_PLAIN);
        look_action(light, "Light", 2, 1, "{\"action\":\"light\"}", TILE_PLAIN);
        look_action(app.paused ? "play" : "pause", app.paused ? "Resume" : "Pause", 1, 1,
                    starting     ? NULL
                    : app.paused ? "{\"action\":\"resume\"}"
                                 : "{\"action\":\"pause\"}",
                    app.paused ? TILE_MAIN : TILE_PLAIN);
    } else {
        look_action("history", "Log", 4, 1, "route:history", TILE_PLAIN);
        look_action(light, "Light", 3, 1, "{\"action\":\"light\"}", TILE_PLAIN);
        /* The files can be opened at any time. The tile looks locked while the
         * backend would refuse to start one of them. */
        bool locked = *ui_control_reason("open_files") || *ui_control_reason("start_print");
        lv_obj_t *print =
            look_action("play", "Print", 2, 2, "open_files", locked ? TILE_PLAIN : TILE_MAIN);
        if (locked && !*ui_control_reason("open_files"))
            home_locked(print);
        live.print = print;
        live.print_locked = locked;
    }
    spool_colors(live.colors, sizeof(live.colors));
    return true;
}

/* ---- Heat ---- */

static bool heat_page(void) {
    int count = LV_MIN(cJSON_GetArraySize(J("heaters")), 3);
    if (!count)
        return false; /* The original page explains why. */
    look_page();
    ui_tabs(false, "heat");
    /* "All off" while there is something to turn off, and whenever nothing
     * prints. The backend's own rule locks it during a print. */
    bool tile = !app.printing && !app.paused;
    for (int i = 0; i < count; i++)
        tile |= jnum(cJSON_GetArrayItem(J("heaters"), i), "target", 0) > 0;
    live.tile = tile;
    const int height = tile ? GRID_BODY_HEIGHT : GRID_FULL_HEIGHT;
    const int middle = tile ? 74 : 112, goal = height - (tile ? 74 : 92);
    for (int i = 0; i < count; i++) {
        cJSON *heater = cJSON_GetArrayItem(J("heaters"), i);
        const char *key = jstr(heater, "key", "");
        char action[100];
        snprintf(action, sizeof(action), "temperature:%s", key);
        const int span = GRID_WIDTH + GRID_GAP, left = i * span / count;
        const int width = (i + 1) * span / count - left - GRID_GAP;
        lv_obj_t *card =
            button(app.content, "", GRID_LEFT + left, GRID_BODY, width, height, action, false);
        lv_obj_set_style_border_width(card, 0, 0);
        look_symbol(card, heater_icons[heater_kind(key)], 38, 38, 38, LOOK_GRAY);
        look_text(card, jstr(heater, "label", ""), 68, 38 - font_ui_24.line_height / 2, width - 76,
                  &font_ui_24, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
        app.current[i] = look_text(card, "", 18, middle, width - 16, &font_look_84, LOOK_LIGHT,
                                   LV_TEXT_ALIGN_LEFT);
        look_symbol(card, "arrow-right", 34, goal, 28, LOOK_GRAY);
        app.temperature_arrow[i] = NULL;
        live.targets[i] = look_text(card, "", 56, goal - font_ui_30.line_height / 2, width - 60,
                                    &font_ui_30, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        live.bars[i] = look_bar(card, 20, height - 36, width - 40, 0);
    }
    if (tile)
        look_action("cool", "All off", 2, 2, "{\"action\":\"heaters_off\"}", TILE_PLAIN);
    if (tile && (app.printing || app.paused))
        look_remark("All off is locked during a print.");
    return true;
}

/* ---- Fans ---- */

static bool fans_page(void) {
    look_page();
    ui_tabs(false, "fans");
    static const char *const fans[][4] = {
        {"Part cooling", "fan", "part", "fan"},
        {"Side fan", "fan_generic auxiliary_fan", "side", "fan"},
        {"Chamber exhaust", "fan_generic exhaust_fan", "exhaust", "fan"}};
    int y = GRID_BODY;
    for (int i = 0; i < 3; i++) {
        if (!cJSON_GetObjectItemCaseSensitive(J("settings"), fans[i][1]))
            continue;
        char path[80], words[20], action[40];
        snprintf(path, sizeof(path), "status.%s.speed", fans[i][1]);
        int speed = (int)round(N(path) * 100);
        if (fan_draft_until[i] > platform_millis())
            speed = fan_draft[i];
        lv_obj_t *card = look_card(GRID_LEFT, y, GRID_WIDTH, 84);
        look_symbol(card, "fan", 42, 42, 34, LOOK_GRAY);
        look_text(card, fans[i][0], 76, (84 - font_ui_22.line_height) / 2, 200, &font_ui_22,
                  LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        snprintf(words, sizeof(words), "%d%%", speed);
        lv_obj_t *output = look_text(card, words, 596, (84 - font_ui_28.line_height) / 2, 80,
                                     &font_ui_28, LOOK_LIGHT, LV_TEXT_ALIGN_RIGHT);
        lv_obj_t *slider = lv_slider_create(card);
        lv_obj_set_pos(slider, 284, 20);
        lv_obj_set_size(slider, 306, 44);
        snprintf(action, sizeof(action), "fan:%s", fans[i][2]);
        if (*ui_control_reason(action)) {
            lv_obj_add_state(slider, LV_STATE_DISABLED);
            lv_obj_set_style_opa(slider, 100, 0);
        }
        lv_slider_set_range(slider, 0, 100);
        lv_slider_set_value(slider, speed, LV_ANIM_OFF);
        static const unsigned parts[] = {LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB};
        for (int part = 0; part < 3; part++) {
            lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, parts[part]);
            lv_obj_set_style_radius(slider, part == 2 ? 5 : 12, parts[part]);
        }
        lv_obj_set_style_bg_color(slider, lv_color_hex(LOOK_TRACK), LV_PART_MAIN);
        lv_obj_set_style_bg_color(slider, app.accent, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(slider, lv_color_hex(LOOK_LIGHT), LV_PART_KNOB);
        lv_obj_set_style_pad_hor(slider, -17, LV_PART_KNOB);
        lv_obj_set_style_pad_ver(slider, 4, LV_PART_KNOB);
        lv_obj_set_ext_click_area(slider, 18);
        lv_obj_clear_flag(slider, LV_OBJ_FLAG_ADV_HITTEST);
        FanControl *control = calloc(1, sizeof(*control));
        control->name = strdup(fans[i][2]);
        control->output = output;
        lv_obj_add_event_cb(slider, slider_event, LV_EVENT_ALL, control);
        y += 96;
    }
    if (cJSON_GetArraySize(J("parts")))
        look_action("mesh-center", "Find on printer", 2, 2, "parts:fans", TILE_PLAIN);
    return true;
}

/* ---- Move ---- */

static void jog(int center_x, int center_y, const char *symbol, const char *axis,
                const char *action) {
    lv_obj_t *key = button(app.content, "", center_x - 38, center_y - 38, 77, 77, action, false);
    lv_obj_set_style_border_width(key, 0, 0);
    lv_obj_set_style_radius(key, 40, 0);
    lv_obj_set_style_bg_opa(key, axis ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_COVER, LV_STATE_PRESSED);
    look_symbol(key, symbol, 38, axis ? 28 : 38, 30, LOOK_LIGHT);
    if (axis)
        look_text(key, axis, 0, 44, 76, &font_ui_20, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
}

static bool move_page(void) {
    if (presentation_policy()->stage == PRESENTATION_PRINTING && !presentation_no_extrusion_pause())
        return false; /* The original page explains why. */
    look_page();
    ui_tabs(false, "move");
    if (ui_unavailable("Movement", "moving the axes"))
        return true;
    look_card(GRID_LEFT, GRID_BODY, GRID_LEFT_WIDTH, GRID_BODY_HEIGHT);
    const int x = 220, z = 388, y = GRID_BODY + GRID_BODY_HEIGHT / 2;
    lv_obj_t *pads[] = {look_card(x - 116, y - 116, 232, 232), look_card(z - 38, y - 116, 76, 232)};
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_radius(pads[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(pads[i], lv_color_hex(LOOK_TRACK), 0);
    }
    bool flat = axis_homed('x'), tall = axis_homed('z');
    jog(x, y - 77, "arrow-up", NULL, flat ? "jog:Y:1" : NULL);
    jog(x - 77, y, "arrow-left", NULL, flat ? "jog:X:-1" : NULL);
    jog(x, y, "house", "XY", "{\"action\":\"home\",\"axis\":\"XY\"}");
    jog(x + 77, y, "arrow-right", NULL, flat ? "jog:X:1" : NULL);
    jog(x, y + 77, "arrow-down", NULL, flat ? "jog:Y:-1" : NULL);
    jog(z, y - 77, "arrow-up", NULL, tall ? "jog:Z:1" : NULL);
    jog(z, y, "house", "Z", "{\"action\":\"home\",\"axis\":\"Z\"}");
    jog(z, y + 77, "arrow-down", NULL, tall ? "jog:Z:-1" : NULL);

    look_card(GRID_RIGHT, GRID_BODY, GRID_RIGHT_WIDTH, 84);
    for (int i = 0; i < 3; i++) {
        char action[30], axis[2] = {"XYZ"[i], 0};
        snprintf(action, sizeof(action), "position:%c", axis[0]);
        lv_obj_t *field = button(app.content, "", GRID_RIGHT + 5 + i * 111, GRID_BODY, 108, 84,
                                 axis_homed("xyz"[i]) ? action : NULL, false);
        lv_obj_set_style_border_width(field, 0, 0);
        look_text(field, axis, 0, 3, 108, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
        /* The original code centers this label in its parent. */
        lv_obj_t *row = box(field, 0, 22, 108, 36, false);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        app.positions[i] = text(row, "—", 0, 0, 104, &font_ui_25, false);
        centered(app.positions[i]);
        lv_obj_t *hidden = box(field, 0, 0, 1, 1, false);
        lv_obj_add_flag(hidden, LV_OBJ_FLAG_HIDDEN);
        app.position_targets[i] = text(hidden, "", 0, 0, 100, &font_ui_17, true);
        app.position_arrows[i] = text(hidden, "", 0, 0, 1, &font_ui_17, true);
        live.moving[i] =
            look_text(field, "", 0, 57, 108, &font_ui_17, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    }

    if (has("settings.extruder")) {
        bool hot = B("status.extruder.can_extrude") &&
                   N("status.extruder.temperature") >=
                       jnum(app.data, "settings.extruder.min_extrude_temp", 170);
        bool enabled =
            hot && app.step <= jnum(app.data, "settings.extruder.max_extrude_only_distance", 50);
        lv_obj_t *nozzle =
            look_tile(NULL, NULL, GRID_RIGHT, 184, 105, 84, "temperature:extruder", TILE_PLAIN);
        look_symbol(nozzle, "nozzle-heat", 52, 28, 32, LOOK_GRAY);
        lv_obj_t *value =
            look_text(nozzle, "", 0, 48, 104, &font_ui_25, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        live.targets[0] = value;
        for (int i = 0; i < 2; i++) {
            lv_obj_t *tile = look_tile(i ? "unload" : "load", i ? "Retract" : "Feed",
                                       GRID_RIGHT + 117 + i * 118, 184, 105, 84,
                                       !enabled ? NULL
                                       : i      ? "extrude:-1"
                                                : "extrude:1",
                                       TILE_PLAIN);
            if (!enabled)
                look_symbol(tile, "lock", 82, 18, 22, LOOK_LIGHT);
        }
    }
    look_tile("bed-mesh", "Bed map", GRID_RIGHT, 280, 164, 84,
              has("settings.bed_mesh") ? "route:mesh" : NULL, TILE_PLAIN);
    bool enabled = motors_locked();
    look_tile(enabled ? "motor-off" : "motor-on", enabled ? "Motors off" : "Motors on",
              GRID_RIGHT + 176, 280, 164, 84, "motor_toggle", TILE_PLAIN);

    lv_obj_t *steps_card = look_card(GRID_LEFT, GRID_ROW, GRID_WIDTH, GRID_ROW_HEIGHT);
    look_text(app.content, "mm", GRID_LEFT + 20, GRID_ROW + 34, 50, &font_ui_20, LOOK_GRAY,
              LV_TEXT_ALIGN_LEFT);
    double steps[] = {.1, 1, 10, 50, 100};
    for (int i = 0; i < 5; i++) {
        char caption[20], action[40];
        snprintf(caption, sizeof(caption), "%g", steps[i]);
        snprintf(action, sizeof(action), "step:%g", steps[i]);
        bool chosen = app.step == steps[i];
        lv_obj_t *step = button(steps_card, "", 72 + i * 122, 12, 116, 68, action, chosen);
        lv_obj_set_style_border_width(step, 0, 0);
        lv_obj_set_style_radius(step, 11, 0);
        lv_obj_set_ext_click_area(step, 8);
        look_text(step, caption, 0, 34 - font_ui_30.line_height / 2, 116, &font_ui_30, LOOK_LIGHT,
                  LV_TEXT_ALIGN_CENTER);
    }
    return true;
}

/* ---- Filament ---- */

static lv_obj_t *filament_card(cJSON *record, const char *slot, int x, int width, int top,
                               int bottom, bool initializing, const char *action) {
    bool external = !strcmp(slot, "E");
    bool scanning = !strcmp(S("filament_activity.action"), "rfid_refresh");
    bool identified = jbool(record, "rfid_identified", false);
    bool present =
        external ? slot_has_profile(record) || feeding_slot("E") : jbool(record, "loaded", false);
    bool busy = filament_slot_busy(slot);
    const char *hex = jstr(record, "color", "");
    char select[50];
    snprintf(select, sizeof(select), "slot:%s", slot);
    lv_obj_t *card = button(app.content, "", x, top, width, bottom - top, action ? action : select,
                            !action && !strcmp(slot, app.selected_slot));
    lv_obj_set_style_border_width(card, 3, 0);
    bool roomy = bottom - top > 220;
    const int size = roomy ? 92 : 70;
    int middle = width / 2 - 3, y = roomy ? 32 : 14;
    bool show_reel = present || jbool(record, "rfid_reading", false) || (busy && !scanning);
    lv_obj_t *reel = filament_reel(card, middle - size / 2, y, size,
                                   show_reel ? (*hex ? hex : "828b98") : NULL, record, slot);
    if (!external) {
        const lv_font_t *font = strlen(slot) > 1 ? &font_ui_18 : roomy ? &font_ui_28 : &font_ui_20;
        lv_obj_t *letter = text(reel, slot, 0, 0, size, font, false);
        centered(letter);
        lv_obj_align(letter, LV_ALIGN_CENTER, 0, 0);
    }
    if (!initializing && !external && B("status.k2_cfs.rfid_supported") && present && !identified) {
        char scan[50];
        snprintf(scan, sizeof(scan), "rfid_refresh:%s", slot);
        lv_obj_t *refresh = button_fixed(card, "", width - 58, 0, 52, 52, scan, false);
        lv_obj_set_pos(refresh, width - 58, 0);
        lv_obj_set_size(refresh, 52, 52);
        lv_obj_set_style_border_width(refresh, 0, 0);
        lv_obj_set_style_bg_opa(refresh, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(refresh, LV_OPA_COVER, LV_STATE_PRESSED);
        icon(refresh, "rfid-refresh", 17, 4, 32, lv_color_hex(LOOK_LIGHT));
    }
    const char *kind = present ? jstr(record, "type", "") : "";
    const char *material = *kind          ? kind
                           : initializing ? ""
                           : external     ? ""
                           : present      ? "No label"
                                          : "Empty";
    const char *name = present && *kind ? color_name(hex) : "";
    int line = y + size + (roomy ? 10 : 4);
    if (external && !*name) {
        name = "Spool holder";
        if (!*material)
            material = present ? "" : "Empty";
    }
    const lv_font_t *font = &font_ui_22;
    if (lv_txt_get_width(name, strlen(name), font, 0, LV_TEXT_FLAG_NONE) > width - 8)
        font = &font_ui_18;
    if (*name)
        look_text(card, name, 0, line, width - 6, font, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    if (*material)
        filament_material_label(card, material, 0, *name ? line + (roomy ? 32 : 26) : line,
                                width - 6, identified, &font_ui_18, true);
    if (external && *kind && roomy)
        look_text(card, "Spool holder", 0, line + 58, width - 6, &font_ui_17, LOOK_GRAY,
                  LV_TEXT_ALIGN_CENTER);
    if (busy && !scanning)
        look_text(card, filament_activity_label(), 0, bottom - top - (roomy ? 44 : 38), width - 6,
                  &font_ui_18, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    else if (feeding_slot(slot)) {
        int height = roomy ? 48 : 34, w = roomy ? 112 : 100;
        lv_obj_t *use =
            box(card, middle - w / 2, bottom - top - height - (roomy ? 14 : 8), w, height, false);
        lv_obj_clear_flag(use, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(use, 11, 0);
        lv_obj_set_style_border_width(use, 0, 0);
        lv_obj_set_style_bg_color(use, lv_color_hex(LOOK_LIGHT), 0);
        const int start = (w - 82) / 2;
        icon(use, "nozzle", start, (height - 28) / 2, 28, lv_color_hex(LOOK_BACK));
        look_text(use, "In use", start + 32, (height - font_ui_18.line_height) / 2, 60, &font_ui_18,
                  LOOK_BACK, LV_TEXT_ALIGN_LEFT);
    }
    return card;
}

static void filament_unit_reading(int left, int width, const char *error) {
    if (error && presentation_cable_fault()) { /* Its reason needs a page of its own. */
        look_tile("warning", "Cable fault", left, GRID_ROW, width, GRID_ROW_HEIGHT,
                  "route:printer_status", TILE_PLAIN);
        return;
    }
    lv_obj_t *card = look_card(left, GRID_ROW, width, GRID_ROW_HEIGHT);
    if (error) {
        lv_point_t size;
        const bool wide = width >= GRID_LEFT_WIDTH;
        const int left = wide ? 78 : 48, room = GRID_ROW_HEIGHT - 10;
        const lv_font_t *font = wide ? &font_ui_20 : &font_ui_18;
        lv_txt_get_size(&size, error, font, 0, 0, width - left - 6, LV_TEXT_FLAG_NONE);
        if (size.y > room) {
            font = &font_ui_15;
            lv_txt_get_size(&size, error, font, 0, 0, width - left - 6, LV_TEXT_FLAG_NONE);
        }
        const int height = LV_MIN(size.y, room);
        look_symbol(card, "warning", wide ? 42 : 26, GRID_ROW_HEIGHT / 2, 34, LOOK_LIGHT);
        lv_obj_t *reason =
            text(card, error, left, (GRID_ROW_HEIGHT - height) / 2, width - left - 6, font, false);
        lv_label_set_long_mode(reason, LV_LABEL_LONG_DOT);
        lv_obj_set_height(reason, height);
        return;
    }
    if (*filament_activity_label() && strcmp(S("filament_activity.action"), "rfid_refresh")) {
        /* The driver has no way to end it halfway. */
        look_symbol(card, "information", 26, GRID_ROW_HEIGHT / 2, 34, LOOK_GRAY);
        lv_obj_t *words = text(card, "Can't be stopped", 48, 0, width - 54, &font_ui_18, false);
        lv_obj_align(words, LV_ALIGN_LEFT_MID, 48, 0);
        return;
    }
    cJSON *unit, *reading = NULL;
    cJSON_ArrayForEach(unit, J("status.box.boxes")) if (jbool(unit, "online", false) &&
                                                        jnum(unit, "address", 0) ==
                                                            strtol(app.cfs_unit, NULL, 10)) {
        reading = unit;
        break;
    }
    const char *const fields[] = {"temp_c", "humidity_pct"}, *const symbols[] = {"thermometer",
                                                                                 "droplets"};
    for (int i = 0; i < 2; i++) {
        cJSON *number = jget(reading, fields[i]);
        char value[24];
        if (cJSON_IsNumber(number))
            snprintf(value, sizeof(value), i ? "%.0f%%" : "%.0f°", number->valuedouble);
        else
            snprintf(value, sizeof(value), "—");
        look_symbol(card, symbols[i], width / 4 + i * width / 2, 30, i ? 32 : 34, LOOK_GRAY);
        look_text(card, value, i * width / 2, 50, width / 2, &font_ui_25, LOOK_LIGHT,
                  LV_TEXT_ALIGN_CENTER);
    }
}

/* The unit and spool the original page would select. */
static void filament_select(char groups[][16], int boxes) {
    if (app.select_feeding_cfs) {
        const char *busy = S("filament_activity.slot"), *chosen = NULL;
        if (*filament_activity_label() && *busy && strcmp(busy, "E"))
            chosen = busy;
        cJSON *record;
        cJSON_ArrayForEach(record, J("slots")) {
            const char *slot = jstr(record, "slot", "");
            if (!chosen && strcmp(slot, "E") && feeding_slot(slot))
                chosen = slot;
        }
        if (chosen) {
            slot_unit(chosen, app.cfs_unit, sizeof(app.cfs_unit));
            snprintf(app.selected_slot, sizeof(app.selected_slot), "%s", chosen);
        }
        app.select_feeding_cfs = false;
    }
    for (int i = 0; i < boxes; i++)
        if (!strcmp(app.cfs_unit, groups[i]))
            return;
    if (boxes)
        snprintf(app.cfs_unit, sizeof(app.cfs_unit), "%.15s", groups[0]);
}

static void filament_units(char groups[][16], int boxes) {
    int width = (GRID_WIDTH - 8 * (boxes - 1)) / boxes;
    for (int i = 0; i < boxes; i++) {
        char label[32], action[32];
        snprintf(label, sizeof(label), "CFS %.15s", groups[i]);
        snprintf(action, sizeof(action), "unit:%.15s", groups[i]);
        bool open = !strcmp(app.cfs_unit, groups[i]);
        lv_obj_t *tab = look_tile(NULL, NULL, GRID_LEFT + i * (width + 8), GRID_BODY, width, 64,
                                  action, TILE_PLAIN);
        lv_obj_set_ext_click_area(tab, 7);
        if (open)
            lv_obj_set_style_bg_color(tab, lv_color_hex(LOOK_TILE), 0);
        look_text(tab, label, 2, 32 - font_ui_22.line_height / 2, width - 4, &font_ui_22,
                  open ? LOOK_LIGHT : LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    }
}

static bool filament_page(void) {
    const char *error = NULL;
    if (presentation_cfs_startup() == CFS_ERROR) {
        error = S("status.box.startup_error");
        if (!*error)
            error = "CFS initialization failed";
    }
    bool offline = fitted() && !B("status.k2_cfs.online");
    /* These explain themselves on the original page. */
    if (((!app.connected || strcmp(S("status.webhooks.state"), "ready")) &&
         presentation_policy()->stage == PRESENTATION_PRINTING) ||
        (offline && presentation_cfs_startup() == CFS_NONE &&
         strcmp(S("filament_activity.action"), "rfid_refresh")))
        return false;
    bool initializing = offline || presentation_cfs_startup() != CFS_NONE;
    look_page();
    ui_tabs(false, "filament");
    char groups[16][16] = {{0}};
    int boxes = 0;
    cJSON *record;
    if (fitted())
        cJSON_ArrayForEach(record, J("slots")) {
            const char *slot = jstr(record, "slot", "");
            char unit[16];
            slot_unit(slot, unit, sizeof(unit));
            bool seen = !*slot || !strcmp(slot, "E");
            for (int i = 0; i < boxes; i++)
                seen |= !strcmp(groups[i], unit);
            if (!seen && boxes < 16)
                snprintf(groups[boxes++], sizeof(groups[0]), "%.15s", unit);
        }
    filament_select(groups, boxes);
    if (!fitted())
        snprintf(app.selected_slot, sizeof(app.selected_slot), "E");
    if (boxes > 1)
        filament_units(groups, boxes);

    cJSON *shown[17];
    int count = 0;
    if (fitted())
        cJSON_ArrayForEach(record, J("slots")) {
            const char *slot = jstr(record, "slot", "");
            char unit[16];
            slot_unit(slot, unit, sizeof(unit));
            if (*slot && strcmp(slot, "E") && !strcmp(unit, app.cfs_unit) && count < 16)
                shown[count++] = record;
        }
    shown[count++] = slot_record("E");
    int width = (GRID_WIDTH - 12 * (count - 1)) / count, left = GRID_LEFT;
    int top = boxes > 1 ? GRID_BODY + 72 : GRID_BODY;
    /* Full width: the cards differ by at most one pixel. */
    const int span = count > 1 ? GRID_WIDTH + 12 : width + 12;
    const char *by_hand = slot_locked_for_print("E") ? "rfid_details" : "edit_slot";
    for (int i = 0; i < count; i++)
        filament_card(shown[i], i == count - 1 ? "E" : jstr(shown[i], "slot", ""),
                      left + i * span / count, (i + 1) * span / count - i * span / count - 12, top,
                      GRID_BODY + GRID_BODY_HEIGHT, initializing,
                      fitted() || initializing ? NULL : by_hand);
    if (!fitted()) {
        /* Without a CFS, filament is loaded and unloaded by hand. */
        if (error)
            filament_unit_reading(GRID_LEFT, GRID_LEFT_WIDTH, error);
        look_action("pencil", slot_locked_for_print("E") ? "Details" : "Edit", 2, 2,
                    initializing ? NULL : by_hand, TILE_PLAIN);
        return true;
    }

    /* The same rules as the original row of buttons. While the CFS starts or
     * reports an error, Release stays reachable through CFS preferences. */
    cJSON *selected = slot_record(app.selected_slot);
    bool external = !strcmp(app.selected_slot, "E");
    const char *active = S("status.k2_cfs.active_slot");
    bool can_load = external || jbool(selected, "loaded", false);
    bool can_unload = !*active || slot_record(active);
    bool read_only = (!external && jbool(selected, "rfid_identified", false)) ||
                     slot_locked_for_print(app.selected_slot);
    bool scanning = !strcmp(S("filament_activity.action"), "rfid_refresh") &&
                    filament_slot_busy(app.selected_slot);
    char load[40] = "Load", unload[40] = "Unload";
    const char *letter = spool_letter(app.selected_slot);
    if (*letter)
        snprintf(load, sizeof(load), "Load %.8s", letter);
    if (*active && strcmp(active, "E"))
        snprintf(unload, sizeof(unload), "Unload %.8s", spool_letter(active));
    filament_unit_reading(GRID_LEFT, 164, error);
    look_action("sliders-horizontal", "CFS", 6, 1, "route:refill", TILE_PLAIN);
    look_action("pencil", read_only ? "Details" : "Edit", 5, 1,
                initializing                          ? NULL
                : (selected || external) && read_only ? "rfid_details"
                : (selected || external) && !scanning ? "edit_slot"
                                                      : NULL,
                TILE_PLAIN);
    look_action("unload", unload, 4, 2, can_unload ? "unload" : NULL, TILE_PLAIN);
    /* The spool in use is loaded already, so this is not the obvious next step. */
    look_action("load", load, 2, 2, can_load ? "load" : NULL,
                feeding_slot(app.selected_slot) ? TILE_PLAIN : TILE_MAIN);
    return true;
}

/* ---- Files ---- */

/* The list and the selected file share one page, so "file" also shows the list. */
static bool list_shown(bool recording) {
    return !strcmp(app.route, recording ? "recordings" : "files") ||
           (!recording && !strcmp(app.route, "file"));
}

/* A video: its picture and name, then save and delete. */
static void video_row_create(BrowserRow *row) {
    row->card = look_row(browser.list, 0, 0, GRID_WIDTH, NULL);
    lv_obj_set_height(row->card, BROWSER_ROW_HEIGHT);
    lv_obj_add_flag(row->card, LV_OBJ_FLAG_EVENT_BUBBLE);
    row->content = lv_obj_create(row->card);
    lv_obj_remove_style_all(row->content);
    lv_obj_set_size(row->content, GRID_WIDTH - 176, BROWSER_ROW_HEIGHT);
    lv_obj_clear_flag(row->content, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t **keys[] = {&row->save, &row->remove};
    static const char *const symbols[] = {"usb", "trash-2"};
    for (int i = 0; i < 2; i++) {
        lv_obj_t *key = button_fixed(row->card, "", GRID_WIDTH - 176 + i * 88, 0, 88,
                                     BROWSER_ROW_HEIGHT, "", false);
        lv_obj_add_flag(key, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_set_style_border_width(key, 0, 0);
        lv_obj_set_style_bg_opa(key, LV_OPA_TRANSP, 0);
        lv_obj_set_style_bg_opa(key, LV_OPA_COVER, LV_STATE_PRESSED);
        look_symbol(key, symbols[i], 44, BROWSER_ROW_HEIGHT / 2, 34, LOOK_GRAY);
        *keys[i] = key;
    }
}

static bool list_row_create(void *browser_row, bool recording) {
    BrowserRow *row = browser_row;
    if (recording) {
        video_row_create(row);
        return true;
    }
    int width = GRID_RIGHT_WIDTH;
    row->card = box(browser.list, 0, 0, width, BROWSER_ROW_HEIGHT, false);
    lv_obj_clear_flag(row->card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(row->card, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_border_width(row->card, 0, 0);
    row->open = button(row->card, "", 0, 0, width, BROWSER_ROW_HEIGHT, "", false);
    lv_obj_add_flag(row->open, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_bg_color(row->open, lv_color_hex(LOOK_PANEL), 0);
    lv_obj_set_style_bg_color(row->open, lv_color_hex(LOOK_TILE), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(row->open, lv_color_hex(LOOK_TILE), LV_STATE_PRESSED);
    lv_obj_set_style_border_width(row->open, 3, 0);
    row->content = lv_obj_create(row->open);
    lv_obj_remove_style_all(row->content);
    lv_obj_set_pos(row->content, -3, -3);
    lv_obj_set_size(row->content, width, BROWSER_ROW_HEIGHT);
    lv_obj_clear_flag(row->content, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    /* No row->remove: deleting moved below the picture of the selected file. */
    return true;
}

static bool list_row_content(lv_obj_t *content, const cJSON *item, const char *thumbnail,
                             bool recording) {
    int width = recording ? GRID_WIDTH - 176 : GRID_RIGHT_WIDTH;
    lv_obj_clean(content);
    const char *path = jstr(item, "path", "");
    const char *open = app.preview_waiting ? app.file : S("file");
    bool selected = !recording && !strcmp(app.route, "file") && !strcmp(path, open);
    lv_obj_t *frame = lv_obj_get_parent(content);
    if (!recording)
        lv_obj_set_style_border_color(frame, lv_color_hex(selected ? LOOK_LIGHT : LOOK_PANEL), 0);
    ModelLook look = {10, 8, 76, 62, MODEL_TINT, 50, true};
    if (!model_picture(content, thumbnail, look))
        look_symbol(content, recording ? "video" : "model", 48, 39, 34, LOOK_OFF);
    char title[1024];
    file_title(title, sizeof(title), path);
    look_text(content, title, 98, 11, width - 108, &font_ui_22, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    time_t stamp = (time_t)jnum(item, "modified", 0);
    struct tm tm;
    char modified[80];
    if (stamp && localtime_r(&stamp, &tm)) {
        strftime(modified, sizeof(modified), "%d %b %Y · %H:%M", &tm);
        look_text(content, modified, 98, 42, width - 108, &font_ui_18, LOOK_GRAY,
                  LV_TEXT_ALIGN_LEFT);
    }
    return true;
}

static void file_facts(bool reading) {
    char values[3][40];
    int minutes = (int)round(N("metadata.estimated_time") / 60);
    if (minutes >= 60)
        snprintf(values[0], sizeof(values[0]), "%d h %d min", minutes / 60, minutes % 60);
    else
        snprintf(values[0], sizeof(values[0]), "%d min", minutes);
    snprintf(values[1], sizeof(values[1]), "%.0f g", N("metadata.filament_weight_total"));
    snprintf(values[2], sizeof(values[2]), "%.0f", N("metadata.layer_count"));
    const char *const symbols[] = {"pending", "cfs", "layers"};
    int widths[3], total = 0;
    for (int i = 0; i < 3; i++) {
        if (reading)
            snprintf(values[i], sizeof(values[i]), "—");
        widths[i] =
            lv_txt_get_width(values[i], strlen(values[i]), &font_ui_20, 0, LV_TEXT_FLAG_NONE);
        total += 34 + widths[i];
    }
    int gap = LV_MAX(8, LV_MIN(22, (GRID_LEFT_WIDTH - 16 - total) / 2));
    int x = GRID_LEFT + (GRID_LEFT_WIDTH - total - 2 * gap) / 2;
    for (int i = 0; i < 3; i++) {
        look_symbol(app.content, symbols[i], x + 14, 340, 28, LOOK_GRAY);
        look_text(app.content, values[i], x + 34, 340 - font_ui_20.line_height / 2, widths[i] + 2,
                  &font_ui_20, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        x += 34 + widths[i] + gap;
    }
}

static void file_selected(void) {
    look_card(GRID_LEFT, GRID_TOP, GRID_LEFT_WIDTH, 352);
    const char *path = app.preview_waiting ? app.file : S("file");
    bool open = !strcmp(app.route, "file") && *path;
    /* Files can still be looked at and deleted during a print, but not started. */
    bool printing = presentation_policy()->stage == PRESENTATION_PRINTING;
    if (!open) {
        look_symbol(app.content, "model", GRID_LEFT + GRID_LEFT_WIDTH / 2, 150, 96, LOOK_TRACK);
        look_text(app.content, "Choose a file", GRID_LEFT, 226, GRID_LEFT_WIDTH, &font_ui_28,
                  LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    } else {
        if (path != app.file)
            snprintf(app.file, sizeof(app.file), "%s", path);
        bool reading = app.preview_waiting || B("file_read.busy");
        ModelLook look = {GRID_LEFT + 2, 20, 336, 258, MODEL_TINT, 50, true};
        if (reading || !model_picture(app.content, S("platform.file_thumbnail"), look))
            preview_placeholder(app.content, look.left, look.top, look.width, look.height, reading);
        char title[1024];
        file_title(title, sizeof(title), path);
        look_text(app.content, title, GRID_LEFT + 12, 282, GRID_LEFT_WIDTH - 24, &font_ui_28,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        if (printing)
            look_text(app.content, "A print is running", GRID_LEFT,
                      340 - font_ui_20.line_height / 2, GRID_LEFT_WIDTH, &font_ui_20, LOOK_GRAY,
                      LV_TEXT_ALIGN_CENTER);
        else
            file_facts(reading);
    }
    bool reading = app.preview_waiting || B("file_read.busy");
    bool missing = has("file_read") && !cJSON_GetArraySize(J("metadata"));
    const int column = 88;
    char *remove = open ? browser_action("file_delete:", "file", app.file) : NULL;
    look_tile("trash-2", "Delete", GRID_LEFT, GRID_ROW, column - 12, GRID_ROW_HEIGHT, remove,
              TILE_PLAIN);
    free(remove);
    int x = GRID_LEFT + column;
    if (B("calibrate_before_print")) {
        lv_obj_t *tile = look_tile(NULL, "Calibrate", x, GRID_ROW, column - 12, GRID_ROW_HEIGHT,
                                   open && !printing ? "calibrate_before" : NULL, TILE_PLAIN);
        lv_obj_t *track = box(tile, (column - 12 - 48) / 2, 19, 48, 30, false);
        lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(track, 15, 0);
        lv_obj_set_style_border_width(track, calibrate_before ? 0 : 3, 0);
        lv_obj_set_style_border_color(track, lv_color_hex(LOOK_GRAY), 0);
        lv_obj_set_style_bg_color(track, lv_color_hex(calibrate_before ? LOOK_LIGHT : LOOK_PANEL),
                                  0);
        lv_obj_t *thumb =
            box(track, 0, 0, calibrate_before ? 22 : 16, calibrate_before ? 22 : 16, false);
        lv_obj_clear_flag(thumb, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(thumb, 11, 0);
        lv_obj_set_style_border_width(thumb, 0, 0);
        lv_obj_set_style_bg_color(thumb, lv_color_hex(calibrate_before ? LOOK_BACK : LOOK_GRAY), 0);
        lv_obj_align(thumb, calibrate_before ? LV_ALIGN_RIGHT_MID : LV_ALIGN_LEFT_MID,
                     calibrate_before ? -4 : 4, 0);
        x += column;
    }
    lv_obj_t *start = look_tile("play", "Print", x, GRID_ROW, GRID_LEFT + GRID_LEFT_WIDTH - x,
                                GRID_ROW_HEIGHT, open ? "review_mapping" : NULL, TILE_MAIN);
    if (reading || missing || printing)
        lv_obj_add_state(start, LV_STATE_DISABLED);
    look_blocked(start);
}

/* The list keeps its place when a file is chosen. */
static void list_restore(void) {
    if (browser.list && !browser.recording && list_scroll > 0) {
        lv_obj_update_layout(browser.list);
        lv_obj_scroll_to_y(browser.list, list_scroll, LV_ANIM_OFF);
        browser_window_refresh();
    }
}

static bool files_page(void) {
    look_page();
    file_selected();
    /* files_view() works in the area left of here, with its own x of zero. */
    lv_obj_t *content = app.content;
    lv_obj_t *side = lv_obj_create(content);
    lv_obj_remove_style_all(side);
    lv_obj_set_pos(side, GRID_RIGHT, 0);
    lv_obj_set_size(side, WIDTH - GRID_RIGHT, HEIGHT);
    lv_obj_clear_flag(side, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    app.content = side;
    files_view(false);
    app.content = content;
    lv_obj_set_width(browser.list, GRID_RIGHT_WIDTH + 8);
    list_restore();
    return true;
}

/* ---- Print start ---- */

static void mapping_side(lv_obj_t *row, int x, lv_color_t color, const char *letter,
                         const char *name, const char *kind, const char *second, bool strong) {
    look_spool(row, x + 44, 42, 28, color, letter);
    const char *first = *name ? name : kind;
    look_text(row, first, x + 88, 9, 190, &font_ui_25, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_text(row, second, x + 88, 44, 190, strong ? &font_ui_22 : &font_ui_20,
              strong ? LOOK_LIGHT : LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
}

static bool mapping_page(void) {
    if (presentation_policy()->stage == PRESENTATION_PRINTING)
        return false; /* The original page explains why. */
    look_page();
    lv_obj_t *bar = look_card(GRID_LEFT, GRID_TOP, GRID_WIDTH, GRID_HEAD);
    lv_obj_t *back = button_fixed(bar, "", 4, 4, 64, 56, "back", false);
    lv_obj_set_pos(back, 4, 4);
    lv_obj_set_size(back, 64, 56);
    lv_obj_set_ext_click_area(back, 12);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_style_border_width(back, 0, 0);
    lv_obj_set_style_bg_opa(back, LV_OPA_TRANSP, 0);
    look_symbol(back, "back", 32, 28, 34, LOOK_LIGHT);
    char title[1024];
    file_title(title, sizeof(title), S("file"));
    look_text(bar, title, 76, 32 - font_ui_25.line_height / 2, 280, &font_ui_25, LOOK_LIGHT,
              LV_TEXT_ALIGN_LEFT);
    look_text(bar, "Spool", 380, 32 - font_ui_22.line_height / 2, 200, &font_ui_22, LOOK_GRAY,
              LV_TEXT_ALIGN_LEFT);

    lv_obj_t *list = scroll_area(GRID_BODY, GRID_ROW - 8);
    lv_obj_set_pos(list, GRID_LEFT, GRID_BODY);
    lv_obj_set_width(list, GRID_WIDTH + 8);
    int count = cJSON_GetArraySize(J("metadata.filaments"));
    if (count > 3)
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ON);
    const int half = GRID_RIGHT - GRID_LEFT;
    for (int i = 0; i < (count ? count : 1); i++) {
        cJSON *filament = cJSON_GetArrayItem(J("metadata.filaments"), i);
        int tool = (int)jnum(filament, "tool", 0);
        char key[20], action[64];
        snprintf(key, sizeof(key), "%d", tool);
        snprintf(action, sizeof(action), "mapping_pick:%d", tool);
        const char *target = jstr(app.mapping, key, "");
        cJSON *record = slot_record(target);
        bool known = known_slot(record);
        /* A color mismatch only informs; a material mismatch still blocks the print. */
        bool mismatch = known && !compatible_material(filament, record);
        ColorMatch match = known && !mismatch
                               ? color_compare(file_color(filament), jstr(record, "color", ""))
                               : COLOR_UNKNOWN;
        bool different = match == COLOR_DIFFERENT, warn = mismatch || different;
        lv_obj_t *row = box(list, 0, i * 96, GRID_WIDTH, 84, false);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(row, 0, 0);
        const char *wanted = file_color(filament);
        const char *type = jstr(filament, "type", "Not specified");
        const char *wanted_name = color_name(wanted);
        char number[40];
        snprintf(number, sizeof(number), "File filament %d", tool + 1);
        mapping_side(row, 0, colour(*wanted ? wanted : "828b98"), NULL, wanted_name, type,
                     *wanted_name ? type : number, false);
        look_symbol(row,
                    warn                   ? "warning"
                    : match == COLOR_MATCH ? "check"
                                           : "arrow-right",
                    half - 36, 42,
                    warn                   ? 40
                    : match == COLOR_MATCH ? 30
                                           : 28,
                    warn || match == COLOR_MATCH ? LOOK_LIGHT : LOOK_GRAY);
        lv_obj_t *pick = button_fixed(row, "", half, 0, GRID_RIGHT_WIDTH, 84, action, false);
        lv_obj_set_style_border_width(pick, warn ? 3 : 0, 0);
        if (warn)
            lv_obj_set_style_border_color(pick, lv_color_hex(LOOK_LIGHT), 0);
        lv_obj_t *side = lv_obj_create(pick);
        lv_obj_remove_style_all(side);
        lv_obj_set_pos(side, warn ? -3 : 0, warn ? -3 : 0);
        lv_obj_set_size(side, GRID_RIGHT_WIDTH, 84);
        lv_obj_clear_flag(side, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        if (known) {
            const char *kind = jstr(record, "type", "Unknown material");
            const char *name = color_name(jstr(record, "color", ""));
            char source[80], detail[160];
            source_label(source, sizeof(source), target);
            bool several = strlen(target) > 1 || !strcmp(target, "E");
            snprintf(detail, sizeof(detail), "%s%s%s", *name ? kind : "",
                     *name && several ? " · " : "", several || !*name ? source : "");
            mapping_side(side, 0, spool_color(record), spool_letter(target), name, kind,
                         mismatch    ? "Different material"
                         : different ? "Different color"
                                     : detail,
                         warn);
        } else {
            lv_obj_t *empty = look_spool(side, 44, 42, 28, lv_color_hex(LOOK_TILE), NULL);
            lv_obj_set_style_border_color(empty, lv_color_hex(LOOK_OFF), 0);
            look_text(side, "Select filament", 88, 42 - font_ui_24.line_height / 2, 200,
                      &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        }
        if (filament_slot_busy(target))
            filament_spinner(side, GRID_RIGHT_WIDTH - 44, 28, 28);
        else
            look_symbol(side, "chevron-down", GRID_RIGHT_WIDTH - 30, 42, 28, LOOK_LIGHT);
    }
    look_action("play", "Print", 2, 2, mapping_ready() ? "start_print" : NULL, TILE_MAIN);
    return true;
}

#include "objects.h"
#include "plain_pages.h"

/* ---- Hooks ---- */

/* The default highlight is light blue here, so its swatch and name say so. */
static bool display_page(void) {
    int brightness[] = {25, 50, 75, 100};
    const char *labels[] = {"25%", "50%", "75%", "100%"};
    choices(96, "Brightness", "brightness", brightness, labels, 4,
            (int)jnum(app.data, "prefs.brightness", 100));
    static const char *const colors[] = {"#3d8bfd", "#d9434a", "#f39c12",
                                         "#27ae60", "#8e44ad", "#d9dfe8"};
    SettingsChoice options[6];
    char *actions[6];
    for (int i = 0; i < 6; i++) {
        cJSON *r = request("preference");
        cJSON_AddStringToObject(r, "key", "accent");
        cJSON_AddStringToObject(r, "value", colors[i]);
        actions[i] = encode(r);
        options[i] = (SettingsChoice){
            .name = i ? color_name(colors[i]) : "Light blue",
            .color = look_accent(colors[i]),
            .action = actions[i],
            .selected = !strcmp(jstr(app.data, "prefs.accent", colors[0]), colors[i])};
    }
    settings_choices(app.content, 226, "Highlights", options, 6);
    for (int i = 0; i < 6; i++)
        free(actions[i]);
    return true;
}

static bool look_view(const char *route) {
    if (!strcmp(route, "heat"))
        return heat_page();
    if (!strcmp(route, "fans"))
        return fans_page();
    if (!strcmp(route, "move"))
        return move_page();
    if (!strcmp(route, "filament"))
        return filament_page();
    if (!strcmp(route, "files") || !strcmp(route, "file"))
        return files_page();
    if (!strcmp(route, "mapping"))
        return mapping_page();
    if (!strcmp(route, "objects"))
        return objects_page();
    if (!strcmp(route, "display"))
        ui_header("Display & appearance");
    return plain_page(route) || (!strcmp(route, "display") && display_page());
}

void look_reset(void) {
    if (browser.list && !browser.recording)
        list_scroll = lv_obj_get_scroll_y(browser.list);
    memset(&live, 0, sizeof(live));
    skip_reset();
}

/* Runs after views_refresh() has updated the original labels. */
void look_refresh(void) {
    char value[80];
    skip_refresh();
    look_status_refresh();
    if (live.time && presentation_cable_fault())
        label_update(app.status_label, "Cable fault");
    if (live.time) {
        snprintf(value, sizeof(value), "%s", lv_label_get_text(app.time_label));
        char *rest = strstr(value, " remaining");
        if (rest)
            *rest = 0;
        label_update(live.time, value);
    }
    if (*live.colors) {
        char now[sizeof(live.colors)];
        spool_colors(now, sizeof(now));
        if (strcmp(now, live.colors))
            app.dirty = true;
    }
    if (live.ready && strcmp(live.activity, home_activity()))
        app.dirty = true;
    if (live.fan) {
        snprintf(value, sizeof(value), "%.0f%%", round(N("status.fan.speed") * 100));
        label_update(live.fan, value);
    }
    if (live.print && live.print_locked !=
                          (*ui_control_reason("open_files") || *ui_control_reason("start_print")))
        app.dirty = true;
    bool heating = false;
    for (int i = 0; i < 4; i++) {
        heating |= jnum(cJSON_GetArrayItem(J("heaters"), i), "target", 0) > 0;
        if (!live.readings[i])
            continue;
        lv_obj_t *mark = lv_obj_get_child(live.readings[i], 3);
        lv_obj_has_state(live.readings[i], LV_STATE_DISABLED)
            ? lv_obj_clear_flag(mark, LV_OBJ_FLAG_HIDDEN)
            : lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
    }
    if (live.bars[0] && live.tile != (heating || (!app.printing && !app.paused)))
        app.dirty = true;
    for (int i = 0; i < 3; i++) {
        cJSON *heater = cJSON_GetArrayItem(J("heaters"), i);
        double target = jnum(heater, "target", 0), now = jnum(heater, "current", 0);
        if (live.goals[i]) {
            /* As on the original page: only while on the way there. */
            bool approaching = presentation_printer_ready() && target > 0 && fabs(now - target) > 1;
            snprintf(value, sizeof(value), "→ %.0f°", target);
            label_update(live.goals[i], approaching ? value : "");
            lv_obj_set_y(app.current[i], approaching ? 29 : 43);
            lv_obj_set_y(lv_obj_get_child(live.readings[i], 1), approaching ? 3 : 9);
        }
        if (live.bars[i]) {
            snprintf(value, sizeof(value), target > 0 ? "%.0f°" : "Off", target);
            label_update(live.targets[i], value);
            int percent = target > 0 ? (int)(100 * fmin(1, fmax(0, now / target))) : 0;
            if (lv_bar_get_value(live.bars[i]) != percent)
                lv_bar_set_value(live.bars[i], percent, LV_ANIM_OFF);
        }
        if (live.moving[i]) {
            bool moving = !lv_obj_has_flag(app.position_targets[i], LV_OBJ_FLAG_HIDDEN);
            snprintf(value, sizeof(value), "%s%s", moving ? "→ " : "",
                     moving ? lv_label_get_text(app.position_targets[i]) : "");
            label_update(live.moving[i], value);
            /* Two lines stand in the middle, three fill the field. */
            lv_obj_t *row = lv_obj_get_parent(app.positions[i]);
            lv_obj_set_y(row, moving ? 22 : 34);
            lv_obj_set_y(lv_obj_get_child(lv_obj_get_parent(row), 1), moving ? 3 : 12);
        }
    }
    if (live.targets[0] && !live.bars[0]) {
        snprintf(value, sizeof(value), "%.0f°", N("status.extruder.temperature"));
        label_update(live.targets[0], value);
    }
}
#endif
