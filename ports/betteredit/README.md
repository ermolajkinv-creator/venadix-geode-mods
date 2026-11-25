# BetterEdit для Android 64

Неофициальный порт BetterEdit 6.10.0-beta.7 и GMD API 1.5.1 от HJfod. Целевая версия игры — Geometry Dash 2.2091 с Geode 6.0.0. Вкладки редактора используют EditorTab API 3. На экране с новой крестовиной дополнительные шаги перемещения находятся в отдельной вкладке режима Edit. Экспорт и восстановление резервных копий используют GMD API.

Для установки импортируй **hjfod.gmd-api.geode** и **hjfod.betteredit.geode** в Geode и перезапусти игру. Остальные зависимости — Node IDs 1.24.0-beta.1, EditorTab API 3.0.0-beta.5 и Level ID API 2.1.0. Установщик Winter распространяется отдельно. [Исходный BetterEdit](https://github.com/HJfod/BetterEdit) · [Исходный GMD API](https://github.com/HJfod/GMD-API)

## Сборка

В архиве с исходниками каталог `sources/` содержит применённые изменения, wolfSSL 5.8.0 и интерфейсы зависимостей Android. При сборке из репозитория сначала запусти `python3 prepare.py`. Скрипт загружает зафиксированные версии и проверяет SHA-256 пакетов с интерфейсами.

Для сборки использованы Android NDK r29, CMake, Ninja, Geode CLI 4.0.2, Geode SDK v6.0.0 и bindings для GD 2.2091, коммит `d14587bf6c08b9114b5605ec6a3c42cc16b02de6`. Переменные `GEODE_SDK`, `GEODE_BINDINGS_REPO_PATH` и `ANDROID_NDK_HOME` указывают на соответствующие каталоги. Geode CLI должен быть в PATH.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
  -DANDROID_PLATFORM=android-23 -DANDROID_ABI=arm64-v8a -DANDROID_STL=c++_shared
cmake --build build --target GMDPortPackage BEPortPackage
```

Оба файла `.geode` появятся в `build/`. Лицензия BetterEdit находится в `sources/betteredit/LICENSE`, условия wolfSSL — в `sources/wolfssl/LICENSING` и `COPYING`.
