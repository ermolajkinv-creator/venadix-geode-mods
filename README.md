# Winter Mods

В WinterMod 3.18.1 доступен **Winter Mod Transfer**. Открой настройки мода на обоих устройствах. Через **Export ZIP** сохрани установленные пакеты, передай ZIP и открой **Import ZIP** на втором устройстве. После проверки совместимости нажми **Install** и перезапусти игру. [Скачать мод отдельно](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/v3.18.1/venadix.mod-transfer.geode)

В WinterMod 3.18.1 для GD 2.2091 и Geode 6 доступны 23 мода на Android и Windows. **V → My Mods → Update installed** обновляет установленные моды. После установки открой паузу редактора. **Arcs** строит дугу между двумя выбранными объектами, **Census** показывает статистику уровня или выделения. [Полный список изменений](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/tag/v3.18.1)

**Tab** открывает и закрывает панель WinterMod. Через **My Mods** установи **Winter Empty Level Cleaner** для просмотра пустых черновиков в **My Levels → Clean**.

**Linux x86-64 (Steam / Proton).** Для GD 2.2091 используй Geode 6.0.0 и тот же файл `venadix.installer.geode`. Если кнопка Geode уже видна в игре, закрой GD, открой в Steam **Geometry Dash → Управление → Просмотреть локальные файлы** и положи файл в подпапку игры `geode/mods/`, затем запусти GD. Для первой установки Geode укажи в свойствах игры параметр запуска `WINEDLLOVERRIDES="xinput1_4=n,b" %command%`. В комплекте есть Windows x64-библиотеки для всех 22 модов. Для Jukebox Helper в Steam открой **Jukebox → + → Video → Setup** и выполни скопированную команду в терминале Linux. Запуск игры под Proton отдельно не проверялся. [Установщик Geode 6.0.0 для Linux](https://github.com/geode-sdk/geode/releases/download/v6.0.0/geode-installer-v6.0.0-linux.sh)

Для iPhone есть отдельный пакет 2.9.1 под GD 2.2081 и Geode 5. [Скачать версию для iOS](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/v2.9.1/venadix.installer.geode)

Все 20 стилей Atlas теперь используют узоры первых семи стилей General. У Ice Cavern кристаллы идут вдоль склона, у Lava Delta видны раскалённые прожилки Magma Forge, а у Observatory огни соединяются в созвездия Star Map. В редакторе выдели исходные блоки, нажми название под **Decor**, выбери **Atlas → стиль** и нажми **Decor**. [Сравнить с General и предыдущим Atlas](auto-decorator/docs/atlas-before-after.png) · [Все 20 стилей](auto-decorator/docs/atlas.png)

В паузе редактора **Slots** сохраняет до трёх выделений до выхода из уровня. **Lights** расставляет огни между двумя выделенными объектами. Оба инструмента входят в каталог **V → My Mods**. Линейка **Ruler** теперь измеряет угол и кратчайший зазор между границами двух объектов. Кнопка **Copy** копирует замеры.

Во вкладке **Styles → Levels** доступны **Tabby** и **Black Blizzard**. Выдели блоки, выбери пресет и нажми **Decor**.

В редакторе открой **BPM Layout**, чтобы создать кубический уровень по темпу, или **Styles → Frutiger Aero**, чтобы применить один из десяти стеклянных стилей. В **Jukebox → Mix** выбор двух треков запускает подбор тональности и громкости.

WinterMod объединяет игровые инструменты и каталог из 23 модов для Geometry Dash 2.2091 и Geode 6.0.0. Установи `venadix.installer.geode` через Geode и перезапусти игру. Кнопка **V** открывает панель в меню, редакторе, уровне, паузе и на экране финиша. Её можно перетащить пальцем. В меню девять основных разделов, поиск и избранное. **Config → Language → Russian** включает русский интерфейс панели. Звезда рядом с функцией добавляет её в избранное. В **Speedhack** можно отдельно менять темп музыки, в **Labels** — собрать экранную статистику, а в **Config → Button** — настроить плавающую кнопку. **Training**, **Replays** и каталог **My Mods** открываются снизу. Доступные моды можно установить всем комплектом или по отдельности. [Скачать WinterMod и отдельные моды](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/latest)

**Material Winter 1.0.1** оформляет меню, выбор уровней, редактор, игровые кнопки и экран финиша в палитре Winter Glow с тёмно-синими панелями и ледяными голубыми акцентами. На финише появляется «Ты прошёл!», в практике — «Практика пройдена!». Импортируй ZIP в Texture Loader, активируй **Material Winter** и нажми **Apply**. Пак можно установить отдельно от WinterMod и Auto Decorator. [Скачать Material Winter](packages/Material-Winter.zip) · [Посмотреть оформление](winter-pack/material-preview.png)

**Winter Glow 1.1.0** добавляет голубое свечение в главное меню, выбор уровней, гараж, редактор, паузу и экран прохождения. Во время игры видны зимняя полоса прогресса, кнопки практики и сенсорные кнопки платформера. Для значков монет в интерфейсе есть отдельное оформление. Для первых иконок куба, корабля, шара, UFO, волны и свинга есть ледяные варианты. Фон и землю выбирает автор уровня. Импортируй ZIP в Texture Loader, выбери Winter Glow и нажми **Apply**. В редакторе Winter доступен в списке стилей Auto Decorator, в фоновых сценах и в Nine Circles. Зимняя палитра есть у монстров и в импорте изображений. Для самой панели выбери **Config → Theme → Winter**. [Скачать текстурпак](packages/Winter-Glow.zip)

Нажми название стиля под **Decor**, открой вкладку и коснись карточки. Доступен 61 стиль. Кнопка **Decor** оформляет выделение, а при пустом выделении открывает готовые формы. В **Night Desk** на чёрных панелях загораются разноцветные точки. **BG → Image...** позволяет выбрать свой PNG или JPEG для фона уровня. В каталоге каждый инструмент получил свою зимнюю иконку.

Открой галерею стилей → **Prompt**. Если блоки уже выделены, нажми **Decorate selection**. Можно также сохранить промпт через **Save for selection**, выделить блоки позже и нажать **Decor**. Например, «синий и мятный градиент, кристаллы, мягкое свечение». Можно задать два цвета словами или в формате `#RRGGBB`, направление, звёзды, сетку, плотность и пульсацию. Описание разбирается на устройстве. Готовый стиль **Polar Gradient** доступен во вкладке **Studio**.

В **Dash Orb** и **Lift** есть шкала **Seek** с предпросмотром по времени. В **Tools** можно вставить остановку, добавить обратный путь, выбрать заготовку или сохранить маршрут для другого объекта.

**Icon → YouTube Icon** собирает аватарку с твоим кубом, кораблём и ником. **Save PNG** сохраняет картинку, а **Insert in level** добавляет декор и триггер подсветки ободка.

Noclip в **V → Level** работает и при запуске плейтеста из редактора.

В редакторе кнопки декора и инструментов смещаются, если их место занимают игровые кнопки. Раскладка учитывает размер экрана и меняется при переключении режима редактора.

| Проект | Что делает |
| --- | --- |
| [WinterMod](venadix-installer/about.md) | Тренировка, повторы, поиск маршрута и каталог модов |
| [Winter GMD Export](winter-gmd-export/about.md) | Сохраняет созданный или скачанный уровень в файл .gmd |
| [Winter Auto Decorator](auto-decorator/README.md) | Оформляет выделенные блоки, слоупы, шипы, зубчатые гряды, пилы, орбы и порталы |
| [WinterDashOrb](winter-dash-orb/about.md) | При удержании дэш-орба ведёт игрока по маршруту Keyframe или Move |
| [Winter Arc Ribbons](winter-arc-ribbons/about.md) | Строит редактируемую дугу между двумя объектами |
| [Winter Level Census](winter-level-census/about.md) | Считает объекты, триггеры, слои и группы уровня или выделения |
| [WinterMovePlayer](winter-move-player/about.md) | Делает из выделенного объекта плавный подъёмник, который срабатывает от касания |
| [WinterRainbow](winter-rainbow/about.md) | Создаёт радужный или двухцветный градиент на выделенных объектах с помощью Area Tint |
| [WinterBeat](winter-beat/about.md) | Записывает ритм и добавляет Studio с анимацией по ключам, кистью, светом и волной вспышек |
| [WinterType](winter-type/about.md) | Вставляет надписи из Google Fonts с горизонтальным или вертикальным градиентом |
| [Winter Mashup Maker](mashup-maker/about.md) | Смешивает две песни со сдвигом и раздельной громкостью для Jukebox |
| [Winter Jukebox Helper](jukebox-helper/about.md) | Берёт звук из видео YouTube, Shorts и TikTok для Jukebox на Android и Linux (Steam / Proton) |
| [Winter Friend Icon](friend-icon/about.md) | Находит игрока по нику и вставляет его цветную иконку в уровень как декор |
| [Winter Nine Circles](nine-circles/about.md) | Заливка горок и фейковые пролёты в шести стилях с [постоянной обводкой](nine-circles/docs/outline.gif). [Classic с пульсирующими шевронами и ромбами](nine-circles/docs/preview.gif) · [Modern с двойными световыми полосами вдоль скатов](nine-circles/docs/modern.gif) · [Modern с созвездиями Star Map, контактами или кристаллами](nine-circles/docs/styles.gif) |
| [Winter Background Maker](background-maker/about.md) | Создаёт семь фонов размером 18 × 11,5 блоков с автоматическим подбором двух цветов земли. Центр фона при движении на два блока опережает куб по горизонтали, нижний край общего фона стоит на линии земли. Для каждой доступен эффект Nine Circles. [Примеры фонов](background-maker/docs/presets.png) |
| [Winter Clubstep Monster Maker](clubstep-monster-maker/about.md) | Создаёт монстров из галереи и генерирует новые варианты. Для оформления использует Auto Decorator |
| [Winter Collab Rooms](collab-rooms/about.md) | Объединяет до восьми авторов уровня по одному коду комнаты |
| [Winter Image Importer](image-importer/about.md) | Превращает PNG, JPEG и кадры MP4 в объекты уровня. Для видео создаёт Toggle и Spawn |
| [Winter Toolkit](venadix-toolkit/about.md) | Показывает движение от Move-триггеров на сетке и добавляет инструменты редактирования и заготовки структур |
| [Winter Selection Slots](winter-selection-slots/about.md) | Хранит три выделения в редакторе |
| [Winter Guide Lights](winter-guide-lights/about.md) | Расставляет цветные огни между двумя объектами |
| [Winter Ruler](venadix-ruler/about.md) | Измеряет расстояния в редакторе |

## Разработка

У каждого мода свои `mod.json` и `CMakeLists.txt`. Библиотека `structure-library` используется декоратором и тулкитом. Клонируй репозиторий целиком, чтобы сохранить относительные пути. [Настройка Geode SDK и сборка](auto-decorator/README.md#сборка)

Для сборки Collab Rooms укажи библиотеки OpenSSL Crypto и zlib для целевой платформы. Для Mashup Maker нужна zlib. В установочных пакетах они уже подключены.

При отправке изменений в `main` GitHub Actions проверяет пакеты каталога и запускает тесты генератора монстров, импорта изображений, эффекта Nine Circles и генератора фонов. [Запуски проверок](https://github.com/ermolajkinv-creator/venadix-geode-mods/actions)

Чтобы подготовить релиз, обнови готовый установщик в `packages/` и пакеты каталога в `venadix-installer/packages/`. Во вкладке **Actions** запусти **Prepare private Geode release** на ветке `main`. После проверки пакетов в **Releases** появится черновик с установщиком и отдельными модами.
