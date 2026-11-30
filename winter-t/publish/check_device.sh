#!/usr/bin/env bash
# Run only in this job's disposable Android emulator.
set -euo pipefail
app=com.wintersnowgd.wintert
global=com.zhiliaoapp.musically
asia=com.ss.android.ugc.trill
apks="$RUNNER_TEMP/wintert"
logs="$RUNNER_TEMP/wintert-qa"
mkdir -p "$logs"
diagnostics() {
  adb logcat -b crash -d > "$logs/crash.txt" || true
  adb shell dumpsys activity activities | grep -E 'mResumedActivity|topResumedActivity' > "$logs/foreground.txt" || true
}
trap diagnostics EXIT
adb devices
adb shell getprop ro.product.cpu.abilist
install_app() {
  adb install --no-streaming "$1"
}
uid_of() {
  adb shell pm list packages -U "$1" | tr -d '\r' | awk -v p="package:$1" '$1==p {print $2}'
}
check_pair() {
  local other_uid mine
  other_uid=$(uid_of "$1")
  mine=$(uid_of "$app")
  test -n "$mine" && test -n "$other_uid" && test "$mine" != "$other_uid"
  echo "$1 ($other_uid) coexists with $app ($mine)"
}
install_app "$apks/modcloud.apk"
install_app "$apks/WinterT-1.0.1.apk"
check_pair "$global"
adb uninstall "$global"
install_app "$apks/asia.apk"
check_pair "$asia"
touch "$logs/coexistence-ok"
component=$(adb shell cmd package resolve-activity --brief -a android.intent.action.MAIN -c android.intent.category.LAUNCHER "$app" | tr -d '\r' | tail -1)
test "${component%%/*}" = "$app"
adb logcat -c
adb shell am start -W -n "$component" | tee "$logs/start.txt"
sleep 12
adb shell pidof "$app"
adb shell dumpsys activity activities | grep -E 'mResumedActivity|topResumedActivity' > "$logs/foreground.txt"
adb shell uiautomator dump /sdcard/window.xml && adb pull /sdcard/window.xml "$logs/window.xml" || true
adb exec-out screencap -p > "$logs/screen.png"
grep -Fq "$app/" "$logs/foreground.txt"
