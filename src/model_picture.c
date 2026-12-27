/* The idea and the fit-without-stretching rule come from the "blueprint" picture
 * in k2-panel (GPL-3.0-only). That one was recolored and zoomed on every draw. */
#include "model_picture.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SOLID = 128,
    /* A plain one-shade model must not have its noise stretched into stripes. */
    LEAST_CONTRAST = 48,
    /* About 2 to 1 against the cards; a quarter of the model must reach it. */
    READABLE = 67,
    MOST_KEPT = 1024 * 1024
};

typedef struct {
    int first, count;
    float *weights;
} Span;

typedef struct {
    const lv_color32_t *pixels;
    int stride;
    lv_area_t model;      /* Without the transparent border. */
    int dark, lit, light; /* "lit" is where the lightest quarter starts. */
} Source;

typedef struct Picture {
    struct Picture *next;
    char *path;
    ModelLook look;
    lv_img_dsc_t image;
    int shown;
} Picture;

static Picture *pictures; /* Newest first. */

static int brightness(lv_color32_t color) {
    return sqrtf(.2126f * color.ch.red * color.ch.red + .7152f * color.ch.green * color.ch.green +
                 .0722f * color.ch.blue * color.ch.blue);
}

/* Frees the oldest unused pictures until the rest fits. */
static void trim(size_t room) {
    for (;;) {
        size_t total = 0;
        Picture **oldest = NULL;
        for (Picture **at = &pictures; *at; at = &(*at)->next) {
            total += (*at)->image.data_size;
            if (!(*at)->shown)
                oldest = at;
        }
        if (total <= room || !oldest)
            return;
        Picture *gone = *oldest;
        *oldest = gone->next;
        lv_img_cache_invalidate_src(&gone->image);
        free((void *)gone->image.data);
        free(gone->path);
        free(gone);
    }
}

void model_picture_release(void) {
    trim(0);
}

/* The shade that this many of the solid pixels do not exceed. */
static int shade_at(const unsigned *shades, unsigned rank) {
    int shade = 0;
    for (unsigned seen = shades[0]; seen <= rank && shade < 255;)
        seen += shades[++shade];
    return shade;
}

/* Finds the model in the thumbnail and its usual range of shades. */
static bool examine(Source *source, int width, int height) {
    unsigned shades[256] = {0}, solid = 0;
    source->model = (lv_area_t){width, height, -1, -1};
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            lv_color32_t color = source->pixels[y * source->stride + x];
            if (!color.ch.alpha)
                continue;
            source->model.x1 = LV_MIN(source->model.x1, x);
            source->model.y1 = LV_MIN(source->model.y1, y);
            source->model.x2 = LV_MAX(source->model.x2, x);
            source->model.y2 = LV_MAX(source->model.y2, y);
            if (color.ch.alpha >= SOLID) {
                shades[brightness(color)]++;
                solid++;
            }
        }
    if (!solid)
        return false;
    source->dark = shade_at(shades, solid / 50);
    source->lit = shade_at(shades, solid - 1 - solid / 4);
    source->light = shade_at(shades, solid - 1 - solid / 50);
    return true;
}

/* Which source pixels make up each output pixel along one side. */
static Span *spans(int from, int to) {
    float ratio = (float)from / to, reach = fmaxf(1, ratio);
    int most = (int)ceilf(reach) * 2 + 1;
    Span *list = malloc(to * (sizeof(Span) + most * sizeof(float)));
    if (!list)
        return NULL;
    float *weights = (float *)(list + to);
    for (int i = 0; i < to; i++, weights += most) {
        float center = (i + .5f) * ratio, total = 0;
        int first = LV_MAX(0, (int)floorf(center - reach));
        int end = LV_MIN(from, (int)ceilf(center + reach));
        end = LV_MIN(end, first + most);
        for (int n = first; n < end; n++) {
            weights[n - first] = fmaxf(0, 1 - fabsf(n + .5f - center) / reach);
            total += weights[n - first];
        }
        for (int n = first; n < end; n++)
            weights[n - first] /= total;
        list[i] = (Span){first, end - first, weights};
    }
    return list;
}

static lv_color32_t whole(const float *sum) {
    lv_color32_t color;
    color.ch.red = sum[0] + .5f;
    color.ch.green = sum[1] + .5f;
    color.ch.blue = sum[2] + .5f;
    color.ch.alpha = sum[3] + .5f;
    return color;
}

/* Colors are multiplied by opacity in between, so hidden ones cannot bleed in. */
static void squeeze(const lv_color32_t *line, const Span *across, int width, lv_color32_t *row) {
    for (int x = 0; x < width; x++) {
        float sum[4] = {0};
        for (int n = 0; n < across[x].count; n++) {
            lv_color32_t color = line[across[x].first + n];
            float opacity = across[x].weights[n] * color.ch.alpha, part = opacity / 255;
            sum[0] += part * color.ch.red;
            sum[1] += part * color.ch.green;
            sum[2] += part * color.ch.blue;
            sum[3] += opacity;
        }
        row[x] = whole(sum);
    }
}

