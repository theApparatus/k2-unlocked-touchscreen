/* Bed screws in the new look. Part of bed_screw_adjust/ui/wizard.c, which holds
 * the measurements, the steps and what every button does. */
#ifdef SCREEN_LOOK
enum { SCREW_HALF = (WIZARD_WIDTH - GRID_GAP) / 2, SCREW_RIGHT = WIZARD_LEFT + SCREW_HALF + 12 };

static lv_obj_t *screw_status_panel;

static void screw_temperature(int x, const char *label, const char *key, double value) {
    char action[64], shown[40];
    snprintf(action, sizeof(action), "screw:temperature:%s", key);
    snprintf(shown, sizeof(shown), "%g°C", value);
    SettingsItem item = {.kind = SETTINGS_ITEM_ACTION,
                         .label = label,
                         .value = shown,
                         .trailing_icon = "pencil",
                         .leading_icon = !strcmp(key, "heater_bed") ? "bed" : "nozzle-heat",
                         .action = action};
    look_wide_setting(app.content, x, GRID_BODY + 96, SCREW_HALF, &item);
}

static void screw_toggle(int x, int y, const char *symbol, const char *label, bool on,
                         const char *action, int width, int height) {
    lv_obj_t *row = look_row(app.content, x, y, width, action);
    lv_obj_set_height(row, height);
    look_symbol(row, symbol, 42, height / 2, 34, LOOK_GRAY);
    const lv_font_t *font = look_fitting(label, width - 78 - 116, width == SCREW_HALF ? 20 : 22);
    lv_obj_t *name = text(row, label, 78, 0, width - 78 - 116, font, false);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 78, 0);
    look_switch(row, width - 60, on, true);
}

