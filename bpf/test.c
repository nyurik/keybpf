// SPDX-License-Identifier: MIT OR Apache-2.0 OR GPL-2.0-only
// Replays keyboard reports through the rewriting code. Run with `just test`.
#include <stdio.h>
#include <string.h>

#include "fn_media.h"

static struct fn_media state;
static int failed;

static void fn(int held) {
    u8 report[HIDPP_LEN] = {0x11, 0xff, CONTROLS_INDEX, 0x00, 0x00, held ? FN_CONTROL : 0x00};

    on_hidpp(&state, report);
}

static void keys(const char *name, u8 key1, u8 key2, u8 want1, u8 want2) {
    u8 report[KEYS_LEN] = {0x01, 0x00, key1, key2};
    u8 want[KEYS_LEN] = {0x01, 0x00, want1, want2};

    on_keys(&state, report);
    if (memcmp(report, want, KEYS_LEN)) {
        printf("FAIL %s: got %02x %02x, want %02x %02x\n", name, report[2], report[3], want1,
               want2);
        failed = 1;
    }
}

static void release(void) {
    keys("release", 0, 0, 0, 0);
}

static void descriptor(void) {
    // Captured from the keyboard
    u8 d[RDESC_LEN] = {
        0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x85, 0x01, 0x05, 0x07, 0x19, 0xe0, 0x29, 0xe7,
        0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02, 0x95, 0x05, 0x05, 0x08,
        0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x03, 0x95, 0x06,
        0x75, 0x08, 0x15, 0x00, 0x26, 0xa4, 0x00, 0x05, 0x07, 0x19, 0x00, 0x2a, 0xa4, 0x00,
    };

    fix_descriptor(d);
    if (d[LOGICAL_MAX + 1] != 0xff || d[USAGE_MAX + 1] != 0xff) {
        puts("FAIL descriptor: limits not raised");
        failed = 1;
    }
}

int main(void) {
    descriptor();

    keys("up", 0x52, 0, 0x52, 0);
    keys("page up, home", 0x4b, 0x4a, 0x4b, 0x4a);
    release();
    keys("left, right", 0x50, 0x4f, 0x50, 0x4f);
    release();

    fn(1);
    keys("fn+up", 0x4b, 0, 0x80, 0);
    release();
    keys("fn+left as home", 0x4a, 0, 0xea, 0);
    release();
    keys("fn+right as end", 0x4d, 0, 0xeb, 0);
    release();
    keys("fn+left as arrow", 0x50, 0, 0xea, 0);
    release();
    keys("fn+right as arrow", 0x4f, 0, 0xeb, 0);
    release();

    keys("fn+down", 0x4e, 0, 0x81, 0);
    fn(0);
    keys("fn released first", 0x4e, 0x04, 0x81, 0x04);
    release();
    keys("page down", 0x4e, 0, 0x4e, 0);
    fn(1);
    keys("page down held before fn", 0x4e, 0x04, 0x4e, 0x04);
    release();

    u8 other[HIDPP_LEN] = {0x11, 0xff, CONTROLS_INDEX + 1};
    on_hidpp(&state, other);
    keys("other feature leaves fn held", 0x4b, 0, 0x80, 0);

    puts(failed ? "bpf: FAILED" : "bpf: ok");
    return failed;
}
