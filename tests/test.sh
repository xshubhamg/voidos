#!/bin/sh

set -u

iso=${1:-build/voidos.iso}
log=${TMPDIR:-/tmp}/voidos-test-$$.log
failures=0

fail() {
  printf 'FAIL: %s\n' "$1" >&2
  failures=$((failures + 1))
}

assert_contains() {
  if ! grep -q -- "$2" "$log"; then
    fail "$1"
  fi
}

trap 'rm -f "$log"' EXIT

# Wait for GRUB and the kernel to reach the shell before typing. QEMU's
# isa-debug-exit turns the kernel's halt port write into a process exit.
(
  sleep 3
  printf 'about\nhelp\necho hello-from-test\nhalt\n'
) | timeout 15 qemu-system-i386 \
  -cdrom "$iso" -m 32M -display none -serial stdio -no-reboot \
  -device isa-debug-exit,iobase=0xf4,iosize=0x04 >"$log" 2>&1

assert_contains "boot banner is missing" "VoidOS 0.2 booting"
assert_contains "shell prompt is missing" "voidos>"
assert_contains "about command did not run" "a 32-bit kernel built from scratch"
assert_contains "help command did not run" "commands: help"
assert_contains "echo command did not run" "hello-from-test"
assert_contains "halt did not run" "halting"

if [ "$failures" -ne 0 ]; then
  printf '%s test(s) failed\n' "$failures" >&2
  exit 1
fi

printf 'All tests passed\n'
