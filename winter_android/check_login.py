import re
import subprocess
import time
import xml.etree.ElementTree as ET
from pathlib import Path

PACKAGE = "gmd.wintersnow.wintermax"

def adb(*args):
    return subprocess.check_output(["adb", *args], text=True).strip()

def screen():
    adb("shell", "uiautomator", "dump", "/sdcard/window.xml")
    return ET.fromstring(adb("exec-out", "cat", "/sdcard/window.xml"))

def tap(node):
    x1, y1, x2, y2 = map(int, re.findall(r'\d+', node.get("bounds")))
    adb("shell", "input", "tap", str((x1+x2)//2), str((y1+y2)//2))

def capture(name):
    Path("dist", name).write_bytes(subprocess.check_output(["adb", "exec-out", "screencap", "-p"]))

adb("install", "dist/client.apk")
activity = adb("shell", "cmd", "package", "resolve-activity", "--brief", PACKAGE).splitlines()[-1]
assert activity.startswith(PACKAGE + "/"), activity
adb("shell", "am", "start", "-W", "-n", activity)
deadline = time.monotonic() + 55
while time.monotonic() < deadline:
    root = screen()
    labels = " ".join(n.get("content-desc", "") + " " + n.get("text", "") for n in root.iter("node"))
    fields = [n for n in root.iter("node") if n.get("class") == "android.widget.EditText"]
    if fields and "Winter MAX" in labels:
        break
    time.sleep(.5)
else:
    capture("login-failure.png")
    print(adb("logcat", "-d", "-s", "flutter:E", "AndroidRuntime:E")[-3000:])
    raise RuntimeError("Account sign-in screen missing: " + labels[:1200])
capture("login.png")
tap(fields[-1])
adb("shell", "input", "text", "123")
assert "123" in ET.tostring(screen(), encoding="unicode"), "Phone field did not accept input"
assert adb("shell", "pidof", PACKAGE)
logs = adb("logcat", "-d", "-s", "flutter:I")
print("Server handshake observed:", "хэндшейк ок" in logs)
print("MAX phone login opens and accepts input. No verification code requested.")
