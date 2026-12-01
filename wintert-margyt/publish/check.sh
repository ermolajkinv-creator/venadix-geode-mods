set -eu
pkg=com.wintersnowgd.wintert
dir="$RUNNER_TEMP/qa"
mkdir -p "$dir"
adb devices
adb shell settings put secure immersive_mode_confirmations confirmed
adb install "$RUNNER_TEMP/wintert/WinterT-3.0.0.apk"
launch=$(adb shell cmd package resolve-activity --brief "$pkg" | tr -d '\r' | tail -1)
adb logcat -c
adb shell am start -W -n "$launch" | tee "$dir/start.txt"
for i in 1 2 3; do
  sleep 7
  adb shell pidof -s "$pkg" > "$dir/pid.txt" || true
done
adb logcat -b crash -d > "$dir/crash.txt"
adb logcat -d -t 3000 > "$dir/device.log"
adb exec-out screencap -p > "$dir/start.png"
adb exec-out uiautomator dump /dev/tty > "$dir/ui.xml" || true
if [[ ! -s "$dir/pid.txt" ]] || grep -Fq "Process: $pkg," "$dir/crash.txt"; then
  tail -80 "$dir/crash.txt"
  exit 1
fi
adb shell dumpsys activity activities | grep mResumedActivity | head || true
