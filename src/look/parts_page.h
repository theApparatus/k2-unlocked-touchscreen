/* Printer parts in the new look. Part of parts.c, which knows the parts and
 * draws the printer. */
#ifdef SCREEN_LOOK
static bool look_parts(void) {
    lv_obj_clean(app.content); /* The header moves with the page. */
    look_page();
    ui_header("Printer parts");
    static const char *const ids[] = {"fans", "sensors"}, *const captions[] = {"Fans", "Sensors"};
    lv_obj_t *track = look_card(GRID_RIGHT + 24, GRID_TOP + 4, 312, 56);
    lv_obj_add_flag(track, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_style_radius(track, 11, 0);
    lv_obj_set_style_bg_color(track, lv_color_hex(LOOK_BACK), 0);
    for (int i = 0; i < 2; i++) {
        char action[32];
        snprintf(action, sizeof(action), "parts:%s", ids[i]);
        bool chosen = !strcmp(group, ids[i]);
        lv_obj_t *tab = button_fixed(track, "", 3 + i * 154, 3, 152, 50, action, chosen);
        lv_obj_set_pos(tab, 3 + i * 154, 3);
        lv_obj_set_height(tab, 50);
        lv_obj_set_style_border_width(tab, 0, 0);
        lv_obj_set_style_radius(tab, 9, 0);
        lv_obj_set_ext_click_area(tab, 14);
        if (!chosen)
            lv_obj_set_style_bg_opa(tab, LV_OPA_TRANSP, 0);
        look_text(tab, captions[i], 0, 25 - font_ui_20.line_height / 2, 152, &font_ui_20,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    }

    /* The drawing, and below it what the part is for. */
    const int size = 266, left = GRID_LEFT + (GRID_HALF - size) / 2, top = GRID_BODY + 10;
    look_card(GRID_LEFT, GRID_BODY, GRID_HALF, GRID_FULL_HEIGHT);
    const cJSON *chosen = find(selected), *state = state_of(selected);
    if (!cJSON_GetArraySize(jget(chosen, "spots")))
        draw_unknown(app.content, left, top, size);
    else if (on_head(chosen))
        draw_head(app.content, chosen, state, left, top, size);
    else
        draw_printer(app.content, chosen, state, left, top, size, true);
    static const lv_font_t *const fonts[] = {&font_ui_18, &font_ui_17, &font_ui_16, &font_ui_15};
    const char *purpose = parts_purpose(selected);
    int font = 0;
    lv_point_t used;
    do
        lv_txt_get_size(&used, look_words(purpose), fonts[font], 0, 0, GRID_HALF - 32,
                        LV_TEXT_FLAG_NONE);
    while (used.y > 88 && ++font < 3);
    text(app.content, purpose, GRID_LEFT + 16, GRID_BODY + 284, GRID_HALF - 32, fonts[font], false);

    lv_obj_t *list = scroll_area(GRID_BODY, HEIGHT - 12);
    lv_obj_set_pos(list, GRID_RIGHT, GRID_BODY);
    lv_obj_set_width(list, GRID_HALF + 8);
    const int height = 72;
    int y = 0;
    const cJSON *part;
    cJSON_ArrayForEach(part, J("parts")) {
        if (!in_group(part))
            continue;
        const char *id = jstr(part, "id", ""), *note;
        char action[48], words[40];
        snprintf(action, sizeof(action), "part:%s", id);
        lv_obj_t *row =
            button_fixed(list, "", 0, y, GRID_HALF, height, action, !strcmp(id, selected));
        look_placed(row);
        if (!strcmp(id, selected)) {
            char key[80];
            snprintf(key, sizeof(key), "parts %s", id);
            look_keep_visible(row, key);
        }
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_ext_click_area(row, 4);
        state_icon(row, part, state_of(id), 20, (height - ICON) / 2);
        row_words(part, state_of(id), words, sizeof(words), &note);
        int value = lv_txt_get_width(words, strlen(words), &font_ui_20, 0, LV_TEXT_FLAG_NONE) + 2;
        look_text(row, words, GRID_HALF - 18 - value, (note ? 11 : 24), value, &font_ui_20,
                  LOOK_LIGHT, LV_TEXT_ALIGN_RIGHT);
        const char *name = jstr(part, "name", "");
        const lv_font_t *fit = look_fitting(name, GRID_HALF - 60 - 26 - value, 20);
        look_text(row, name, 60, note ? 11 : (height - fit->line_height) / 2,
                  GRID_HALF - 60 - 26 - value, fit, LOOK_LIGHT, LV_TEXT_ALIGN_LEFT);
        if (note)
            look_text(row, note, 60, 38, GRID_HALF - 78, &font_ui_17, LOOK_GRAY,
                      LV_TEXT_ALIGN_LEFT);
        y += height + 8;
    }
    return true;
}
#else
#define look_parts() false
#endif
