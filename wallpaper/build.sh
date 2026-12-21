#!/bin/bash
set -euo pipefail
src="$(cd "$(dirname "$0")" && pwd)"
out="$PWD/eclipse.apk"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
export PATH="$ANDROID_HOME/build-tools/35.0.0:$PATH"
jar="$ANDROID_HOME/platforms/android-35/android.jar"
mkdir assets classes
g++ -std=c++17 -fPIC "$src/render.cpp" -o render $(pkg-config --cflags --libs Qt6Gui)
./render
javac -source 8 -target 8 -classpath "$jar" -d classes "$src/Apply.java"
d8 --lib "$jar" --min-api 26 --output . classes/io/github/androliz/eclipse/Apply.class
aapt2 link -I "$jar" -A assets --manifest "$src/AndroidManifest.xml" -o unsigned.apk
zip -j unsigned.apk classes.dex
zipalign -f 4 unsigned.apk aligned.apk
keytool -genkeypair -keystore temp.jks -storepass android -keypass android -alias eclipse -keyalg RSA -validity 3650 -dname CN=androliz
apksigner sign --ks temp.jks --ks-pass pass:android --out "$out" aligned.apk
apksigner verify "$out"
