import plistlib
from pathlib import Path

DOMAIN = "dev.winter.home"
SETTINGS = [
    ("Рабочий стол", [
        ("enabled", "Включить Winter Home", True),
        ("palette", "Палитра", 0, ["Лёд", "Северное сияние", "Аметист", "Полярная роза", "Графит", "Янтарь"]),
    ]),
    ("Док", [
        ("dockMode", "Заливка", 2, ["Системная", "Один цвет", "Градиент слева направо", "Градиент сверху вниз"]),
        ("dockOpacity", "Непрозрачность", 55, [15,30,40,55,70,85,100]),
        ("dockRadius", "Скругление", 24, [0,8,16,24,32,40]),
        ("dockInset", "Отступ", 0, [0,2,4,6,8,12]),
        ("dockBorder", "Рамка", 1, [0,1,2,3]),
    ]),
    ("Подписи иконок", [
        ("labelMode", "Подложка", 0, ["Системная", "Один цвет", "Горизонтальный градиент", "Вертикальный градиент"]),
        ("labelOpacity", "Непрозрачность", 35, [15,25,35,50,65,80,100]),
        ("labelRadius", "Скругление", 6, [0,3,6,9,12]),
        ("labelPadding", "Поле по бокам", 3, [0,1,2,3,4,6]),
    ]),
    ("Точки страниц", [
        ("dotTint", "Цветные индикаторы", False),
        ("dotOpacity", "Яркость неактивных точек", 65, [20,35,50,65,80,100]),
        ("dotCapsule", "Капсула под точками", False),
        ("dotWidth", "Ширина капсулы", 74, [44,60,74,96,120,140]),
        ("dotHeight", "Высота капсулы", 20, [12,16,20,24,30,36]),
    ]),
]
# The first 16 keys also exist in version 1.0; keep their defaults and preset scope.
LEGACY_KEYS = [row[0] for _, rows in SETTINGS for row in rows]
SETTINGS[2][1].append(("hideLabels","Скрыть подписи иконок",False))
SETTINGS[3][1].append(("dimPages","Приглушить точки страниц",False))
SETTINGS += [
    ("Бейджи приложений", [
        ("hideBadges","Скрыть бейджи постоянно",False),
        ("badgeOpacity","Непрозрачность бейджей",100,[25,50,75,100]),
        ("badgeBorder","Толщина контура",0,[0,1,2,3]),
    ]),
    ("Папки", [
        ("folderFill","Подложка открытой папки",0,["Системная","Один цвет","Горизонтальный градиент","Вертикальный градиент"]),
        ("folderOpacity","Непрозрачность подложки",30,[15,30,45,65,90]),
        ("folderBorder","Контур иконки папки",0,[0,1,2,3]),
        ("folderRadius","Скругление оформления",14,[6,10,14,20,28]),
        ("folderAlign","Выравнивание названия",0,["Системное","Слева","По центру","Справа"]),
        ("folderSelect","Выделять название при переименовании",False),
        ("folderSpell","Отключить автокоррекцию названия",False),
        ("folderDone","Клавиша «Готово» при вводе",False),
    ]),
    ("Быстрые действия", [
        ("dockGesture","Жест на доке",0,["Выключен","Коснуться двумя пальцами","Удерживать двумя пальцами"]),
        ("quickHaptic","Тактильный отклик",True),
        ("quickNoteItem","Показать быструю заметку",True),
        ("quickBadgeItem","Показать паузу бейджей",True),
        ("quietMinutes","Длительность паузы, мин",30,[5,15,30,60,120,180]),
        ("quickPaletteItem","Показать смену палитры",True),
        ("quickCalendar","Показать Календарь",True),
    ]),
    ("Экран блокировки", [
        ("lockLine","Строка между быстрыми кнопками",0,["Выключена","Второй часовой пояс","День недели и дата","Номер недели ISO","День года"]),
        ("lockZone","Часовой пояс",1,["UTC","Москва","Екатеринбург","Новосибирск","Владивосток","Лондон","Нью-Йорк","Лос-Анджелес","Токио","Дели","Аделаида","Катманду"]),
        ("lock24Hour","24-часовой формат второго времени",True),
        ("lockFont","Размер текста",14,[11,12,14,16,18,22]),
        ("lockAccent","Цвет текста из палитры",False),
        ("lockChip","Подложка текста",False),
        ("lockDateStyle","Формат даты",0,["Полная дата","Короткая дата","С днём недели и годом"]),
        ("lockCity","Название города перед временем",True),
        ("lockChipOpacity","Непрозрачность подложки",38,[15,25,38,55,75,90]),
        ("lockWeight","Начертание строки",1,["Обычное","Полужирное","Жирное"]),
    ]),
    ("Пункт управления", [
        ("moduleBorder","Толщина контура модулей",0,[0,1,2,3]),
        ("moduleRadius","Скругление контура",18,[8,12,18,24,32]),
        ("moduleOpacity","Непрозрачность контура",70,[30,50,70,100]),
    ]),
    ("Уведомления", [
        ("noticeEdge","Акцент на карточке",0,["Выключен","Слева","Справа","Снизу"]),
        ("noticeWidth","Толщина полоски",3,[1,2,3,4,6]),
        ("noticeInset","Отступ от краёв",12,[4,8,12,16,24]),
        ("noticeOpacity","Непрозрачность полоски",75,[25,50,75,100]),
    ]),
    ("Переключатель приложений", [
        ("switcherCover","Миниатюры карточек",0,["Системные","Размыть","Закрыть сплошным цветом"]),
        ("switcherCaption","Подпись на обложке",True),
        ("switcherSymbol","Значок на обложке",True),
        ("switcherAccent","Палитра Winter на обложке",False),
        ("switcherHeaderOpacity","Яркость заголовка карточки",100,[25,50,75,100]),
    ]),
]
PAGES=["General","Dock","Labels","Pages","Badges","Folders","Actions","Lock","Controls","Notices","Switcher"]
HELP={
    "Switcher":"Обложка отображается поверх миниатюр в переключателе приложений. Чтобы убрать детали полностью, выбери сплошной цвет.",
    "Actions":"Жест срабатывает на доке рабочего стола. Пауза скрывает бейджи на время, доставка уведомлений продолжается.",
    "Lock":"Строка появляется между кнопками фонарика и камеры на поддерживаемом экране блокировки.",
    "Folders":"Для настроек ввода открой папку и начни редактировать её название.",
    "Pages":"Чтобы увидеть точки, отключи показ кнопки «Поиск» на экране «Домой» в настройках iOS.",
}
DEFAULTS = {row[0]:row[2] for _, rows in SETTINGS for row in rows}
PRESETS = [
    ("Ледник", {}),
    ("Северное сияние", dict(palette=1,dockMode=3,dockOpacity=70,labelMode=2,dotTint=True,dotCapsule=True)),
    ("Аметист", dict(palette=2,dockRadius=32,dockBorder=2,labelMode=3,labelPadding=4,dotTint=True)),
    ("Полярная роза", dict(palette=3,dockMode=1,dockInset=4,labelMode=1,dotTint=True,dotCapsule=True)),
    ("Графит", dict(palette=4,dockMode=1,dockOpacity=30,dockBorder=0,dockRadius=8,labelMode=1,labelOpacity=25)),
    ("Янтарь", dict(palette=5,dockMode=3,dockBorder=2,labelMode=1,dotCapsule=True,dotWidth=96)),
]


