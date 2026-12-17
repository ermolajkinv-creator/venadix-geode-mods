#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Linux x86_64, JDK 21, Android 37, NDK r28c or r29. See IWINTER.md.
set -euo pipefail
cd "$(dirname "$0")/.."
SDK=${ANDROID_HOME:?Set ANDROID_HOME}
NDK=${ANDROID_NDK:-"$SDK/ndk/28.2.13676358"}
export ANDROID_NDK="$NDK"
export PATH="$SDK/cmake/3.22.1/bin:$PATH"
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-4}
BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
BT="$SDK/build-tools/$(ls "$SDK/build-tools" | sort -V | tail -1)"
JAR="$SDK/platforms/android-37.0/android.jar"
test -f "$JAR" || JAR="$SDK/platforms/android-37/android.jar"
test -f "$JAR"
D=build/iwinter
mkdir -p "$D"
APK="$D/iDroid-v0.10.apk"
if ! test -f "$APK"; then
    curl -fsSL --retry 3 https://github.com/tiann/iDroid/releases/download/v0.10/iDroid-v0.10.apk -o "$APK.part"
    mv "$APK.part" "$APK"
fi
echo "fe09ed677e39ade857a7fcdc4a50fac3e3dc64bb1caf2463c54512341d35998c  $APK" | sha256sum -c -
scripts/build.sh
scripts/build-fwprep.sh android
O=$(mktemp -d "$D/temp.XXXXXX")
trap 'rm -rf "$O"' EXIT
mkdir -p "$O"/{gen,stub,classes,dex}
"$BT/aapt2" compile --dir app/res -o "$O/res.zip"
"$BT/aapt2" link --debug-mode -o "$O/app.apk" -I "$JAR" --manifest app/AndroidManifest.xml --java "$O/gen" --version-code 10018 --version-name "0.10.18" "$O/res.zip"
javac --release 8 -Xlint:-options -cp "$JAR" -d "$O/stub" $(find app/hidden-api -name '*.java')
javac --release 8 -Xlint:-options -cp "$JAR:$O/stub:app/libs/runtime/*" -d "$O/classes" $(find app/src "$O/gen" -name '*.java')
# Test renderer choice and firmware metadata against the Java sources compiled for this APK.
javac --release 11 -cp "$JAR:$O/stub:$O/classes" -d "$O/test" tests/android/{GpuDriverTest,FirmwareArchiveTest}.java
java -cp "$O/test:$O/classes:$O/stub:$JAR" dev.iwinter.panel.GpuDriverTest
java -cp "$O/test:$O/classes:$O/stub:$JAR" dev.iwinter.panel.FirmwareArchiveTest
find "$O/classes" -name '*.class' > "$O/dexargs"
printf '%s\n' app/libs/runtime/*.jar >> "$O/dexargs"
"$BT/d8" --min-api 26 --lib "$JAR" --output "$O/dex" "@$O/dexargs"
# Only unchanged guest assets and runtime components. Never reuse DEX, resources or signatures.
unzip -qq "$APK" 'assets/*' 'lib/arm64-v8a/*' -d "$O"
scripts/build-home16.sh "$O/assets/daemons-ios16/iwinter-home16"
# Separate arm64e Metal driver. Never substitute the upstream iOS 27 binary.
GPU16=build/gpu/bundle-ios16/reims-graphics.bundle
if [ -n "${IWINTER_GPU16_ZIP:-}" ]; then
    echo "14e283d0d24d1015b029bfcd2733e82d187768082d4efaad8f604ebd8cad5c62  $IWINTER_GPU16_ZIP" | sha256sum -c -
    unzip -qq "$IWINTER_GPU16_ZIP" -d "$O/gpu16"
    GPU16="$O/gpu16/reims-graphics.bundle"
    test -d "$GPU16"
fi
if [ -d "$GPU16" ]; then
    python3 scripts/check-gpu16.py "$GPU16"
    mkdir -p "$O/assets/gpu-ios16"
    cp -R "$GPU16" "$O/assets/gpu-ios16/"
else
    echo "No iOS 16 driver found. This build only offers CPU for 20G81." >&2
fi
LIB="$O/lib/arm64-v8a"
"$BIN/llvm-strip" -o "$LIB/libikernel.so" build/android/ikernel
cp build/android/fwprep "$LIB/libfwprep.so"
"$BIN/aarch64-linux-android29-clang" -shared -fPIC -O2 -Wl,-z,max-page-size=16384 app/jni/display.c -landroid -lnativewindow -llog -ldl -o "$LIB/libidroidpanel.so"
"$BIN/aarch64-linux-android26-clang++" -std=c++17 -O2 -Wall -Wextra -Wl,-z,max-page-size=16384 -static-libstdc++ app/jni/wintercopy.cpp -o "$LIB/libwintercopy.so"
"$BIN/aarch64-linux-android26-clang" -O2 -Wall -Wextra -fPIE -pie -Wl,-z,max-page-size=16384 tools/display-relay.c -o "$LIB/libidroidrelay.so"
"$BIN/llvm-strip" "$LIB/libidroidpanel.so" "$LIB/libidroidrelay.so" "$LIB/libwintercopy.so"
printf '\n%s\n' 'iWinter — independent fork based on tiann/iDroid v0.10, GPL-3.0-or-later. See IWINTER.md in the accompanying source distribution.' >> "$O/assets/NOTICES.txt"
(cd "$O" && zip -q -r app.apk lib assets && zip -q -j app.apk dex/classes*.dex)
"$BT/zipalign" -f -P 16 4 "$O/app.apk" "$O/aligned.apk"
KEY=${IWINTER_KEY:-"$HOME/.android/iwinter-dev.p12"}
export IWINTER_PASS=${IWINTER_PASS:-android}
if [ ! -f "$KEY" ]; then
    mkdir -p "$(dirname "$KEY")"
    (umask 077; keytool -genkeypair -keystore "$KEY" -alias iwinter -dname "CN=iWinter development" -keyalg RSA -keysize 3072 -validity 7000 -storepass:env IWINTER_PASS)
fi
"$BT/apksigner" sign --ks "$KEY" --ks-pass env:IWINTER_PASS --out "$D/iWinter.apk" "$O/aligned.apk"
"$BT/apksigner" verify --verbose "$D/iWinter.apk"
"$BT/zipalign" -c -P 16 4 "$D/iWinter.apk"
echo "Built $D/iWinter.apk"
