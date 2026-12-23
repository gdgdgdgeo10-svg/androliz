#!/bin/bash
# Exercise CLI SDK resolution without downloading Android or requiring KVM.
set -euo pipefail

app="$(realpath "${1:?Usage: sdk-install.sh /path/to/androliz}")"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

fixture() {
  local sdk="$1"
  mkdir -p "$sdk/platform-tools" "$sdk/emulator" "$sdk/system-images/android-35/google_apis_playstore/x86_64"
  touch "$sdk/platform-tools/adb" "$sdk/system-images/android-35/google_apis_playstore/x86_64/system.img"
  cat > "$sdk/emulator/emulator" <<'STUB'
#!/bin/bash
set -euo pipefail
[[ $# == 1 && $1 == -accel-check ]]
printf '%s\n' "$0" >> "$ACCEL_LOG"
exit "${ACCEL_EXIT:-0}"
STUB
  chmod +x "$sdk/emulator/emulator"
}

prepare() {
  export HOME="$tmp/$1/home" XDG_CONFIG_HOME="$tmp/$1/config" ANDROID_AVD_HOME="$tmp/$1/avds"
  export ACCEL_LOG="$tmp/$1/accel.log" QT_QPA_PLATFORM=offscreen
  unset ANDROID_HOME ANDROID_SDK_ROOT ANDROID_USER_HOME ACCEL_EXIT
  mkdir -p "$HOME" "$XDG_CONFIG_HOME/androliz"
}

install_sdk() {
  "$app" --install-sdk --accept-android-sdk-license "$@"
}

check_selected() {
  install_sdk --check-acceleration
  [[ "$(cat "$ACCEL_LOG")" == "$1/emulator/emulator" ]]
  [[ -f "$ANDROID_AVD_HOME/androliz_play_35.ini" ]]
}

(
  prepare default
  sdk="$HOME/Android/Sdk"
  fixture "$sdk"
  check_selected "$sdk"
)
(
  prepare android-home
  export ANDROID_HOME="$tmp/sdk with spaces" ANDROID_SDK_ROOT="$tmp/ignored-root"
  fixture "$ANDROID_HOME"
  fixture "$ANDROID_SDK_ROOT"
  check_selected "$ANDROID_HOME"
)
(
  prepare sdk-root
  export ANDROID_SDK_ROOT="$tmp/sdk-root-path"
  fixture "$ANDROID_SDK_ROOT"
  check_selected "$ANDROID_SDK_ROOT"
)
(
  prepare saved
  export ANDROID_HOME="$tmp/env-home" ANDROID_SDK_ROOT="$tmp/env-root"
  sdk="$tmp/saved-sdk"
  # Ensure valid but distinct alternatives cannot be accidentally selected.
  fixture "$ANDROID_HOME"
  fixture "$ANDROID_SDK_ROOT"
  fixture "$HOME/Android/Sdk"
  fixture "$sdk"
  printf '[General]\nsdk=%s\n' "$sdk" > "$XDG_CONFIG_HOME/androliz/androliz.conf"
  check_selected "$sdk"
  export ACCEL_EXIT=7
  rc=0
  install_sdk --check-acceleration || rc=$?
  [[ $rc == 7 ]]
  rm "$ACCEL_LOG"
  install_sdk
  [[ ! -e "$ACCEL_LOG" ]]
  chmod -x "$sdk/emulator/emulator"
  rc=0
  install_sdk --check-acceleration || rc=$?
  [[ $rc == 1 && ! -e "$ACCEL_LOG" ]]
)
(
  prepare failed-install
  export ANDROID_HOME="$tmp/incomplete-sdk"
  fixture "$ANDROID_HOME"
  rm "$ANDROID_HOME/platform-tools/adb"
  # An existing incomplete folder causes an immediate error, not a download.
  if install_sdk --check-acceleration; then
    echo "Expected installation failure" >&2
    exit 1
  fi
  [[ ! -e "$ACCEL_LOG" ]]
)
echo "SDK installation and acceleration-check path tests passed"
