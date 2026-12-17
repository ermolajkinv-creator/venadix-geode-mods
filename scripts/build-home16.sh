#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# NDK clang/LLD can target Mach-O too. This is a link-only declaration
# of the handful of libSystem imports used by our notification listener.
set -euo pipefail
cd "$(dirname "$0")/.."
bin="${ANDROID_NDK:?Set ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin"
out=${1:?output file}
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
cat >"$temp/libSystem.tbd" <<'STUB'
--- !tapi-tbd
tbd-version: 4
targets: [ arm64-ios ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ arm64-ios ]
    symbols: [ _close, _mkstemp, _rename, _unlink, __NSConcreteGlobalBlock,
               _dispatch_main, _dispatch_get_global_queue, _notify_register_dispatch, _notify_get_state,
               ___stack_chk_guard, ___stack_chk_fail, dyld_stub_binder ]
...
STUB
"$bin/clang" -target arm64-apple-ios16.0 -fblocks -O2 -Wall -Wextra -Werror -fstack-protector-strong \
    -c guest/home16/home16.c -o "$temp/listener.o"
mkdir -p "$(dirname "$out")"
"$bin/lld" -flavor darwin -platform_version ios 16.0 16.0 -arch arm64 -adhoc_codesign \
    -fixup_chains -L"$temp" -lSystem "$temp/listener.o" -o "$out"