static void screw_preparation(void) {
    static const char *const steps[] = {"Clear the bed", "Fit the plate, if needed",
                                        "Close the door"};
    lv_obj_t *card = look_card(WIZARD_LEFT, GRID_BODY, WIZARD_WIDTH, LOOK_ROW);
    static const int lefts[] = {24, 254, 552};
    for (int i = 0; i < 3; i++) {
        char number[4];
        snprintf(number, sizeof(number), "%d", i + 1);
        look_text(card, number, lefts[i], 42 - font_ui_28.line_height / 2, 24, &font_ui_28,
                  LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
        look_text(card, steps[i], lefts[i] + 28, 42 - font_ui_20.line_height / 2, 244, &font_ui_20,
                  LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    }
    screw_temperature(WIZARD_LEFT, "Bed", "heater_bed", w.bed_temperature);
    screw_temperature(SCREW_RIGHT, "Nozzle", "extruder", w.nozzle_temperature);
    const int y = GRID_BODY + 192;
    screw_toggle(WIZARD_LEFT, y, "pending", "10-minute bed soak", w.extended_soak,
                 "screw:toggle_soak", w.managed ? WIZARD_WIDTH : SCREW_HALF, LOOK_ROW);
    if (!w.managed)
        screw_toggle(SCREW_RIGHT, y, "radar", "Use Cartographer", w.cartographer,
                     "screw:toggle_cart", SCREW_HALF, LOOK_ROW);
    if (!w.managed && w.cartographer)
        screw_toggle(WIZARD_LEFT + 176, GRID_ROW, "warning",
                     "Confirm: Cartographer is\nset up for meshing only", w.cart_confirmed,
                     "screw:confirm_cart", 424, GRID_ROW_HEIGHT);
    else
        look_steps_remark("information", w.cartographer
                                             ? "PR Touch: homing and probing\nCartographer: bed "
                                               "meshing"
                                             : "PR Touch handles homing and bed meshing.");
    primary("Heat and measure", "screw:next");
}

/* Called by status_view() for each of its steps, and then to finish. */
/* The bar under the steps shows how many of them are done. */
static int screw_steps_done, screw_steps_count;

static void screw_step(int row, int count, const char *label, const char *state) {
    if (!row) {
        screw_steps_done = 0;
        screw_status_panel = look_card(WIZARD_LEFT, GRID_BODY, WIZARD_WIDTH, GRID_BODY_HEIGHT);
    }
    screw_steps_count = count;
    screw_steps_done += !strcmp(state, "done");
    int height = LV_MIN(56, 236 / count);
    look_step(screw_status_panel, 8 + row * height, height, label, state);
}

static void screw_steps_end(const char *soak) {
    const int full = WIZARD_WIDTH - 48, y = GRID_BODY_HEIGHT - 26;
    look_bar(screw_status_panel, 24, y, full, 0);
    w.busy = box(screw_status_panel, 24, y,
                 LV_MAX(12, full * screw_steps_done / LV_MAX(1, screw_steps_count)), 12, false);
    lv_obj_set_style_bg_color(w.busy, app.accent, 0);
    lv_obj_set_style_border_width(w.busy, 0, 0);
    lv_obj_set_style_radius(w.busy, 6, 0);
    if (soak)
        look_steps_remark("pending", soak);
}

static void screw_adjustment(void) {
    look_card(WIZARD_LEFT, GRID_BODY, GRID_HALF, GRID_BODY_HEIGHT);
    w.map = box(app.content, WIZARD_LEFT + 20, GRID_BODY - 6, 300, 276, false);
    lv_obj_set_style_bg_opa(w.map, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(w.map, 0, 0);
    lv_obj_add_event_cb(w.map, draw_map, LV_EVENT_DRAW_MAIN, NULL);
    look_text(app.content, "BED TOP", WIZARD_LEFT, 205, GRID_HALF, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_CENTER);
    look_text(app.content, "FRONT / DOOR", WIZARD_LEFT, 334, GRID_HALF, &font_ui_17, LOOK_GRAY,
              LV_TEXT_ALIGN_CENTER);
    const int left = 364, width = 424;
    lv_obj_t *card = look_card(left, GRID_BODY, width, GRID_BODY_HEIGHT);
    char amount[48];
    if (runtime() && fabs(w.turns) > .00001)
        snprintf(amount, sizeof(amount), "About 1/%d turn", (int)lround(1 / fabs(w.turns)));
    else
        snprintf(amount, sizeof(amount), "About %s turn", w.round ? "1/16" : "1/8");
    bool live = w.use_cartographer;
    int y = live ? 16 : *w.correction ? 34 : 62;
    look_text(card,
              runtime() ? w.knob
              : w.round ? "Rear-left knob"
                        : "Front-right knob",
              24, y, width - 48, &font_ui_22, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    look_text(card, amount, 24, y + 32, width - 48, &font_ui_36, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_text(card, w.reverse ? "Counterclockwise" : "Clockwise", 24, y + 80, width - 48,
              &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    look_text(card, "Seen from above, as in the picture", 24, y + 110, width - 48, &font_ui_18,
              LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    if (*w.correction)
        text(card, w.correction, 24, y + 138, width - 48, live ? &font_ui_17 : &font_ui_20, true);
    if (live) {
        w.feedback = box(card, 12, GRID_BODY_HEIGHT - 104, width - 24, 92, false);
        lv_obj_set_style_border_width(w.feedback, 0, 0); /* A reading, not a button */
        lv_obj_set_style_bg_opa(w.feedback, LV_OPA_TRANSP, 0);
        w.reading = text(w.feedback, "Turn slowly", 14, 18, width - 56, &font_ui_24, false);
        centered(w.reading);
        live_label();
    }
    lv_obj_t *next = primary("Next", "screw:next");
    if (runtime() && live && !B("bed_screws.adjustment_ready"))
        lv_obj_add_state(next, LV_STATE_DISABLED);
}

static void screw_value(lv_obj_t *card, int y, const char *name, const char *before,
                        const char *after) {
    const int width = lv_obj_get_style_width(card, 0);
    look_text(card, name, 20, y, 90, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    if (after) {
        look_text(card, before, 82, y, 74, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_RIGHT);
        look_symbol(card, "arrow-right", 174, y + font_ui_18.line_height / 2, 16, LOOK_GRAY);
    }
    look_text(card, after ? after : before, width - 130, y - 1, 112, &font_ui_20, LOOK_LIGHT,
              LV_TEXT_ALIGN_RIGHT);
}

static void screw_results(bool final) {
    bool show_after = final && w.view_after;
    MeshStats before = mesh_stats(w.before), after = mesh_stats(w.after);
    MeshStats shown = show_after ? after : before;
    const int map_width = 488, side = WIZARD_LEFT + map_width + GRID_GAP;
    lv_obj_t *map = look_card(WIZARD_LEFT, GRID_BODY, map_width, GRID_BODY_HEIGHT);
    look_text(map, show_after ? "Final surface" : "Initial surface", 18, 14, 260, &font_ui_22,
              LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    mesh_front_surface(map, show_after ? w.after : w.before, 6, 46, map_width - 12, 220);
    mesh_front_axes(map, 4, GRID_BODY_HEIGHT - 80, 76, 76);
    static const char *const keys[][2] = {{"mesh-center", "mesh_reset"},
                                          {"arrow-left-right", "screw:toggle_mesh"}};
    for (int i = 0; i < (final ? 2 : 1); i++) {
        lv_obj_t *key = button_fixed(map, "", map_width - 68, i ? 4 : GRID_BODY_HEIGHT - 64, 64, 60,
                                     keys[i][1], false);
        lv_obj_set_style_border_width(key, 0, 0);
        look_symbol(key, keys[i][0], 32, 30, 28, LOOK_LIGHT);
        lv_obj_set_ext_click_area(key, 8);
    }
    lv_obj_t *card = look_card(side, GRID_BODY, 276, GRID_BODY_HEIGHT);
    look_text(card, final ? "Measured changes" : "Initial measurements", 20, 14, 240, &font_ui_22,
              LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    char values[2][40];
    snprintf(values[0], sizeof(values[0]), "%d × %d", shown.rows, shown.cols);
    screw_value(card, 62, "Grid", values[0], NULL);
    const char *names[] = {"Z range", "Lowest", "Highest"};
    double old_values[] = {before.max - before.min, before.min, before.max};
    double new_values[] = {after.max - after.min, after.min, after.max};
    for (int i = 0; i < 3; i++) {
        snprintf(values[0], sizeof(values[0]), final ? "%.3f" : "%.3f mm", old_values[i]);
        snprintf(values[1], sizeof(values[1]), "%.3f", new_values[i]);
        screw_value(card, 104 + i * 42, names[i], values[0], final ? values[1] : NULL);
    }
    if (!final) {
        primary(w.outcome == CURVATURE ? "Verify surface" : "Adjust screws", "screw:next");
        return;
    }
    const double tolerance = .020, gain = old_values[0] - new_values[0];
    bool trial = w.stage == LIMITED && B("bed_screws.decision.trial_available");
    const char *warning = S("bed_screws.result_warning");
    const char *second = w.stage == LIMITED ? (trial ? "A small trial may help or worsen it."
                                                     : "Shimming may help remaining low areas.")
                                            : warning;
    char words[400];
    snprintf(words, sizeof(words), "%s%s%s",
             gain > tolerance    ? "Alignment improved"
             : gain < -tolerance ? "Bed variation increased"
                                 : "No clear improvement",
             *second ? "\n" : "", second);
    look_steps_remark(gain > tolerance    ? "check"
                      : gain < -tolerance ? "warning"
                                          : "information",
                      words);
    if (trial) /* In the place of Cancel, which this result does not have. */
        look_tile("screwdriver", "Try a small adjustment", WIZARD_LEFT, GRID_ROW, 164,
                  GRID_ROW_HEIGHT, "screw:trial", TILE_PLAIN);
    primary("Finish", "screw:exit");
}

#ifdef BED_SCREW_PREVIEW
/* A tool of the desktop preview, not in the package. */
static void screw_options(void) {
    char model[64], action[40];
    snprintf(model, sizeof(model), "Model: %s", models[w.model]);
    for (int i = 0; i < 9; i++) {
        snprintf(action, sizeof(action), "screw:outcome:%d", i - 3);
        lv_obj_t *key = button_fixed(app.content,
                                     i == 0   ? model
                                     : i == 1 ? "Cartographer fitted"
                                     : i == 2 ? "PR Touch only"
                                              : outcomes[i - 3],
                                     0, 0, 250, LOOK_ROW,
                                     i == 0   ? "screw:cycle_model"
                                     : i == 1 ? "screw:cart"
                                     : i == 2 ? "screw:probe"
                                              : action,
                                     i == 0   ? false
                                     : i == 1 ? w.cartographer
                                     : i == 2 ? !w.cartographer
                                              : w.outcome == (Outcome)(i - 3));
        look_placed(key);
        lv_obj_set_pos(key, WIZARD_LEFT + i % 3 * 263, GRID_BODY + i / 3 * (LOOK_ROW + GRID_GAP));
        lv_obj_set_style_border_width(key, 0, 0);
    }
    primary("Return to preview", "screw:resume");
}
#endif

static void status_view(void);
static bool look_screws(const char *title) {
    look_page();
    look_steps_header(w.stage == SURVEY ? "Measuring the bed" : title, 0, 0);
    if (w.stage == FAILURE) {
        if (!app.overlay)
            ui_notice(strstr(S("bed_screws.message"), "Cartographer") ? "Cartographer unavailable"
                                                                      : "Bed screw adjustment",
                      S("bed_screws.message"));
        return true;
    }
    /* Nothing is left to cancel once there are results. */
    if (w.stage != DONE && w.stage != LIMITED && w.stage != CANCELLING)
        button_fixed(app.content, "Cancel", 0, GRID_ROW, 160, 64, "screw:cancel", false);
    if (w.stage == INTRO) {
        lv_obj_t *card = look_card(WIZARD_LEFT, GRID_BODY, WIZARD_WIDTH, GRID_BODY_HEIGHT);
        lv_obj_t *words = text(card,
                               "The printer will heat the bed and nozzle, clean the nozzle, "
                               "and measure the bed with PR Touch or Cartographer.\n\n"
                               "You will rotate the bed screws following the on-screen guidance. "
                               "Adjustments are based on the whole bed surface.",
                               28, 0, WIZARD_WIDTH - 56, &font_ui_24, false);
        lv_obj_align(words, LV_ALIGN_LEFT_MID, 28, 0);
        look_steps_remark("warning", "Experimental feature — use at your own risk");
        primary("Accept & continue", "screw:next");
    } else if (w.stage == PREP)
        screw_preparation();
    else if (w.stage == BASELINE || w.stage == DONE || w.stage == LIMITED)
        screw_results(w.stage != BASELINE);
    else if (w.stage == ADJUST)
        screw_adjustment();
#ifdef BED_SCREW_PREVIEW
    else if (w.stage == OPTIONS)
        screw_options();
#endif
    else
        status_view();
    return true;
}
#else
#define look_screws(title) false
#define screw_step(row, count, label, state) ((void)(label), (void)(state))
#define screw_steps_end(soak) ((void)(soak))
#endif
