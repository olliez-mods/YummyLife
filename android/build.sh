#!/bin/bash
set -e

# Builds the Android app, from Linux, WSL or macOS. Needs JDK 17 and the Android SDK
# command line tools. The first run also fetches and builds what it depends on.
#
#   ./build.sh        a debug build, for phones and the emulator
#   ./build.sh rel    a signed release for phones, needs keystore.properties
#                     (PREVIEW_BUILD=true for a preview)
#
#   ANDROID_HOME     the SDK                              default: ~/android-sdk
#   YL_ANDROID_DIR   dependencies and build output        default: ~/yl-android
#   YL_ABIS          e.g. arm64-v8a for just phones       default: arm64-v8a,x86_64

release=false
case "${1:-}" in
  "") ;;
  rel|release) release=true ;;
  *) echo "usage: ./build.sh [rel]" >&2; exit 1 ;;
esac
if $release; then
  [ -f "$(dirname "$0")/keystore.properties" ] || { echo "No keystore.properties, see keystore.properties.example" >&2; exit 1; }
  export YL_ABIS=arm64-v8a
fi

export ANDROID_HOME="${ANDROID_HOME:-$HOME/android-sdk}"
export YL_ANDROID_DIR="${YL_ANDROID_DIR:-$HOME/yl-android}"
export YL_ABIS="${YL_ABIS:-arm64-v8a,x86_64}"

here="$(cd "$(dirname "$0")" && pwd)"
ndk=28.2.13676358
sdl=3.4.22
sdl_sha=803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907
openssl=3.0.15
gradle=8.11.1

# the NDK has one darwin-x86_64 folder for both kinds of Mac
if [ "$(uname -s)" = Darwin ]; then
  ndk_host=darwin-x86_64
  sha256check() { shasum -a 256 -c --quiet; }
  cpus=$(sysctl -n hw.ncpu)
else
  ndk_host=linux-x86_64
  sha256check() { sha256sum -c --quiet; }
  cpus=$(nproc)
fi

mkdir -p "$YL_ANDROID_DIR"/{dl,libs}
cd "$YL_ANDROID_DIR/dl"

# fetch URL FILE SHA256
fetch() {
  curl -fsSL -o "$2" "$1"
  echo "$3  $2" | sha256check
}

if [ ! -d "$ANDROID_HOME/ndk/$ndk" ]; then
  echo ----- SDK packages -----
  "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" --sdk_root="$ANDROID_HOME" \
    "ndk;$ndk" "cmake;3.31.6" "build-tools;35.0.0" "platforms;android-35"
fi

if [ ! -f "../libs/SDL3-$sdl.aar" ]; then
  echo ----- SDL3 -----
  fetch "https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-devel-$sdl-android.zip" sdl.zip $sdl_sha
  rm -f ../libs/SDL3-*.aar
  unzip -oqj sdl.zip "SDL3-$sdl.aar" -d ../libs
fi

if [ ! -d "../gradle-$gradle" ]; then
  echo ----- Gradle -----
  url="https://services.gradle.org/distributions/gradle-$gradle-bin.zip"
  fetch "$url" gradle.zip "$(curl -fsSL "$url.sha256")"
  unzip -oq gradle.zip -d ..
fi

for abi in ${YL_ABIS//,/ }; do
  [ -f "../openssl/$abi/lib/libssl.a" ] && continue
  echo "----- OpenSSL, for $abi -----"
  case "$abi" in
    arm64-v8a) target=android-arm64 ;;
    x86_64)    target=android-x86_64 ;;
    *) echo "No OpenSSL target for $abi" >&2; exit 1 ;;
  esac
  url="https://github.com/openssl/openssl/releases/download/openssl-$openssl/openssl-$openssl.tar.gz"
  [ -f openssl.tar.gz ] || fetch "$url" openssl.tar.gz "$(curl -fsSL "$url.sha256" | grep -oE '[0-9a-f]{64}')"
  rm -rf "openssl-$abi"; mkdir "openssl-$abi"
  tar xzf openssl.tar.gz -C "openssl-$abi" --strip-components=1
  (
    cd "openssl-$abi"
    export ANDROID_NDK_ROOT="$ANDROID_HOME/ndk/$ndk"
    export PATH="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/$ndk_host/bin:$PATH"
    ./Configure $target -D__ANDROID_API__=24 no-shared no-tests \
      --prefix="$YL_ANDROID_DIR/openssl/$abi" --libdir=lib
    make -j"$cpus" build_libs
    make install_dev
  ) > "openssl-$abi.log" 2>&1 || { tail -20 "openssl-$abi.log"; exit 1; }
done

# OpenSSL ignores SSL_CERT_FILE inside an Android app, so httplib loads the file itself
httplib="$here/../CPP-HTTPLib/httplib.h"
python3 - "$httplib" <<'END'
import sys
p = sys.argv[1]
s = open(p, newline='').read()
mark = '#elif defined(__ANDROID__)'
if mark not in s:
    old = '#endif // _WIN32\n      if (!loaded) { SSL_CTX_set_default_verify_paths(ctx_); }'
    if s.count(old) != 1: sys.exit('httplib.h changed, patch its load_certs by hand')
    s = s.replace(old, mark + '\n      auto certs = getenv("SSL_CERT_FILE");\n'
                  '      loaded = certs && SSL_CTX_load_verify_locations(ctx_, certs, nullptr);\n' + old)
    open(p, 'w', newline='').write(s)
    print('patched httplib.h for Android certificates')
END

if $release; then
  # only what bundleData.sh makes goes out
  ls "$YL_ANDROID_DIR/bundle" | grep -vqx client.zip && { echo "Unexpected files in $YL_ANDROID_DIR/bundle" >&2; exit 1; }
fi
echo ----- app -----
cd "$here"
"$YL_ANDROID_DIR/gradle-$gradle/bin/gradle" --project-cache-dir "$YL_ANDROID_DIR/build/gradle" \
  --console=plain $($release && echo assembleRelease || echo assembleDebug)

if $release; then
  apk="$YL_ANDROID_DIR/build/app/outputs/apk/release/app-release.apk"
  out=relbuild/YummyLife_android.apk
else
  apk="$YL_ANDROID_DIR/build/app/outputs/apk/debug/app-debug.apk"
  out=devbuild/YummyLife_dev_android.apk
fi
mkdir -p "../$(dirname $out)"
cp "$apk" "../$out"
echo "Built $out"
