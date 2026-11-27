"""Run against a clean, unlocked emulator with the debug APK already installed."""
import re
import subprocess
import time
import xml.etree.ElementTree as ET
from pathlib import Path

PACKAGE = "gmd.wintersnow.island"
OUTPUT = Path("qa-results")
OUTPUT.mkdir(exist_ok=True)


def shell(*args):
    return subprocess.check_output(["adb", "shell", *args], text=True).strip()


def tree():
    shell("uiautomator", "dump", "/sdcard/winter-ui.xml")
    return ET.fromstring(shell("cat", "/sdcard/winter-ui.xml"))


def bounds(node):
    return list(map(int, re.findall(r"-?\d+", node.get("bounds"))))


def pick(label):
    for attempt in range(6):
        root = tree()
        for node in root.iter("node"):
            if label in (node.get("text"), node.get("content-desc")):
                return bounds(node)
        scroller = next(n for n in root.iter("node") if n.get("scrollable") == "true")
        x1, y1, x2, y2 = bounds(scroller)
        mid = str((x1+x2)//2)
        shell("input", "swipe", mid, str((y1+4*y2)//5), mid, str((4*y1+y2)//5), "350")
    raise AssertionError("Missing control: " + label)


def tap(label):
    x1,y1,x2,y2 = pick(label)
    shell("input","tap",str((x1+x2)//2),str((y1+y2)//2))


def prefs():
    data = shell("run-as", PACKAGE, "cat", "shared_prefs/island.xml")
    return {e.get("name"): e.get("value", e.text) for e in ET.fromstring(data)}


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


shell("pm","clear",PACKAGE)
shell("appops","set",PACKAGE,"SYSTEM_ALERT_WINDOW","allow")
shell("cmd","notification","allow_listener",PACKAGE+"/.NotificationFeed")
launch()
capture("settings")
tap("Включить островок")
wait_overlay(True,4)
tap("Капля")
x1,y1,x2,y2=pick("Макет экрана. Перетащи островок или используй ползунки положения.")
mid=(x1+x2)//2
shell("input","swipe",str(mid),str((y1+y2)//2),str(mid+20),str((y1+2*y2)//3),"420")
saved=prefs()
assert saved["shape"]=="drop" and int(saved["y"])>35 and int(saved["x"])>50, saved
tap("При уведомлении")
wait_overlay(False,4)
shell("input","keyevent","KEYCODE_HOME")
shell("cmd","notification","post","-t","Winter alert","winter-island-qa","Тест")
wait_overlay(True,4)
time.sleep(.6)
capture("event")
wait_overlay(False,7)
shell("am","force-stop",PACKAGE)
launch()
assert prefs()["shape"]=="drop" and prefs()["y"]==saved["y"]
tap("Всегда")
wait_overlay(True,4)
shell("wm","size","1768x1856")
try:
    time.sleep(1)
    wait_overlay(True,4)
    assert prefs()["x"]==saved["x"] and prefs()["y"]==saved["y"]
    capture("wide")
finally:
    shell("wm","size","reset")
shell("appops","set",PACKAGE,"SYSTEM_ALERT_WINDOW","deny")
wait_overlay(False,4)
assert prefs()["enabled"]=="false", prefs()
assert PACKAGE not in shell("logcat","-b","crash","-d"), "App crash logged"
print("PASS: enable, shape, drag, event-only, real notification, persistence, resize, permission revocation.")
