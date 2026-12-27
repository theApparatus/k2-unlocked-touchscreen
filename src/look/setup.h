/* First setup in the new look. Part of first_run/screens.c, which decides the
 * steps and what every button does. */
#ifdef SCREEN_LOOK
enum { SETUP_STEPS = 6, PICTURE_WIDTH = 340, WORDS_LEFT = 364, WORDS_WIDTH = 424 };

/* The printer on the left. Returns the panel for the words. */
static lv_obj_t *setup_picture(int step, bool tiles) {
    look_card(WIZARD_LEFT, GRID_TOP, PICTURE_WIDTH, 456);
    char path[1400];
    snprintf(path, sizeof(path), "%s/look-printer-cfs.png", app.assets);
    ui_image_fit(app.content, path, WIZARD_LEFT, 40, PICTURE_WIDTH, 400);
    lv_obj_t *panel = look_card(WORDS_LEFT, GRID_TOP, WORDS_WIDTH, tiles ? 352 : 456);
    if (step >= 0)
        look_step_marks(panel, WORDS_WIDTH - 28, 32, step, SETUP_STEPS);
    return panel;
}

static void setup_words(lv_obj_t *panel, int y, const char *title, const char *detail) {
    lv_obj_t *label = look_text(panel, title, 28, y, WORDS_WIDTH - 56, &font_ui_36, LOOK_LIGHT,
                                LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_update_layout(label);
    text(panel, detail, 28, y + lv_obj_get_height(label) + 14, WORDS_WIDTH - 56, &font_ui_22, true);
}

static void setup_waiting(int step, const char *title, const char *detail) {
    lv_obj_t *panel = setup_picture(step, false);
    look_spinner(panel, 60, 172, 64);
    setup_words(panel, 224, title, detail);
}

static void setup_tiles(const char *back, const char *next_label, const char *next) {
    if (back)
        button_fixed(app.content, "Back", 0, GRID_ROW, 180, 64, back, false);
    button_fixed(app.content, next_label, 454, GRID_ROW, 220, 64, next, true);
}

static void setup_features(bool experimental) {
    look_steps_header(experimental ? "Experimental features" : "Features", experimental ? 3 : 2,
                      SETUP_STEPS);
    const int half = (WIZARD_WIDTH - GRID_GAP) / 2;
    int shown = 0;
    for (size_t i = 0; i < feature_count; i++) {
        const Feature *feature = &features[i];
        if (feature->experimental != experimental)
            continue;
        const char *status = feature_status(feature);
        bool enabled = feature->edited ? feature->value : feature_current(feature);
        bool stopped = !status && !feature->edited && !strcmp(feature->key, "bridge") && enabled &&
                       !jbool(feature_state(feature), "running", false);
        SettingsItem item = {.kind = status            ? SETTINGS_ITEM_VALUE
                                     : feature->action ? SETTINGS_ITEM_TOGGLE
                                                       : SETTINGS_ITEM_SELECTOR,
                             .label = feature->label,
                             .subtitle = stopped ? "Stopped" : NULL,
                             .action = status ? NULL : feature->action,
                             .help_action = feature->help,
                             .enabled = enabled,
                             .value = status    ? status
                                      : enabled ? "Mainsail"
                                                : "Fluidd",
                             .choices = {"Fluidd", "Mainsail"},
                             .choice_actions = {"first_run:fluidd", "first_run:mainsail"}};
        /* Two of the four plain features share a line. */
        int line = experimental ? shown : (int[]){0, 1, 2, 1}[LV_MIN(shown, 3)];
        bool shared = !experimental && line == 1;
        look_wide_setting(app.content, WIZARD_LEFT + (shared && shown == 3 ? half + GRID_GAP : 0),
                          GRID_BODY + line * (LOOK_ROW + GRID_GAP), shared ? half : WIZARD_WIDTH,
                          &item);
        shown++;
    }
    if (experimental)
        look_steps_remark(NULL, "Still in beta testing. Some cases may be missed. Photos and "
                                "time-lapses help improve it: k2unlocked.org");
    setup_tiles(experimental ? "first_run:features" : "first_run:start", "Continue",
                experimental ? "first_run:hardware" : "first_run:experimental");
}

static void setup_network(void) {
    look_steps_header("Wi-Fi network", 1, SETUP_STEPS);
    if (wifi_joining || wifi_scan_pending || B("wifi.busy")) {
        look_waiting(wifi_joining ? "Connecting to Wi-Fi" : "Scanning for Wi-Fi networks", "");
        return;
    }
    lv_obj_t *list = scroll_area(GRID_BODY, GRID_ROW - 8);
    lv_obj_set_pos(list, WIZARD_LEFT, GRID_BODY);
    lv_obj_set_width(list, WIZARD_WIDTH + 8);
    cJSON *entry;
    int y = 0;
    cJSON_ArrayForEach(entry, J("wifi.networks")) {
        cJSON *ssid = cJSON_GetArrayItem(entry, 0), *rssi = cJSON_GetArrayItem(entry, 1);
        if (!cJSON_IsString(ssid))
            continue;
        cJSON *choice = cJSON_CreateObject();
        cJSON_AddStringToObject(choice, "ssid", ssid->valuestring);
        cJSON_AddBoolToObject(choice, "secured", cJSON_IsTrue(cJSON_GetArrayItem(entry, 2)));
        char *json = cJSON_PrintUnformatted(choice);
        char *action = malloc(strlen(json) + 13);
        sprintf(action, "wifi_select:%s", json);
        double signal = cJSON_IsNumber(rssi) ? rssi->valuedouble : -100;
        int level = signal >= -50 ? 4 : signal >= -80 ? (int)((signal + 90) / 10) : 0;
        char symbol[24];
        snprintf(symbol, sizeof(symbol), "wifi-signal-%d", level);
        SettingsItem item = {.kind = SETTINGS_ITEM_SUBMENU,
                             .label = ssid->valuestring,
                             .action = action,
                             .leading_icon = symbol};
        look_wide_setting(list, 0, y, WIZARD_WIDTH, &item);
        free(action);
        free(json);
        cJSON_Delete(choice);
        y += LOOK_ROW + GRID_GAP;
    }
    if (!y)
        look_empty(list, "No Wi-Fi networks found");
    look_tile("back", "Back", WIZARD_LEFT, GRID_ROW, 164, GRID_ROW_HEIGHT, "first_run:network_back",
              TILE_PLAIN);
    /* Opening this step again scans again. */
    look_action("refresh-cw", "Scan again", 4, 2, "first_run:start",
                y || wifi_connected ? TILE_PLAIN : TILE_MAIN);
    look_action("chevron-right", wifi_connected ? "Continue" : "Skip", 2, 2, "first_run:features",
                wifi_connected ? TILE_MAIN : TILE_PLAIN);
}

static void setup_hardware(void) {
    look_steps_header("Installed mods", 4, SETUP_STEPS);
    static const char *const names[] = {"cartographer", "dxc2", "micro_swiss"},
                             *const labels[] = {"Cartographer", "DXC2 extruder",
                                                "Microswiss FlowTech Hotend"};
    for (int i = 0; i < 3; i++) {
        bool enabled = hardware_preview_enabled(names[i]);
        char action[80];
        snprintf(action, sizeof(action), "hardware_preview:%s", names[i]);
        SettingsItem item = {.kind = i ? SETTINGS_ITEM_TOGGLE : SETTINGS_ITEM_SUBMENU,
                             .label = labels[i],
                             .value = i         ? NULL
                                      : enabled ? "On"
                                                : "Off",
                             .action = i ? action : "first_run:cartographer",
                             .pending = hardware_preview_pending(names[i]),
                             .enabled = enabled};
        look_wide_setting(app.content, WIZARD_LEFT, GRID_BODY + i * (LOOK_ROW + GRID_GAP),
                          WIZARD_WIDTH, &item);
    }
    setup_tiles("first_run:experimental", "Confirm", "first_run:hardware_confirm");
}

static void setup_calibration(void) {
    lv_obj_t *panel = setup_picture(5, false);
    look_text(panel, "Calibration", 28, 12, 180, &font_ui_25, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_text(panel, "Can't be stopped here", 28, 42, 220, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_LEFT);
    bool align = B("first_run.z_align");
    int count = align ? 6 : 5, height = align ? 62 : 72;
    for (int row = 0; row < count; row++) {
        int i = row >= 1 && !align ? row + 1 : row;
        look_step(panel, 68 + row * height, height, calibration_names[i],
                  row == calibration_step  ? "current"
                  : row > calibration_step ? "pending"
                  : calibration_failed[i]  ? "failed"
                                           : "done");
    }
}

static bool look_setup(void) {
    look_page();
    lv_obj_t *panel;
    switch (screen) {
    case WELCOME:
        panel = setup_picture(0, true);
        setup_words(panel, 104, "Printer setup",
                    "Wi-Fi, features and calibration.\nAbout 15 minutes.");
        look_symbol(panel, "book-open", 41, 316, 24, LOOK_GRAY);
        look_text(panel, "Guides: k2unlocked.org", 62, 316 - font_ui_18.line_height / 2, 320,
                  &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
        look_action("chevron-right", "Skip setup", 4, 2, "first_run:skip", TILE_PLAIN);
        look_action("play", "Start setup", 2, 2, "first_run:start", TILE_MAIN);
        return true;
    case SKIP_WARNING:
        panel = setup_picture(0, true);
        setup_words(panel, 84, "Skip initial setup?",
                    "Before printing, home the axes, calibrate the cutter and nozzle, "
                    "check bed heating, and tune input shaping.");
        look_action("back", "Back", 4, 2, "first_run:skip_back", TILE_MAIN);
        look_action("chevron-right", "Skip setup", 2, 2, "first_run:skip_confirm", TILE_LOSES);
        return true;
    case NETWORK:
        setup_network();
        return true;
    case FEATURES:
    case EXPERIMENTAL:
        setup_features(screen == EXPERIMENTAL);
        return true;
    case HARDWARE_SETUP:
        setup_hardware();
        return true;
    case HARDWARE_APPLYING:
        hardware_spinner_visible = true;
        if (hardware_waiting_for_motors)
            setup_waiting(4, "Waiting for motors",
                          "Calibration will start when the motors are ready");
        else
            setup_waiting(4, "Applying settings", "Calibration starts next");
        return true;
    case CALIBRATION:
        setup_calibration();
        return true;
    case CALIBRATION_SAVING:
        setup_waiting(5, "Saving calibration", "Saving measured settings to Klipper");
        return true;
    case CALIBRATION_RECONNECTING:
        setup_waiting(5, "Restarting Klipper", "Waiting for motors and filament status");
        return true;
    }
    return false;
}

/* It heats and moves next, so the answer says what it starts. */
static bool look_chamber_question(void) {
    modal_frame("Start calibration?", 120, 60, 560, 360, true);
    modal_message("Make sure the chamber is empty. The printer heats up and moves by itself.");
    button(app.body, "Back", 24, 282, 230, 56, "first_run:chamber_back", false);
    button(app.body, "Start calibration", 306, 282, 230, 56, "close", true);
    return true;
}

static bool look_calibration_failure(void) {
    modal_frame("Some calibrations failed", 120, 60, 560, 360, true);
    char words[400] = "";
    size_t used = 0;
    for (int i = 0; i < 7; i++)
        if (calibration_failed[i] && used < sizeof(words))
            used += snprintf(words + used, sizeof(words) - used, "• %s\n", calibration_names[i]);
    if (used < sizeof(words))
        snprintf(words + used, sizeof(words) - used, "\nCheck Klipper logs");
    modal_message(words);
    button(app.body, "OK", 160, 282, 240, 56, "close", true);
    return true;
}
#else
#define look_setup() false
#define look_chamber_question() false
#define look_calibration_failure() false
#endif
