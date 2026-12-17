[Скачать iWinter 0.10.8 для Android arm64](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/iwinter-v0.10.8/iWinter-0.10.8-arm64.apk) · [Инструкция](https://github.com/ermolajkinv-creator/venadix-geode-mods/blob/6af961a7886b8c660142c30bc2e3b7e8b3e7a767/IWINTER.md)

### iOS 16.6.1 и Metal

Установи APK поверх 0.10.7 и открой уже установленную iOS 16.6.1. Скачивать прошивку заново не нужно. Если GPU был включён, оставь его включённым. Вернуться с CPU на GPU можно через **••• → Графика** с перезапуском iOS.

- Для 20G81 с GPU добавлен параметр QuartzCore `CA_DISABLE_INPLACE_SHADERS=1`. Он запрашивает другой путь отрисовки, чтобы избежать падения `backboardd` на `inplace_copy_lph` при отсутствии `FragmentShaderPixelInterlock`. Режим CPU и другие системы сохранили свои настройки.
- В **••• → Диагностика** появится подсказка, если до первого кадра повторится ошибка создания конвейера Metal. При этом iWinter не сбрасывает настройки и не перезапускает iOS самостоятельно.
- В **Настройки → Диагностика → Журналы как текст** строка `20G81 boot request` показывает параметры запуска. Если кадра нет, сохрани её и последние строки `ikernel.log` и `gpu-host.log` перед перезапуском. Удали личные сведения перед отправкой.

### Проверка

Прошли тесты формирования команды, распознавания повторных сбоев по фрагменту журнала, iWinter, fwprep, проверки передачи портов ARM64 под QEMU и подписи APK. Загрузка до домашнего экрана на физическом телефоне пока не подтверждена. Файлы прошивки в релиз не входят.

[Исходный код](https://github.com/ermolajkinv-creator/venadix-geode-mods/tree/6af961a7886b8c660142c30bc2e3b7e8b3e7a767) · [tiann/iDroid v0.10](https://github.com/tiann/iDroid/tree/v0.10) · GPL-3.0-or-later
