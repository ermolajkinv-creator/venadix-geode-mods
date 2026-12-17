[Скачать iWinter 0.10.13 для Android arm64](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/iwinter-v0.10.13/iWinter-0.10.13-arm64.apk) · [Инструкция](https://github.com/ermolajkinv-creator/venadix-geode-mods/blob/277b8aad1d453e19d28e1474af0b92f56e34f932/IWINTER.md)

### Буферы изображения iOS 16.6.1

Установи APK поверх 0.10.12 и открой прежний профиль в режиме **Интерфейс на CPU, приложения на GPU**. Скачивать IPSW заново и очищать данные не нужно. Подпись совпадает с 0.10.12.

- Исправлен формат IOSurface при создании буфера и при его поиске по ID или порту. Старая версия могла передать iOS 16 размер памяти вместо ширины и ноль вместо высоты.
- Исправлены пределы размеров, описание плоскостей изображения и данные о цвете и прозрачности. Формат ответов для iOS 27 сохранён.
- В журнале появилась строка `20G81 display: backboardd surface=` для запроса буфера размером с экран. Получение изображения по-прежнему отмечается отдельно в `first_frame`.

Проверки ARM64 в QEMU прошли. В тесте через IOKit за пустым запросом на показ успешно прошёл кадр 1440 × 1600 с контрольными пикселями в двух углах. Запуск домашнего экрана на физическом Fold пока не подтверждён. Ошибки фоновых служб `identityservicesd` и `photoanalysisd` остаются, их связь с отсутствием первого кадра не установлена.

[Исходный код](https://github.com/ermolajkinv-creator/venadix-geode-mods/tree/277b8aad1d453e19d28e1474af0b92f56e34f932) · [tiann/iDroid v0.10](https://github.com/tiann/iDroid/tree/v0.10) · GPL-3.0-or-later
