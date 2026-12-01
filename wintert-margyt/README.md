# WinterT 2.1.2

На экране входа появилась кнопка «Закрыть». При первом запуске кнопка ведёт в настройки WinterT. Там можно открыть tiktok.com в браузере, вернуться ко входу или свернуть приложение. В обычной форме, открытой из другого раздела, кнопка отменяет вход. Если TikTok сразу снова вызовет форму, откроются настройки WinterT.

Профили «Дома» и «В дороге» сохраняют страну, включение региона и режим производительности. Оба профиля настраиваются в меню WinterT. Исправлено открытие списков плагинов после закрытия экрана и обработка старых настроек, если плагин поменял тип поля.

Форк публичной MargyT 2.4.1 (TikTok 47.9.3). В настройках WinterT доступны зимняя палитра, избранный регион и пауза DEX-плагинов после перезапуска. Регион применяется через собственный механизм MargyT. Раздел автора и поддержки MargyT сохранён.

Приложение использует Android ID com.wintersnowgd.wintert. Предыдущий WinterT с тем же ID можно обновить. Перенос настроек модов между разными базами не реализован.

## Сборка

Нужны JDK 17 или 21, Python 3.11+, Pillow, patch, Android SDK Platform 35 и Build Tools 35.0.0. Укажите ANDROID_HOME и добавьте JDK в PATH. Команды запускаются из этого каталога.

```sh
base=https://git.narez.xyz/narezany/MargyT
curl -fL "$base/archive/v2.4.1.tar.gz" -o upstream.tgz
echo 'c897768e3c5587c07e6ec7b9aff37db682abcfb34971fbec019f51aa7f34c790  upstream.tgz' | sha256sum -c
mkdir upstream deps
tar -xzf upstream.tgz -C upstream --strip-components=1
curl -fL "$base/releases/download/v2.4.1/margyt.apk" -o upstream.apk
maven=https://repo.maven.apache.org/maven2
curl -fL "$maven/org/smali/dexlib2/2.5.2/dexlib2-2.5.2.jar" -o deps/dexlib.jar
curl -fL "$maven/com/google/guava/guava/27.1-android/guava-27.1-android.jar" -o deps/guava.jar
python build.py upstream.apk upstream deps WinterT-aligned.apk
"$ANDROID_HOME/build-tools/35.0.0/apksigner" sign --ks your-release.jks --out WinterT.apk WinterT-aligned.apk
```

build.py проверяет SHA-256 базы и зависимостей. Он применяет edits к копии исходников, собирает изменённые классы MargyT, сохраняет остальные классы и подписывается вашим ключом отдельной командой. Релиз содержит полные исходники MargyT и изменения WinterT. К исходникам MargyT применяются LICENSE и ADDITIONAL-TERMS.md.
