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

# Build the BPF program
build-bpf:
    mkdir -p {{parent_directory(bpf_obj)}}
    clang {{c_flags}} -target bpf -mcpu=v3 -c bpf/{{bpf_name}}.bpf.c -o {{bpf_obj}}

# Run all checks as expected by CI
ci-test: test-fmt clippy test test-udev && assert-git-is-clean

# Run cargo clippy to lint the code
clippy *args:
    cargo clippy --all-targets {{args}}

# Build and pack the release archive for `target` into target/dist
dist target=(arch() + '-unknown-linux-musl'): build-bpf
    rustup target add {{target}}
    cargo build --release --locked --target {{target}}
    rm -rf target/dist
    mkdir -p target/dist/keybpf
    cp target/{{target}}/release/keybpf {{bpf_obj}} udev/70-keybpf.rules install.sh LICENSE-* target/dist/keybpf/
    tar -C target/dist -czf target/dist/keybpf-{{target}}.tar.gz keybpf

# Reformat all code
fmt:
    cargo fmt --all

# Build and install, applying it on every connect. Uses sudo
install: dist
    sudo target/dist/keybpf/install.sh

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
    sudo ./install.sh uninstall

# Unload the BPF program until the next connect. Uses sudo
unload:
    sudo udev-hid-bpf remove {{hid_device}}

# Make sure the release tag matches the version in Cargo.toml
[private]
assert-version tag:
    [ {{quote(tag)}} = "v$(cargo metadata --no-deps --format-version 1 | jq -r '.packages[0].version')" ]

# Make sure the git repo has no uncommitted changes. Fails if CI envvar is set.
[private]
assert-git-is-clean:
    @if [ -n "$(git status --porcelain --untracked-files=all)" ]; then \
        git status ;\
        echo "git repo is not clean" ;\
        [ "{{ci_mode}}" != "1" ] ;\
    fi
