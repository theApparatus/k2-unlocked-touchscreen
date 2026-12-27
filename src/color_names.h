#ifndef COLOR_NAMES_H
#define COLOR_NAMES_H
/* The plain name of an RRGGBB color, with or without '#'. Returns "" for a
 * missing color or any other format, so callers can leave the name out. */
const char *color_name(const char *hex);
typedef enum {
    COLOR_UNKNOWN,  /* one of the colors is missing or not RRGGBB */
    COLOR_MATCH,    /* same name and nearly the same color */
    COLOR_NEAR,     /* neither a match nor a clear mismatch; say nothing */
    COLOR_DIFFERENT /* a clear mismatch */
} ColorMatch;
/* Compare two filament colors for display. Never used to select a slot. */
ColorMatch color_compare(const char *wanted, const char *actual);
#endif
