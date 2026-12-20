# androliz

androliz запускает Android 15 в отдельном окне через Android Emulator. Можно выбрать объём памяти и режим графики, запускать существующие виртуальные устройства и устанавливать APK. Интерфейс на русском языке.

## Установка на Arch Linux x86_64

Вставьте команду в терминал. Она скачает [последний релиз](https://github.com/gdgdgdgeo10-svg/androliz/releases/latest), проверит SHA-256 и передаст пакет в pacman. Для установки потребуются права администратора.

```bash
curl -fsSL https://raw.githubusercontent.com/gdgdgdgeo10-svg/androliz/main/install.sh | bash
```

Запустите **androliz** из меню или командой `androliz` от обычного пользователя. Для обновления повторите команду установки. Для аппаратного ускорения нужен доступ к /dev/kvm.

## Windows 10/11 x64

[Скачайте ZIP](https://github.com/gdgdgdgeo10-svg/androliz/releases/latest/download/androliz-Windows-x64.zip), распакуйте всю папку и откройте **androliz.exe**. Используются системные curl.exe и tar.exe. Для ускорения включите компонент Windows Hypervisor Platform и перезагрузите компьютер.

## Первый запуск

1. Убедитесь, что в UEFI включена виртуализация и на диске есть 12 ГБ свободного места. Кнопка «Ускорение CPU» проверяет [аппаратное ускорение](https://developer.android.com/studio/run/emulator-acceleration) после установки.
2. Прочитайте [условия Android SDK](https://developer.android.com/studio/terms). После подтверждения androliz скачает ADB, Android Emulator и образ Android 15 Google APIs x86_64 с серверов Google (до 2,3 ГБ), проверит архивы и создаст androliz_35. Android Studio и Java не нужны. Пакеты Google в релиз не входят.
3. По умолчанию SDK находится в `~/Android/Sdk` на Arch или `%LOCALAPPDATA%\\Android\\Sdk` на Windows. Для выбора уже установленного SDK нажмите «Позже», затем «Выбрать». Если скачивание прервалось, нажмите «Установить Android 15» для продолжения.
4. Выберите androliz_35 и нажмите «Запустить Android». При проблемах с графикой попробуйте software и холодный старт. Первый запуск занимает больше времени. При выборе менее 2560 МБ включается режим экономии памяти без Vulkan и снимков состояния. На компьютере с 4 ГБ ОЗУ начните с 1280 МБ.
5. После загрузки нажмите «Обновить», выберите emulator-… в списке ADB для установки APK или остановки. Закрытие androliz оставляет Android запущенным.

Версии для обеих ОС проверяются в [GitHub Actions](https://github.com/gdgdgdgeo10-svg/androliz/actions). Готовые пакеты находятся в [Releases](https://github.com/gdgdgdgeo10-svg/androliz/releases). MIT распространяется на код androliz. Qt и Android SDK имеют собственные условия использования.
