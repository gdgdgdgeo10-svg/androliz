#!/bin/bash
# Single-user Ubuntu 24.04 x86_64 VM. Run as the non-root owner of this fresh profile.
set -euo pipefail
umask 077
[[ $(uname -m) == x86_64 && -c /dev/kvm && -w /dev/kvm && -r /dev/kvm ]] || {
  echo 'Нужен Linux x86_64 с доступом к /dev/kvm.' >&2; exit 1;
}
[[ $EUID -ne 0 ]] || { echo 'Запусти от обычного пользователя.' >&2; exit 1; }
[[ ${1:-} == --accept-android-sdk-license ]] || {
  echo 'Прочитай https://developer.android.com/studio/terms и после согласия добавь --accept-android-sdk-license.' >&2; exit 1;
}
dir="$HOME/.local/lib/androliz"
mkdir -p "$dir" "$HOME/.config/androliz"
cd "$dir"
url=https://github.com/gdgdgdgeo10-svg/androliz/releases/download/v0.8.1
bin=androliz-ubuntu-x86_64
for f in SHA256SUMS "$bin"; do
  curl -fsSL --retry 4 --proto '=https' "$url/$f" -o "$f"
done
awk -v file="$bin" '$2==file {print}' SHA256SUMS | sha256sum -c -
install -m 755 "$bin" androliz
if [[ ! -e "$HOME/.config/androliz/androliz.conf" ]]; then
  printf '[General]\ngpu=software\nram=2048\ncores=2\n' > "$HOME/.config/androliz/androliz.conf"
fi
if [[ ! -e access.key ]]; then openssl rand -hex 32 > access.key; fi
chmod 600 access.key
export QT_QPA_PLATFORM=offscreen
./androliz --install-sdk --accept-android-sdk-license
"$HOME/Android/Sdk/emulator/emulator" -accel-check
