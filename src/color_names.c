/* Plain color names, independent of LVGL and of printer state. */
#include "color_names.h"
#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    BLACK,
    WHITE,
    GRAY,
    BROWN,
    RED,
    ORANGE,
    YELLOW,
    GREEN,
    CYAN,
    BLUE,
    PURPLE,
    PINK
} Family;
typedef struct {
    double l, a, b;
} Lab;
typedef struct {
    Family family;
    const char *name;
    unsigned rgb;
} Reference;
static const Reference references[] = {
#define COLOR(family, name, rgb) {family, name, rgb},
#include "color_names.def"
#undef COLOR
};
enum { REFERENCES = sizeof(references) / sizeof(references[0]) };

static bool parse(const char *hex, unsigned *rgb) {
    if (!hex)
        return false;
    if (*hex == '#')
        hex++;
    if (strlen(hex) != 6)
        return false;
    for (int i = 0; i < 6; i++)
        if (!isxdigit((unsigned char)hex[i]))
            return false;
    *rgb = strtoul(hex, NULL, 16);
    return true;
}
static double linear(unsigned channel) {
    double value = (channel & 255) / 255.;
    return value <= .04045 ? value / 12.92 : pow((value + .055) / 1.055, 2.4);
}
/* OKLab (Ottosson, 2020): distances follow perceived difference better than RGB. */
static Lab oklab(unsigned rgb) {
    double r = linear(rgb >> 16), g = linear(rgb >> 8), b = linear(rgb);
    double l = cbrt(.4122214708 * r + .5363325363 * g + .0514459929 * b);
    double m = cbrt(.2119034982 * r + .6806995451 * g + .1073969566 * b);
    double s = cbrt(.0883024619 * r + .2817188376 * g + .6299787005 * b);
    return (Lab){.2104542553 * l + .7936177850 * m - .0040720468 * s,
                 1.9779984951 * l - 2.4285922050 * m + .4505937099 * s,
                 .0259040371 * l + .7827717662 * m - .8086757660 * s};
}
static const Reference *nearest(unsigned rgb) {
    static Lab labs[REFERENCES];
    static bool ready;
    if (!ready) {
        for (int i = 0; i < REFERENCES; i++)
            labs[i] = oklab(references[i].rgb);
        ready = true;
    }
    Lab value = oklab(rgb);
    int best = 0;
    double best_distance = INFINITY;
    for (int i = 0; i < REFERENCES; i++) {
        double l = value.l - labs[i].l, a = value.a - labs[i].a, b = value.b - labs[i].b;
        double distance = l * l + a * a + b * b;
        if (distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }
    return &references[best];
}
const char *color_name(const char *hex) {
    unsigned rgb;
    return parse(hex, &rgb) ? nearest(rgb)->name : "";
}

/* CIEDE2000 difference. Two shades of one color family often differ by 20 to 35,
 * a different family by more than 20. */
static Lab cielab(unsigned rgb) {
    double r = linear(rgb >> 16), g = linear(rgb >> 8), b = linear(rgb);
    double xyz[] = {(.4124564 * r + .3575761 * g + .1804375 * b) / .95047,
                    .2126729 * r + .7151522 * g + .0721750 * b,
                    (.0193339 * r + .1191920 * g + .9503041 * b) / 1.08883};
    for (int i = 0; i < 3; i++)
        xyz[i] = xyz[i] > 216 / 24389. ? cbrt(xyz[i]) : (24389 / 27. * xyz[i] + 16) / 116;
    return (Lab){116 * xyz[1] - 16, 500 * (xyz[0] - xyz[1]), 200 * (xyz[1] - xyz[2])};
}
static double radians(double degrees) {
    return degrees * 3.14159265358979323846 / 180;
}
static double hue(double a, double b) {
    double angle = a == 0 && b == 0 ? 0 : atan2(b, a) * 180 / 3.14159265358979323846;
    return angle < 0 ? angle + 360 : angle;
}
static double chroma_weight(double chroma) {
    double c7 = pow(chroma, 7);
    return sqrt(c7 / (c7 + 6103515625.)); /* 25^7 */
}
static double difference(unsigned first, unsigned second) {
    Lab x = cielab(first), y = cielab(second);
    double g = 1.5 - .5 * chroma_weight((hypot(x.a, x.b) + hypot(y.a, y.b)) / 2);
    x.a *= g;
    y.a *= g;
    double c1 = hypot(x.a, x.b), c2 = hypot(y.a, y.b), h1 = hue(x.a, x.b), h2 = hue(y.a, y.b);
    bool gray = c1 * c2 == 0;
    double turn = gray ? 0 : h2 - h1;
    if (turn > 180)
        turn -= 360;
    else if (turn < -180)
        turn += 360;
    double mean_hue = gray ? h1 + h2 : (h1 + h2) / 2;
    if (!gray && fabs(h1 - h2) > 180)
        mean_hue += mean_hue < 180 ? 180 : -180;
    double light = (x.l + y.l) / 2 - 50, chroma = (c1 + c2) / 2;
    double t = 1 - .17 * cos(radians(mean_hue - 30)) + .24 * cos(radians(2 * mean_hue)) +
               .32 * cos(radians(3 * mean_hue + 6)) - .2 * cos(radians(4 * mean_hue - 63));
    double dl = (y.l - x.l) / (1 + .015 * light * light / sqrt(20 + light * light));
    double dc = (c2 - c1) / (1 + .045 * chroma);
    double dh = 2 * sqrt(c1 * c2) * sin(radians(turn) / 2) / (1 + .015 * chroma * t);
    double bend = (mean_hue - 275) / 25;
    double rotation = -2 * chroma_weight(chroma) * sin(radians(60 * exp(-bend * bend)));
    return sqrt(dl * dl + dc * dc + dh * dh + rotation * dc * dh);
}
/* Neighbors that red-green colorblind people can't tell apart, so the warning
 * has to say it. Elsewhere, two names this close are likely the same filament. */
static bool easily_confused(Family a, Family b) {
    static const Family pairs[][2] = {{BLUE, PURPLE}, {YELLOW, ORANGE}, {GREEN, BROWN},
                                      {RED, BROWN},   {RED, GREEN},     {YELLOW, BROWN},
                                      {YELLOW, GREEN}};
    for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++)
        if ((a == pairs[i][0] && b == pairs[i][1]) || (a == pairs[i][1] && b == pairs[i][0]))
            return true;
    return false;
}
ColorMatch color_compare(const char *wanted, const char *actual) {
    /* Slicer defaults rarely equal the real filament, so prefer silence: a shade of
     * the same family only counts as different when it is very far away. */
    const double match = 15, confused = 6, other_family = 20, same_family = 40;
    unsigned first, second;
    if (!parse(wanted, &first) || !parse(actual, &second))
        return COLOR_UNKNOWN;
    const Reference *a = nearest(first), *b = nearest(second);
    double distance = difference(first, second);
    double limit = a->family == b->family                  ? same_family
                   : easily_confused(a->family, b->family) ? confused
                                                           : other_family;
    if (distance >= limit)
        return COLOR_DIFFERENT;
    return distance < match && !strcmp(a->name, b->name) ? COLOR_MATCH : COLOR_NEAR;
}
