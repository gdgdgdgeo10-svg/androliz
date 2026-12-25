"""Verify boot and shutdown use an AVD's configured content directory."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import urllib.request

app = str(Path(sys.argv[1]).resolve())
url = "http://127.0.0.1:8787"
name = "androliz_play_35"

def wait_for(predicate, timeout=12):
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        if predicate():
            return
        time.sleep(0.1)
    raise AssertionError("Timed out waiting for fixture state")

def api(op):
    req = urllib.request.Request(url + "/api", json.dumps({"op": op}).encode(),
        {"Content-Type": "application/json", "Origin": url, "X-Androliz": "1"})
    with urllib.request.urlopen(req, timeout=2) as response:
        return json.loads(response.read())["state"]

def fixture(relocated):
    with tempfile.TemporaryDirectory(prefix="androliz-avd-") as directory:
        root = Path(directory)
        sdk = root / "sdk"
        avd_home = root / "avds"
        content = root / "data disk=2" / (name + ".avd") if relocated else avd_home / (name + ".avd")
        config = root / "config/androliz"
        for folder in (sdk / "emulator", sdk / "platform-tools", root / "home",
                       root / "runtime", avd_home, config, content / "snapshots/default_boot"):
            folder.mkdir(parents=True, exist_ok=True)
        (root / "runtime").chmod(0o700)
        ini = avd_home / (name + ".ini")
        ini.write_text("avd.ini.encoding=UTF-8\npath=" + str(content) + "\ntarget=android-35\n")
        original_ini = ini.read_bytes()
        (content / "snapshots/default_boot/snapshot.pb").touch()
        (content / "config.ini").write_text("fixture, do not modify\n")
        lock = content / "hardware-qemu.ini.lock"
        lock.mkdir()
        (config / "androliz.conf").write_text(
            "[General]\nram=1024\ncores=1\ngpu=software\n"
            "[quickBoot]\n" + name + "=-no-window -grpc-use-token -avd " + name +
            " -memory 1024 -cores 1 -gpu software -lowram -no-boot-anim -feature -Vulkan\n")
        emulator = sdk / "emulator/emulator"
        emulator.write_text("""#!/bin/sh
set -eu
if [ "$1" = "-list-avds" ]; then
    echo androliz_play_35
else
    printf '%s\\n' "$*" >> "$FIXTURE/launch-args"
    touch "$FIXTURE/running"
fi
""")
        adb = sdk / "platform-tools/adb"
        adb.write_text("""#!/bin/sh
set -eu
if [ "$1" = "devices" ]; then
    echo "List of devices attached"
    if [ -e "$FIXTURE/running" ]; then printf 'emulator-5554\\tdevice\\n'; fi
elif [ "$1" = "-s" ] && [ "$2" = "emulator-5554" ]; then
    shift 2
    case "$1 $2" in
      "emu avd") echo androliz_play_35 ;;
      "emu kill") touch "$FIXTURE/killed"; rm -f "$FIXTURE/running" ;;
      "shell test "*) printf 'RUNNING_UNLOCKED\\nmCurrentFocus=Window{fixture}\\n'
        touch "$FIXTURE/detected-ready" ;;
    esac
fi
""")
        for program in (emulator, adb):
            program.chmod(0o755)
        env = os.environ.copy()
        for key in ("ANDROID_USER_HOME", "ANDROID_EMULATOR_HOME", "ANDROLIZ_WEB_ORIGIN", "ANDROLIZ_WEB_KEY_FILE"):
            env.pop(key, None)
        env.update(HOME=str(root / "home"), XDG_CONFIG_HOME=str(root / "config"),
                   XDG_DATA_HOME=str(root / "data"), XDG_CACHE_HOME=str(root / "cache"),
                   XDG_RUNTIME_DIR=str(root / "runtime"), ANDROID_HOME=str(sdk),
                   ANDROID_SDK_ROOT=str(sdk), ANDROID_AVD_HOME=str(avd_home),
                   FIXTURE=str(root), QT_QPA_PLATFORM="offscreen")
        with (root / "server.log").open("w+") as log:
            server = subprocess.Popen([app, "--web"], env=env, stdout=log, stderr=log)
            try:
                def listening():
                    if server.poll() is not None:
                        raise AssertionError("Web server exited")
                    try:
                        with urllib.request.urlopen(url, timeout=1):
                            return True
                    except OSError:
                        return False
                wait_for(listening)
                api("frame")
                wait_for(lambda: (root / "detected-ready").exists())
                time.sleep(0.5)
                args = (root / "launch-args").read_text().split()
                print("Emulator args:", " ".join(args), flush=True)
                api("stop")
                wait_for(lambda: (root / "killed").exists())
                time.sleep(0.7)
                state = api("status")
                print("State with content lock held:", state, flush=True)
                lock.rmdir()
                wait_for(lambda: api("status") == "off")
                assert "-no-snapshot-load" not in args and "-no-snapshot" not in args, "Existing snapshot ignored"
                assert state == "stopping", "Shutdown completed before content lock was released"
                assert ini.read_bytes() == original_ini
                assert (content / "config.ini").read_text() == "fixture, do not modify\n"
                print("AVD content path test passed:", "relocated" if relocated else "sibling", flush=True)
            except Exception:
                log.seek(0)
                print(log.read(), file=sys.stderr)
                raise
            finally:
                server.terminate()
                try:
                    server.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    server.kill()
                    server.wait()

for relocated in (False, True):
    fixture(relocated)
