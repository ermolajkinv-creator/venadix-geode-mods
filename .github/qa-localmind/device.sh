set -eu -o pipefail
pkg=com.localmind.chat.beta
out="$RUNNER_TEMP/results"
mkdir -p "$out"
adb install -r "$RUNNER_TEMP/peers/localmind.apk"
adb install -r "$RUNNER_TEMP/peers/browser.apk"
adb install -r "$RUNNER_TEMP/peers/test.apk"
adb push "$RUNNER_TEMP/smoke.gguf" /data/local/tmp/smoke.gguf
adb shell "run-as $pkg mkdir -p files/models shared_prefs"
adb shell "run-as $pkg sh -c 'cat > files/models/test.gguf' < /data/local/tmp/smoke.gguf"
echo '<map><string name="mode">FILE</string><string name="format">gguf</string><string name="modelId">test</string></map>' |
    adb shell "run-as $pkg sh -c 'cat > shared_prefs/models.xml'"
adb shell am start -W -n "$pkg/com.localmind.chat.MainActivity"
adb shell input keyevent 3
adb shell pm list packages | grep -E 'localmind|wintersnow.browser'
adb shell dumpsys package gmd.wintersnow.browser | grep -E -i 'permission.CHAT|signatures=' | head -20
adb shell dumpsys package "$pkg" | grep -E -i 'permission.CHAT|signatures=|BrowserChatService' | head -30
name=actualOfflineAnswerAndPrivateSessionLifetime
adb shell am instrument -w -r -e paired true -e class "gmd.wintersnow.browser.EmbeddedChatTest#$name" gmd.wintersnow.browser.test/androidx.test.runner.AndroidJUnitRunner | tee "$out/instrumentation.txt"
adb logcat -d -s AndroidRuntime libc ActivityManager lowmemorykiller lmkd | tail -250 > "$out/device.log"
python3 - "$out" "$name" <<'PYTHON'
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
folder = Path(sys.argv[1])
name = sys.argv[2]
text = (folder/"instrumentation.txt").read_text()
if not ("OK (1 test)" in text and "INSTRUMENTATION_STATUS: test="+name in text and "INSTRUMENTATION_STATUS_CODE: 0" in text):
    print((folder/"device.log").read_text()[-6000:])
    raise SystemExit("Cross-app instrumented test failed")
root = ET.Element("testsuite",tests="1",failures="0")
ET.SubElement(root,"testcase",name=name,classname="gmd.wintersnow.browser.EmbeddedChatTest")
ET.ElementTree(root).write(folder/"paired.xml")
PYTHON
