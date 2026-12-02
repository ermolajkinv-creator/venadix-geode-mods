set -eu
adb install Kotiki-1.0.58.apk
adb install Talking-Yulik-1.5.apk
check_game() {
    pkg=$1
    activity=$2
    adb shell am start -W -n "$pkg/.$activity" | tee /tmp/launch-result
    grep -q 'Status: ok' /tmp/launch-result
    sleep 4
    adb shell pidof "$pkg"
    adb shell dumpsys activity activities > /tmp/activities
    grep -E "mResumedActivity|topResumedActivity" /tmp/activities | grep -F "$pkg"
    adb shell am force-stop "$pkg"
}
check_game com.nachofarm.game FarmActivity
check_game com.yulik.game MainActivity
