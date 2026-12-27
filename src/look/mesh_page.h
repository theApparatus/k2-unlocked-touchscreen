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
    int right = MAP_WIDTH - 4;
    cJSON *profile;
    cJSON_ArrayForEach(profile, J("status.bed_mesh.profiles")) {
        if (profile->string && !strcmp(profile->string, shown)) {
            char action[PROFILE_ACTION];
            snprintf(action, sizeof(action), "mesh:rename:%s", profile->string);
            right -= KEY;
            look_mesh_key(card, "pencil", action, right, 0, KEY, 64, NULL);
            break;
        }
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
        char action[PROFILE_ACTION];
        snprintf(action, sizeof(action), "mesh:preview:%s", profile->string);
        const int name_width = SIDE_WIDTH - 12;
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
        index++;
    }
    if (!index)
        look_text(list, "No saved profiles", 4, 24, SIDE_WIDTH - 8, &font_ui_20, LOOK_GRAY,
                  LV_TEXT_ALIGN_LEFT);
    int offset = profile_scroll;
    lv_obj_update_layout(list);
    lv_obj_scroll_to_y(list, offset, LV_ANIM_OFF);
}

/* For the map on view, so that every row only has to be tapped to choose it. */
static void look_mesh_tiles(const char *shown, const char *probe, bool valid) {
    char load[PROFILE_ACTION] = "", delete[PROFILE_ACTION] = "";
    cJSON *profile;
    cJSON_ArrayForEach(profile, J("status.bed_mesh.profiles")) {
        if (profile->string && !strcmp(profile->string, shown)) {
            if (strcmp(shown, S("status.bed_mesh.profile_name")))
                snprintf(load, sizeof(load), "mesh:load:%s", profile->string);
            snprintf(delete, sizeof(delete), "mesh:delete:%s", profile->string);
        }
    }
    look_action("trash-2", "Delete", 3, 1, *delete ? delete : NULL, TILE_PLAIN);
    look_action("check", "Load", 2, 1, *load ? load : NULL, TILE_MAIN);
    look_action("bed-mesh", "Probe", 1, 1, probe, valid ? TILE_PLAIN : TILE_MAIN);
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
    if (valid && bump_row >= 0) /* That is the only tile of the row so far. */
        lv_obj_set_x(lv_obj_get_child(app.content, -1), GRID_LEFT + GRID_WIDTH + 12 - 5 * 88);
    look_mesh_tiles(shown, probe, valid);
    const int facts_width = bump_row < 0 ? 428 : 252;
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
    look_text(facts, value, 18, 8, 120, &font_ui_22, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
    snprintf(value, sizeof(value), "%s%d × %d", bump_row < 0 ? "Range · " : "", rows, cols);
    look_text(facts, value, 138, 10, facts_width - 156, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_RIGHT);
    const int left = 18, width = facts_width - 2 * left;
    bool flat = high - low < .0005; /* One height has one color. */
    for (int i = 0; i < 32; i++) {
        lv_obj_t *part =
            box(facts, left + width * i / 32, 42, width * (i + 1) / 32 - width * i / 32, 12, false);
        lv_obj_set_style_bg_color(part, height_color(flat ? .5 : i / 31.), 0);
        lv_obj_set_style_border_width(part, 0, 0);
        lv_obj_set_style_radius(part, 0, 0);
    }
    snprintf(value, sizeof(value), "%.3f", low);
    look_text(facts, flat ? "Flat" : value, left, 60, width / 2, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_LEFT);
    snprintf(value, sizeof(value), "%.3f", high);
    look_text(facts, value, left + width / 2, 60, width / 2, &font_ui_18, LOOK_GRAY,
              LV_TEXT_ALIGN_RIGHT);
    return true;
}
#else
#define look_mesh(valid, low, high, rows, cols) false
#endif
