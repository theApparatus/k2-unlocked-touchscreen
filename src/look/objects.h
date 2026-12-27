/* Skipping one object of a running print. Part of page_code.h.
 *
 * Numbers join the picture and the list, counted from the front left. One object
 * at a time: choose it, check its number and name, skip it. An object counts as
 * skipped only once the printer lists it, never because the request was sent. */

typedef struct {
    const char *name;
    const cJSON *outline;
    double left, right, front, back;
    int number;
    bool skipped, current, chosen;
    bool pending; /* Accepted, but the printer has not left anything out yet */
} Part;

/* An object as drawn, in pixels of the picture. */
typedef struct {
    int number, count;
    bool skipped, chosen;
    int size; /* Index into number_fonts */
    lv_point_t *points;
    lv_area_t area;
    lv_point_t mark; /* The middle of its number */
    const lv_font_t *font;
    bool chip; /* Too small for its number, which then needs its own background */
} Shape;

typedef struct {
    int count;
    Shape shapes[];
} Plate;

static struct {
    bool asking;
    char waiting[600]; /* The object whose skipping the printer has not confirmed */
    int number;
    uint32_t accepted; /* When the printer said that the command went through */
    int scroll;
    lv_obj_t *list;
} skip;

enum { PLATE = 340, CONFIRM_MS = 5000, STRIPES = 10 };

static bool listed(const cJSON *names, const char *name) {
    const cJSON *entry;
    cJSON_ArrayForEach(entry, names) if (cJSON_IsString(entry) &&
                                         !strcmp(entry->valuestring, name)) return true;
    return false;
}

static int by_depth(const void *a, const void *b) {
    const Part *p = a, *q = b;
    double d = p->front + p->back - q->front - q->back;
    return d < 0 ? -1 : d > 0;
}

static int by_side(const void *a, const void *b) {
    const Part *p = a, *q = b;
    double d = p->left + p->right - q->left - q->right;
    return d < 0 ? -1 : d > 0 ? 1 : strcmp(p->name, q->name);
}

/* Row by row from the front, each from the left. The caller frees the list. */
static int skip_parts(Part **list) {
    const cJSON *all = J("status.exclude_object.objects"), *object;
    const cJSON *skipped = J("status.exclude_object.excluded_objects");
    /* Newer drivers also say which objects have really been left out. */
    const cJSON *left_out = J("status.exclude_object.skipped_objects");
    int size = cJSON_GetArraySize(all), count = 0;
    Part *parts = *list = calloc(size + 1, sizeof(Part));
    if (!parts)
        return 0;
    cJSON_ArrayForEach(object, all) {
        const cJSON *outline = cJSON_GetObjectItemCaseSensitive(object, "polygon"), *point;
        int corners = cJSON_GetArraySize(outline);
        const char *name = jstr(object, "name", "");
        if (!*name)
            continue;
        Part *part = &parts[count++];
        *part = (Part){.name = name, .outline = corners > 2 && corners <= 1024 ? outline : NULL};
        part->left = part->front = 1e9;
        part->right = part->back = -1e9;
        if (!part->outline) /* Listed without a shape */
            part->left = part->front = part->right = part->back = 0;
        cJSON_ArrayForEach(point, part->outline) {
            double x = jnum(point, "0", 0), y = jnum(point, "1", 0);
            part->left = fmin(part->left, x);
            part->right = fmax(part->right, x);
            part->front = fmin(part->front, y);
            part->back = fmax(part->back, y);
        }
        part->skipped = listed(skipped, name);
        part->pending = part->skipped && cJSON_IsArray(left_out) && !listed(left_out, name);
        part->current = !strcmp(S("status.exclude_object.current_object"), name);
        part->chosen = !part->skipped && listed(app.object_selection, name);
    }
    qsort(parts, count, sizeof(Part), by_depth);
    for (int i = 0, end; i < count; i = end) {
        double reach = (parts[i].front + 3 * parts[i].back) / 4;
        for (end = i + 1; end < count && (parts[end].front + parts[end].back) / 2 <= reach;)
            end++;
        qsort(parts + i, end - i, sizeof(Part), by_side);
    }
    for (int i = 0; i < count; i++)
        parts[i].number = i + 1;
    return count;
}

