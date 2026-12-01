# WinterInstaller

Android 9 и новее. APK содержит каталог Android-приложений, IPA AeroKit и 19 модов для Geometry Dash. Вкладка «Моды Geode» работает офлайн. Нажмите на название, выберите «Сохранить из комплекта» и папку. Через «Скачать список» можно сохранить все результаты текущего поиска. APK устанавливается системным установщиком Android после сохранения.

В настройках доступны выбор светлой или тёмной темы и стиля Material You, Liquid Glass или Fluent, проверка релизов GitHub и импорт личного APK с телефона. Для закрытых репозиториев приложение принимает fine-grained токен с разрешением Contents: Read-only на нужные репозитории. Токен хранится только до завершения процесса, заголовок Authorization передаётся только api.github.com. Релиз можно открыть и в браузере.

## Сборка

Нужны JDK 17, Android SDK 35 и Gradle Wrapper из этой папки. Каталог хранится в app/src/main/assets/catalog.json. Из корня репозитория подготовьте файлы и соберите приложение.

```sh
mkdir -p /tmp/winter-mods
gh release download v3.11.0 -R ermolajkinv-creator/venadix-geode-mods -p '*.geode' -D /tmp/winter-mods
python winter-installer/tools/seed.py /tmp/winter-mods /tmp/winter-base.zip
cd winter-installer
./gradlew :app:assembleDebug
python tools/verify.py app/build/outputs/apk/debug/app-debug.apk
```

Команда `python tools/seed.py` из папки проекта обновляет снимок каталога через GitHub CLI. Для подготовки офлайн-комплекта потребуются файлы релиза Geode, записанного в этом снимке. Рабочий процесс winterinstaller.yml проверяет подпись APK, все вложенные моды и экспорт через системный диалог на Android 15.
