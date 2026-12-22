#!/bin/bash
# Run only in the isolated Actions runner with one androliz AVD.
set -euo pipefail
export PATH="$ANDROID_HOME/platform-tools:$PATH"
log="$HOME/.local/share/androliz/androliz/emulator.log"
avd="$HOME/.android/avd/androliz_play_35.avd"
trap 'adb -e emu kill || true' EXIT
diagnose() {
  tail -70 "$log" || true
  adb devices
  timeout 10 adb -e shell 'getprop sys.boot_completed; dumpsys window | grep mCurrentFocus' || true
  timeout 10 adb -e logcat -d -s androliz:E AndroidRuntime:E | tail -40 || true
}
trap diagnose ERR
home() {
  timeout 15 adb -e shell input keyevent HOME
  for i in {1..20}; do
    focus=$(timeout 10 adb -e shell 'dumpsys window | grep mCurrentFocus' || true)
    if [[ "$focus" == *launcher* ]]; then echo "$focus"; return 0; fi
    sleep 1
  done
  echo "Home did not respond: $focus"
  return 1
}
boot() {
  local start=$SECONDS
  timeout 350 ./androliz --integration-test
  home
  echo "$1 to interactive Home: $((SECONDS-start)) s" | tee -a "$GITHUB_STEP_SUMMARY"
  timeout 15 adb -e exec-out screencap -p > "$1.png"
  /usr/bin/python3 - "$1.png" <<'PYTHON'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("L")
w, h = im.size
assert im.crop((0,h//10,w,9*h//10)).getextrema()[1] > 18, "Empty Home frame"
PYTHON
  timeout 30 adb -e shell am start -W -a android.settings.SETTINGS | tee settings.log
  grep -q 'Status: ok' settings.log
  for i in {1..15}; do
    focus=$(timeout 10 adb -e shell 'dumpsys window | grep mCurrentFocus' || true)
    if [[ "$focus" == *com.android.settings* ]]; then break; fi
    sleep 1
  done
  [[ "$focus" == *com.android.settings* ]]
  home
  timeout 10 adb -e logcat -b events -d -s am_anr > anr.log
  if grep -Eq 'com.android.systemui|nexuslauncher|android.launcher' anr.log; then cat anr.log; return 1; fi
}
boot Cold
adb -e shell df -h /data
adb -e shell pm path com.android.vending | grep package:
timeout 60 adb -e shell am start -W -a android.intent.action.MAIN -c android.intent.category.LAUNCHER -p com.android.vending | tee play.log
grep -q 'Status: ok' play.log
home
adb -e emu kill
for i in {1..90}; do
  if [[ ! -e "$avd/hardware-qemu.ini.lock" && -s "$avd/snapshots/default_boot/snapshot.pb" ]]; then break; fi
  sleep 1
done
test -s "$avd/snapshots/default_boot/snapshot.pb"
test ! -e "$avd/hardware-qemu.ini.lock"
mv "$log" cold.log
boot Restored
grep -i 'snapshot' "$log"
grep -qi 'Successfully loaded snapshot' "$log"
export ANDROLIZ_WEB_ORIGIN=https://private.example
export ANDROLIZ_WEB_KEY_FILE="$RUNNER_TEMP/androliz-key"
umask 077
openssl rand -hex 32 > "$ANDROLIZ_WEB_KEY_FILE"
./androliz --web &
web_pid=$!
trap 'kill "$web_pid" || true; adb -e emu kill || true' EXIT
curl -fsS --retry 8 --retry-connrefused http://127.0.0.1:8787/ -o /dev/null
/usr/bin/python3 tests/web.py