/* "BRACKET.STL_ID_0_COPY_1" is how a slicer and Klipper write "bracket". */
static void skip_name(char *out, size_t size, const char *name) {
    snprintf(out, size, "%s", name);
    bool lower = false;
    for (const char *c = out; *c; c++)
        lower |= *c >= 'a' && *c <= 'z';
    for (char *c = out; *c && !lower; c++)
        if (*c >= 'A' && *c <= 'Z')
            *c += 'a' - 'A';
    char *id = strstr(out, "_id_"), *end = NULL;
    if (id && id > out) {
        strtol(id + 4, &end, 10);
        if (end > id + 4 && (!*end || !strncmp(end, "_copy_", 6)))
            *id = 0;
    }
    char *dot = strrchr(out, '.');
    static const char *const kinds[] = {".stl", ".3mf", ".step", ".stp", ".obj"};
    for (unsigned i = 0; dot && dot > out && i < sizeof(kinds) / sizeof(kinds[0]); i++)
        if (!strcasecmp(dot, kinds[i])) {
            *dot = 0;
            break;
        }
}

/* ---- The picture ---- */

static bool shape_holds(const Shape *shape, double x, double y) {
    bool inside = false;
    const lv_point_t *p = shape->points;
    for (int i = 0, j = shape->count - 1; i < shape->count; j = i++)
        if ((p[i].y > y) != (p[j].y > y) &&
            x < (double)(p[j].x - p[i].x) * (y - p[i].y) / (p[j].y - p[i].y) + p[i].x)
            inside = !inside;
    return inside;
}

static const lv_font_t *const number_fonts[] = {&font_ui_36, &font_ui_28, &font_ui_22, &font_ui_18,
                                                &font_ui_14};
enum { NUMBER_FONTS = sizeof(number_fonts) / sizeof(number_fonts[0]) };

static double shape_size(const Shape *shape) {
    return (double)lv_area_get_width(&shape->area) * lv_area_get_height(&shape->area);
}

/* Would its number, half w wide and h high, cover a smaller object? */
static bool covers(const Plate *plate, const Shape *shape, double x, double y, double w, double h) {
    for (int i = 0; i < plate->count; i++) {
        const lv_area_t *a = &plate->shapes[i].area;
        if (shape_size(&plate->shapes[i]) < shape_size(shape) && x + w > a->x1 && x - w < a->x2 &&
            y + h > a->y1 && y - h < a->y2)
            return true;
    }
    return false;
}

/* The largest number that fits, as near to the middle as the outline allows. */
static void shape_mark(const Plate *plate, Shape *shape, int size) {
    const lv_font_t *const *fonts = number_fonts;
    shape->font = NULL;
    shape->chip = false;
    char number[12];
    snprintf(number, sizeof(number), "%d", shape->number);
    const lv_area_t *area = &shape->area;
    double middle_x = (area->x1 + area->x2) / 2., middle_y = (area->y1 + area->y2) / 2.;
    for (int f = size; f < NUMBER_FONTS; f++) {
        double w =
            lv_txt_get_width(number, strlen(number), fonts[f], 0, LV_TEXT_FLAG_NONE) / 2. + 3;
        double h = fonts[f]->line_height * .36 + 2, best = 1e9;
        for (int i = 0; i <= 12; i++)
            for (int j = 0; j <= 12; j++) {
                double x = area->x1 + (area->x2 - area->x1) * i / 12.;
                double y = area->y1 + (area->y2 - area->y1) * j / 12.;
                double away = hypot(x - middle_x, y - middle_y);
                if (away < best && shape_holds(shape, x, y) && shape_holds(shape, x - w, y - h) &&
                    shape_holds(shape, x + w, y - h) && shape_holds(shape, x - w, y + h) &&
                    shape_holds(shape, x + w, y + h) && !covers(plate, shape, x, y, w, h)) {
                    best = away;
                    shape->mark = (lv_point_t){lround(x), lround(y)};
                    shape->font = fonts[f];
                    shape->size = f;
                }
            }
        if (shape->font)
            return;
    }
    shape->font = &font_ui_14;
    shape->chip = true;
    shape->size = NUMBER_FONTS;
    shape->mark = (lv_point_t){lround(middle_x), lround(middle_y)};
}

