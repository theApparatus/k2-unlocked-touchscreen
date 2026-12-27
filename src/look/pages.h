/* What views.c calls in page_code.h. Included once, near the top of views.c. */
#ifdef SCREEN_LOOK
#define colour(hex) look_named_color((colour)(hex), hex, #hex)
static bool look_view(const char *route);
static bool list_shown(bool recording);
static bool list_row_create(void *browser_row, bool recording);
static bool list_row_content(lv_obj_t *content, const cJSON *item, const char *thumbnail,
                             bool recording);
#else
#define look_view(route) false
#define list_shown(recording) (!strcmp(app.route, (recording) ? "recordings" : "files"))
#define list_row_content(content, item, thumbnail, recording) false
#define list_row_create(row, recording) false
#define look_refresh() look_nothing()
#endif
