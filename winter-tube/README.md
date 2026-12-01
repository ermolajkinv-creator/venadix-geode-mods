# WinterTube 1.2.0

Android-клиент для просмотра YouTube. Главная, поиск, очередь, сохранённые ролики и действия с видео используют нативные элементы Android и Material. В нижней панели расположены Главная, Shorts, Подписки и Вы. Сохранённые ролики и очередь открываются из раздела «Вы». На широком экране навигация перемещается в боковую панель. Плеер, Shorts и подписки используют мобильный YouTube.

Нажмите «Скачать» под роликом или откройте меню карточки. «Скачать MP4» сохраняет видео со звуком, «Скачать аудио M4A» — только звук. В обоих случаях папку выбираете вы. Для M4A сначала используется отдельный поток AAC, а если доступен только совмещённый MP4, приложение извлекает звуковую дорожку без перекодирования. Скачивание продолжится при сворачивании приложения. Доступность файла зависит от того, какие открытые потоки предоставляет YouTube. Для раздельных MP4/M4A WinterTube объединяет дорожки на телефоне. Онлайн-трансляции в файл не записываются.

## Сборка

Нужны JDK 17+, Android SDK 35 и доступ к Google Maven, Maven Central и JitPack.

```sh
./gradlew :app:testDebugUnitTest :app:assembleRelease
```

Android ID gmd.wintersnow.tube. Для обновления установленного приложения требуется тот же ключ подписи.

## Исходники и авторы

WinterTube распространяется по GPL-3.0. Поиск и получение потоков реализованы с [NewPipeExtractor v0.27.1](https://github.com/TeamNewPipe/NewPipeExtractor/tree/v0.27.1), GPL-3.0-or-later. См. LICENSE.

В стартовой подборке использованы уменьшенные обложки открытых фильмов Blender Foundation, распространяемых по [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). [Big Buck Bunny](https://www.youtube.com/watch?v=YE7VzlLtp-4), [Sintel](https://www.youtube.com/watch?v=eRsGyueVLvQ), [Tears of Steel](https://www.youtube.com/watch?v=R6MlUcmOul8). Обложки преобразованы в WebP.
