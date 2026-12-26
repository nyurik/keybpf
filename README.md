# keybpf

[![GitHub repo](https://img.shields.io/badge/github-nyurik/keybpf-8da0cb?logo=github)](https://github.com/nyurik/keybpf)
[![CI build status](https://github.com/nyurik/keybpf/actions/workflows/ci.yml/badge.svg)](https://github.com/nyurik/keybpf/actions)

Customize a keyboard on Linux, with no background process. The only supported model so far is the Logitech ERGO K860,
where it changes these keys:

| Key         | Does                                                    |
|-------------|---------------------------------------------------------|
| Fn-lock     | Nothing, so it can no longer flip the F-row by accident |
| F1–F12      | F-keys. Hold Fn for brightness, volume, etc.            |
| Fn+↑ / Fn+↓ | Volume up / down                                        |
| Fn+← / Fn+→ | Previous / next track                                   |

The dedicated Page Up, Page Down, Home, and End keys keep working as usual.

## Requirements

* The keyboard connected over **Bluetooth**. Logitech USB receivers are not supported.
* Linux 6.11 or newer with `CONFIG_HID_BPF`. Tested on 7.0.
* [Rust](https://rustup.rs), clang, [just](https://github.com/casey/just), and
  [udev-hid-bpf](https://gitlab.freedesktop.org/libevdev/udev-hid-bpf). On Ubuntu 26.04 and Linux Mint 27:

  ```bash
  sudo apt install clang just udev-hid-bpf
  ```

## Install

```bash
git clone https://github.com/nyurik/keybpf
cd keybpf
just install
```

Then switch the keyboard off and on.

To undo, run `sudo keybpf f-row media` and `just uninstall`, then switch the keyboard off and on again.

## Customize

* **Fn+arrows:** edit `on_keys` in [`bpf/fn_media.h`](bpf/fn_media.h). `just load` tries a change without installing it.
* **Fn-lock and F-row:** edit [`udev/70-keybpf.rules`](udev/70-keybpf.rules). To try a setting first:

  ```bash
  sudo keybpf fn-lock-key on   # or off
  sudo keybpf f-row media      # or keys
  sudo keybpf status
  ```

Run `just install` to keep the changes.

## How it works

* **Fn-lock and F-row** are settings inside the keyboard, changed over Logitech's HID++ protocol. The keyboard forgets
  the Fn-lock one when switched off, so a udev rule runs `keybpf` on every connect.
* **Fn+arrows** are rewritten by a small [HID-BPF](https://docs.kernel.org/hid/hid-bpf.html) program inside the kernel.
  The keyboard sends Fn+↑ as Page Up, but also reports Fn itself, which tells it apart from the dedicated key. udev
  loads the program on every connect.

If Fn+arrows stop working after a firmware update, `sudo keybpf status` shows what to change.

## Development

Run `just` to list the available commands, and `just test` to run the tests. They need neither the keyboard nor root.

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
