#!/bin/sh
# Builds the APK with the NDK clang directly - no Gradle, no wrapper jar, nothing that needs
# downloading beyond what a GitHub runner already has installed.
#   ANDROID_HOME must point at an SDK with an NDK, build-tools and a platform (runners have all three).
set -e
cd "$(dirname "$0")"
ROOT=$(cd .. && pwd)
SDK=${ANDROID_HOME:-/usr/local/lib/android/sdk}
NDK=${ANDROID_NDK_ROOT:-$(ls -d "$SDK"/ndk/* 2>/dev/null | sort -V | tail -1)}
BT=$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -1)
PLAT=$(ls -d "$SDK"/platforms/android-* 2>/dev/null | sort -V | tail -1)
[ -n "$NDK" ] || { echo "no NDK under $SDK/ndk"; exit 1; }
[ -n "$BT" ] || { echo "no build-tools under $SDK"; exit 1; }
[ -n "$PLAT" ] || { echo "no platforms under $SDK"; exit 1; }
API=24
CXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/clang++"
OUT=build
rm -rf "$OUT" && mkdir -p "$OUT"

echo "NDK:  $NDK"
echo "BT:   $BT"
echo "PLAT: $PLAT"

"$CXX" --target=aarch64-linux-android$API -O2 -std=c++17 -fno-exceptions -fno-rtti \
    -shared -fPIC -I"$ROOT/src" \
    -o "$OUT/libgame.so" \
    android_main.cpp glue.cpp \
    "$ROOT"/src/gfx/*.cpp "$ROOT"/src/game/*.cpp \
    -llog -landroid -lEGL -lGLESv3 -lOpenSLES -lm -landroid
echo "libgame.so: $(stat -c%s "$OUT/libgame.so") bytes"

"$BT/aapt2" link -o "$OUT/base.apk" -I "$PLAT/android.jar" \
    --manifest AndroidManifest.xml -A "$ROOT/assets" \
    --min-sdk-version $API --target-sdk-version 34 \
    --auto-add-overlay
mkdir -p "$OUT/lib/arm64-v8a"
cp "$OUT/libgame.so" "$OUT/lib/arm64-v8a/libgame.so"
# base.apk carries the manifest and assets; drop the native lib into it alongside them
(cd "$OUT" && zip -qg base.apk lib/arm64-v8a/libgame.so)
"$BT/zipalign" -f 4 "$OUT/base.apk" "$OUT/aligned.apk"

if [ ! -f "$OUT/debug.keystore" ]; then
    keytool -genkeypair -keystore "$OUT/debug.keystore" -storepass android -keypass android \
        -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
        -dname "CN=Android Debug,O=Android,C=US" >/dev/null 2>&1
fi
"$BT/apksigner" sign --ks "$OUT/debug.keystore" --ks-pass pass:android --key-pass pass:android \
    --out "$OUT/train-appolocause.apk" "$OUT/aligned.apk"
"$BT/apksigner" verify "$OUT/train-appolocause.apk"
echo "APK: $OUT/train-appolocause.apk $(stat -c%s "$OUT/train-appolocause.apk") bytes"
