#!/usr/bin/env bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
# Resolve Latest once: publishing a new version between the two downloads
# must not mix a package with a different release's checksum manifest.
repo=https://github.com/gdgdgdgeo10-svg/androliz/releases
release=$(curl -q -fsSL --retry 3 --proto '=https' --proto-redir '=https' -o /dev/null -w '%{url_effective}' "$repo/latest")
tag=${release#"$repo/tag/"}
if [[ "$release" != "$repo/tag/$tag" || ! "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Не удалось определить версию релиза androliz." >&2
    exit 1
fi
url="$repo/download/$tag"
pkg=androliz-x86_64.pkg.tar.zst
curl -q -fsSL --retry 3 --proto '=https' -o "$pkg" "$url/$pkg"
curl -q -fsSL --retry 3 --proto '=https' -o SHA256SUMS "$url/SHA256SUMS"
awk -v name="$pkg" '$2==name {print $1 "  " name}' SHA256SUMS | sha256sum -c -
pacman -Qp "$pkg"
if [[ ${1:-} == --check ]]; then exit 0; fi
sudo pacman -U "./$pkg" </dev/tty
