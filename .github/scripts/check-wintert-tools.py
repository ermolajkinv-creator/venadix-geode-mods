"""Exercise the installed APK's local tools, storage, timer and credits on Android."""
from pathlib import Path
import os
import re
import subprocess
import time
import xml.etree.ElementTree as ET

pkg = "com.wintersnowgd.wintert"
settings = pkg + "/cat.narezany.margyt.SettingsActivity"
out = Path(os.environ["RUNNER_TEMP"]) / "winter-settings"
out.mkdir(exist_ok=True)

def adb(*args, check=True):
    return subprocess.run(["adb", *args], capture_output=True, check=check, timeout=35).stdout

def tree():
    raw = adb("exec-out", "uiautomator", "dump", "/dev/tty", check=False)
    try:
        return ET.fromstring(raw[raw.index(b"<?xml"):raw.rindex(b"</hierarchy>") + 12])
    except (ValueError, ET.ParseError):
        return ET.Element("hierarchy")

def bounds(node):
    return [int(n) for n in re.findall(r"\d+", node.get("bounds"))]

def touch(node):
    x, y, r, b = bounds(node)
    adb("shell", "input", "tap", str((x+r)//2), str((y+b)//2))
    time.sleep(0.35)

def find(label, *, contains=False, scroll=True):
    for attempt in range(10):
        nodes = list(tree().iter("node"))
        for n in nodes:
            values = [n.get("text", ""), n.get("content-desc", "")]
            if (any(label in v for v in values) if contains else label in values):
                return n
        if any(n.get("text") in ("Help fix crashes?", "Помочь исправлять вылеты?") for n in nodes):
            decline = next((n for n in nodes if n.get("text") in ("No","Нет")), None)
            if decline is not None:
                touch(decline)
                continue
        pane = next((n for n in nodes if n.get("scrollable") == "true"), None)
        if pane is not None and scroll:
            x,y,r,b=bounds(pane)
            adb("shell", "input", "swipe", str((x+r)//2), str(y+(b-y)*3//4),
                str((x+r)//2), str(y+(b-y)//4), "340")
        time.sleep(0.4)
    raise RuntimeError("Missing " + label)

def tap(label):
    touch(find(label))

def enter(label, text):
    # All test fields are initially empty.
    tap(label)
    adb("shell", "input", "text", text)
    jig = adb("shell","dumpsys","input_method").decode(errors="replace")
    if "mInputShown=true" in jig:
        adb("shell","input","keyevent","4")
    time.sleep(0.4)

def launch():
    adb("shell","am","force-stop",pkg)
    adb("shell","am","start","-W","-n",settings)
    time.sleep(2)

try:
    launch()
    adb("logcat","-c")
    tap("Инструменты WinterT")
    (out/"winter-tools.png").write_bytes(adb("exec-out","screencap","-p"))
    tap("Шаблоны текста")
    tap("Создать шаблон")
    enter("Название", "WinterDraft")
    enter("Текст шаблона", "Hello%sWinter")
    tap("Сохранить")
    tap("WinterDraft")
    find("Hello Winter")
    tap("В избранное")
    tap("Назад")
    tap("Показать избранные")
    find("★  WinterDraft")
    launch()
    tap("Инструменты WinterT")
    tap("Шаблоны текста")
    enter("Поиск","Draft")
    tap("★  WinterDraft")
    tap("Копировать текст")
    tap("Назад")
    tap("Назад")
    tap("Очистить ссылку")
    enter("Ссылка TikTok","https://www.tiktok.com/@winter/video/123?utm_source=qa")
    tap("Очистить")
    find("https://www.tiktok.com/@winter/video/123")
    tap("Назад")
    tap("Назад")
    tap("Коллекция роликов")
    tap("Добавить ролик")
    enter("Название","Aurora")
    enter("Ссылка TikTok","https://vm.tiktok.com/Z123/")
    enter("Заметка","North")
    tap("Сохранить")
    enter("Поиск","North")
    tap("Aurora")
    find("North")
    (out/"winter-bookmark.png").write_bytes(adb("exec-out","screencap","-p"))
    tap("Назад")
    tap("Назад")
    tap("Напоминание о перерыве")
    tap("Запустить таймер")
    find("Напоминание установлено", contains=True)
    tap("Отменить напоминание")
    find("Минуты (1–240)")
    tap("Назад")
    tap("Резервная копия")
    tap("Экспорт в файл")
    find("WinterT-collection",contains=True)
    save = next(n for n in tree().iter("node") if n.get("resource-id") == "android:id/button1" or n.get("text","").lower() in ("save","сохранить"))
    touch(save)
    tap("Назад")
    tap("Закрыть инструменты")
    credits=find("WinterT 3.0.0 · сборка",contains=True)
    assert "MargyT" in credits.get("text","")
    print("Reopened saved template, filtered favourites, cleaned link, found note, started and cancelled timer, exported JSON; credits visible.",flush=True)
finally:
    (out/"tools-last.xml").write_bytes(ET.tostring(tree(),encoding="utf-8"))
    crash=adb("logcat","-b","crash","-d").decode(errors="replace")
    (out/"tools-crash.txt").write_text(crash)
    if f"Process: {pkg}," in crash:
        raise RuntimeError(crash)
