// SPDX-License-Identifier: GPL-3.0-or-later
// Protocol derived from xonard, Copyright 2012-2013 Alessandro Pignotti.
// macOS decoder refactoring: 2026-10-18. See LICENSE.
#ifndef XONAR_DIAL_H
#define XONAR_DIAL_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { int position; bool pressed; } XonarDial;
typedef struct { int direction; bool clicked; } XonarDialEvent;
static inline XonarDialEvent xonarDecode(XonarDial *state, const uint8_t *report, size_t length) {
    XonarDialEvent event = {0, false};
    if (length != 16) return event;
    static const int phase[4] = {0, 1, 3, 2};
    int next = phase[report[6] & 3];
    int delta = state->position < 0 ? 0 : (next - state->position + 4) % 4;
    if (delta == 1) event.direction = 1;
    else if (delta == 3) event.direction = -1;
    bool pressed = (report[6] & 4) != 0;
    event.clicked = pressed && !state->pressed;
    state->pressed = pressed;
    state->position = next;
    return event;
}
#endif
