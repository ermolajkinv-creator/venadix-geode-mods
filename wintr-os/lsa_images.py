"""Wintr LSA image library, read-only inspection and disposable launches."""
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import tempfile
import threading
import gi

gi.require_version('Gtk','3.0')
gi.require_version('Gdk','3.0')
from gi.repository import Gtk, Gdk, Gio, GLib, Pango
import lsa_formats as formats
import lsa_vm as vm
import lsa_gsi as gsi

TYPES = dict(system='Система Android', vendor='Раздел vendor', filesystem='Файловая система',
             iso='Загрузочный ISO', disk='Диск IMG', qcow2='Диск QCOW2', boot='Ядро Android',
             super='Раздел super', unknown='Неизвестный формат')
DISKS = ('disk','iso','qcow2')
MIB = 1024**2
STYLE = b"""
#lsa-images, #lsa-images headerbar {background: #101b2c; color: #e7effc; border-color:#283c50;}
#lsa-images label {color:#ebf3ff;}
#lsa-images .heading {font-weight: bold; font-size: 19px;}
#lsa-images .h2 {font-weight: bold; font-size: 15px;}
#lsa-images .sub {font-size:13px; color:#b0c5d9;}
#lsa-images .mint {color:#82e8ce; font-weight:bold;}
#lsa-images .card {background: #182b40; border: 1px solid #2a435a; border-radius:14px; padding:16px;}
#lsa-images .intro {background:linear-gradient(115deg,#182e4a,#12505c);border-radius:14px;padding:17px;}
#lsa-images button {color:#ebf7ff; background:#213952; border:1px solid #34516b; box-shadow:none;
    text-shadow:none; border-radius:9px; padding:7px 12px;}
#lsa-images button:hover {background:#30516d;}
#lsa-images button.primary {font-weight:bold; color:#0e2c32; background:#82e8cd;
    border:none; padding:10px 20px;}
#lsa-images button.primary:hover {background:#b4ffea;}
#lsa-images button.primary label {color:#0e2c32;}
#lsa-images button:disabled label {color:#93a9bd;}
#lsa-images button.stop label {color:#ffb5a7;}
#lsa-images button.stop {color:#ffb5a7;}
#lsa-images button:disabled {background:#203547; color:#748b9b;}
#lsa-images .error {color:#ffbaaf;}
"""


def state_path():
    return Path(os.getenv('XDG_STATE_HOME') or Path.home()/'.local/state')/'wintr/lsa-recent.json'


def recent():
    path = state_path()
    if not path.exists():
        return []
    if path.is_symlink() or not path.is_file() or path.stat().st_size>65536:
        raise ValueError('Не удалось открыть список недавних файлов.')
    data = json.loads(path.read_text())
    if not isinstance(data,list) or not all(isinstance(s,str) and Path(s).is_absolute() and '\0' not in s for s in data):
        raise ValueError('Проверь список недавних файлов.')
    return data[:6]


