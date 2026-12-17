#!/system/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# From a computer: adb shell -T < iwinter-import.sh
# On an Android debugging shell: sh /sdcard/Download/iwinter-import.sh
# Save your work in iDroid first. Keep iWinter open on its import screen.
set -e
u=$(am get-current-user)
p=$(pm path --user "$u" dev.iwinter.panel | sed -n '1s/^package://p')
test -n "$p" || { echo "Install and launch iWinter first."; exit 1; }
h="${p%/*}/lib/arm64/libwintercopy.so"
test -x "$h" || { echo 'Missing iWinter arm64 helper'; exit 1; }
run-as dev.idroid.panel --user "$u" sh -c 'test -f files/root/sbin/launchd' || {
    echo 'iDroid iPhone not found or run-as unavailable'; exit 1;
}
run-as dev.iwinter.panel --user "$u" sh -c 'test -d files && test ! -e files/root' || {
    echo 'Open iWinter once. Existing systems cannot be overwritten.'; exit 1;
}
echo 'Closing iDroid and copying iOS. See iWinter for progress.'
am force-stop --user "$u" dev.idroid.panel
run-as dev.idroid.panel --user "$u" "$h" send | run-as dev.iwinter.panel --user "$u" "$h" receive