def plist(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(plistlib.dumps(value, sort_keys=False))


def write_settings(bundle):
    root=[dict(cell="PSGroupCell",label="Winter Home"),
          dict(cell="PSButtonCell",label="Найти настройку",action="searchSettings"),
          dict(cell="PSButtonCell",label="Мои профили",action="manageProfiles"),
          dict(cell="PSButtonCell",label="Готовые образы оформления",action="choosePreset")]
    search=[]
    for page,(section,rows) in zip(PAGES,SETTINGS):
        cells=[]
        if page!="General":
            root.append(dict(cell="PSLinkCell",detail="WHSectionPrefs",label=section,winterPage=page))
        for key,label,default,*options in rows:
            cell=dict(key=key,id=key,label=label,defaults=DOMAIN,default=default,
                      get="readPreferenceValue:",set="setPreferenceValue:specifier:")
            if options:
                choices=options[0]
                numeric=isinstance(choices[0],int)
                cell.update(cell="PSLinkListCell",detail="PSListItemsController",
                            validValues=choices if numeric else list(range(len(choices))),
                            validTitles=[f"{v}%" if key.endswith("Opacity") else str(v) for v in choices])
            else: cell["cell"]="PSSwitchCell"
            cells.append(cell)
            search.append(dict(key=key,label=label,section=section,page=page,default=default))
        if page=="General":
            root.extend(cells)
            root.append(dict(cell="PSGroupCell",label="Разделы"))
        else:
            group=dict(cell="PSGroupCell")
            if page in HELP: group["footerText"]=HELP[page]
            plist(bundle/(page+".plist"),dict(title=section,items=[group]+cells))
    root.extend([dict(cell="PSGroupCell"),dict(cell="PSButtonCell",label="Галерея обоев",action="wallpapers")])
    plist(bundle/"Root.plist",dict(title="Winter Home",items=root))
    plist(bundle/"Search.plist",search)
    # Style presets must not reset the other sections or personal profiles.
    plist(bundle/"Presets.plist",[dict(name=name,settings={k:DEFAULTS[k] for k in LEGACY_KEYS} | changes) for name,changes in PRESETS])
