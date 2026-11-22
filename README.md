# Venadix Geode Mods

Моды для редактора Geometry Dash 2.2081. Чтобы установить их из игры, скачай `venadix.installer.geode`, установи его через Geode и перезапусти GD. В главном меню нажми **V**, выбери нужные моды и нажми **Restart GD**. В том же релизе каждый мод доступен отдельно. [Скачать установщик и моды](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/latest)

В редакторе кнопки декора и инструментов смещаются, если их место занимают игровые кнопки. Раскладка учитывает размер экрана и меняется при переключении режима редактора.

| Проект | Что делает |
| --- | --- |
| [Venadix Installer](venadix-installer/about.md) | Устанавливает и обновляет моды из встроенного офлайн-каталога |
| [Auto Decorator](auto-decorator/README.md) | Оформляет выделенные блоки, слоупы, шипы, зубчатые гряды, пилы, орбы и порталы |
| [Mashup Maker](mashup-maker/about.md) | Смешивает две песни со сдвигом и раздельной громкостью для Jukebox |
| [Jukebox Helper](jukebox-helper/about.md) | Берёт звук из видео YouTube, Shorts и TikTok для Jukebox на Android |
| [Friend Icon](friend-icon/about.md) | Находит игрока по нику и вставляет его цветную иконку в уровень как декор |
| [Venadix Nine Circles](nine-circles/about.md) | Заливка горок и фейковые пролёты в пяти стилях с [постоянной обводкой](nine-circles/docs/outline.gif). [Classic с пульсирующими шевронами и ромбами](nine-circles/docs/preview.gif) · [Modern с двойными световыми полосами вдоль скатов](nine-circles/docs/modern.gif) · [Modern с созвездиями Star Map, контактами или кристаллами](nine-circles/docs/styles.gif) |
| [Background Maker](background-maker/about.md) | Создаёт шесть фонов размером 18 × 11,5 блоков с автоматическим подбором двух цветов земли. Центр фона при движении на два блока опережает куб по горизонтали, нижний край общего фона стоит на линии земли. Для каждой доступен эффект Nine Circles. [Примеры фонов](background-maker/docs/presets.png) |
| [Clubstep Monster Maker](clubstep-monster-maker/about.md) | Создаёт монстров из галереи и генерирует новые варианты. Для оформления использует Auto Decorator |
| [Editor Collab Rooms](collab-rooms/about.md) | Синхронизирует редакторы двух игроков по коду комнаты |
| [Image Importer](image-importer/about.md) | Превращает PNG и JPEG в объекты уровня |
| [Venadix Toolkit](venadix-toolkit/about.md) | Добавляет инструменты редактирования и заготовки структур |
| [Venadix Ruler](venadix-ruler/about.md) | Измеряет расстояния в редакторе |
| Editor Collab (offline) | Файловый обмен. В каталоге есть готовый пакет для Windows и Android |

## Разработка

У каждого из девяти проектов с исходниками свои `mod.json` и `CMakeLists.txt`. Библиотека `structure-library` используется декоратором и тулкитом. Клонируй репозиторий целиком, чтобы сохранить относительные пути. [Настройка Geode SDK и сборка](auto-decorator/README.md#сборка)

При отправке изменений в `main` GitHub Actions проверяет пакеты каталога и запускает тесты генератора монстров, импорта изображений, эффекта Nine Circles и генератора фонов. [Запуски проверок](https://github.com/ermolajkinv-creator/venadix-geode-mods/actions)

Чтобы подготовить релиз, обнови готовый установщик в `packages/` и пакеты каталога в `venadix-installer/packages/`. Во вкладке **Actions** запусти **Prepare private Geode release** на ветке `main`. После проверки пакетов в **Releases** появится черновик с установщиком и отдельными модами.
