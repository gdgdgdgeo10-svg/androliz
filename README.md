# Androliz • Orbit

Нативное приложение на C++17 и Qt 6 для Arch Linux и Windows x64. Orbit запускает [Android Emulator](https://developer.android.com/studio/run/emulator-commandline) в отдельном окне. Движок, ADB и образ Android устанавливаются из Android SDK отдельно. Проект не распространяет пакеты Google.

## Скачать и запустить

В [GitHub Actions](https://github.com/gdgdgdgeo10-svg/androliz/actions) выберите успешную сборку Orbit и скачайте нужный архив из Artifacts, войдя в GitHub. Распакуйте ZIP.

* Arch Linux x86_64 — в папке с пакетом выполните `sudo pacman -U ./orbit-android-[0-9]*.pkg.tar.zst`. Откройте Orbit в меню или командой `orbit`.
* Windows x64 — запустите `orbit.exe` из распакованной папки. Оставьте DLL и подпапки рядом с программой. При необходимости установите [Microsoft Visual C++ Redistributable x64](https://aka.ms/vs/17/release/vc_redist.x64.exe).

## Первый запуск

Если уже есть Android Studio, в Orbit укажите через «Выбрать» корень SDK с каталогами emulator и platform-tools. Созданные в Device Manager устройства появятся после обновления. Можно сразу переходить к шагу 4.

1. Включите виртуализацию CPU в UEFI. На Arch проверьте доступ на чтение и запись к /dev/kvm. На Windows включите компонент Windows Hypervisor Platform и перезагрузитесь. [Проверка ускорения](https://developer.android.com/studio/run/emulator-acceleration).
2. Для создания устройства из Orbit установите JDK 21 (Arch — `sudo pacman -S jdk21-openjdk`, Windows — JDK 21 с java в PATH), затем перезапустите Orbit. Скачайте [Command-line Tools](https://developer.android.com/studio#command-tools) для своей ОС. Распакуйте содержимое каталога cmdline-tools в подпапку cmdline-tools/latest внутри SDK. Сохраните bin, lib и остальные файлы вместе.

   Arch — `~/Android/Sdk/cmdline-tools/latest/bin/sdkmanager`  
   Windows — `%LOCALAPPDATA%\Android\Sdk\cmdline-tools\latest\bin\sdkmanager.bat`

3. Укажите папку Sdk и нажмите «Создать Android 15». Прочитайте запросы [sdkmanager](https://developer.android.com/tools/sdkmanager) в журнале. Отвечайте y или n только при запросе. Будут загружены emulator, platform-tools и образ Google APIs x86_64 API 35. Дождитесь создания Orbit_35. При ошибке можно создать AVD вручную через Device Manager Android Studio.
4. Нажмите «Ускорение CPU», выберите устройство, объём памяти и режим графики. Начните с auto. Нажмите «Запустить Android». При чёрном экране попробуйте software и холодный старт.
5. Дождитесь рабочего стола Android и нажмите «Обновить». Выберите нужный номер emulator-… для установки APK или остановки. Подключённые по USB телефоны в этот список не попадают. Закрытие Orbit оставляет Android запущенным.

## Сборка из исходников

Arch — установите base-devel и qt6-base, затем из корня репозитория запустите `makepkg -si` обычным пользователем. Для сборки без установки достаточно `makepkg`.

Windows — установите Visual Studio 2022 с рабочей нагрузкой C++ и Qt 6.8.x MSVC 2022 x64. В x64 Native Tools Command Prompt с каталогом Qt bin в PATH выполните

```bat
mkdir build
cd build
qmake ..\Orbit.pro "CONFIG+=release"
nmake release
windeployqt --release --compiler-runtime release\orbit.exe
```

GitHub Actions собирает обе платформы при push, pull request и ручном запуске. Тест --smoke-test открывает и закрывает окно без загрузки Android. Для проверки гостевой ОС нужны SDK, образ и поддержка виртуализации. Лицензия MIT распространяется на код Orbit. Qt и Android SDK имеют собственные условия использования.
