[Скачать iWinter 0.10.6 для Android arm64](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/iwinter-v0.10.6/iWinter-0.10.6-arm64.apk) · [Инструкция](https://github.com/ermolajkinv-creator/venadix-geode-mods/blob/fc18c51fc0725cd0f2ed628ca44bddbb1af5b88b/IWINTER.md)

### Подготовка данных iOS 16.6.1

Обнови iWinter поверх 0.10.5. Если на шаге 4 написано «Прошивка загружена и проверена», открой тот же профиль iOS 16.6.1 и нажми **Подготовить**. Не удаляй загрузку.

При запуске `newfs_apfs` загрузчик 20G81 сообщал `dyld shared region dynamic config data was not set`. Для этого кэша iWinter теперь формирует область v0 с идентификаторами тома и файла. Для остальных профилей сохраняется v3.

### Проверка

Проверены выбор формата для заголовка кэша 20G81, оба формата данных, сборка APK и совместимость подписи. Прошли тесты iWinter и fwprep. Сами файлы прошивки в релиз не входят.

**Создание раздела Data и загрузка до домашнего экрана на Android arm64 ещё не подтверждены.** Если подготовка снова остановится, пришли весь текст следующей ошибки.

[Исходный код](https://github.com/ermolajkinv-creator/venadix-geode-mods/tree/fc18c51fc0725cd0f2ed628ca44bddbb1af5b88b) · [tiann/iDroid v0.10](https://github.com/tiann/iDroid/tree/v0.10) · GPL-3.0-or-later