static int by_size(const void *a, const void *b) {
    double d = shape_size(b) - shape_size(a);
    return d < 0 ? -1 : d > 0;
}

static Plate *plate_create(const Part *parts, int count) {
    double left = 1e9, right = -1e9, front = 1e9, back = -1e9;
    for (int i = 0; i < count; i++)
        if (parts[i].outline) {
            left = fmin(left, parts[i].left);
            right = fmax(right, parts[i].right);
            front = fmin(front, parts[i].front);
            back = fmax(back, parts[i].back);
        }
    Plate *plate = calloc(1, sizeof(Plate) + count * sizeof(Shape));
    if (!plate || right < left)
        return plate;
    const double width = PLATE - 40, height = 278;
    double scale = fmin(5, fmin(width / fmax(right - left, 1), height / fmax(back - front, 1)));
    double x0 = PLATE / 2. - (left + right) / 2 * scale;
    double y0 = 24 + height / 2 + (front + back) / 2 * scale;
    for (int i = 0; i < count; i++) {
        const cJSON *point;
        int corners = cJSON_GetArraySize(parts[i].outline);
        lv_point_t *points = corners ? malloc(corners * sizeof(lv_point_t)) : NULL;
        if (!points)
            continue;
        Shape *shape = &plate->shapes[plate->count++];
        *shape = (Shape){.number = parts[i].number,
                         .points = points,
                         .skipped = parts[i].skipped,
                         .chosen = parts[i].chosen};
        cJSON_ArrayForEach(point, parts[i].outline) points[shape->count++] = (lv_point_t){
            lround(x0 + jnum(point, "0", 0) * scale), lround(y0 - jnum(point, "1", 0) * scale)};
        shape->area =
            (lv_area_t){lround(x0 + parts[i].left * scale), lround(y0 - parts[i].back * scale),
                        lround(x0 + parts[i].right * scale), lround(y0 - parts[i].front * scale)};
    }
    /* Large shapes first, so that a part inside another stays visible. */
    qsort(plate->shapes, plate->count, sizeof(Shape), by_size);
    for (int i = 0; i < plate->count; i++)
        shape_mark(plate, &plate->shapes[i], 0);
    /* Equal parts get equal numbers. */
    for (int i = 0, end; i < plate->count; i = end) {
        int size = 0;
        double largest = shape_size(&plate->shapes[i]);
        for (end = i; end < plate->count && shape_size(&plate->shapes[end]) > largest * .85; end++)
            size = LV_MAX(size, plate->shapes[end].size);
        for (int k = i; k < end; k++)
            if (plate->shapes[k].size < size)
                shape_mark(plate, &plate->shapes[k], size);
    }
    return plate;
}

static void plate_free(lv_event_t *event) {
    Plate *plate = lv_event_get_user_data(event);
    for (int i = 0; plate && i < plate->count; i++)
        free(plate->shapes[i].points);
    free(plate);
}

/* Where a line across the shape enters and leaves it. slope 0 is level; slope 1
 * runs down to the left, where x + y stays the same. */
