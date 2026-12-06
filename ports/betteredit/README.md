# BetterEdit для Android 64

Неофициальный порт BetterEdit 6.10.0-beta.8 и GMD API 1.5.1 от HJfod. Целевая версия игры — Geometry Dash 2.2091 с Geode 6.0.0. Вкладки редактора используют EditorTab API 3. На экране с новой крестовиной дополнительные шаги перемещения находятся в отдельной вкладке режима Edit. Экспорт и восстановление резервных копий используют GMD API.

Для установки импортируй **hjfod.gmd-api.geode** и **hjfod.betteredit.geode** в Geode и перезапусти игру. Остальные зависимости — Node IDs 1.24.0-beta.1, EditorTab API 3.0.0-beta.5 и Level ID API 2.1.0. Установщик Winter распространяется отдельно. [Исходный BetterEdit](https://github.com/HJfod/BetterEdit) · [Исходный GMD API](https://github.com/HJfod/GMD-API)

## Исправление панелей и паузы

При масштабе 100% версия beta.8 сохраняет положение панелей из Node IDs для GD 2.2091. При меньшем масштабе панели сохраняют свои точки привязки. Кнопки Reset Scroll и About используют доступное меню паузы. Эти изменения исправляют обращение к отсутствующим узлам старого интерфейса.

[Скачать полную сборку](packages/hjfod.betteredit.geode)

## Android с Tinker

Профиль **Winter BetterEdit for Tinker** объединяет классический интерфейс, окно **Пауза → Controls** и ручные резервные копии BetterEdit. Tinker обслуживает вкладки, масштаб интерфейса и буфер обмена. Профиль читает существующий каталог ручных копий BetterEdit. В меню локального уровня кнопка Backups позволяет создать или восстановить копию. Автосохранение и просмотр резервной копии в отдельном редакторе доступны в полном форке.

Для перехода отключи полный **BetterEdit** и отдельный **Winter Classic Editor**, если они установлены. Оставь Tinker включённым. Установи **Winter BetterEdit for Tinker**, **GMD API** и **Level ID API**. В Android-комплекте лежат все три файла. Если зависимости уже стоят и совместимы, достаточно заменить файл профиля. Установленные моды и резервные копии можно сохранить при замене. Совместимость манифестов проверена с Tinker 1.2.0-beta.14. [Исходники Tinker](https://github.com/Alphalaneous/Tinker)

[Скачать профиль для Tinker](packages/venadix.betteredit-tinker.geode) · [Скачать GMD API](packages/hjfod.gmd-api.geode)

Отдельный **Winter Classic Editor** для Windows x64, Android arm64 и armv7 включает интерфейс и быстрый доступ к кнопкам редактора. Исходники находятся в соседнем каталоге classic-editor.

## Сборка

В архиве с исходниками каталог `sources/` содержит применённые изменения, wolfSSL 5.8.0 и интерфейсы зависимостей Android. При сборке из репозитория сначала запусти `python3 prepare.py`. Скрипт загружает зафиксированные версии и проверяет SHA-256 пакетов с интерфейсами.

Для сборки использованы Android NDK r29, CMake, Ninja, Geode CLI 4.0.2, Geode SDK v6.0.0 и bindings для GD 2.2091, коммит `d14587bf6c08b9114b5605ec6a3c42cc16b02de6`. Переменные `GEODE_SDK`, `GEODE_BINDINGS_REPO_PATH` и `ANDROID_NDK_HOME` указывают на соответствующие каталоги. Geode CLI должен быть в PATH.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_PLATFORM=android-23 -DANDROID_ABI=arm64-v8a -DANDROID_STL=c++_shared
cmake --build build --target GMDPortPackage BEPortPackage BETinkerPackage
```

Все три файла `.geode` появятся в `build/`. Лицензия BetterEdit находится в `sources/betteredit/LICENSE`, условия wolfSSL — в `sources/wolfssl/LICENSING` и `COPYING`.
