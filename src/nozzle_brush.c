/* Clean nozzle by hand: one step per screen. Klipper owns the stages, the
 * timers and the heater, so this page only shows them and sends the answers. */
#include "screen.h"
#include "status_screen.h"
#include <stdio.h>
#include <string.h>

static bool started; /* The finished screen belongs to a cycle seen here. */

bool nozzle_brush_active(void) {
    const char *stage = S("status.nozzle_brush.stage");
    return *stage && strcmp(stage, "idle");
}

static bool at(const char *stage) {
    return !strcmp(S("status.nozzle_brush.stage"), stage);
}

void nozzle_brush_refresh(void) {
    if (!app.brush_live)
        return;
    double now = N("status.extruder.temperature");
    int left = (int)N("status.nozzle_brush.remaining");
    char value[80] = "";
    if (at("heating"))
        snprintf(value, sizeof(value), "%.0f / %.0f °C", now, N("status.nozzle_brush.target"));
    else if (at("brushing"))
        snprintf(value, sizeof(value), "%.0f °C  •  %d:%02d left", now, left / 60, left % 60);
    else if (at("hands_clear"))
        snprintf(value, sizeof(value), "Still %.0f °C", now);
    if (strcmp(lv_label_get_text(app.brush_live), value))
        lv_label_set_text(app.brush_live, value);
}

void nozzle_brush_view(void) {
    char detail[700];
    StatusScreen screen = {.align_title_to_printer = true, .live_line = true, .detail = detail};
    started |= nozzle_brush_active();
    if (at("moving")) {
        screen.title = "Moving";
        screen.detail = "Keep your hands out.";
    } else if (at("heating")) {
        screen.title = "Heating";
        screen.brush = BRUSH_HEATING;
        screen.detail = "Keep your hands out for now.";
        screen.primary_label = "Cancel";
        screen.primary_action = "brush:CANCEL";
    } else if (at("brushing")) {
        screen.title = "Scrub now";
        screen.brush = BRUSH_STROKES;
        screen.detail = "HOT! Brush under the tip, then each side.\n"
                        "Brass brush, not steel.\n"
                        "Keep it off the wires: they can short.\n"
                        "Leave the silicone sock on.\n\n"
                        "Heater is off. Plastic hard? Tap Reheat.";
        screen.secondary_label = "Cancel";
        screen.secondary_action = "brush:CANCEL";
        screen.tertiary_label = "Reheat";
        screen.tertiary_action = "brush:REHEAT";
        screen.primary_label = "Done";
        screen.primary_action = "brush:DONE";
    } else if (at("hands_clear")) {
        screen.title = "Hands clear?";
        screen.brush = BRUSH_HANDS_CLEAR;
        snprintf(detail, sizeof(detail),
                 "%s\n\nTake your hand and the brush out.\n"
                 "Clean and park moves the head.",
                 S("status.nozzle_brush.message"));
        screen.secondary_label = "Stop here";
        screen.secondary_action = "brush:CANCEL";
        screen.primary_label = "Clean and park";
        screen.primary_action = "brush:CLEAN";
    } else if (at("cleaning")) {
        screen.title = "Cleaning";
        screen.detail = "Keep your hands out.";
    } else if (started) {
        const char *result = S("status.nozzle_brush.result");
        screen.title = !strcmp(result, "done")                  ? "Finished"
                       : look_on() && !strcmp(result, "failed") ? "Cleaning failed"
                                                                : "Stopped";
        snprintf(detail, sizeof(detail), "%s\n\nHeater off. The nozzle may still be hot.",
                 S("status.nozzle_brush.message"));
        screen.primary_label = "OK";
        screen.primary_action = "back";
    } else {
        screen.title = "Clean nozzle by hand";
        screen.detail = "Get a brass brush, not steel.\n\n"
                        "The head comes to the front and heats up. "
                        "Then you scrub the nozzle.";
        screen.secondary_label = "Back";
        screen.secondary_action = "back";
        screen.primary_label = "Start";
        screen.primary_action = "brush:START";
    }
    status_screen_render(&screen);
    app.brush_live = text(app.content, "", 282, 116, 418, &font_ui_28, false);
    lv_obj_set_style_text_align(app.brush_live, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(app.brush_live, app.accent, 0);
    look_brush_live();
    nozzle_brush_refresh();
}

bool nozzle_brush_action(const char *action) {
    if (strncmp(action, "brush:", 6))
        return false;
    if (!strcmp(action, "brush:open")) {
        started = false;
        ui_route("nozzle_brush", false);
    } else {
        cJSON *request = cJSON_CreateObject();
        cJSON_AddStringToObject(request, "action",
                                !strcmp(action, "brush:START") ? "nozzle_brush"
                                                               : "nozzle_brush_control");
        cJSON_AddStringToObject(request, "step", action + 6);
        ui_send(request);
    }
    return true;
}
