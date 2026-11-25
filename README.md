# Winter Mods

Выпуск 3.1.0 для GD 2.2091 доступен на Android и Windows. Для iOS доступен предыдущий выпуск 2.9.1 под GD 2.2081 и Geode 5.

WinterMod объединяет игровые инструменты и каталог из 11 модов для Geometry Dash 2.2091 и Geode 6.0.0. Установи `venadix.installer.geode` через Geode и перезапусти игру. Кнопка **V** открывает панель в меню, редакторе, уровне, паузе и на экране финиша. Её можно перетащить пальцем. В меню девять основных разделов, поиск и избранное. **Config → Language → Russian** включает русский интерфейс панели. Звезда рядом с функцией добавляет её в избранное. В **Speedhack** можно отдельно менять темп музыки, в **Labels** — собрать экранную статистику, а в **Config → Button** — настроить плавающую кнопку. **Training**, **Replays** и каталог **My Mods** открываются снизу. Доступные моды можно установить всем комплектом или по отдельности. [Скачать WinterMod и отдельные моды](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/latest)

**Winter Glow 1.1.0** добавляет голубое свечение в главное меню, выбор уровней, гараж, редактор, паузу и экран прохождения. Во время игры видны зимняя полоса прогресса, кнопки практики и сенсорные кнопки платформера. Для значков монет в интерфейсе есть отдельное оформление. Для первых иконок куба, корабля, шара, UFO, волны и свинга есть ледяные варианты. Фон и землю выбирает автор уровня. Импортируй ZIP в Texture Loader, выбери Winter Glow и нажми **Apply**. В редакторе Winter доступен в каждой вкладке выбора стиля Auto Decorator, в фоновых сценах и в Nine Circles. Зимняя палитра есть у монстров и в импорте изображений. Для самой панели выбери **Config → Theme → Winter**. [Скачать текстурпак](packages/Winter-Glow.zip)

В редакторе кнопки декора и инструментов смещаются, если их место занимают игровые кнопки. Раскладка учитывает размер экрана и меняется при переключении режима редактора.

| Проект | Что делает |
| --- | --- |
| [WinterMod](venadix-installer/about.md) | Тренировка, повторы, поиск маршрута и каталог модов |
| [Winter Auto Decorator](auto-decorator/README.md) | Оформляет выделенные блоки, слоупы, шипы, зубчатые гряды, пилы, орбы и порталы |
| [Winter Mashup Maker](mashup-maker/about.md) | Смешивает две песни со сдвигом и раздельной громкостью для Jukebox |
| [Winter Jukebox Helper](jukebox-helper/about.md) | Берёт звук из видео YouTube, Shorts и TikTok для Jukebox на Android |
| [Winter Friend Icon](friend-icon/about.md) | Находит игрока по нику и вставляет его цветную иконку в уровень как декор |
| [Winter Nine Circles](nine-circles/about.md) | Заливка горок и фейковые пролёты в шести стилях с [постоянной обводкой](nine-circles/docs/outline.gif). [Classic с пульсирующими шевронами и ромбами](nine-circles/docs/preview.gif) · [Modern с двойными световыми полосами вдоль скатов](nine-circles/docs/modern.gif) · [Modern с созвездиями Star Map, контактами или кристаллами](nine-circles/docs/styles.gif) |
| [Winter Background Maker](background-maker/about.md) | Создаёт семь фонов размером 18 × 11,5 блоков с автоматическим подбором двух цветов земли. Центр фона при движении на два блока опережает куб по горизонтали, нижний край общего фона стоит на линии земли. Для каждой доступен эффект Nine Circles. [Примеры фонов](background-maker/docs/presets.png) |
| [Winter Clubstep Monster Maker](clubstep-monster-maker/about.md) | Создаёт монстров из галереи и генерирует новые варианты. Для оформления использует Auto Decorator |
| [Winter Collab Rooms](collab-rooms/about.md) | Объединяет до восьми авторов уровня по одному коду комнаты |
| [Winter Image Importer](image-importer/about.md) | Превращает PNG, JPEG и кадры MP4 в объекты уровня. Для видео создаёт Toggle и Spawn |
| [Winter Toolkit](venadix-toolkit/about.md) | Показывает движение от Move-триггеров на сетке и добавляет инструменты редактирования и заготовки структур |
| [Winter Ruler](venadix-ruler/about.md) | Измеряет расстояния в редакторе |

## Разработка

У каждого из двенадцати проектов с исходниками свои `mod.json` и `CMakeLists.txt`. Библиотека `structure-library` используется декоратором и тулкитом. Клонируй репозиторий целиком, чтобы сохранить относительные пути. [Настройка Geode SDK и сборка](auto-decorator/README.md#сборка)

Для сборки Collab Rooms укажи библиотеки OpenSSL Crypto и zlib для целевой платформы. Для Mashup Maker нужна zlib. В установочных пакетах они уже подключены.

При отправке изменений в `main` GitHub Actions проверяет пакеты каталога и запускает тесты генератора монстров, импорта изображений, эффекта Nine Circles и генератора фонов. [Запуски проверок](https://github.com/ermolajkinv-creator/venadix-geode-mods/actions)

Чтобы подготовить релиз, обнови готовый установщик в `packages/` и пакеты каталога в `venadix-installer/packages/`. Во вкладке **Actions** запусти **Prepare private Geode release** на ветке `main`. После проверки пакетов в **Releases** появится черновик с установщиком и отдельными модами.
