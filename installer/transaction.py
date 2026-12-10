"""Activate a staged Linux root on ext4 with a power-loss recovery journal."""
import json
import os
from pathlib import Path

AREA = ".winteros-install"
KEEP = {AREA, "lost+found"}


def syncdir(path):
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def store(area, plan):
    tmp = area / "state.tmp"
    with tmp.open("w") as out:
        json.dump(plan, out, ensure_ascii=False)
        out.flush()
        os.fsync(out.fileno())
    os.replace(tmp, area / "state.json")
    syncdir(area)


def move(source, dest):
    if os.path.lexists(dest):
        raise RuntimeError(f"Файл уже существует: {dest}")
    source.rename(dest)
    syncdir(source.parent)
    syncdir(dest.parent)


def rollback(root):
    area = root / AREA
    plan = json.loads((area / "state.json").read_text())
    if plan["phase"] not in ("saving", "deploying", "restoring-new", "restoring-old"):
        raise ValueError("Нет незаконченного переключения системы.")
    for name in plan["old"] + plan["new"]:
        if name in KEEP or name in (".", "..", "") or Path(name).name != name:
            raise ValueError("Недопустимый путь в журнале.")
    if plan["phase"] in ("deploying", "restoring-new"):
        plan["phase"] = "restoring-new"
        store(area, plan)
        for name in plan["new"]:
            if not os.path.lexists(area / "new" / name):
                move(root / name, area / "new" / name)
    plan["phase"] = "restoring-old"
    store(area, plan)
    for name in plan["old"]:
        saved = area / "previous" / name
        if os.path.lexists(saved):
            move(saved, root / name)
    plan["phase"] = "restored"
    store(area, plan)


def activate(root):
    area = root / AREA
    plan = dict(phase="saving", old=sorted(p.name for p in root.iterdir() if p.name not in KEEP),
                new=sorted(p.name for p in (area / "new").iterdir()))
    if KEEP.intersection(plan["new"]) or not plan["new"] or any((area / "previous").iterdir()):
        raise ValueError("Неподходящее содержимое каталога установки.")
    store(area, plan)
    try:
        for name in plan["old"]:
            move(root / name, area / "previous" / name)
        plan["phase"] = "deploying"
        store(area, plan)
        for name in plan["new"]:
            move(area / "new" / name, root / name)
    except (OSError, RuntimeError, KeyboardInterrupt):
        rollback(root)
        raise
    plan["phase"] = "installed"
    store(area, plan)
