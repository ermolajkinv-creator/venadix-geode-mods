"""Run against a clean, unlocked emulator with the debug APK already installed."""
import re
import shlex
import subprocess
import sys
import time
import xml.etree.ElementTree as ET
from pathlib import Path

PACKAGE = "gmd.wintersnow.island"
OUTPUT = Path("qa-results")
OUTPUT.mkdir(exist_ok=True)


def shell(*args):
    return subprocess.check_output(["adb", "shell", shlex.join(args)], text=True).strip()


def tree():
    # During an activity transition uiautomator may return success with a null root.
    # A unique path prevents a tap from using the previous activity's stale coordinates.
    for attempt in range(5):
        path = f"/sdcard/winter-ui-{time.monotonic_ns()}.xml"
        shell("uiautomator", "dump", path)
        if shell("sh", "-c", f"test -s {path} && echo ready || echo pending") == "ready":
            shell("mv", path, "/sdcard/winter-ui.xml")
            return ET.fromstring(shell("cat", "/sdcard/winter-ui.xml"))
        time.sleep(.35)
    raise AssertionError("No fresh accessibility tree available")


def bounds(node):
    return list(map(int, re.findall(r"-?\d+", node.get("bounds"))))


def pick(label, widget=None):
    for attempt in range(9):
        root = tree()
        nodes = list(root.iter("node"))
        for node in nodes:
            if label in (node.get("text"), node.get("content-desc")) and (
                    widget is None or widget == node.get("class")):
                b = bounds(node)
                if b[3] - b[1] >= 12:
                    return b
        # AOSP Quickstep can time out during a freshly booted CI emulator's first launch.
        if any("Quickstep isn't responding" in n.get("text", "") for n in nodes):
            close = next(n for n in nodes if n.get("text") == "Close app")
            x1,y1,x2,y2 = bounds(close)
            shell("input","tap",str((x1+x2)//2),str((y1+y2)//2))
            launch()
            continue
        scroller = next((n for n in nodes if n.get("scrollable") == "true"), None)
        if scroller is None:
            time.sleep(.6)
            continue
        x1, y1, x2, y2 = bounds(scroller)
        mid = str((x1+x2)//2)
        shell("input", "swipe", mid, str((y1+4*y2)//5), mid, str((4*y1+y2)//5), "350")
    raise AssertionError("Missing control: " + label + "; visible: " +
                         str([n.get("text") for n in nodes if n.get("text")]))


def tap(label):
    x1,y1,x2,y2 = pick(label)
    shell("input","tap",str((x1+x2)//2),str((y1+y2)//2))


def prefs():
    data = shell("run-as", PACKAGE, "cat", "shared_prefs/island.xml")
    return {e.get("name"): e.get("value", e.text) for e in ET.fromstring(data)}


def wait_value(key, predicate):
    # SharedPreferences.apply() updates the UI immediately and flushes the XML asynchronously.
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        current = prefs().get(key)
        if current is not None and predicate(current):
            return
        time.sleep(.12)
    raise AssertionError(f"{key}: {prefs()}")


def overlay():
    return bool(re.search(r"Window #\d+ Window\{[^\n]*\bu\d+ Winter Island\}", shell("dumpsys","window","windows")))


def wait_overlay(expected, seconds):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if overlay() == expected:
            return
        time.sleep(.15)
    raise AssertionError("Overlay visible != " + str(expected))


def capture(name):
    (OUTPUT / (name+".png")).write_bytes(subprocess.check_output(["adb","exec-out","screencap","-p"]))


def launch():
    shell("am", "start", "-W", "-n", PACKAGE+"/.SettingsActivity")


def diagnostics(exc, value, tb):
    capture("failure")
    (OUTPUT/"crash.log").write_text(shell("logcat","-b","crash","-d"))
    (OUTPUT/"windows.log").write_text(shell("dumpsys","window","windows"))
    (OUTPUT/"last-ui.xml").write_text(shell("cat","/sdcard/winter-ui.xml"))
    print("Crash buffer:", shell("logcat","-b","crash","-d")[-2500:], flush=True)
    sys.__excepthook__(exc, value, tb)


sys.excepthook = diagnostics
shell("input","keyevent","KEYCODE_WAKEUP")
shell("wm","dismiss-keyguard")
shell("logcat","-b","crash","-c")
shell("pm","clear",PACKAGE)
shell("appops","set",PACKAGE,"SYSTEM_ALERT_WINDOW","allow")
shell("cmd","notification","allow_listener",PACKAGE+"/.NotificationFeed")
launch()
pick("Включить островок")
capture("settings")
tap("Включить островок")
wait_overlay(True,4)
tap("Капля")
x1,y1,x2,y2=pick("Макет экрана. Перетащи островок или используй ползунки положения.")
mid=(x1+x2)//2
shell("input","swipe",str(mid),str((y1+y2)//2),str(mid+20),str((y1+2*y2)//3),"420")
for label, key, default, fraction in (("Ширина","width",100,.40),("Высота","height",30,.11)):
    a,b,c,d=pick(label, "android.widget.SeekBar")
    shell("input","tap",str(round(a+(c-a)*fraction)),str((b+d)//2))
    wait_value(key, lambda value: int(value)>default)
saved=prefs()
assert saved["shape"]=="drop" and int(saved["y"])>35 and int(saved["x"])>50, saved
tap("При уведомлении")
wait_overlay(False,4)
clock = shell("cmd","package","resolve-activity","--brief","-a","android.intent.action.SHOW_ALARMS")
if "/" in clock:
    shell("am","start","-W","-a","android.intent.action.SHOW_ALARMS")
else:
    shell("am","start","-W","-a","android.settings.SETTINGS")
shell("cmd","notification","post","-t","Winter alert","winter-island-qa","Тест")
wait_overlay(True,4)
time.sleep(.6)
capture("event")
wait_overlay(False,7)
shell("am","force-stop",PACKAGE)
launch()
assert prefs()["shape"]=="drop" and prefs()["y"]==saved["y"]
tap("Всегда")
wait_value("always", lambda value: value=="true")
wait_overlay(True,4)
shell("wm","size","1768x1856")
try:
    time.sleep(1)
    wait_overlay(True,4)
    assert prefs()["x"]==saved["x"] and prefs()["y"]==saved["y"]
    # Verify the actual overlay frame, including its new anchor, on the near-square display.
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        block = re.search(r"Window #\d+ Window\{[^\n]* u0 Winter Island\}:.*?(?=\n  Window #|\Z)",
                          shell("dumpsys","window","windows"), re.S)
        if block:
            frame = re.search(r"Frames: parent=\[0,0\]\[(\d+),(\d+)\].*? frame=\[(\d+),(\d+)\]\[(\d+),(\d+)\]", block.group())
            if frame:
                sw,sh,x,y,right,bottom = map(int,frame.groups())
                dx = abs(x - (sw-right+x)*int(saved["x"])/100)
                dy = abs(y - (sh-bottom+y)*int(saved["y"])/100)
                if (sw,sh) == (1768,1856) and dx <= 2 and dy <= 2:
                    break
        time.sleep(.2)
    else:
        raise AssertionError("Overlay did not follow the new display bounds")
    capture("wide")
finally:
    shell("wm","size","reset")
shell("appops","set",PACKAGE,"SYSTEM_ALERT_WINDOW","deny")
wait_overlay(False,4)
launch()
wait_value("enabled", lambda value: value=="false")
assert PACKAGE not in shell("logcat","-b","crash","-d"), "App crash logged"
print("PASS: enable, shape, drag, event-only, real notification, persistence, resize, permission revocation.")
