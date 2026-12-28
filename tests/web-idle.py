"""Exercise real web lifecycle with a disposable emulator/ADB fixture."""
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
idle_seconds = 5
boot_seconds = 10

def wait_for(predicate, timeout=12):
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        if predicate():
            return
        time.sleep(0.1)
    raise AssertionError("Timed out waiting for fixture state")

def process_gone(pid):
    try:
        os.kill(pid, 0)
        return False
    except ProcessLookupError:
        return True

def api(op):
    req = urllib.request.Request(url + "/api", json.dumps({"op": op}).encode(),
        {"Content-Type": "application/json", "Origin": url, "X-Androliz": "1"})
    with urllib.request.urlopen(req, timeout=2) as response:
        return json.loads(response.read())

def fixture(case):
    with tempfile.TemporaryDirectory(prefix="androliz-idle-") as directory:
        root = Path(directory)
        sdk = root / "sdk"
        for folder in (sdk / "emulator", sdk / "platform-tools", root / "home", root / "runtime"):
            folder.mkdir(parents=True)
        (root / "runtime").chmod(0o700)
        emulator = sdk / "emulator/emulator"
        emulator.write_text("""#!/bin/sh
set -eu
if [ "$1" = "-list-avds" ]; then
    echo fixture
else
    touch "$FIXTURE/running" "$FIXTURE/started"
fi
""")
        adb = sdk / "platform-tools/adb"
        adb.write_text("""#!/bin/sh
set -eu
if [ "$1" = "devices" ]; then
    if [ -e "$FIXTURE/transient-list-error" ] && [ -e "$FIXTURE/hung-pid" ] &&
       ! kill -0 "$(cat "$FIXTURE/hung-pid")" 2>/dev/null && [ ! -e "$FIXTURE/list-failed" ]; then
        touch "$FIXTURE/list-failed"
        exit 1
    fi
    echo "List of devices attached"
    if [ -e "$FIXTURE/running" ]; then
        if [ -e "$FIXTURE/replaced" ]; then printf 'emulator-5556\\tdevice\\n';
        else printf 'emulator-5554\\tdevice\\n'; fi
    fi
elif [ "$1" = "-s" ] && { [ "$2" = "emulator-5554" ] || [ "$2" = "emulator-5556" ]; }; then
    serial="$2"
    shift 2
    case "$1 $2" in
      "emu avd")
        echo fixture
        touch "$FIXTURE/serial-observed"
        if [ "$serial" = "emulator-5556" ]; then touch "$FIXTURE/replacement-detected"; fi ;;
      "emu kill")
        if [ -e "$FIXTURE/hang" ] && [ ! -e "$FIXTURE/kill-in-flight" ]; then
          touch "$FIXTURE/kill-in-flight"
          if [ -e "$FIXTURE/hang-gone" ]; then
            rm -f "$FIXTURE/running"
          elif [ -e "$FIXTURE/hang-replaced" ]; then
            touch "$FIXTURE/replaced"
          fi
          # exec ensures killing the client leaves no child process behind.
          echo $$ > "$FIXTURE/hung-pid"
          exec sleep 60
        fi
        if [ -e "$FIXTURE/busy" ] && [ ! -e "$FIXTURE/failed-kill" ]; then
          touch "$FIXTURE/kill-in-flight"
          sleep 4
          touch "$FIXTURE/failed-kill"
          exit 1
        fi
        touch "$FIXTURE/killed"; rm -f "$FIXTURE/running" ;;
      "shell test "*) if [ -e "$FIXTURE/ready" ]; then
          printf 'RUNNING_UNLOCKED\\nmCurrentFocus=Window{fixture}\\n'
          touch "$FIXTURE/detected-ready"
        fi ;;
    esac
fi
""")
        for program in (emulator, adb):
            program.chmod(0o755)
        env = os.environ.copy()
        for key in ("ANDROID_USER_HOME", "ANDROLIZ_WEB_ORIGIN", "ANDROLIZ_WEB_KEY_FILE"):
            env.pop(key, None)
        env.update(HOME=str(root / "home"), XDG_CONFIG_HOME=str(root / "config"),
                   XDG_DATA_HOME=str(root / "data"), XDG_CACHE_HOME=str(root / "cache"), XDG_RUNTIME_DIR=str(root / "runtime"),
                   ANDROID_HOME=str(sdk), ANDROID_SDK_ROOT=str(sdk),
                   ANDROID_AVD_HOME=str(root / "avds"), FIXTURE=str(root),
                   QT_QPA_PLATFORM="offscreen")
        if case in ("external", "unready-external"):
            (root / "running").touch()
            if case == "external":
                (root / "ready").touch()
        with (root / "server.log").open("w+") as log:
            server = subprocess.Popen([app, "--web", "--web-idle-test"],
                                      env=env, stdout=log, stderr=log)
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
                first = time.monotonic()
                if case == "external":
                    wait_for(lambda: (root / "detected-ready").exists())
                    assert not (root / "started").exists()
                    time.sleep(idle_seconds + 2)
                    assert not (root / "killed").exists(), "External emulator was stopped"
                elif case in ("never-ready", "unready-reset", "unready-replaced", "unready-external"):
                    if case != "unready-external":
                        wait_for(lambda: (root / "started").exists())
                    wait_for(lambda: (root / "serial-observed").exists())
                    if case == "unready-external":
                        assert not (root / "started").exists()
                    if case == "unready-replaced":
                        (root / "replaced").touch()
                        wait_for(lambda: (root / "replacement-detected").exists())
                    # No more frame/start requests; don't cut short the startup grace.
                    time.sleep(max(0, first + idle_seconds + 1 - time.monotonic()))
                    assert not (root / "killed").exists(), "Stopped before startup grace ended"
                    if case == "unready-reset":
                        # A new frame near the grace deadline postpones idle stop.
                        time.sleep(max(0, first + boot_seconds - 2 - time.monotonic()))
                        api("frame")
                        fresh = time.monotonic()
                        time.sleep(max(0, fresh + idle_seconds - 1 - time.monotonic()))
                        assert not (root / "killed").exists(), "New frame did not reset deadline for unready guest"
                    if case in ("never-ready", "unready-reset"):
                        wait_for(lambda: (root / "killed").exists(), timeout=20)
                        wait_for(lambda: api("status")["state"] == "off")
                    else:
                        time.sleep(max(0, first + boot_seconds + 4 - time.monotonic()))
                        assert (root / "running").exists() and not (root / "killed").exists(), "Stopped external/replacement emulator"
                elif case in ("busy", "hang", "hang-gone", "hang-replaced"):
                    wait_for(lambda: (root / "started").exists())
                    (root / "ready").touch()
                    wait_for(lambda: (root / "detected-ready").exists())
                    if case == "busy":
                        (root / "busy").touch()
                    else:
                        (root / "hang").touch()
                        (root / case).touch()
                        if case == "hang":
                            (root / "transient-list-error").touch()
                    lock = root / "avds/fixture.avd/hardware-qemu.ini.lock"
                    if case == "hang-gone":
                        lock.parent.mkdir(parents=True)
                        lock.touch()
                    # A stop command that fails or hangs across the idle deadline.
                    time.sleep(max(0, first + idle_seconds - 2 - time.monotonic()))
                    api("stop")
                    wait_for(lambda: (root / "kill-in-flight").exists())
                    if case != "busy":
                        wait_for(lambda: (root / "hung-pid").exists())
                        # Read after the shell writes the PID, not just creates the file.
                        wait_for(lambda: (root / "hung-pid").read_text().strip())
                        pid = int((root / "hung-pid").read_text())
                        wait_for(lambda: process_gone(pid), timeout=12)
                    if case == "busy":
                        wait_for(lambda: (root / "failed-kill").exists())
                        wait_for(lambda: (root / "killed").exists())
                    elif case == "hang":
                        wait_for(lambda: (root / "killed").exists(), timeout=20)
                        assert (root / "list-failed").exists(), "Transient ADB failure was not exercised"
                    elif case == "hang-gone":
                        wait_for(lambda: api("status")["state"] == "stopping", timeout=20)
                        assert lock.exists() and not (root / "killed").exists()
                        lock.unlink()
                        wait_for(lambda: api("status")["state"] == "off")
                        assert not (root / "killed").exists(), "Stopped twice after first request succeeded"
                    else:
                        wait_for(lambda: (root / "replacement-detected").exists(), timeout=20)
                        time.sleep(2)
                        assert not (root / "killed").exists(), "Stopped replacement emulator"
                else:
                    wait_for(lambda: (root / "started").exists())
                    # No more requests until the idle deadline has expired.
                    time.sleep(max(0, first + idle_seconds + 1 - time.monotonic()))
                    assert not (root / "killed").exists(), "Stopped before readiness"
                    if case == "reset":
                        api("frame")
                        fresh = time.monotonic()
                    (root / "ready").touch()
                    wait_for(lambda: (root / "detected-ready").exists())
                    if case == "reset":
                        time.sleep(max(0, fresh + idle_seconds - 1 - time.monotonic()))
                        assert not (root / "killed").exists(), "New frame did not reset deadline"
                    wait_for(lambda: (root / "killed").exists())
                print("Web idle case passed:", case, flush=True)
            except Exception:
                log.seek(0)
                print(log.read(), file=sys.stderr)
                print("Fixture files:", [p.name for p in root.iterdir()], file=sys.stderr)
                raise
            finally:
                server.terminate()
                try:
                    server.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    server.kill()
                    server.wait()

for case in ("deferred", "reset", "busy", "hang", "hang-gone", "hang-replaced", "external", "never-ready", "unready-reset", "unready-replaced", "unready-external"):
    fixture(case)
