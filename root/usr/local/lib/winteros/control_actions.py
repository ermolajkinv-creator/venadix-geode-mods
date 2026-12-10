"""User-facing commands provided by WinterOS. Arguments always remain separate."""
from dataclasses import dataclass
from pathlib import Path
import re
import shutil


@dataclass(frozen=True)
class Action:
    title: str
    detail: str
    command: tuple
    argument: str = ""
    terminal: bool = False
    needs: tuple = ()


APPLICATIONS = {
    "Приложения Windows и Android": (
        Action("WinterL", "Открыть файл APK или EXE", ("winterl",)),
        Action("Скачать и открыть", "Загрузить APK или EXE по прямой HTTPS-ссылке", ("winter-fetch",), needs=("zenity", "winterl")),
        Action("Подготовить Wine", "Установить компоненты для программ EXE", ("winter-runtime", "wine"), terminal=True),
        Action("Подготовить Waydroid", "Установить компоненты Android для приложений APK", ("winter-runtime", "android"), terminal=True),
        Action("Ярлык Windows в меню", "Выбрать переносимую программу EXE", ("winter-pin-exe",), "exe", needs=("kdialog",)),
        Action("WinBoat", "Запустить Windows в виртуальной машине", ("winter-winboat",), needs=("docker",)),
        Action("Android на компьютере", "Открыть рабочий стол Waydroid в сеансе Wayland", ("winter-android", "home"), needs=("waydroid", "kdialog")),
        Action("Экран телефона", "Показать экран подключённого по USB Android", ("winter-android", "phone"), needs=("adb", "scrcpy")),
        Action("Отправить APK на телефон", "Установить на подключённый Android и открыть его экран", ("winter-android", "phone"), "apk", needs=("adb", "scrcpy")),
        Action("Android в QEMU", "Выбрать ISO Android-x86 или Bliss OS", ("winter-android", "vm"), needs=("qemu-system-x86_64", "qemu-img", "kdialog")),
    ),
    "Искусственный интеллект": (
        Action("Nyarch Assistant", "Ассистент с локальной моделью", ("winter-ai", "nyarch"), needs=("flatpak", "winter-flatpak")),
        Action("Чат с Qwen", "Комплектная модель в терминале llama.cpp", ("winter-ai", "local"), needs=("kitty", "llama-cli")),
        Action("Модель, ускорение и перевод", "Выбрать GGUF, процессор или GPU и язык модели", ("winter-ai", "settings"), needs=("kdialog",)),
        Action("Распознать текст на изображении", "Русский и английский текст через Tesseract", ("winter-ai", "ocr"), needs=("kdialog", "tesseract")),
        Action("Расшифровать аудио", "Сохранить речь в текстовый файл через Whisper", ("winter-ai", "speech"), needs=("kdialog", "ffmpeg", "whisper-cli")),
    ),
    "Игры": (
        Action("Roblox", "Открыть Sober", ("winter-flatpak", "sober"), needs=("flatpak",)),
        Action("Запустить игру с WinterC", "Выбрать исполняемый файл Linux или игру EXE", ("winterc",), "game", needs=("gamemoderun",)),
        Action("Состояние WinterC", "Проверить, активен ли GameMode", ("winterc", "--status"), terminal=True, needs=("gamemoded",)),
    ),
    "Система": (
        Action("Сочетания клавиш Hyprland", "Клавиши рабочего стола Winter Hyprland", ("winter-keys",), needs=("kdialog",)),
        Action("Fastfetch", "Показать сведения о системе", ("fastfetch",), terminal=True),
        Action("Neofetch", "Показать сведения о системе", ("neofetch",), terminal=True),
    ),
}

APT = "/usr/local/bin/apt"
PACKAGES = {
    "Пакеты Arch · pacman": (
        Action("Найти пакет", "Поиск по названию или описанию", (APT, "search"), "query", True),
        Action("Сведения о пакете", "Версия, зависимости и описание", (APT, "show"), "package", True),
        Action("Установить пакет", "Установка из подключённых репозиториев", (APT, "install"), "package", True),
        Action("Удалить пакет", "Посмотреть список изменений и подтвердить в терминале", (APT, "remove"), "package", True),
        Action("Установленные пакеты", "Названия и версии всех пакетов pacman", (APT, "list", "--installed"), terminal=True),
        Action("Проверить обновления", "Показать доступные обновления", (APT, "update"), terminal=True, needs=("checkupdates",)),
        Action("Обновить систему", "Проверить и подтвердить обновления в терминале", (APT, "upgrade"), terminal=True),
    ),
    "Пакеты Debian": (
        Action("Установить файл DEB", "Преобразовать через debtap и проверить пакет перед установкой", ("winter-deb",), "deb", True, needs=("/usr/local/bin/debtap", "bwrap", "pacman")),
    ),
    "Nix · nixpkgs": (
        Action("Найти в nixpkgs", "Поиск в каталоге Nix", ("nix", "search", "nixpkgs"), "query", True),
        Action("Запустить из nixpkgs", "Открыть программу по имени пакета", ("nix", "run"), "nix", True),
        Action("Добавить в профиль Nix", "Установить пакет в личный профиль", ("nix", "profile", "add"), "nix", True),
        Action("Мой профиль Nix", "Показать пакеты личного профиля", ("nix", "profile", "list"), terminal=True),
    ),
}


def command_for(action, value=None):
    cmd = list(action.command)
    if not action.argument:
        return cmd
    if value is None:
        raise ValueError("Нужно выбрать файл или ввести значение.")
    if action.argument in ("apk", "exe", "deb", "game"):
        file = Path(value).absolute()
        if not file.is_file():
            raise ValueError("Файл не найден.")
        if action.argument != "game" and file.suffix.lower() != "." + action.argument:
            raise ValueError(f"Выбери файл .{action.argument}.")
        if action.argument == "game" and file.suffix.lower() != ".exe" and not shutil.which(str(file)):
            raise ValueError("У файла игры нет права на запуск.")
        cmd.append(str(file))
    else:
        text = str(value).strip()
        if not text or text.startswith("-"):
            raise ValueError("Введи название или часть названия пакета.")
        if action.argument == "nix":
            if not re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9_.+\-]*", text):
                raise ValueError("Введи имя пакета из nixpkgs, например ripgrep.")
            text = "nixpkgs#" + text
        elif action.argument == "package" and not re.fullmatch(
                r"[a-zA-Z0-9@_+][a-zA-Z0-9@._+:-]*(/[a-zA-Z0-9@_+][a-zA-Z0-9@._+:-]*)?", text):
            raise ValueError("Введи имя одного пакета Arch, например vlc.")
        cmd.append(text)
    return cmd


def terminal_command(command):
    # For terminals without a hold option, run our own argv-based terminal wrapper.
    for app, switches in (("kitty", ["--hold"]), ("konsole", ["--hold", "-e"]),
                          ("xfce4-terminal", ["--hold", "--execute"]), ("xterm", ["-hold", "-e"])):
        if shutil.which(app):
            return [app, *switches, *command]
    for app, switches in (("gnome-terminal", ["--"]), ("kgx", ["--"]),
                          ("x-terminal-emulator", ["-e"])):
        if shutil.which(app):
            return [app, *switches, "winterctrl", "--terminal-run", *command]
    raise ValueError("Для этого действия нужен терминал. Установи Kitty, Konsole или GNOME Terminal.")