static int crossings(const Shape *shape, double level, int slope, double *x, int limit) {
    int found = 0;
    const lv_point_t *p = shape->points;
    for (int i = 0, j = shape->count - 1; i < shape->count && found < limit; j = i++) {
        double a = p[i].y + slope * p[i].x, b = p[j].y + slope * p[j].x;
        if ((a > level) == (b > level))
            continue;
        double at = p[i].x + (p[j].x - p[i].x) * (level - a) / (b - a);
        int k = found++;
        for (; k && x[k - 1] > at; k--)
            x[k] = x[k - 1];
        x[k] = at;
    }
    return found & ~1;
}

/* LVGL fills only convex shapes, and an L is not one. */
static void shape_fill(lv_draw_ctx_t *ctx, const Shape *shape, lv_point_t origin,
                       lv_color_t color) {
    lv_draw_rect_dsc_t look;
    lv_draw_rect_dsc_init(&look);
    look.bg_color = color;
    double last[16];
    int count = 0, start = 0;
    for (int y = shape->area.y1; y <= shape->area.y2 + 1; y++) {
        double now[16];
        int found = y <= shape->area.y2 ? crossings(shape, y + .5, 0, now, 16) : 0;
        bool same = found == count;
        for (int i = 0; same && i < found; i++)
            same = lround(now[i]) == lround(last[i]);
        if (same)
            continue;
        for (int i = 0; i < count; i += 2) {
            lv_area_t band = {origin.x + lround(last[i]), origin.y + start,
                              origin.x + lround(last[i + 1]), origin.y + y - 1};
            lv_draw_rect(ctx, &look, &band);
        }
        memcpy(last, now, sizeof(last));
        count = found;
        start = y;
    }
}

static void shape_line(lv_draw_ctx_t *ctx, lv_point_t origin, double x1, double y1, double x2,
                       double y2, int width, lv_color_t color) {
    lv_draw_line_dsc_t look;
    lv_draw_line_dsc_init(&look);
    look.color = color;
    look.width = width;
    lv_point_t a = {origin.x + lround(x1), origin.y + lround(y1)},
               b = {origin.x + lround(x2), origin.y + lround(y2)};
    lv_draw_line(ctx, &look, &a, &b);
}

static void shape_edge(lv_draw_ctx_t *ctx, const Shape *shape, lv_point_t origin, int width,
                       lv_color_t color) {
    for (int i = 0, j = shape->count - 1; i < shape->count; j = i++) {
        lv_point_t a = shape->points[j], b = shape->points[i];
        double length = hypot(b.x - a.x, b.y - a.y);
        /* Dashes for what is no longer printed. */
        double step = shape->skipped ? 12 : length + 1, dash = shape->skipped ? 7 : length;
        for (double at = 0; at < length; at += step) {
            double from = at / length, to = fmin(1, (at + dash) / length);
            shape_line(ctx, origin, a.x + (b.x - a.x) * from, a.y + (b.y - a.y) * from,
                       a.x + (b.x - a.x) * to, a.y + (b.y - a.y) * to, width, color);
        }
    }
}

static void shape_number(lv_draw_ctx_t *ctx, const Shape *shape, lv_point_t origin) {
    char number[12];
    snprintf(number, sizeof(number), "%d", shape->number);
    int width = lv_txt_get_width(number, strlen(number), shape->font, 0, LV_TEXT_FLAG_NONE);
    int height = shape->font->line_height;
    int x = origin.x + shape->mark.x, y = origin.y + shape->mark.y;
    if (shape->chip || shape->skipped) {
        lv_draw_rect_dsc_t back;
        lv_draw_rect_dsc_init(&back);
        back.bg_color = lv_color_hex(shape->chosen    ? LOOK_LIGHT
                                     : shape->skipped ? LOOK_PANEL
                                                      : LOOK_TILE);
        back.radius = 4;
        int half = shape->chip ? height / 2 - 1 : height * 2 / 5;
        lv_area_t area = {x - width / 2 - 4, y - half, x + width / 2 + 4, y + half};
        lv_draw_rect(ctx, &back, &area);
    }
    lv_draw_label_dsc_t look;
    lv_draw_label_dsc_init(&look);
    look.font = shape->font;
    look.color = lv_color_hex(shape->chosen ? LOOK_BACK : shape->skipped ? LOOK_GRAY : LOOK_LIGHT);
    lv_area_t area = {x - width / 2, y - height / 2, x - width / 2 + width,
                      y - height / 2 + height};
    lv_draw_label(ctx, &look, &area, number, NULL);
    if (shape->skipped)
        shape_line(ctx, origin, shape->mark.x - width / 2 - 3, shape->mark.y,
                   shape->mark.x + width / 2 + 3, shape->mark.y, 2, lv_color_hex(LOOK_GRAY));
}

