// SPDX-License-Identifier: MIT OR Apache-2.0 OR GPL-2.0-only
// Logitech ERGO K860: Fn+Up/Down changes the volume, Fn+Left/Right switches tracks.
//
// The keyboard sends Fn+Up/Down as Page Up/Down, the same codes as the dedicated keys. It also
// reports Fn itself in a separate vendor (HID++) report, which is what tells the two apart.
//
// Kernel types are declared here with only the fields used, so building needs nothing but clang.
// The loader matches them to the running kernel by name.
#include "fn_media.h"

#define SEC(name) __attribute__((section(name), used))

enum hid_report_type { HID_INPUT_REPORT };

struct hid_bpf_ctx {
    unsigned int allocated_size;
    union {
        int retval;
        int size;
    };
} __attribute__((preserve_access_index));

// udev-hid-bpf stores the target device in the first field
struct hid_bpf_ops {
    int hid_id;
    unsigned int flags;
    int (*hid_device_event)(struct hid_bpf_ctx *, enum hid_report_type, u64);
    int (*hid_rdesc_fixup)(struct hid_bpf_ctx *);
};

extern u8 *hid_bpf_get_data(struct hid_bpf_ctx *ctx, unsigned int offset,
                            const unsigned long rdwr_buf_size) SEC(".ksyms");

// Devices to attach to. udev-hid-bpf reads the array sizes from the type information.
union {
    struct {
        int (*name)[0];
        int (*bus)[0x05]; // Bluetooth
        int (*group)[0x01];
        int (*vid)[0x046d];
        int (*pid)[0xb359];
    } k860;
} _device_ids SEC(".hid_bpf_config");

struct fn_media state;

SEC("struct_ops/hid_device_event")
int k860_event(u64 *args) {
    struct hid_bpf_ctx *ctx = (struct hid_bpf_ctx *)args[0];
    u8 *report;

    if (ctx->size == KEYS_LEN) {
        report = hid_bpf_get_data(ctx, 0, KEYS_LEN);
        if (report)
            on_keys(&state, report);
    } else if (ctx->size == HIDPP_LEN) {
        report = hid_bpf_get_data(ctx, 0, HIDPP_LEN);
        if (report)
            on_hidpp(&state, report);
    }
    return 0;
}

SEC("struct_ops/hid_rdesc_fixup")
int k860_rdesc(u64 *args) {
    struct hid_bpf_ctx *ctx = (struct hid_bpf_ctx *)args[0];
    u8 *descriptor = hid_bpf_get_data(ctx, 0, RDESC_LEN);

    if (descriptor)
        fix_descriptor(descriptor);
    return 0;
}

SEC(".struct_ops.link")
struct hid_bpf_ops ergo_k860 = {
    .hid_device_event = (void *)k860_event,
    .hid_rdesc_fixup = (void *)k860_rdesc,
};

// The kernel requires a GPL-compatible license and only recognizes a fixed set of strings
char _license[] SEC("license") = "Dual MIT/GPL";
