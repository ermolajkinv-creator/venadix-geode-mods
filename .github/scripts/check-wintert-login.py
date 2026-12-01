"""Cancel the actual native first-run sign-in chooser without entering any credentials."""
import os
from pathlib import Path
import re
import subprocess
import time
import xml.etree.ElementTree as ET

pkg = "com.wintersnowgd.wintert"
out = Path(os.environ["RUNNER_TEMP"]) / "qa"
close_label = "Закрыть вход"


def adb(*args, check=True):
    return subprocess.run(["adb", *args], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          check=check, timeout=30).stdout


def screen():
    raw = adb("exec-out", "uiautomator", "dump", "/dev/tty", check=False)
    try:
        return ET.fromstring(raw[raw.index(b"<?xml"):raw.rindex(b"</hierarchy>") + 12])
    except (ValueError, ET.ParseError):
        return ET.Element("hierarchy")


def find(root, label):
    return next((n for n in root.iter("node") if label in
                 (n.get("text"), n.get("content-desc"))), None)


def tap(node):
    x, y, right, bottom = map(int, re.findall(r"\d+", node.get("bounds")))
    adb("shell", "input", "tap", str((x + right) // 2), str((y + bottom) // 2))


def focus():
    state = adb("shell", "dumpsys", "window", "windows").decode(errors="replace")
    matches = re.findall(r"mCurrentFocus=Window\{[^\n]*?\bu\d+ ([^\s}]+)", state)
    if matches:
        return matches[0]
    state = adb("shell", "dumpsys", "activity", "activities").decode(errors="replace")
    match = re.search(r"(?:topResumedActivity=|mResumedActivity:)[^\n]*?\bu\d+ ([^\s}]+)", state)
    return match.group(1) if match else ""


def wait_button(label, seconds=100):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        root = screen()
        node = find(root, label)
        if node is not None:
            return node
        if any(n.get("text") in ("Help fix crashes?", "Помочь исправлять вылеты?") for n in root.iter("node")):
            decline = next((n for n in root.iter("node") if n.get("text") in ("No", "Нет")), None)
            if decline is not None:
                tap(decline)
                time.sleep(1)
                continue
        deny = next((n for n in root.iter("node")
                     if n.get("package") in {"com.google.android.permissioncontroller", "com.android.permissioncontroller"}
                     and n.get("resource-id", "").endswith(":id/permission_deny_button")), None)
        if deny is not None:
            tap(deny)
            print("Dismissed Android permission prompt", flush=True)
            time.sleep(1)
            continue
        if label == close_label:
            login_link = next((find(root, title) for title in
                               ("I already have an account", "У меня уже есть аккаунт")
                               if find(root, title) is not None), None)
            if login_link is not None:
                tap(login_link)
                print("Opened the sign-in chooser from the welcome screen", flush=True)
                time.sleep(2)
                continue
        if label in ("Вернуться ко входу", "Открыть TikTok в браузере") and focus().endswith("SettingsActivity"):
            scroll = next((n for n in root.iter("node") if n.get("scrollable") == "true"), None)
            if scroll is not None:
                x, y, right, bottom = map(int, re.findall(r"\d+", scroll.get("bounds")))
                adb("shell", "input", "swipe", str((x + right) // 2), str(y + (bottom - y) * 3 // 4),
                    str((x + right) // 2), str(y + (bottom - y) // 2), "320")
        system_hint = next((n for n in root.iter("node") if
                            n.get("resource-id") == "android:id/ok" and
                            find(root, "Viewing full screen") is not None), None)
        if system_hint is not None:
            tap(system_hint)
        time.sleep(1)
    raise RuntimeError(f"Missing {label!r}, foreground {focus()}")


try:
    button = wait_button(close_label)
    previous = focus()
    print("Native login before cancellation:", previous, flush=True)
    (out / "login-before.png").write_bytes(adb("exec-out", "screencap", "-p"))
    tap(button)
    # The host can immediately request sign-in again. Check the settled destination.
    time.sleep(14)
    root = screen()
    current = focus()
    print("After cancelling sign-in:", current, flush=True)
    (out / "login-after.png").write_bytes(adb("exec-out", "screencap", "-p"))
    chooser_visible = any(find(root, text) is not None for text in
                         (close_label, "Log in to TikTok", "Войти в TikTok", "Sign up for TikTok"))
    if not current or chooser_visible or ".account.login." in current:
        raise RuntimeError("The login screen did not stay closed")
    if previous.endswith("I18nSignUpActivityWithNoAnimation") and not current.endswith("SettingsActivity"):
        raise RuntimeError("The first-run chooser must land on the local WinterT menu")
    if current == f"{pkg}/cat.narezany.margyt.SettingsActivity":
        wait_button("Открыть TikTok в браузере", 45)
        return_to_login = wait_button("Вернуться ко входу", 45)
        tap(return_to_login)
        wait_button(close_label, 20)
        print("Local settings returned to the native sign-in on explicit request", flush=True)
    else:
        print("Android restored the previous screen", flush=True)
finally:
    (out / "login-last.xml").write_bytes(ET.tostring(screen(), encoding="utf-8"))
    crash = adb("logcat", "-b", "crash", "-d").decode(errors="replace")
    if f"Process: {pkg}," in crash:
        raise RuntimeError("WinterT crashed while dismissing the login")