static void plate_draw(lv_event_t *event) {
    const Plate *plate = lv_event_get_user_data(event);
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    lv_area_t place;
    lv_obj_get_coords(lv_event_get_target(event), &place);
    lv_point_t origin = {place.x1, place.y1};
    for (int i = 0; plate && i < plate->count; i++) {
        const Shape *shape = &plate->shapes[i];
        if (shape->skipped) {
            double x[16];
            for (int c = shape->area.x1 + shape->area.y1; c < shape->area.x2 + shape->area.y2;
                 c += STRIPES) {
                int found = crossings(shape, c + .5, 1, x, 16);
                for (int k = 0; k < found; k += 2)
                    shape_line(ctx, origin, x[k], c - x[k], x[k + 1], c - x[k + 1], 2,
                               lv_color_hex(LOOK_OFF));
            }
        } else
            shape_fill(ctx, shape, origin, lv_color_hex(shape->chosen ? LOOK_LIGHT : LOOK_TILE));
        shape_edge(ctx, shape, origin, 2,
                   lv_color_hex(shape->skipped  ? LOOK_OFF
                                : shape->chosen ? LOOK_LIGHT
                                                : LOOK_GRAY));
    }
    for (int i = 0; plate && i < plate->count; i++)
        shape_number(ctx, &plate->shapes[i], origin);
}

/* The smallest object under the finger, so a part inside another can be chosen;
 * or else the nearest one close by. */
static void plate_tap(lv_event_t *event) {
    const Plate *plate = lv_event_get_user_data(event);
    lv_area_t place;
    lv_point_t tap;
    lv_obj_get_coords(lv_event_get_target(event), &place);
    lv_indev_get_point(lv_indev_get_act(), &tap);
    tap.x -= place.x1;
    tap.y -= place.y1;
    double best = 1e18;
    int number = 0;
    for (int i = 0; plate && i < plate->count; i++) {
        const Shape *shape = &plate->shapes[i];
        const lv_area_t *a = &shape->area;
        if (shape->skipped)
            continue;
        double away = hypot(fmax(0, fmax(a->x1 - tap.x, tap.x - a->x2)),
                            fmax(0, fmax(a->y1 - tap.y, tap.y - a->y2)));
        double rank = shape_holds(shape, tap.x + .5, tap.y + .5)
                          ? (double)lv_area_get_width(a) * lv_area_get_height(a)
                          : 1e12 + away;
        if (rank < best && away <= 24) {
            best = rank;
            number = shape->number;
        }
    }
    if (number) {
        char action[32];
        snprintf(action, sizeof(action), "skip_pick:%d", number);
        if (tap_accepted(action))
            ui_action(action);
    }
}

