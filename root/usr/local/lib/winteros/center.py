#!/usr/bin/python3
import configparser
from itertools import product
import os
from pathlib import Path
import shutil
import subprocess
import threading
import gi
gi.require_version("Gtk","3.0")
from gi.repository import GLib, Gtk
from control_actions import APPLICATIONS, PACKAGES, Action, command_for, terminal_command
from convert import FORMATS, convert
from maintenance import CHECKS, atomic_write, backup, config_dir, digest, restore

DESCRIPTIONS = {
    "river":"River Classic · Тайлинг на Wayland. Super+Shift+Enter открывает терминал.",
    "mango":"MangoWC · Динамический тайлинг и анимации. Alt+Enter открывает терминал, Alt+Space — приложения.",
    "herbstluftwm":"Ручная раскладка окон в рамках на X11.",
    "spectrwm":"Тайлинг на X11 с простым текстовым конфигом.",
    "wmaker":"Window Maker · Классический рабочий стол с доком в стиле NeXTSTEP.",
    "trinity":"Trinity · Классическое меню, панель и файловый менеджер Konqueror.",
    "winter-dwm":"dwm · Минимальный тайлинг на X11. Alt+Shift+Enter открывает терминал, Alt+P — приложения.",
    "winter-miracle":"Miracle-WM · Тайлинг с раскладками и анимациями на базе Mir.",
    "winter-deepin":"Deepin · Рабочий стол с доком и центром управления. Перед первым входом скачай окружение.",
    "winter-ukui":"UKUI · Панель и меню Ubuntu Kylin. Перед первым входом скачай окружение.",
    "bspwm":"Тайлинг с делением экрана на две области. Горячими клавишами управляет sxhkd."
}

def sessions():
    found=[]
    for folder, protocol in [("/usr/share/xsessions","X11"),("/usr/share/wayland-sessions","Wayland")]:
        for file in sorted(Path(folder).glob("*.desktop")):
            cfg=configparser.ConfigParser(interpolation=None,strict=False)
            try:
                cfg.read(file,encoding="utf-8")
                d=cfg["Desktop Entry"]
                if not d.get("Exec") or d.getboolean("Hidden",False): continue
                binary=d.get("TryExec")
                if binary and not shutil.which(binary): continue
                name=d.get("Name[ru]",d.get("Name",file.stem))
                desc=DESCRIPTIONS.get(file.stem) or DESCRIPTIONS.get(file.stem.removeprefix('winter-')) or d.get("Comment[ru]",d.get("Comment",""))
                found.append((str(file),name,protocol,desc))
            except (OSError,ValueError,KeyError,configparser.Error):
                continue
    return sorted(found,key=lambda row:(row[1].casefold(),row[2]))

def button(label,fn):
    item=Gtk.Button.new_with_label(label)
    item.connect("clicked",lambda _:fn())
    return item

def scroll(widget):
    panel=Gtk.ScrolledWindow()
    panel.add(widget)
    return panel

def column():
    box=Gtk.Box(orientation=Gtk.Orientation.VERTICAL,spacing=10)
    box.set_border_width(12)
    return box

