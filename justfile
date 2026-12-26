#!/usr/bin/env just --justfile

bpf_name := '0010-Logitech__ERGO-K860'
bpf_obj := 'target/bpf' / bpf_name + '.bpf.o'
hid_device := '/sys/bus/hid/devices/0005:046D:B359.*'
c_flags := '-O2 -g -Wall -Wextra -Werror'

# if running in CI, treat warnings as errors by setting CARGO_BUILD_WARNINGS to 'deny' unless it is already set
ci_mode := if env('CI', '') != '' {'1'} else {''}
export CARGO_BUILD_WARNINGS := env('CARGO_BUILD_WARNINGS', if ci_mode == '1' {'deny'} else {'warn'})

@_default:
    {{quote(just_executable())}} --list

# Build the command-line tool and the BPF program
build: build-bpf
    cargo build --release --locked

# Build the BPF program
build-bpf:
    mkdir -p {{parent_directory(bpf_obj)}}
    clang {{c_flags}} -target bpf -mcpu=v3 -c bpf/{{bpf_name}}.bpf.c -o {{bpf_obj}}

# Run all checks as expected by CI
ci-test: test-fmt clippy test test-udev build && assert-git-is-clean

# Run cargo clippy to lint the code
clippy *args:
    cargo clippy --all-targets {{args}}

# Reformat all code
fmt:
    cargo fmt --all

# Install everything and apply it on every connect. Uses sudo
install: build
    sudo install -m 755 target/release/keybpf /usr/local/bin/keybpf
    sudo install -m 644 udev/70-keybpf.rules /etc/udev/rules.d/70-keybpf.rules
    sudo udev-hid-bpf install --force {{bpf_obj}}
    sudo udevadm control --reload

# Try the BPF program without installing it, until the keyboard disconnects. Uses sudo
load: build-bpf
    sudo udev-hid-bpf add --replace {{hid_device}} {{absolute_path(bpf_obj)}}

# Run all tests. Needs neither the keyboard nor root
test:
    mkdir -p {{parent_directory(bpf_obj)}}
    cc {{c_flags}} -fsanitize=address,undefined bpf/test.c -o target/bpf/test
    target/bpf/test
    cargo test --all-targets

# Test code formatting
test-fmt:
    cargo fmt --all -- --check

# Check the syntax of udev rules
test-udev:
    udevadm verify udev/70-keybpf.rules

# Remove everything added by `install`. Uses sudo
uninstall:
    sudo rm -f /usr/local/bin/keybpf /etc/udev/rules.d/70-keybpf.rules
    sudo rm -f /etc/udev-hid-bpf/{{bpf_name}}.bpf.o /etc/udev/rules.d/99-hid-bpf-{{bpf_name}}.rules
    sudo udevadm control --reload

# Unload the BPF program until the next connect. Uses sudo
unload:
    sudo udev-hid-bpf remove {{hid_device}}

# Make sure the git repo has no uncommitted changes. Fails if CI envvar is set.
[private]
assert-git-is-clean:
    @if [ -n "$(git status --porcelain --untracked-files=all)" ]; then \
        git status ;\
        echo "git repo is not clean" ;\
        [ "{{ci_mode}}" != "1" ] ;\
    fi
