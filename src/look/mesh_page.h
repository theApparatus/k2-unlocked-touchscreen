/* The bed map in the new look. Part of mesh.c, which reads and draws the map. */
#ifdef SCREEN_LOOK
enum { MAP_WIDTH = 404, SIDE_LEFT = GRID_LEFT + MAP_WIDTH + GRID_GAP, SIDE_WIDTH = 276, KEY = 76 };

static lv_obj_t *look_mesh_key(lv_obj_t *parent, const char *symbol, const char *action, int x,
                               int y, int width, int height, const char *event) {
    lv_obj_t *key = button_fixed(parent, "", x, y, width, height, event ? event : action, false);
    lv_obj_set_pos(key, x, y);
    lv_obj_set_size(key, width, height);
    lv_obj_set_style_border_width(key, 0, 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_opa(key, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_ext_click_area(key, height < KEY ? 12 : 0);
    look_symbol(key, symbol, width / 2, height / 2, 28, LOOK_LIGHT);
    return key;
}

/* Name of the map on view, with what can be done to it. */
static void look_mesh_title(lv_obj_t *card, const char *shown, bool valid) {
    bool loaded = !strcmp(shown, S("status.bed_mesh.profile_name"));
    int index = 0, right = MAP_WIDTH - 4;
    cJSON *profile;
    cJSON_ArrayForEach(profile, J("status.bed_mesh.profiles")) {
        if (profile->string && !strcmp(profile->string, shown)) {
            char action[48];
            snprintf(action, sizeof(action), "mesh:rename:%d", index);
            right -= KEY;
            look_mesh_key(card, "pencil", action, right, 0, KEY, 64, NULL);
            if (!loaded) {
                snprintf(action, sizeof(action), "mesh:load:%d", index);
                right -= KEY;
                look_mesh_key(card, "circle-arrow-up", action, right, 0, KEY, 64, NULL);
            }
            break;
        }
        index++;
    }
    char words[180];
    snprintf(words, sizeof(words), "%s%s",
             !valid   ? "No mesh loaded"
             : *shown ? shown
                      : "Unsaved mesh",
             valid && !loaded ? " · Preview" : "");
    lv_obj_t *name = look_text(card, words, 18, 30 - font_ui_22.line_height / 2, right - 26,
                               &font_ui_22, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    ui_hold_label_scroll(name, name);
    lv_obj_add_event_cb(name, name_event, LV_EVENT_ALL, NULL);
}

static void look_mesh_profiles(const char *shown) {
    lv_obj_t *list = lv_obj_create(app.content);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, SIDE_LEFT, GRID_BODY);
    lv_obj_set_size(list, SIDE_WIDTH + 8, GRID_BODY_HEIGHT);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ELASTIC);
    look_scroll(list);
    lv_obj_add_event_cb(list, remember_profile_scroll, LV_EVENT_SCROLL, NULL);
    int index = 0;
    cJSON *profile;
    cJSON_ArrayForEach(profile, J("status.bed_mesh.profiles")) {
        if (!profile->string)
            continue;
        bool active = !strcmp(profile->string, S("status.bed_mesh.profile_name"));
        lv_obj_t *row = look_row(list, 0, index * (LOOK_ROW + GRID_GAP), SIDE_WIDTH, NULL);
        if (!strcmp(profile->string, shown)) {
            lv_obj_set_style_outline_width(row, 3, 0);
            lv_obj_set_style_outline_pad(row, -3, 0);
            lv_obj_set_style_outline_color(row, lv_color_hex(LOOK_LIGHT), 0);
        }
        char action[48];
        snprintf(action, sizeof(action), "mesh:preview:%d", index);
        const int name_width = active ? SIDE_WIDTH - KEY : SIDE_WIDTH - 2 * KEY;
        lv_obj_t *choose = box(row, 0, 0, name_width, LOOK_ROW, false);
        lv_obj_add_flag(choose, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(choose, strdup(action));
        lv_obj_set_style_bg_opa(choose, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(choose, 0, 0);
        lv_obj_t *label = look_text(choose, profile->string, 18, active ? 14 : 29, name_width - 20,
                                    &font_ui_20, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
        if (active)
            look_text(choose, "Loaded", 18, 44, name_width - 20, &font_ui_18, LOOK_GRAY,
                      LV_TEXT_ALIGN_LEFT);
        ui_hold_label_scroll(choose, label);
        lv_obj_add_event_cb(choose, name_event, LV_EVENT_ALL, NULL);
        if (!active) {
            snprintf(action, sizeof(action), "mesh:load:%d", index);
            look_mesh_key(row, "circle-arrow-up", action, SIDE_WIDTH - 2 * KEY, 0, KEY, LOOK_ROW,
                          NULL);
        }
        snprintf(action, sizeof(action), "mesh:delete:%d", index);
        look_mesh_key(row, "trash-2", action, SIDE_WIDTH - KEY, 0, KEY, LOOK_ROW, NULL);
        index++;
    }
    if (!index)
        look_text(list, "No saved profiles", 4, 24, SIDE_WIDTH - 8, &font_ui_20, LOOK_GRAY,
                  LV_TEXT_ALIGN_LEFT);
    int offset = profile_scroll;
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, offset, LV_ANIM_OFF);
}

static bool look_mesh(bool valid, double low, double high, int rows, int cols) {
    lv_obj_clean(app.content); /* The header moves with the page. */
    look_page();
    ui_header("Bed mesh");
    const char *shown = *preview_profile ? preview_profile : S("status.bed_mesh.profile_name");
    const char *probe = J("settings.bed_mesh") ? "calibrate:mesh" : NULL;
    lv_obj_t *map = look_card(GRID_LEFT, GRID_BODY, MAP_WIDTH, GRID_BODY_HEIGHT);
    look_mesh_title(map, shown, valid);
    look_mesh_profiles(shown);
    bump_row = -1;
    if (valid) /* Adds its tile when there is a bump. */
        bump_button(preview_mesh ? preview_mesh : J("status.bed_mesh"));
    button(app.content, "Probe", 0, GRID_ROW, 164, 64, probe, false);
    const int facts_width = bump_row < 0 ? 516 : GRID_HALF;
    lv_obj_t *facts = look_card(GRID_LEFT, GRID_ROW, facts_width, GRID_ROW_HEIGHT);
    if (!valid) {
        look_symbol(map, "bed-mesh", MAP_WIDTH / 2, 150, 72, LOOK_OFF);
        look_text(facts, "Load a saved profile or probe the bed.", 20, 34, facts_width - 40,
                  &font_ui_20, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        return true;
    }
    /* First, so that a label can lie over it. */
    mesh_front_axes(map, 4, GRID_BODY_HEIGHT - 80, 76, 76);
    lv_obj_t *plot = mesh_front_surface(map, preview_mesh, 6, 54, MAP_WIDTH - 12, 216);
    lv_obj_add_flag(plot, LV_OBJ_FLAG_USER_1); /* label the highest and lowest points */
    look_mesh_key(map, "mesh-center", "mesh_reset", MAP_WIDTH - KEY, GRID_BODY_HEIGHT - KEY, KEY,
                  KEY, NULL);
    char value[64];
    snprintf(value, sizeof(value), "%.3f mm", high - low);
    look_text(facts, value, 18, 16, 146, &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    snprintf(value, sizeof(value), "Range · %d × %d", rows, cols);
    look_text(facts, value, 18, 50, 150, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    const int left = 172, width = facts_width - left - 18;
    for (int i = 0; i < 32; i++) {
        lv_obj_t *part =
            box(facts, left + width * i / 32, 24, width * (i + 1) / 32 - width * i / 32, 12, false);
        lv_obj_set_style_bg_color(part, height_color(i / 31.), 0);
        lv_obj_set_style_border_width(part, 0, 0);
        lv_obj_set_style_radius(part, 0, 0);
    }
    snprintf(value, sizeof(value), "%.3f", low);
    look_text(facts, value, left, 50, width / 2, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
    snprintf(value, sizeof(value), "%.3f", high);
    look_text(facts, value, left + width / 2, 50, width / 2, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_RIGHT);
    return true;
}
#else
#define look_mesh(valid, low, high, rows, cols) false
#endif
