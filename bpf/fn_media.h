// SPDX-License-Identifier: MIT OR Apache-2.0 OR GPL-2.0-only
// Report rewriting, free of BPF specifics so that test.c can run it as a normal program.
#pragma once

typedef unsigned char u8;
typedef unsigned long long u64;

#define INLINE static inline __attribute__((always_inline))

// Keyboard report: 01 <modifiers> <six held keys>
#define KEYS_LEN 8
#define KEYS_REPORT_ID 0x01
#define FIRST_KEY 2

// HID++ report: 11 ff <feature index> <event> <four held controls, 16-bit big-endian> ...
#define HIDPP_LEN 20
#define HIDPP_REPORT_ID 0x11
// Index of the controls feature (0x1B04). Firmware-specific: `keybpf status` reports a mismatch.
#define CONTROLS_INDEX 0x0a
#define FN_CONTROL 0x34

// The start of the report descriptor, up to and including the limits on key codes
#define RDESC_LEN 56
#define LOGICAL_MAX 46
#define USAGE_MAX 53

// What a key was taken as when pressed. Kept until its release, so that letting go of Fn first
// does not turn a held media key back into the original key.
enum key { RELEASED, ORIGINAL, MEDIA };

struct fn_media {
    u8 fn;
    u8 page_up, page_down, home, end, left, right;
};

INLINE void remap(u8 fn, u8 *key, u8 *report, u8 from, u8 to) {
    u8 held = 0;

    for (int i = FIRST_KEY; i < KEYS_LEN; i++)
        held |= report[i] == from;
    if (!held)
        *key = RELEASED;
    else if (*key == RELEASED)
        *key = fn ? MEDIA : ORIGINAL;

    if (*key == MEDIA)
        for (int i = FIRST_KEY; i < KEYS_LEN; i++)
            if (report[i] == from)
                report[i] = to;
}

// Codes are from the Keyboard page of the USB HID Usage Tables. The kernel also understands
// 0xe8 and above as media keys, see `hid_keyboard` in drivers/hid/hid-input.c.
INLINE void on_keys(struct fn_media *s, u8 *report) {
    if (report[0] != KEYS_REPORT_ID)
        return;
    remap(s->fn, &s->page_up, report, 0x4b, 0x80);   // Fn+Up: Volume Up
    remap(s->fn, &s->page_down, report, 0x4e, 0x81); // Fn+Down: Volume Down
    // Fn+Left: Previous, Fn+Right: Next, sent either as Home and End or as plain arrows
    remap(s->fn, &s->home, report, 0x4a, 0xea);
    remap(s->fn, &s->end, report, 0x4d, 0xeb);
    remap(s->fn, &s->left, report, 0x50, 0xea);
    remap(s->fn, &s->right, report, 0x4f, 0xeb);
}

INLINE void on_hidpp(struct fn_media *s, const u8 *report) {
    if (report[0] != HIDPP_REPORT_ID || report[1] != 0xff || report[2] != CONTROLS_INDEX ||
        report[3] != 0)
        return;
    s->fn = 0;
    for (int i = 4; i < 12; i += 2)
        s->fn |= report[i] == 0 && report[i + 1] == FN_CONTROL;
}

// The keyboard declares key codes up to 0xa4, and the kernel ignores any above the declared
// limit. Raise it to allow Previous and Next.
INLINE void fix_descriptor(u8 *d) {
    if (d[LOGICAL_MAX] != 0x26 || d[LOGICAL_MAX + 1] != 0xa4 || d[LOGICAL_MAX + 2] != 0 ||
        d[USAGE_MAX] != 0x2a || d[USAGE_MAX + 1] != 0xa4 || d[USAGE_MAX + 2] != 0)
        return;
    d[LOGICAL_MAX + 1] = 0xff;
    d[USAGE_MAX + 1] = 0xff;
}
