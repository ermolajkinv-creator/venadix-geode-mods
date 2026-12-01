# WinterT 3.0.0

В настройках откройте «Инструменты WinterT». Сохраните ссылку на ролик, дайте ей название и добавьте заметку. Коллекцию можно искать по названию, заметке и ссылке, отмечать звёздочкой и открывать в TikTok. Шаблоны текста редактируются, копируются и отправляются через системное меню Android.

Очиститель убирает метки пересылки из ссылок TikTok и сохраняет адрес ролика. Таймер принимает от 1 до 240 минут и напоминает о перерыве, когда приложение на экране. Коллекцию и шаблоны можно экспортировать в JSON и объединять с резервной копией. Всё это работает локально без входа.

Названия в настройках, быстрых действиях, подсказках и диагностике обновлены для WinterT. Кнопка обновлений открывает выпуски WinterT на GitHub. Экран автора MargyT, исходный проект и ссылки поддержки сохранены. WinterT — независимая сборка WinterSnowGMD на основе MargyT 2.4.1 (TikTok 47.9.3). ID приложения — com.wintersnowgd.wintert. Подписанный APK устанавливается поверх WinterT 2.1.2.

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
