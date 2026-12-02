import re
import subprocess
import time
import xml.etree.ElementTree as ET
from pathlib import Path

pkg = "gmd.wintersnow.winterchat"
def adb(*args):
    return subprocess.check_output(["adb", *args], text=True)
def view(label):
    nodes = []
    for _ in range(10):
        adb("shell","uiautomator","dump","/sdcard/winter-ui.xml")
        nodes = list(ET.fromstring(adb("exec-out","cat","/sdcard/winter-ui.xml")).iter("node"))
        for node in nodes:
            values = [node.get(k, "") for k in ("text","content-desc")]
            if any(label in value.splitlines() for value in values):
                return node
        time.sleep(.4)
    raise RuntimeError(f"Missing {label}: {[(n.get('text'),n.get('content-desc')) for n in nodes]}")
def tap(label):
    points = list(map(int,re.findall(r'\d+',view(label).get("bounds"))))
    adb("shell","input","tap",str((points[0]+points[2])//2),str((points[1]+points[3])//2))
def capture(name):
    data = subprocess.check_output(["adb","exec-out","screencap","-p"])
    Path("dist",name+".png").write_bytes(data)

adb("install","dist/emulator.apk")
adb("shell","am","start","-W","-n",pkg+"/.MainActivity")
view("Метель")
capture("inbox")
tap("Метель")
view("Добавить входящее")
tap("Добавить входящее")
view("Это входящее сообщение для проверки.")
capture("chat")
assert "android.permission.INTERNET" not in adb("shell","dumpsys","package",pkg).split("requested permissions:")[-1].split("install permissions:")[0]
print("Offline chat confirmed on Android 15")
