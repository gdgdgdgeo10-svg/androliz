"""No-root, network-free regression for the public Arch installer."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

installer = Path(sys.argv[1]).resolve()
repo = "https://github.com/gdgdgdgeo10-svg/androliz/releases"
pkg = "androliz-x86_64.pkg.tar.zst"

curl_stub = '''#!/usr/bin/env python3
import hashlib, os, pathlib, sys
args = sys.argv[1:]
url = args[-1]
root = pathlib.Path(os.environ["FIXTURE"])
mode = os.environ["CASE"]
with (root / "urls").open("a") as log:
    log.write(url + "\\n")
repo = "https://github.com/gdgdgdgeo10-svg/androliz/releases"
pkg = "androliz-x86_64.pkg.tar.zst"
a, b = b"package A\\n", b"package B\\n"
if url == repo + "/latest":
    assert args[args.index("-w")+1] == "%{url_effective}"
    assert args[args.index("-o")+1] == "/dev/null"
    if mode == "resolve-error":
        sys.exit(22)
    if mode == "bad-location":
        print("https://github.com/other/androliz/releases/tag/v0.8.6", end="")
    elif mode == "bad-tag":
        print(repo + "/tag/v0.8.6-rc1", end="")
    else:
        print(repo + "/tag/v0.8.6", end="")
else:
    assert url.startswith(repo + "/download/v0.8.6/") or url.startswith(repo + "/latest/download/")
    name = url.rsplit("/",1)[-1]
    path = pathlib.Path(args[args.index("-o")+1])
    if name == pkg:
        path.write_bytes(a)
    elif name == "SHA256SUMS":
        content = b if mode == "bad-checksum" or (mode == "rollover" and "/latest/download/" in url) else a
        entry = "different.pkg.tar.zst" if mode == "missing-checksum" else pkg
        path.write_text(hashlib.sha256(content).hexdigest()+"  "+entry+"\\n")
    else:
        sys.exit(2)
'''

pacman_stub = '''#!/bin/sh
set -eu
[ "$#" = 2 ] && [ "$1" = -Qp ] && [ "$2" = androliz-x86_64.pkg.tar.zst ]
[ "$(cat "$2")" = "package A" ]
touch "$FIXTURE/pacman-called"
'''

sudo_stub = '''#!/bin/sh
touch "$FIXTURE/sudo-called"
exit 99
'''


def run(case):
    with tempfile.TemporaryDirectory(prefix="androliz-arch-install-") as directory:
        root = Path(directory)
        bin_dir = root / "bin"
        bin_dir.mkdir()
        for name, script in (("curl", curl_stub), ("pacman", pacman_stub), ("sudo", sudo_stub)):
            file = bin_dir / name
            file.write_text(script)
            file.chmod(0o755)
        env = dict(os.environ, PATH=str(bin_dir)+os.pathsep+os.environ["PATH"], FIXTURE=str(root), CASE=case)
        result = subprocess.run(["bash", str(installer), "--check"], env=env, capture_output=True, text=True, timeout=15)
        assert not (root / "sudo-called").exists(), "--check invoked sudo"
        log = (root / "urls").read_text().splitlines()
        pacman = (root / "pacman-called").exists()
        return result, log, pacman


for name in ("same", "rollover", "bad-checksum", "missing-checksum", "bad-location", "bad-tag", "resolve-error"):
    r, urls, called = run(name)
    success = name in ("same", "rollover")
    assert (r.returncode == 0) == success and called == success, r.stdout + r.stderr
    expected = [repo+"/latest"]
    if name not in ("bad-location", "bad-tag", "resolve-error"):
        expected += [repo+"/download/v0.8.6/"+pkg, repo+"/download/v0.8.6/SHA256SUMS"]
    assert urls == expected, urls
    print("Arch release fixture passed:", name, flush=True)
