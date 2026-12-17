[Скачать iWinter 0.10.11 для Android arm64](https://github.com/ermolajkinv-creator/venadix-geode-mods/releases/download/iwinter-v0.10.11/iWinter-0.10.11-arm64.apk) · [Инструкция](https://github.com/ermolajkinv-creator/venadix-geode-mods/blob/bc8161af75ef0b69bdfe5c5cd872ab9dd4cbd8c5/IWINTER.md)

### Сбой backboardd при запуске iOS 16.6.1

В 0.10.11 iWinter добавляет в реестр виртуального дисплея три недостающих параметра для CoreBrightness. Из-за пропущенного значения служба экрана завершалась с `signal 11` на `0x1870a7854` до первого кадра. Обновление использует уже сохранённые параметры панели.

1. Установи APK поверх 0.10.10 и снова открой профиль iOS 16.6.1. Стирать данные или скачивать IPSW заново не нужно.
2. Если выбран режим **Интерфейс на CPU, приложения на GPU**, оставь его для проверки.
3. Открой **••• → Диагностика**. Если первого кадра по-прежнему нет, сохрани строки `20G81`, `fwprep-registry.log` и `ikernel.log` из раздела **Настройки → Диагностика → Журналы как текст**.

Проверены подпись APK, обновление с 0.10.10 и подготовка нового реестра на дереве устройств 20G81. Запуск на физическом телефоне пока не проверен. Драйвер GPU в этой версии не менялся.

[Исходный код](https://github.com/ermolajkinv-creator/venadix-geode-mods/tree/bc8161af75ef0b69bdfe5c5cd872ab9dd4cbd8c5) · [tiann/iDroid v0.10](https://github.com/tiann/iDroid/tree/v0.10) · GPL-3.0-or-later
