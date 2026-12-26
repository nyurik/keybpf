# keybpf

[![GitHub repo](https://img.shields.io/badge/github-nyurik/keybpf-8da0cb?logo=github)](https://github.com/nyurik/keybpf)
[![CI build status](https://github.com/nyurik/keybpf/actions/workflows/ci.yml/badge.svg)](https://github.com/nyurik/keybpf/actions)

**Remap keyboard keys on Linux without a background process.**

Most remappers run a daemon that handles every key press, and cannot see the Fn key. keybpf changes settings inside the
keyboard where it can, and remaps the rest, including Fn combinations, with a tiny
[HID-BPF](https://docs.kernel.org/hid/hid-bpf.html) program in the kernel.

So far it supports one keyboard, the **Logitech ERGO K860** over Bluetooth:

| Key         | Does                                                    |
|-------------|---------------------------------------------------------|
| Fn-lock     | Nothing, so it can no longer flip the F-row by accident |
| F1–F12      | F-keys. Hold Fn for brightness, volume, etc.            |
| Fn+↑ / Fn+↓ | Volume up / down                                        |
| Fn+← / Fn+→ | Previous / next track                                   |

## Install

Needs Linux 6.11 or newer and [udev-hid-bpf](https://gitlab.freedesktop.org/libevdev/udev-hid-bpf). On Ubuntu 26.04 and
Linux Mint 27:

```bash
sudo apt install udev-hid-bpf
curl -L https://github.com/nyurik/keybpf/releases/latest/download/keybpf-$(uname -m)-unknown-linux-musl.tar.gz | tar xz
sudo keybpf/install.sh
```

Then switch the keyboard off and on. To remove it, run `sudo keybpf/install.sh uninstall`.

## Customize

Building needs [Rust](https://rustup.rs), clang, and [just](https://github.com/casey/just). Edit these files, then run
`just install`:

* [`bpf/fn_media.h`](bpf/fn_media.h): the Fn+arrow keys, in `on_keys`. `just load` tries a change without installing it.
* [`udev/70-keybpf.rules`](udev/70-keybpf.rules): the Fn-lock key and the F-row. See `keybpf --help` for the options.

If Fn+arrows stop working after a keyboard firmware update, `sudo keybpf status` shows what to change.

## License

Licensed under either of

* Apache License, Version 2.0 ([LICENSE-APACHE](LICENSE-APACHE) or <https://www.apache.org/licenses/LICENSE-2.0>)
* MIT license ([LICENSE-MIT](LICENSE-MIT) or <https://opensource.org/licenses/MIT>)
  at your option.

The code in [`bpf`](bpf) is also available under GPL-2.0, as the kernel only loads GPL-compatible programs.

This project is not affiliated with Logitech.

### Contribution

Unless you explicitly state otherwise, any contribution intentionally
submitted for inclusion in the work by you, as defined in the
Apache-2.0 license, shall be licensed as above, without any
additional terms or conditions.
