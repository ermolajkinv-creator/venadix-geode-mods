import plistlib
from pathlib import Path

DOMAIN = "dev.winter.home"
SETTINGS = [
    ("Рабочий стол", [
        ("enabled", "Оформление Winter", True),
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
    cells = [dict(cell="PSGroupCell",label="Winter Home"),
             dict(cell="PSButtonCell",label="Выбрать готовый образ",action="choosePreset"),
             dict(cell="PSButtonCell",label="Галерея обоев",action="wallpapers")]
    for section, rows in SETTINGS:
        cells.append(dict(cell="PSGroupCell",label=section))
        for key, label, default, *options in rows:
            cell = dict(key=key,label=label,defaults=DOMAIN,default=default,
                        get="readPreferenceValue:",set="setPreferenceValue:specifier:")
            if options:
                choices = options[0]
                percents = key.endswith("Opacity")
                numeric = isinstance(choices[0],int)
                cell.update(cell="PSLinkListCell",detail="PSListItemsController",
                            validValues=choices if numeric else list(range(len(choices))),
                            validTitles=[f"{v}%" if percents else str(v) for v in choices])
            else:
                cell["cell"] = "PSSwitchCell"
            cells.append(cell)
    plist(bundle/"Root.plist",dict(title="Winter Home",items=cells))
    plist(bundle/"Presets.plist",[dict(name=name,settings=DEFAULTS | changes) for name, changes in PRESETS])
