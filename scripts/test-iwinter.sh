#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
D=build/iwinter
mkdir -p "$D/test"
javac --release 11 -d "$D/test" app/src/dev/iwinter/panel/{BootStats,PhoneDisplay,SileoDownload,SileoBootstrap,IosFileTree}.java \
  tests/android/{BootStatsTest,PhoneDisplayTest}.java tests/host/SileoBootstrapTest.java
java -cp "$D/test" dev.iwinter.panel.BootStatsTest
java -cp "$D/test" dev.iwinter.panel.SileoBootstrapTest
java -cp "$D/test" dev.iwinter.panel.PhoneDisplayTest modes > "$D/modes"
g++ -std=c++20 -O1 -Ikernel tests/host/dyldconfigtest.cpp -o "$D/dyldconfigtest"
"$D/dyldconfigtest"
g++ -std=c++20 -O1 -Ikernel tests/host/identitytest.cpp kernel/identity.cpp kernel/path.cpp kernel/darwin.cpp -o "$D/identitytest"
mapfile -t profiles < <(tr ' ' '\n' < "$D/modes" | sed '/^$/d')
"$D/identitytest" "${profiles[@]}" > "$D/identity.log"
cc -O2 -Wall -Wextra tools/display-relay.c -o "$D/display-relay"
python3 tests/host/displayrelaytest.py "$D/display-relay"
python3 tests/host/test_iwinter.py
python3 scripts/check-translations.py --require-complete values-ru
python3 tests/android/test_translations.py
(umask 022; cd tools/fwprep; ./with-apfs.sh test ./...)
# Optional on x86 hosts. Exercise the ARM64 display, MIG and IPC paths
# without a firmware image or the signal tests that need a real kernel.
if [[ -n "${IWINTER_QEMU_ARM64:-}" ]]; then
    cxx="${ANDROID_NDK:?Set ANDROID_NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android33-clang++"
    flags=(-std=gnu++20 -O2 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections -pthread -static -Wl,--gc-sections)
    (
        test_dir=$(mktemp -d)
        trap 'rm -rf "$test_dir"' EXIT
        cc="${cxx%++}"
        "$cc" -std=c17 -O2 -Wall -Wextra -Werror -fblocks -static tests/host/home16test.c -o "$test_dir/listener"
        runner=$(realpath "$IWINTER_QEMU_ARM64")
        cd "$test_dir"
        "$runner" -cpu cortex-a72 ./listener
    )
    python3 tests/host/gpu16warmup.py "$cxx" "$IWINTER_QEMU_ARM64"
    "$cxx" "${flags[@]}" tests/host/locktest.cpp kernel/{commpage,shm,counter,bsd_lock,proc,darwin}.cpp -o "$D/locktest"
    "${IWINTER_QEMU_ARM64}" -cpu cortex-a72 "$D/locktest" --startup-posters
    "$cxx" "${flags[@]}" tests/host/threadinfotest.cpp kernel/{mig,signals}.cpp -o "$D/migtest"
    "$cxx" "${flags[@]}" tests/host/msgtest.cpp kernel/{ipc,shm,counter}.cpp -o "$D/ipctest"
    "$cxx" "${flags[@]}" tests/host/iokittest.cpp kernel/{iokit,path,darwin,shm,counter,log}.cpp -o "$D/iokittest"
    "${IWINTER_QEMU_ARM64}" -cpu cortex-a72 "$D/iokittest" --framebuffer
    "$cxx" "${flags[@]}" tests/host/iosurfacetest.cpp kernel/iosurface.cpp -o "$D/iosurfacetest"
    "${IWINTER_QEMU_ARM64}" -cpu cortex-a72 "$D/iosurfacetest"
    "$cxx" "${flags[@]}" tests/host/panelframetest.cpp kernel/{hostlink,shm,counter,log}.cpp -o "$D/panelframetest"
    (
        socket_dir=$(mktemp -d)
        trap 'unlink "$socket_dir/panel.sock" 2>/dev/null || true; unlink "$socket_dir/panel.sock.lock" 2>/dev/null || true; rmdir "$socket_dir"' EXIT
        "${IWINTER_QEMU_ARM64}" -cpu cortex-a72 "$D/panelframetest" "$socket_dir/panel.sock"
    )
    for binary in "$D/migtest" "$D/ipctest"; do
        "${IWINTER_QEMU_ARM64}" -cpu cortex-a72 "$binary" --registered-ports
    done
fi
echo "iWinter tests passed."