class Center(Gtk.Window):
    def __init__(self):
        super().__init__(title="WinterCtrl")
        self.set_default_size(780,590)
        self.set_icon_name("winteros")
        self.busy=False
        tabs=Gtk.Notebook()
        self.add(tabs)
        apps = dict(APPLICATIONS)
        live = Path("/run/archiso/bootmnt/winter").is_dir()
        if Path("/etc/winteros-release").is_file():
            branding = "/usr/local/lib/winteros/apply-branding"
            command = ("pkexec", branding, "--live") if live else ("pkexec", branding)
            apps["Система"] += (Action("Применить оформление WinterOS",
                                       "Обновить системное название и логотипы", command,
                                       terminal=True, needs=(branding,)),)
        if shutil.which("winter-setup") and live:
            apps["Система"] += (Action("Установить WinterOS", "Открыть установщик с этого носителя",
                                       ("winter-setup",), terminal=True),)
        tabs.append_page(self.action_page(apps), Gtk.Label(label="Приложения"))
        tabs.append_page(self.action_page(PACKAGES), Gtk.Label(label="Пакеты"))
        tools=column()
        tabs.append_page(tools,Gtk.Label(label="Инструменты"))
        self.menu=Gtk.ComboBoxText()
        for key,(label,_) in CHECKS.items(): self.menu.append(key,label)
        for key,label in [("hash","Проверить SHA-256 файла"),("backup","Сохранить настройки рабочих столов"),("restore","Восстановить настройки из копии")]:
            self.menu.append(key,label)
        for key,(title,_) in FORMATS.items(): self.menu.append(key,title)
        self.menu.set_active(0)
        row=Gtk.Box(spacing=8)
        row.pack_start(self.menu,True,True,0)
        self.run_button=button("Открыть",self.run_tool)
        row.add(self.run_button)
        tools.pack_start(row,False,False,0)
        report=Gtk.TextView(editable=False,monospace=True,wrap_mode=Gtk.WrapMode.WORD_CHAR)
        report.set_left_margin(8)
        self.output=report.get_buffer()
        tools.pack_start(scroll(report),True,True,0)
        self.savebtn=button("Сохранить результат…",self.save_report)
        tools.pack_end(self.savebtn,False,False,0)
        desktops=column()
        tabs.append_page(desktops,Gtk.Label(label="Рабочие столы"))
        self.search=Gtk.SearchEntry()
        self.search.set_placeholder_text("Найти рабочий стол")
        self.only=Gtk.CheckButton(label="Только избранные")
        filters=Gtk.Box(spacing=8)
        filters.pack_start(self.search,True,True,0)
        filters.add(self.only)
        desktops.pack_start(filters,False,False,0)
        self.model=Gtk.ListStore(str,str,str,str)
        view=Gtk.TreeView(model=self.model)
        for idx,title in [(1,"Рабочий стол"),(2,"Сеанс")]:
            view.append_column(Gtk.TreeViewColumn(title,Gtk.CellRendererText(),text=idx))
        self.sel=view.get_selection()
        self.sel.connect("changed",lambda *_:self.describe())
        desktops.pack_start(scroll(view),True,True,0)
        self.detail=Gtk.Label(xalign=0)
        self.detail.set_line_wrap(True)
        desktops.pack_start(self.detail,False,False,0)
        actions=Gtk.Box(spacing=8)
        self.star=button("В избранное",self.favorite)
        self.prep=button("Подготовить…",self.prepare)
        self.next=button("Выбрать для следующего входа",self.preselect)
        for item in (self.star,self.prep,self.next): actions.add(item)
        desktops.pack_start(actions,False,False,0)
        self.favfile=config_dir()/"winteros/favorites.txt"
        self.favs=set(self.favfile.read_text().splitlines()) if self.favfile.is_file() else set()
        self.rows=sessions()
        self.search.connect("search-changed",lambda *_:self.refresh())
        self.only.connect("toggled",lambda *_:self.refresh())
        self.refresh()
        # Collect disk usage only when the user views diagnostics; slow network
        # filesystems must not hold up the launcher.
        def show_initial_report(book, page, _index):
            if page == tools and not self.busy:
                book.disconnect(first_visit)
                self.job(CHECKS["space"][1])
        first_visit = tabs.connect("switch-page", show_initial_report)
        self.connect("destroy",lambda *_:Gtk.main_quit())

    def action_page(self, sections):
        page = column()
        search = Gtk.SearchEntry()
        search.set_placeholder_text("Найти действие")
        page.pack_start(search, False, False, 0)
        listing = Gtk.ListBox()
        listing.set_selection_mode(Gtk.SelectionMode.NONE)
        listing.set_activate_on_single_click(True)
        for group, actions in sections.items():
            for action in actions:
                row = Gtk.ListBoxRow()
                row.action = action
                row.group = group
                row.keywords = " ".join((group, action.title, action.detail, *action.command)).casefold()
                line = Gtk.Box(spacing=10)
                line.set_border_width(7)
                labels = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=2)
                labels.add(Gtk.Label(label=action.title, xalign=0))
                detail = Gtk.Label(label=action.detail, xalign=0)
                detail.set_line_wrap(True)
                detail.get_style_context().add_class("dim-label")
                labels.add(detail)
                line.pack_start(labels, True, True, 0)
                line.pack_end(Gtk.Image.new_from_icon_name("go-next-symbolic", Gtk.IconSize.MENU),
                              False, False, 4)
                row.add(line)
                listing.add(row)

        def header(row, previous):
            if previous is not None and row.group == previous.group:
                row.set_header(None)
                return
            label = Gtk.Label(label=row.group, xalign=0)
            label.get_style_context().add_class("dim-label")
            label.set_margin_start(7)
            label.set_margin_top(10)
            label.set_margin_bottom(3)
            row.set_header(label)
            label.show()

        empty = Gtk.Label(label="Ничего не найдено")
        empty.show()
        listing.set_placeholder(empty)
        listing.set_header_func(header)
        listing.set_filter_func(lambda row: search.get_text().strip().casefold() in row.keywords)
        search.connect("search-changed", lambda *_: listing.invalidate_filter())
        status = Gtk.Label(xalign=0)
        status.set_line_wrap(True)
        status.set_no_show_all(True)
        listing.connect("row-activated", lambda _, row: self.launch_action(row.action, status))
        page.pack_start(scroll(listing), True, True, 0)
        page.pack_end(status, False, False, 0)
        return page

    def action_value(self, action):
        kind = action.argument
        if not kind:
            return None
        if kind in ("apk", "exe", "deb", "game"):
            return self.choose(action.title, extension=None if kind == "game" else kind)
        dialog = Gtk.Dialog(title=action.title, transient_for=self, modal=True)
        dialog.add_buttons("Отмена", Gtk.ResponseType.CANCEL, "Продолжить", Gtk.ResponseType.OK)
        dialog.set_default_response(Gtk.ResponseType.OK)
        entry = Gtk.Entry()
        entry.set_width_chars(32)
        entry.set_activates_default(True)
        entry.set_placeholder_text({"nix": "Пакет nixpkgs, например ripgrep",
                                    "query": "Название или часть названия",
                                    "package": "Имя пакета, например vlc"}[kind])
        field = dialog.get_content_area()
        field.set_border_width(12)
        field.add(entry)
        dialog.show_all()
        result = entry.get_text().strip() if dialog.run() == Gtk.ResponseType.OK else None
        dialog.destroy()
        return result

    def launch_action(self, action, status):
        missing = [exe for exe in (action.command[0], *action.needs) if not shutil.which(exe)]
        if missing:
            self.notice("Для этого действия установи недостающие программы: " + ", ".join(missing))
            return
        value = self.action_value(action)
        if action.argument and value is None:
            return
        try:
            cmd = command_for(action, value)
            if action.terminal:
                cmd = terminal_command(cmd)
            process = subprocess.Popen(cmd)
        except (OSError, ValueError) as error:
            self.notice(f"Не удалось выполнить действие. {error}")
            return

        status.process = process
        status.set_text(f"Запущено: {action.title}")
        status.show()

        def finished():
            code = process.poll()
            if code is None:
                return GLib.SOURCE_CONTINUE
            if status.process is process:
                if code:
                    status.set_text(f"«{action.title}»: действие отменено или завершилось с ошибкой (код {code}).")
                else:
                    status.set_text(f"«{action.title}»: завершено.")
            return GLib.SOURCE_REMOVE

        GLib.timeout_add(400, finished)

    def row(self):
        model,it=self.sel.get_selected()
        return list(model[it]) if it is not None else None

    def refresh(self):
        prior=self.row()
        self.model.clear()
        q=self.search.get_text().casefold()
        for row in self.rows:
            if q in (row[1]+" "+row[2]+" "+row[3]).casefold() and (not self.only.get_active() or row[0] in self.favs):
                it=self.model.append(row)
                if prior and row[0]==prior[0]: self.sel.select_iter(it)
        if self.row() is None and len(self.model): self.sel.select_path(0)
        self.describe()

    def describe(self):
        r=self.row()
        self.star.set_sensitive(bool(r))
        self.next.set_sensitive(bool(r))
        self.prep.set_sensitive(bool(r and Path(r[0]).stem in ("winter-deepin","winter-ukui")))
        self.star.set_label("Убрать из избранного" if r and r[0] in self.favs else "В избранное")
        self.detail.set_text(r[3] if r else "Подходящих сеансов нет.")

    def favorite(self):
        path=self.row()[0]
        changed=self.favs ^ {path}
        try: atomic_write(self.favfile,("\n".join(sorted(changed))+"\n").encode())
        except OSError as err:
            self.notice(str(err))
            return
        self.favs=changed
        self.refresh()

    def notice(self, text, ask=False):
        d=Gtk.MessageDialog(transient_for=self,modal=True,
            message_type=Gtk.MessageType.QUESTION if ask else Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.YES_NO if ask else Gtk.ButtonsType.OK)
        d.set_property("text",text)
        result=d.run()
        d.destroy()
        return result==Gtk.ResponseType.YES

    def choose(self,title,save=None,multiple=False,extension=None):
        d=Gtk.FileChooserDialog(title=title,transient_for=self,
             action=Gtk.FileChooserAction.SAVE if save else Gtk.FileChooserAction.OPEN)
        d.add_buttons("Отмена",Gtk.ResponseType.CANCEL,"Сохранить" if save else "Открыть",Gtk.ResponseType.OK)
        if extension:
            file_filter = Gtk.FileFilter()
            file_filter.set_name(extension.upper())
            for letters in product(*((ch.lower(), ch.upper()) for ch in extension)):
                file_filter.add_pattern("*." + "".join(letters))
            d.add_filter(file_filter)
        if multiple: d.set_select_multiple(True)
        if save:
            d.set_do_overwrite_confirmation(True)
            d.set_current_name(save)
        ok=d.run()==Gtk.ResponseType.OK
        if multiple:
            files=[Path(s) for s in d.get_filenames()] if ok else []
            d.destroy()
            return files
        file=d.get_filename() if ok else None
        d.destroy()
        return Path(file) if file else None

    def job(self,fn,desktop=False):
        if self.busy:
            self.notice("Дождись завершения текущей задачи.")
            return
        self.busy=True
        self.run_button.set_sensitive(False)
        self.savebtn.set_sensitive(False)
        dest=self.detail.set_text if desktop else self.output.set_text
        dest("Выполняется…")
        def done(text):
            self.busy=False
            self.run_button.set_sensitive(True)
            self.savebtn.set_sensitive(True)
            dest(text)
            return False
        def run():
            try: result=fn()
            except Exception as e: result=f"Не удалось выполнить задачу.\n{e}"
            GLib.idle_add(done,result)
        threading.Thread(target=run).start()

    def prepare(self):
        name=Path(self.row()[0]).stem.removeprefix("winter-")
        if not self.notice(f"Скачать {name} в домашнюю папку? Нужны интернет и несколько гигабайт свободного места.",True): return
        def install():
            folder=Path(os.environ.get("XDG_STATE_HOME") or Path.home()/".local/state")/"winteros"
            folder.mkdir(parents=True,exist_ok=True)
            log=folder/f"setup-{name}.log"
            with log.open("w") as stream:
                result=subprocess.run(["/usr/local/bin/winter-box-session",name,"--prepare"],stdout=stream,stderr=subprocess.STDOUT)
            return f"{name} готов к выбору на экране входа." if not result.returncode else f"Не удалось подготовить {name}. Журнал: {log}"
        self.job(install,True)

    def preselect(self):
        path=self.row()[0]
        if Path(path).stem in ("winter-deepin","winter-ukui"):
            name=Path(path).stem.removeprefix("winter-")
            ready=Path(os.environ.get("XDG_DATA_HOME") or Path.home()/".local/share")/"winteros/desktops"/name/"ready"
            if not ready.is_file():
                self.notice("Сначала нажми «Подготовить».")
                return
        def change():
            subprocess.run(["pkexec","/usr/local/lib/winteros/preselect-session",path],check=True)
            return "Сеанс выбран для экрана входа SDDM. Выйди из текущего сеанса, когда будет удобно."
        self.job(change,True)

    def run_tool(self):
        key=self.menu.get_active_id()
        if key in CHECKS:
            self.job(CHECKS[key][1])
            return
        if key in FORMATS:
            if key=="pdf":
                files=self.choose("Выбери фотографии. Страницы будут расположены по имени файла.",multiple=True)
            else:
                file=self.choose("Выбери исходный файл")
                files=[file] if file else []
            if not files: return
            ext=FORMATS[key][1]
            name="Фотографии.pdf" if key=="pdf" else files[0].stem+"-копия"+ext
            dest=self.choose("Куда сохранить результат",name)
            if dest: self.job(lambda:convert(key,files,dest))
            return
        file=self.choose("Выбери файл", "winter-settings.zip" if key=="backup" else None)
        if not file: return
        if key=="hash":
            d=Gtk.Dialog(title="Сверить SHA-256",transient_for=self,modal=True)
            entry=Gtk.Entry()
            entry.set_placeholder_text("Ожидаемая сумма, если известна")
            entry.set_width_chars(55)
            d.get_content_area().add(entry)
            d.add_buttons("Отмена",Gtk.ResponseType.CANCEL,"Вычислить",Gtk.ResponseType.OK)
            d.show_all()
            ok=d.run()==Gtk.ResponseType.OK
            expected=entry.get_text().strip().lower()
            d.destroy()
            if not ok:return
            if expected and (len(expected)!=64 or set(expected)-set("0123456789abcdef")):
                self.notice("SHA-256 состоит из 64 шестнадцатеричных символов.")
                return
            def verify():
                value=digest(file)
                match=("Совпадает" if value==expected else "Суммы различаются") if expected else "SHA-256"
                return f"{match}\n{value}\n{file}"
            self.job(verify)
        elif key=="backup": self.job(lambda:backup(file))
        elif self.notice("Применить настройки из архива? Текущие версии заменяемых файлов сохранятся отдельной копией.",True):
            self.job(lambda:restore(file))

    def save_report(self):
        file=self.choose("Сохранить результат","winter-report.txt")
        if file:
            try: atomic_write(file,self.output.get_text(*self.output.get_bounds(),False).encode())
            except OSError as err: self.notice(str(err))

if __name__=="__main__":
    app=Center()
    app.show_all()
    Gtk.main()