def remember(source):
    path = state_path()
    items = [str(source),*(s for s in recent() if s!=str(source))]
    path.parent.mkdir(parents=True, mode=0o700, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        tmp = Path(file.name)
        try:
            file.write(json.dumps(items[:6], ensure_ascii=False).encode())
            file.close()
            tmp.replace(path)
        finally:
            tmp.unlink(missing_ok=True)


def pretty(size):
    return (f'{size/(1024*MIB):.2f} ГиБ' if size>=1024*MIB else f'{size/MIB:.1f} МиБ').replace('.',',')


@dataclass(frozen=True)
class Plan:
    mode: str
    description: str


def boot_disk(image):
    return (image is not None and image.kind in DISKS and
            not image.note.startswith('Android Emulator') and not gsi.sdk_disk(image))


def disk_cpu(image,choice='auto'):
    if choice not in ('auto','arm64','x86_64'):
        raise ValueError('Неизвестный тип процессора.')
    if choice=='auto':
        return 'arm64' if image.arch=='arm64' else 'x86_64'
    return choice


def plan(image,choice='auto'):
    if gsi.sdk_disk(image):
        return gsi.compatibility(image,Plan)
    if image.kind in DISKS:
        if not boot_disk(image):
            return Plan('','Это диск Android SDK. Открой установленный комплект кнопкой теста или выбери отдельный system.img.')
        if image.arch=='arm':
            return Plan('','Для диска ARM32 нет подходящего профиля.')
        if disk_cpu(image,choice)=='arm64':
            if not vm.arm_available():
                return Plan('','Нужны QEMU для AArch64, qemu-img и прошивка edk2-aarch64.')
            return Plan('disk','ARM64 · UEFI · Программная эмуляция. Нужен загрузчик BOOTAA64.EFI для QEMU virt. Без сети, записи временные.')
        if not Path(vm.QEMU).is_file():
            return Plan('', 'Для запуска дисков установи QEMU для x86 с графическим интерфейсом GTK.')
        hint = 'Архитектура не определена. Для ARM64 выбери процессор вручную. ' if choice=='auto' and image.arch=='unknown' else ''
        return Plan('disk',hint+'Загрузка x86 в отдельном окне без сети. Записи в гостевой системе удалятся после закрытия.')
    if image.kind=='system':
        return gsi.compatibility(image, Plan)
    return Plan('', {
        'boot':'В boot.img есть ядро и начальный диск. Для запуска Android нужен системный образ.',
        'vendor':'В vendor.img находятся компоненты устройства. Выбери совместимый system.img.',
        'super':'В super.img несколько разделов. Выбери распакованный system.img для проверки.',
        'filesystem':'Распознан отдельный раздел. Не удалось опознать в нём систему Android.',
    }.get(image.kind,'Нет признаков загрузочного диска или системы Android. Проверь тип и целостность файла.'))


def digest(source, stop, progress):
    h = hashlib.sha256()
    with formats.regular(source) as stream:
        size = os.fstat(stream.fileno()).st_size
        done, shown = 0, -1
        while block:=stream.read(2*MIB):
            if stop.is_set():
                raise formats.Cancelled('Отменено')
            h.update(block)
            done += len(block)
            percent = done*100//size
            if percent != shown:
                progress(f'SHA-256 исходного файла   ·   {percent} %')
                shown = percent
    return h.hexdigest()


def box(spacing=10, row=False):
    return Gtk.Box(spacing=spacing, orientation=Gtk.Orientation.HORIZONTAL if row else Gtk.Orientation.VERTICAL)


def styled(w, style):
    if style:
        w.get_style_context().add_class(style)
    return w


def label(text='', style='', wrap=False):
    w = styled(Gtk.Label(label=text, xalign=0),style)
    if wrap:
        w.set_line_wrap(True)
        w.set_line_wrap_mode(Pango.WrapMode.WORD_CHAR)
        w.set_max_width_chars(70)
    else:
        w.set_ellipsize(Pango.EllipsizeMode.MIDDLE)
    return w


def button(text, cb, style=''):
    w = styled(Gtk.Button.new_with_label(text),style)
    w.connect('clicked',lambda *_: cb())
    return w


def combo(options, pos):
    w = Gtk.ComboBoxText()
    for name in options:
        w.append_text(name)
    w.set_active(pos)
    return w


class Library(Gtk.Window):
    def __init__(self):
        super().__init__(title='LSA · Образы Android')
        self.set_name('lsa-images')
        self.set_icon_name('lsa')
        self.set_default_size(744,-1)
        self.set_position(Gtk.WindowPosition.CENTER)
        self.set_titlebar(Gtk.HeaderBar(title='LSA   /   Образы Android',show_close_button=True))
        self.temp = self.image = self.source = self.sig = self.task = None
        self.mode = ''
        self.closing = False
        self.stop = threading.Event()
        self.connect('delete-event',self.close_request)
        self.connect('destroy',self.closed)
        self.drag_dest_set(Gtk.DestDefaults.ALL, [], Gdk.DragAction.COPY)
        self.drag_dest_add_uri_targets()
        self.connect('drag-data-received',self.drop)
        body = box(14)
        body.set_border_width(20)
        self.add(body)
        header = styled(box(12,True),'intro')
        icon = Gtk.Image.new_from_icon_name('lsa',Gtk.IconSize.DIALOG)
        icon.set_pixel_size(50)
        header.add(icon)
        intro = box(5)
        intro.add(label('Запуск образов','heading'))
        intro.add(label('Перетащи файл сюда   ·   GSI, IMG, ISO и QCOW2','sub'))
        header.pack_start(intro,True,True,0)
        self.choose = button('Открыть файл',self.pick,'primary')
        self.choose.set_valign(Gtk.Align.CENTER)
        header.add(self.choose)
        body.add(header)
        actions = box(8,True)
        self.history = Gtk.MenuButton(label='Недавние')
        self.populate()
        actions.add(self.history)
        self.example = button('Тест x86_64',self.demo)
        self.example.set_tooltip_text('Открыть системный образ из установленного комплекта Android')
        actions.add(self.example)
        self.arm_demo = button('Тест ARM64',lambda:self.demo('arm64'))
        self.arm_demo.set_tooltip_text('Выбрать Android 13 ARM64 для программной эмуляции')
        actions.add(self.arm_demo)
        self.checksum = button('SHA-256',self.hash_source)
        self.checksum.set_tooltip_text('Рассчитать контрольную сумму выбранного файла')
        actions.pack_end(self.checksum,False,False,0)
        body.add(actions)
        details = styled(box(8),'card')
        self.title = label('Выбери образ локального диска','h2')
        self.info = label('ARM64 и x86_64   ·   Android sparse, ZIP, GZ, XZ, BZ2 и ZST','mint',True)
        self.about = label('LSA проверит структуру и архитектуру. Для GSI нужны совместимые компоненты Android.','sub',True)
        self.reason = label('Запуск выполняется вручную после проверки. Открывай образы из источников, которым доверяешь.','',True)
        self.hashline = label('','sub',True)
        self.hashline.set_selectable(True)
        for obj in (self.title,self.info,self.about,self.reason,self.hashline):
            details.add(obj)
        self.expected = Gtk.Entry(placeholder_text='Вставь SHA-256 или строку из файла контрольных сумм')
        self.expected.set_max_length(2048)
        self.expected.connect('changed',self.compare_hash)
        details.add(self.expected)
        body.add(details)
        self.options = box(8,True)
        self.memory = combo(['2 ГиБ','3 ГиБ','4 ГиБ','6 ГиБ','8 ГиБ'],1)
        self.cores = combo(['2','4','6','8'],0)
        self.firmware = combo(['UEFI','BIOS'],0)
        self.arch = combo(['Авто','x86_64','ARM64'],0)
        self.arch.connect('changed',self.choose_cpu)
        self.screen = combo(list(gsi.DISPLAYS),1)
        self.screen_label = label('Экран','sub')
        self.cpu_label = label('CPU','sub')
        self.fw_label = label('Загрузка','sub')
        for w in (label('Память','sub'),self.memory,label('Ядра','sub'),self.cores,
                  self.cpu_label,self.arch,self.fw_label,self.firmware,self.screen_label,self.screen):
            self.options.pack_start(w,False,False,0)
        self.engine = label('','mint')
        self.engine.set_ellipsize(Pango.EllipsizeMode.NONE)
        self.options.pack_end(self.engine,False,False,0)
        body.add(self.options)
        self.interpret = Gtk.CheckButton.new_with_label('Совместимость ART · временный adb root внутри отладочного Android 13')
        self.interpret.set_tooltip_text(
            'Включает медленный интерпретатор через временный adb root только внутри '
            'виртуального Android. Увеличивает время ожидания служб на период загрузки.')
        body.add(self.interpret)
        bottom = box(10,True)
        self.spinner = Gtk.Spinner()
        bottom.add(self.spinner)
        self.status = label('Готово к проверке','sub',True)
        bottom.pack_start(self.status,True,True,0)
        self.cancel = button('Отменить',self.cancel_job,'stop')
        bottom.add(self.cancel)
        self.play = button('Запустить',self.launch,'primary')
        bottom.add(self.play)
        body.add(bottom)
        self.show_all()
        self.controls()

    def populate(self,*_):
        menu = Gtk.Menu()
        try:
            paths = recent()
        except (OSError,ValueError,RecursionError):
            paths = []
        for value in paths:
            item = Gtk.MenuItem.new_with_label(formats.clean(Path(value).name)[:54])
            item.set_tooltip_text(value)
            item.connect('activate',lambda _,path=value:self.load(Path(path)))
            menu.append(item)
        clear = Gtk.MenuItem.new_with_label('Очистить список' if paths else 'Нет недавних образов')
        clear.set_sensitive(bool(paths))
        clear.connect('activate',self.clear_recent)
        menu.append(clear)
        menu.show_all()
        self.history.set_popup(menu)
        return False

    def clear_recent(self,*_):
        try:
            state_path().unlink(missing_ok=True)
            self.status.set_text('Список очищен. Файлы образов сохранены.')
        except OSError as exc:
            self.notice(str(exc),True)
        self.populate()

    def choice(self):
        return ('auto','x86_64','arm64')[self.arch.get_active()]

    def choose_cpu(self,*_):
        if self.task or not boot_disk(self.image):
            return
        task = plan(self.image,self.choice())
        self.mode = task.mode
        self.reason.set_text(task.description)
        self.firmware.set_active(int(self.image.fs=='mbr' and disk_cpu(self.image,self.choice())!='arm64'))
        self.notice('Готово к запуску' if self.mode else 'Запуск недоступен',not self.mode)
        self.controls()

    def controls(self):
        busy = bool(self.task)
        for w in (self.choose,self.history,self.example,self.arm_demo):
            w.set_sensitive(not busy)
        self.checksum.set_sensitive(not busy and self.image is not None)
        self.play.set_sensitive(not busy and bool(self.mode))
        disk = boot_disk(self.image)
        android = self.mode in ('gsi','avd')
        cpu = disk_cpu(self.image,self.choice()) if disk else (
            (gsi.sdk_disk(self.image) or self.image.arch) if android else '')
        self.options.set_sensitive(not busy and (disk or android))
        for w in (self.cpu_label,self.arch,self.fw_label,self.firmware):
            w.set_visible(not android)
        for w in (self.firmware,self.fw_label):
            w.set_sensitive(disk and cpu!='arm64')
        for w in (self.screen,self.screen_label):
            w.set_visible(android)
        kvm = os.access('/dev/kvm',os.R_OK|os.W_OK)
        pinned = android and cpu=='arm64'
        self.interpret.set_visible(pinned)
        self.interpret.set_sensitive(pinned and not busy)
        self.memory.set_sensitive(not pinned)
        self.memory.set_tooltip_text('Профиль Android ARM64 использует 2 ГиБ памяти.' if pinned else None)
        self.engine.set_text('TCG' if cpu=='arm64' else ('KVM' if kvm else 'TCG') if cpu else '')
        self.expected.set_visible(bool(self.hashline.get_text()))
        self.expected.set_sensitive(not busy)
        self.cancel.set_visible(busy)
        self.cancel.set_sensitive(busy and not self.stop.is_set())
        self.cancel.set_label('Остановить' if self.task=='run' else 'Отменить')
        self.hashline.set_visible(bool(self.hashline.get_text()))
        self.spinner.set_visible(busy)
        self.spinner.start() if busy else self.spinner.stop()

    def notice(self, value, error=False):
        ctx = self.status.get_style_context()
        (ctx.add_class if error else ctx.remove_class)('error')
        self.status.set_text(str(value)[:450])
        return False

    def clean(self):
        if self.temp:
            self.temp.cleanup()
            self.temp = None

    def closed(self,*_):
        self.stop.set()
        if not self.task:
            self.clean()
        Gtk.main_quit()

    def close_request(self,*_):
        if self.task:
            self.closing = True
            self.cancel_job()
            return True
        return False

    def cancel_job(self):
        self.stop.set()
        self.cancel.set_sensitive(False)
        self.notice('Завершение…')

    def do(self, key, work, done):
        if self.task:
            return
        self.task = key
        self.stop.clear()
        self.controls()

        def finish(result=None, error=None):
            self.task = None
            if self.closing:
                self.destroy()
                return False
            if error or self.stop.is_set():
                if key=='read':
                    self.clean()
                    self.title.set_text('Образ не подготовлен')
                self.notice('Остановлено' if self.stop.is_set() else str(error),not self.stop.is_set())
            else:
                try:
                    done(result)
                except Exception as exc:
                    self.notice(exc,True)
            self.controls()
            return False

        def worker():
            try:
                result = work(lambda msg: GLib.idle_add(self.notice,msg))
            except Exception as exc:
                GLib.idle_add(finish,None,exc)
            else:
                GLib.idle_add(finish,result)
        threading.Thread(target=worker,daemon=False).start()

    def pick(self):
        picker = Gtk.FileChooserDialog(title='Выбери образ Android или диск',transient_for=self,
                                       action=Gtk.FileChooserAction.OPEN)
        picker.add_buttons('Отмена',Gtk.ResponseType.CANCEL,'Открыть',Gtk.ResponseType.OK)
        for title,patterns in [('Образы и архивы',('img','gsi','simg','iso','raw','qcow2','xz','gz','zip','zst')),
                               ('Все файлы',('*',))]:
            flt = Gtk.FileFilter()
            flt.set_name(title)
            for ext in patterns:
                flt.add_pattern('*' if ext=='*' else '*.'+''.join(f'[{c}{c.upper()}]' for c in ext))
            picker.add_filter(flt)
        file = picker.get_filename() if picker.run()==Gtk.ResponseType.OK else None
        picker.destroy()
        if file:
            self.load(Path(file))

    def drop(self, _widget, context, _x, _y, data, _info, timestamp):
        uris = data.get_uris()
        path = Gio.File.new_for_uri(uris[0]).get_path() if uris and len(uris)==1 else None
        Gtk.drag_finish(context, bool(path and not self.task), False, timestamp)
        if path and not self.task:
            self.load(Path(path))
        elif not self.task:
            self.notice('Перетащи один локальный файл.',True)

    def demo(self,arch='x86_64'):
        path = gsi.example(arch)
        if path:
            self.load(path)
        else:
            self.notice(f'В системе нет готового образа Android {arch}.',True)

    def load(self, source):
        if self.task:
            return
        self.clean()
        source = source.absolute()
        self.source = source
        self.image = None
        self.arch.set_active(0)
        self.expected.set_text('')
        self.mode = ''
        self.title.set_text(formats.clean(source.name))
        self.title.set_tooltip_text(str(source))
        for w in (self.hashline,self.info,self.about,self.reason):
            w.set_text('')
        self.notice('Проверка образа…')
        def read(progress):
            cache = Path(os.getenv('XDG_CACHE_HOME') or Path.home()/'.cache')/'wintr/lsa'
            cache.mkdir(parents=True,mode=0o700,exist_ok=True)
            self.temp = tempfile.TemporaryDirectory(dir=cache)
            prepared = formats.prepare(source,Path(self.temp.name),self.stop,progress)
            return prepared,formats.stamp(prepared.path.lstat()),formats.stamp(source.lstat()),plan(prepared)
        def done(result):
            img,self.sig,self.original,task = result
            self.image = img
            self.mode = task.mode
            self.info.set_text('   ·   '.join(s for s in (TYPES.get(img.kind,img.kind),
                               img.arch if img.arch!='unknown' else '',img.fs,pretty(img.size)) if s))
            summary = img.label if task.mode in ('gsi','waydroid') else '  ·  '.join(s for s in (img.label,img.note) if s)
            self.about.set_text(summary)
            cpu = gsi.sdk_disk(img) or img.arch
            self.interpret.set_active(False)
            if boot_disk(img):
                self.firmware.set_active(int(img.fs=='mbr' and cpu!='arm64'))
            elif task.mode in ('gsi','avd'):
                self.memory.set_active(0 if cpu=='arm64' else 1)
                self.screen.set_active(0 if cpu=='arm64' else 1)
                self.cores.set_active(1 if cpu=='arm64' else 0)
            self.reason.set_text(task.description)
            self.notice('Проверка завершена' if self.mode else 'Запуск недоступен',not self.mode)
            self.play.set_label('Открыть Android' if self.mode=='waydroid' else 'Запустить')
            if self.mode:
                try:
                    remember(source)
                    self.populate()
                except (OSError,ValueError,RecursionError):
                    self.notice('Не удалось обновить список недавних образов.')
        self.do('read',read,done)

    def unchanged(self):
        if formats.stamp(self.source.lstat())!=self.original or formats.stamp(self.image.path.lstat())!=self.sig:
            raise ValueError('Файл изменился. Открой его заново.')

    def compare_hash(self,*_):
        if not self.hashline.get_text():
            return
        text = self.expected.get_text().strip()
        if not text:
            self.notice('Скопируй сумму или вставь ожидаемое значение для сверки.')
            return
        from wintr_verify import parse_hash
        try:
            self.unchanged()
            match = parse_hash(text)==self.hashline.get_text().split()[-1]
        except (ValueError,OSError) as exc:
            self.notice(str(exc),True)
        else:
            self.notice('Сумма совпадает' if match else 'Сумма не совпадает',not match)

    def hash_source(self):
        self.notice('Вычисление контрольной суммы…')
        def check(progress):
            self.unchanged()
            return digest(self.source,self.stop,progress)
        def done(value):
            self.hashline.set_text('SHA-256   '+value)
            self.compare_hash()
        self.do('hash',check,done)

    def launch(self):
        if not self.mode or self.task:
            return
        ram = [2048,3072,4096,6144,8192][self.memory.get_active()]
        cpus = [2,4,6,8][self.cores.get_active()]
        uefi = self.firmware.get_active()==0
        arch = disk_cpu(self.image,self.choice())
        display = self.screen.get_active_text()
        interpret = self.interpret.get_active()
        self.notice('Подготовка запуска…')
        def run(progress):
            self.unchanged()
            with tempfile.TemporaryDirectory(dir=self.temp.name) as tmp:
                folder = Path(tmp)
                if self.mode=='disk':
                    vm.run(self.image.path,self.image.kind,folder,self.stop,progress,
                           uefi=uefi,ram=ram,cpus=cpus,arch=arch)
                else:
                    gsi.run(self.image,self.mode,folder,self.stop,progress,ram=ram,cpus=cpus,
                            display=display,interpret=interpret)
        self.do('run',run,lambda _: self.notice('Запрос передан в Waydroid.' if self.mode=='waydroid'
                                               else 'Сеанс завершён. Временные записи удалены.'))


def main(args):
    if not Gtk.init_check()[0]:
        raise RuntimeError('Для запуска нужен графический сеанс.')
    style = Gtk.CssProvider()
    style.load_from_data(STYLE)
    Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), style, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
    win = Library()
    if len(args)>1:
        win.notice('Выбери один образ за раз.',True)
    elif args:
        win.load(Path(args[0]))
    Gtk.main()
    return 0
