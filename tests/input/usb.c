// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The port kit's USB code, with the reports from the test.
#include <assert.h>

#include "badge_hid_host.c"

static gamepad_report_t pad;
static mouse_report_t   mouse;

gamepad_report_t handle_gamepad_event(const uint8_t* const data, const int length) { (void)data, (void)length; return pad; }
mouse_report_t handle_mouse_event(const uint8_t* const data, const int length) { (void)data, (void)length; return mouse; }

void pad_report(bool a, bool down) {
    static const uint8_t data[8];
    pad              = (gamepad_report_t){.lx = 128, .ly = 128, .rx = 128, .ry = 128, .valid = true};
    pad.buttons.a    = a;
    pad.dpad_down    = down;
    pad.buttons.down = down;
    hid_host_generic_report_callback(data, sizeof(data));
}

void mouse_report(int buttons) {
    static const uint8_t data[8];
    mouse             = (mouse_report_t){.valid = true};
    mouse.buttons.val = (uint8_t)buttons;
    hid_host_mouse_report_callback(data, sizeof(data));
}
