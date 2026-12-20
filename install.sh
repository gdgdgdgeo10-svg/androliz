#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
url=https://github.com/gdgdgdgeo10-svg/androliz/releases/latest/download
pkg=orbit-android-x86_64.pkg.tar.zst
curl -q -fsSL --retry 3 --proto '=https' -o "$pkg" "$url/$pkg"
curl -q -fsSL --retry 3 --proto '=https' -o SHA256SUMS "$url/SHA256SUMS"
awk -v name="$pkg" '$2==name {print $1 "  " name}' SHA256SUMS | sha256sum -c -
pacman -Qp "$pkg"
if [[ ${1:-} == --check ]]; then exit 0; fi
sudo pacman -U "./$pkg" </dev/tty