static lv_color32_t finish(float *sum, const Source *source, const ModelLook *look) {
    float scale = sum[3] > 0 ? 255 / sum[3] : 0;
    for (int i = 0; i < 3; i++)
        sum[i] = fminf(255, sum[i] * scale);
    lv_color32_t color = whole(sum);
    if (look->own_colors && source->lit >= READABLE)
        return color;
    float contrast = LV_MAX(source->light - source->dark, LEAST_CONTRAST);
    float level = 1 - (source->light - brightness(color)) / contrast;
    level = (look->darkest + (100 - look->darkest) * fminf(1, fmaxf(0, level))) / 100;
    lv_color32_t tint = lv_color_hex(look->tint);
    return whole((float[]){tint.ch.red * level, tint.ch.green * level, tint.ch.blue * level,
                           color.ch.alpha});
}

static lv_color32_t *redraw(const Source *source, const ModelLook *look, int width, int height) {
    int from_width = lv_area_get_width(&source->model);
    int from_height = lv_area_get_height(&source->model);
    Span *across = spans(from_width, width), *down = spans(from_height, height);
    lv_color32_t *rows = malloc(sizeof(*rows) * width * from_height);
    lv_color32_t *result = malloc(sizeof(*result) * width * height);
    if (across && down && rows && result) {
        for (int y = 0; y < from_height; y++) {
            int line = (source->model.y1 + y) * source->stride + source->model.x1;
            squeeze(source->pixels + line, across, width, rows + y * width);
        }
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                float sum[4] = {0};
                for (int n = 0; n < down[y].count; n++) {
                    lv_color32_t color = rows[(down[y].first + n) * width + x];
                    sum[0] += down[y].weights[n] * color.ch.red;
                    sum[1] += down[y].weights[n] * color.ch.green;
                    sum[2] += down[y].weights[n] * color.ch.blue;
                    sum[3] += down[y].weights[n] * color.ch.alpha;
                }
                result[y * width + x] = finish(sum, source, look);
            }
    } else {
        free(result);
        result = NULL;
    }
    free(across);
    free(down);
    free(rows);
    return result;
}

static bool same_look(const ModelLook *a, const ModelLook *b) {
    return a->width == b->width && a->height == b->height && a->tint == b->tint &&
           a->darkest == b->darkest && a->own_colors == b->own_colors;
}

static Picture *prepare(const char *path, const ModelLook *look) {
    for (Picture *ready = pictures; ready; ready = ready->next)
        if (!strcmp(ready->path, path) && same_look(&ready->look, look))
            return ready;
    /* Opened directly: LVGL's image cache would keep the unscaled copy too. */
    lv_img_decoder_dsc_t decoded;
    if (lv_img_decoder_open(&decoded, path, lv_color_black(), 0) != LV_RES_OK)
        return NULL;
    Source source = {.pixels = (const lv_color32_t *)decoded.img_data, .stride = decoded.header.w};
    Picture *picture = calloc(1, sizeof(*picture));
    if (picture && source.pixels && decoded.header.cf == LV_IMG_CF_TRUE_COLOR_ALPHA &&
        examine(&source, decoded.header.w, decoded.header.h)) {
        float from_width = lv_area_get_width(&source.model);
        float from_height = lv_area_get_height(&source.model);
        float scale = fminf(look->width / from_width, look->height / from_height);
        int width = LV_CLAMP(1, (int)lroundf(from_width * scale), look->width);
        int height = LV_CLAMP(1, (int)lroundf(from_height * scale), look->height);
        picture->look = *look;
        picture->path = strdup(path);
        picture->image.header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
        picture->image.header.w = width;
        picture->image.header.h = height;
        picture->image.data_size = sizeof(lv_color32_t) * width * height;
        picture->image.data = (const uint8_t *)redraw(&source, look, width, height);
    }
    lv_img_decoder_close(&decoded);
    if (!picture || !picture->path || !picture->image.data) {
        if (picture) {
            free((void *)picture->image.data);
            free(picture->path);
        }
        free(picture);
        return NULL;
    }
    picture->next = pictures;
    pictures = picture;
    return picture;
}

static void hidden(lv_event_t *event) {
    ((Picture *)lv_event_get_user_data(event))->shown--;
}

lv_obj_t *model_picture(lv_obj_t *parent, const char *thumbnail, ModelLook look) {
    char path[1400];
    if (!thumbnail || !*thumbnail ||
        snprintf(path, sizeof(path), "A:%s", thumbnail) >= (int)sizeof(path))
        return NULL;
    Picture *picture = prepare(path, &look);
    if (!picture)
        return NULL;
    lv_obj_t *object = lv_img_create(parent);
    lv_img_set_src(object, &picture->image);
    lv_obj_set_pos(object, look.left + (look.width - picture->image.header.w) / 2,
                   look.top + (look.height - picture->image.header.h) / 2);
    lv_obj_add_event_cb(object, hidden, LV_EVENT_DELETE, picture);
    picture->shown++;
    trim(MOST_KEPT);
    return object;
}
