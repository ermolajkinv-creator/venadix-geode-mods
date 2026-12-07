"""Install the universal APK and exercise the real document picker and profile switch."""
import os
import re
import subprocess as sp
import time
import xml.etree.ElementTree as ET
from pathlib import Path

out = Path("device-check")
out.mkdir(exist_ok=True)
def adb(*args):
    return sp.check_output(["adb",*args])
def tree():
    for _ in range(12):
        adb("shell","rm","-f","/data/local/tmp/winter-ui.xml")
        adb("shell","uiautomator","dump","/data/local/tmp/winter-ui.xml")
        raw=sp.run(["adb","exec-out","cat","/data/local/tmp/winter-ui.xml"],capture_output=True).stdout
        try:
            root=ET.fromstring(raw)
            (out/"last-ui.xml").write_bytes(raw)
            return root
        except ET.ParseError:
            time.sleep(.5)
    raise RuntimeError("DocumentsUI did not provide a complete hierarchy")
def tap(label, wait=25):
    for _ in range(wait):
        root=tree()
        for node in root.iter("node"):
            if label in (node.get("text"),node.get("content-desc")):
                x,y,u,v = map(int,re.findall(r"\d+",node.get("bounds")))
                adb("shell","input","tap",str((x+u)//2),str((y+v)//2))
                return
        time.sleep(.5)
    (out/"missing.xml").write_bytes(ET.tostring(root, encoding="utf-8"))
    raise AssertionError(label)
def screenshot(name):
    (out/name).write_bytes(adb("exec-out","screencap","-p"))
pkg="dev.venadix.winterloader"
try:
    adb("install","-r",os.environ["RUNNER_TEMP"]+"/winter-test.apk")
    adb("shell","am","start","-W","-n",pkg+"/com.geode.launcher.MainActivity")
    for _ in range(25):
        if any(n.get("text")=="Перенести данные" for n in tree().iter("node")): break
        time.sleep(.5)
    screenshot("home.png")
    tap("Перенести данные")
    screenshot("transfer.png")
    # Use the system Downloads provider so the picker sees the fixture immediately.
    adb("shell","content","insert","--uri","content://media/external/downloads","--bind","_display_name:s:CCLocalLevels.dat","--bind","mime_type:s:application/octet-stream","--bind","relative_path:s:Download/")
    collection="content://media/external/downloads"
    record=adb("shell","content","query","--uri",collection,"--projection","_id:_display_name").decode()
    item=re.search(r"_id=(\d+), _display_name=CCLocalLevels.dat",record).group(1)
    sp.run(["adb","shell","content","write","--uri",collection+"/"+item],input=b"local-levels-fixture",check=True)
    tap("Выбрать файлы")
    current=tree()
    if not any(n.get("text")=="CCLocalLevels.dat" for n in current.iter("node")):
        tap("Show roots"); tap("Downloads")
    tap("CCLocalLevels.dat")
    # OpenMultipleDocuments may require confirmation on some DocumentsUI versions.
    if any(n.get("text","").lower()=="open" for n in tree().iter("node")):
        for n in tree().iter("node"):
            if n.get("text","").lower()=="open": tap(n.get("text"));break
    tap("Перенести в новый профиль")
    tap("К профилю")
    screenshot("profile.png")
    assert any(n.get("text")=="Свои уровни перенесены" for n in tree().iter("node"))
    files = adb("shell","find","/sdcard/Android/media/"+pkg+"/profiles","-name","CCLocalLevels.dat").decode().splitlines()
    assert len(files)==1 and adb("exec-out","cat",files[0].strip())==b"local-levels-fixture"
    tap("Сменить"); tap("Основной")
    tap("Перенести данные")
finally:
    screenshot("last.png")
    (out/"crash.log").write_bytes(adb("logcat","-b","crash","-d") or b"No crash entries\n")