static void skip_plate(const Part *parts, int count, bool choose) {
    lv_obj_t *card = look_card(GRID_LEFT, GRID_TOP, PLATE, 352);
    Plate *plate = plate_create(parts, count);
    lv_obj_add_event_cb(card, plate_draw, LV_EVENT_DRAW_MAIN_END, plate);
    lv_obj_add_event_cb(card, plate_free, LV_EVENT_DELETE, plate);
    if (choose) {
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(card, plate_tap, LV_EVENT_CLICKED, plate);
    }
    look_text(card, "Front door", 0, 318, PLATE, &font_ui_18, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    for (int i = 0; plate && i < plate->count; i++) {
        const Shape *shape = &plate->shapes[i];
        if (!parts[shape->number - 1].current)
            continue;
        int size = lv_area_get_width(&shape->area) > 60 ? 34 : 26;
        lv_obj_t *mark =
            box(card, LV_MIN(shape->area.x2 - size * 6 / 10, PLATE - size - 2),
                LV_MAX(shape->area.y1 - (shape->chip ? size + 4 : size / 2), 2), size, size, false);
        lv_obj_clear_flag(mark, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(mark, 7, 0);
        lv_obj_set_style_bg_color(mark, lv_color_hex(LOOK_LIGHT), 0);
        lv_obj_set_style_border_color(mark, lv_color_hex(LOOK_PANEL), 0);
        lv_obj_set_style_border_width(mark, 2, 0);
        int symbol = size == 34 ? 26 : 18;
        icon(mark, "nozzle", (size - symbol) / 2 - 2, (size - symbol) / 2 - 2, symbol,
             lv_color_hex(LOOK_BACK));
    }
}

/* ---- The list ---- */

static void skip_list(const Part *parts, int count) {
    const int pitch = 91, height = 79;
    skip.list = scroll_area(GRID_TOP, GRID_TOP + 352);
    lv_obj_set_pos(skip.list, GRID_RIGHT, GRID_TOP);
    lv_obj_set_width(skip.list, GRID_RIGHT_WIDTH + 8);
    int chosen = -1;
    for (int i = 0; i < count; i++) {
        const Part *part = &parts[i];
        char action[32], number[12], name[300];
        snprintf(action, sizeof(action), "skip_pick:%d", part->number);
        snprintf(number, sizeof(number), "%d", part->number);
        skip_name(name, sizeof(name), part->name);
        lv_obj_t *row = button(skip.list, "", 0, i * pitch, GRID_RIGHT_WIDTH, height,
                               part->skipped ? NULL : action, part->chosen);
        lv_obj_set_pos(row, 0, i * pitch);
        lv_obj_set_height(row, height);
        lv_obj_set_style_border_width(row, 0, 0);
        look_solid(row);
        if (part->chosen)
            chosen = i;
        unsigned ink = part->skipped ? LOOK_GRAY : LOOK_LIGHT;
        const char *note = part->pending   ? "Skips from its next layer"
                           : part->skipped ? "Skipped"
                           : part->current ? "Printing now"
                                           : NULL;
        look_text(row, number, 4, (height - font_ui_30.line_height) / 2, 58, &font_ui_30, ink,
                  LV_TEXT_ALIGN_CENTER);
        look_text(row, name, 68, note ? 12 : (height - font_ui_24.line_height) / 2,
                  part->skipped || part->chosen ? 204 : 248, &font_ui_24, ink, LV_TEXT_ALIGN_LEFT);
        if (note) {
            lv_color_t shade = lv_color_hex(part->chosen ? LOOK_TILE : LOOK_GRAY);
            if (part->current && !part->skipped)
                icon(row, "nozzle", 68, 46, 22, shade);
            lv_obj_t *label = look_text(row, note, part->skipped ? 68 : 96, 44, 212, &font_ui_18,
                                        LOOK_GRAY, LV_TEXT_ALIGN_LEFT);
            lv_obj_set_style_text_color(label, shade, 0);
        }
        if (part->skipped || part->chosen)
            look_symbol(row, part->skipped ? "close" : "check", GRID_RIGHT_WIDTH - 34, height / 2,
                        part->skipped ? 30 : 38, part->skipped ? LOOK_GRAY : LOOK_LIGHT);
    }
    ui_track_scroll(NULL); /* The page keeps its own place. */
    lv_obj_update_layout(skip.list);
    int top = skip.scroll;
    if (chosen >= 0) { /* Chosen in the picture, perhaps far down the list */
        top = LV_MIN(top, chosen * pitch);
        top = LV_MAX(top, chosen * pitch + height - 352);
    }
    lv_obj_scroll_to_y(skip.list, top, LV_ANIM_OFF);
}

/* ---- The page ---- */

static bool filament_changing(void) {
    return B("status.k2_cfs.change_pending") || *S("filament_activity.action");
}

static void skip_words(const Part *part, bool waiting, bool last) {
    lv_obj_t *card = look_card(GRID_RIGHT, GRID_TOP, GRID_RIGHT_WIDTH, 352);
    char number[12], name[300];
    snprintf(number, sizeof(number), "%d", part->number);
    skip_name(name, sizeof(name), part->name);
    const int width = GRID_RIGHT_WIDTH - 24;
    look_text(card, number, 12, 22, width, &font_look_84, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    look_text(card, name, 12, 124, width, &font_ui_28, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    if (waiting) {
        bool change = filament_changing();
        look_symbol(card, "pending", GRID_RIGHT_WIDTH / 2, 206, 40, LOOK_GRAY);
        look_text(card, change ? "Skips after the" : "Skipping…", 12, 246, width, &font_ui_24,
                  LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
        if (change)
            look_text(card, "filament change", 12, 276, width, &font_ui_24, LOOK_LIGHT,
                      LV_TEXT_ALIGN_CENTER);
        return;
    }
    look_text(card, last ? "This is the last object." : "This can't be undone.", 12, 184, width,
              &font_ui_24, LOOK_LIGHT, LV_TEXT_ALIGN_CENTER);
    look_text(card, last ? "Without it, nothing prints." : "The object stops here and", 12, 226,
              width, &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
    look_text(card, last ? "Stop the print instead." : "stays on the bed, unfinished.", 12, 254,
              width, &font_ui_20, LOOK_GRAY, LV_TEXT_ALIGN_CENTER);
}

static bool objects_page(void) {
    if ((!app.printing && !app.paused) || !cJSON_GetArraySize(J("status.exclude_object.objects")))
        return false; /* The original page explains why. */
    Part *parts;
    int count = skip_parts(&parts), left = 0;
    const Part *chosen = NULL, *waiting = NULL;
    for (int i = 0; i < count; i++) {
        left += !parts[i].skipped;
        if (!parts[i].skipped && !strcmp(parts[i].name, skip.waiting))
            waiting = &parts[i];
        if (parts[i].chosen)
            chosen = &parts[i];
    }
    if (!chosen || waiting)
        skip.asking = false;
    look_page();
    skip_plate(parts, count, !skip.asking && !waiting);
    char label[32] = "Skip";
    if (chosen)
        snprintf(label, sizeof(label), "Skip %d", chosen->number);
    if (skip.asking) {
        /* Cancel is where the first Skip was, so a double tap changes nothing. */
        bool last = left == 1;
        skip_words(chosen, false, last);
        look_tile(last ? "square" : "skip-object", last ? "Stop print" : label, GRID_LEFT, GRID_ROW,
                  GRID_LEFT_WIDTH, GRID_ROW_HEIGHT, last ? "cancel_print" : "skip_confirm",
                  TILE_LOSES);
        look_tile(last ? "back" : "close", last ? "Back" : "Cancel", GRID_RIGHT, GRID_ROW,
                  GRID_RIGHT_WIDTH, GRID_ROW_HEIGHT, "skip_cancel", TILE_MAIN);
    } else {
        if (waiting)
            skip_words(waiting, true, false);
        else
            skip_list(parts, count);
        look_tile("back", "Back", GRID_LEFT, GRID_ROW, 164, GRID_ROW_HEIGHT, "back", TILE_PLAIN);
        look_tile("skip-object", waiting ? "Waiting" : label, GRID_RIGHT, GRID_ROW,
                  GRID_RIGHT_WIDTH, GRID_ROW_HEIGHT, chosen && !waiting ? "exclude" : NULL,
                  TILE_MAIN);
    }
    free(parts);
    return true;
}

static void skip_select(const char *name) {
    cJSON_Delete(app.object_selection);
    app.object_selection = cJSON_CreateArray();
    if (name)
        cJSON_AddItemToArray(app.object_selection, cJSON_CreateString(name));
    app.dirty = true;
}

bool look_command(const char *action) {
    if (!strcmp(action, "brush:CLEAN") && look_brush_wait())
        return true;
    if (!strncmp(action, "skip_pick:", 10)) {
        Part *parts;
        int count = skip_parts(&parts), number = atoi(action + 10);
        if (number > 0 && number <= count && !parts[number - 1].skipped && !skip.asking &&
            !*skip.waiting)
            skip_select(parts[number - 1].chosen ? NULL : parts[number - 1].name);
        free(parts);
    } else if (!strcmp(action, "exclude") || !strcmp(action, "skip_cancel")) {
        skip.asking = !strcmp(action, "exclude") && cJSON_GetArraySize(app.object_selection) == 1;
        app.dirty = true;
    } else if (!strcmp(action, "skip_confirm")) {
        const cJSON *name = cJSON_GetArrayItem(app.object_selection, 0);
        if (!skip.asking || !cJSON_IsString(name))
            return true;
        Part *parts;
        int count = skip_parts(&parts);
        for (int i = 0; i < count; i++)
            if (parts[i].chosen)
                skip.number = parts[i].number;
        free(parts);
        cJSON *r = request("exclude");
        cJSON_AddItemToObject(r, "names", cJSON_Duplicate(app.object_selection, true));
        cJSON_AddBoolToObject(r, "confirm", true);
        skip.accepted = 0;
        skip.asking = false;
        app.dirty = true;
        /* Nothing answers a request that is not sent. */
        char *command = encode(r);
        if (presentation_allows_command("exclude", "") && !*ui_control_reason(command)) {
            snprintf(skip.waiting, sizeof(skip.waiting), "%s", name->valuestring);
            ui_command(command);
        }
        free(command);
    } else
        return false;
    return true;
}

/* The printer's answer to the request. The page stays, with the object marked. */
void look_result(const cJSON *result) {
    if (strcmp(jstr(result, "action", ""), "exclude"))
        return;
    if (jbool(result, "success", false))
        skip.accepted = LV_MAX(lv_tick_get(), 1);
    else {
        skip.waiting[0] = 0;
        /* A request that was never tried has no message of its own. */
        if (jbool(result, "rejected", false))
            ui_notice("Object not skipped", jstr(result, "error", "Printer unavailable"));
    }
    app.dirty = true;
}

/* An accepted command is not proof: Klipper used to ignore names it didn't know. */
static void skip_refresh(void) {
    if (!*skip.waiting)
        return;
    bool done = listed(J("status.exclude_object.excluded_objects"), skip.waiting);
    bool gone = !app.printing && !app.paused;
    bool failed = !done && !gone && skip.accepted && lv_tick_elaps(skip.accepted) > CONFIRM_MS;
    if (!done && !gone && !failed)
        return;
    skip.waiting[0] = 0;
    skip_select(NULL);
    if (failed) {
        char words[120];
        snprintf(words, sizeof(words),
                 "The printer did not confirm it. Object %d may still be printing.", skip.number);
        ui_notice("Object not skipped", words);
    }
}

static void skip_reset(void) {
    if (skip.list)
        skip.scroll = lv_obj_get_scroll_y(skip.list);
    skip.list = NULL;
    if (!app.service_link) /* The answer is lost with the service. */
        skip.waiting[0] = 0;
    if (strcmp(app.route, "objects")) {
        skip.asking = false;
        skip.scroll = 0;
    }
}
