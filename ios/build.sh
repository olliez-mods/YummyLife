#!/bin/bash
set -e

# Builds the iOS app on a Mac with Xcode. The first run also fetches and builds
# what it depends on.
#
#   ./build.sh          an unsigned YummyLife_dev_ios.ipa in devbuild/, for
#                       AltStore, Sideloadly and the like, which sign it with
#                       your Apple ID
#   ./build.sh rel      the same, as YummyLife_ios.ipa in relbuild/
#                       (PREVIEW_BUILD=true for a preview)
#   ./build.sh sign     signs it with your team, for your own registered phones
#   ./build.sh install  signs it, then installs and starts it on your phone
#                       (both also take rel, e.g. ./build.sh rel install)
#   ./build.sh store    signs it for the App Store and uploads it to App Store
#                       Connect, ready to submit there
#   ./build.sh xcode    makes the Xcode project and opens it, to pick a team and
#                       run it on a plugged in iPhone
#   ./build.sh sim      builds for the Simulator, then installs and starts it
#
#   YL_IOS_DIR   dependencies and build output        default: ~/yl-ios,
#                                                     ~/yl-ios-sim for sim
#   YL_IOS_SIM   the Simulator to use, e.g. "iPhone 17"  default: the one
#                running, else the first iPhone
#   YL_IOS_TEAM  the team to sign with, e.g. AB12CD34EF   default: the team
#                of the first Apple Development certificate in the keychain
#   YL_IOS_DEVICE  the phone to install on, by name or id  default: the first
#                  paired iPhone
#   YL_ASC_KEY_ID, YL_ASC_ISSUER_ID   the App Store Connect API key, for store
#                (these two and the team can go in appstore.properties instead,
#                see appstore.properties.example)
#   YL_ASC_KEY   its .p8 file   default: ~/.appstoreconnect/private_keys/AuthKey_<id>.p8

xcode=false
release=false
sign=false
install=false
store=false
sdk=iphoneos
for arg in "$@"; do
  case "$arg" in
    rel|release) release=true ;;
    sign) sign=true ;;
    install) sign=true; install=true ;;
    store) sign=true; store=true ;;
    xcode) xcode=true ;;
    sim) sdk=iphonesimulator ;;
    *) echo "usage: ./build.sh [rel] [sign|install] | store | xcode | sim" >&2; exit 1 ;;
  esac
done
[ "$(uname -s)" = Darwin ] || { echo "iOS apps only build on a Mac" >&2; exit 1; }

# property NAME, empty if it isn't there
properties="$(cd "$(dirname "$0")" && pwd)/appstore.properties"
property() {
  [ -f "$properties" ] || return 0
  sed -n "s/^$1=//p" "$properties" | tail -1 | tr -d '[:space:]'
}
YL_ASC_KEY_ID="${YL_ASC_KEY_ID:-$(property keyId)}"
YL_ASC_ISSUER_ID="${YL_ASC_ISSUER_ID:-$(property issuerId)}"
YL_IOS_TEAM="${YL_IOS_TEAM:-$(property teamId)}"

build_number=
if $store; then
  : "${YL_ASC_KEY_ID:?no keyId, see appstore.properties.example}"
  : "${YL_ASC_ISSUER_ID:?no issuerId, see appstore.properties.example}"
  asc_key="${YL_ASC_KEY:-$HOME/.appstoreconnect/private_keys/AuthKey_$YL_ASC_KEY_ID.p8}"
  [ -f "$asc_key" ] || { echo "No API key at $asc_key" >&2; exit 1; }
  build_number=$(date -u +%y%m%d.%H%M)
fi

team="${YL_IOS_TEAM:-}"
if $sign && [ -z "$team" ]; then
  team=$(security find-certificate -c "Apple Development" -p 2>/dev/null \
    | openssl x509 -noout -subject 2>/dev/null | grep -oE 'OU ?= ?[A-Z0-9]{10}' | grep -oE '[A-Z0-9]{10}$' || true)
  if [ -z "$team" ]; then
    echo "No team to sign with. Add your Apple ID in Xcode > Settings > Accounts, then" >&2
    echo "run ./build.sh xcode and pick it under Signing & Capabilities, or set YL_IOS_TEAM" >&2
    exit 1
  fi
fi

# the Simulator needs its own builds of everything
default_dir="$HOME/yl-ios"
[ $sdk = iphonesimulator ] && default_dir="$HOME/yl-ios-sim"
export YL_IOS_DIR="${YL_IOS_DIR:-$default_dir}"

here="$(cd "$(dirname "$0")" && pwd)"
sdl=3.4.22
sdl_sha=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
openssl=3.0.15
ios_min=15.0
cpus=$(sysctl -n hw.ncpu)

mkdir -p "$YL_IOS_DIR/dl"
cd "$YL_IOS_DIR/dl"

# fetch URL FILE SHA256
fetch() {
  curl -fsSL -o "$2" "$1"
  echo "$3  $2" | shasum -a 256 -c --quiet
}

if [ ! -f "../sdl3/lib/libSDL3.a" ]; then
  echo ----- SDL3 -----
  fetch "https://github.com/libsdl-org/SDL/releases/download/release-$sdl/SDL3-$sdl.tar.gz" sdl.tar.gz $sdl_sha
  rm -rf sdl; mkdir sdl
  tar xzf sdl.tar.gz -C sdl --strip-components=1
  (
    cmake -S sdl -B sdl/build -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=$sdk -DCMAKE_OSX_ARCHITECTURES=arm64 \
      -DCMAKE_OSX_DEPLOYMENT_TARGET=$ios_min -DCMAKE_BUILD_TYPE=Release \
      -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
      -DCMAKE_INSTALL_PREFIX="$YL_IOS_DIR/sdl3"
    cmake --build sdl/build -j"$cpus"
    cmake --install sdl/build
  ) > sdl.log 2>&1 || { tail -20 sdl.log; exit 1; }
fi

if [ ! -f "../openssl/lib/libssl.a" ]; then
  echo ----- OpenSSL -----
  url="https://github.com/openssl/openssl/releases/download/openssl-$openssl/openssl-$openssl.tar.gz"
  [ -f openssl.tar.gz ] || fetch "$url" openssl.tar.gz "$(curl -fsSL "$url.sha256" | grep -oE '[0-9a-f]{64}')"
  rm -rf openssl; mkdir openssl
  tar xzf openssl.tar.gz -C openssl --strip-components=1
  (
    cd openssl
    if [ $sdk = iphonesimulator ]; then
      target="iossimulator-xcrun -mios-simulator-version-min=$ios_min"
    else
      target="ios64-xcrun -mios-version-min=$ios_min"
    fi
    ./Configure $target no-shared no-tests \
      --prefix="$YL_IOS_DIR/openssl" --libdir=lib
    make -j"$cpus" build_libs
    make install_dev
  ) > openssl.log 2>&1 || { tail -20 openssl.log; exit 1; }
fi

python3 "$here/../android/patchHttplib.py" "$here/../CPP-HTTPLib/httplib.h"

echo ----- our own files -----
YL_ANDROID_DIR="$YL_IOS_DIR" "$here/../android/bundleData.sh"
rm -rf "$YL_IOS_DIR/client"
unzip -q "$YL_IOS_DIR/bundle/client.zip" -d "$YL_IOS_DIR/client"

echo ----- app -----
preview=OFF
[ "${PREVIEW_BUILD:-}" = true ] && preview=ON
cmake -S "$here/.." -B "$YL_IOS_DIR/build" -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=$sdk -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=$ios_min \
  -DYL_IOS_DIR="$YL_IOS_DIR" -DSDL3_DIR="$YL_IOS_DIR/sdl3/lib/cmake/SDL3" \
  -DPREVIEW_BUILD=$preview -DYL_IOS_TEAM="$team" -DYL_IOS_BUILD_NUMBER="$build_number" \
  -DCMAKE_XCODE_GENERATE_SCHEME=ON

if $xcode; then
  open "$YL_IOS_DIR/build/YummyLife.xcodeproj"
  exit 0
fi

if $store; then
  auth=(-allowProvisioningUpdates -authenticationKeyPath "$asc_key"
    -authenticationKeyID "$YL_ASC_KEY_ID" -authenticationKeyIssuerID "$YL_ASC_ISSUER_ID")
  archive="$YL_IOS_DIR/YummyLife.xcarchive"
  rm -rf "$archive" "$YL_IOS_DIR/export"
  # Debug for the same reason as below. Unsigned: the export signs it for the
  # App Store, while signing here would want a development profile, which
  # needs a registered device
  xcodebuild archive -project "$YL_IOS_DIR/build/YummyLife.xcodeproj" -scheme YummyLife_ios \
    -configuration Debug -destination generic/platform=iOS -archivePath "$archive" CODE_SIGNING_ALLOWED=NO
  cat > "$YL_IOS_DIR/ExportOptions.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>method</key><string>app-store-connect</string>
	<key>destination</key><string>upload</string>
	<key>teamID</key><string>$team</string>
	<key>signingStyle</key><string>automatic</string>
	<key>manageAppVersionAndBuildNumber</key><false/>
</dict>
</plist>
EOF
  # Apple's rsync, which the export runs, chokes on Homebrew's when that comes first
  PATH="/usr/bin:$PATH" xcodebuild -exportArchive -archivePath "$archive" -exportOptionsPlist "$YL_IOS_DIR/ExportOptions.plist" \
    -exportPath "$YL_IOS_DIR/export" "${auth[@]}"
  echo "Uploaded build $build_number. Once App Store Connect has processed it, pick it there and submit"
  exit 0
fi

signing=CODE_SIGNING_ALLOWED=NO
$sign && signing="-allowProvisioningUpdates -allowProvisioningDeviceRegistration"

app="$YL_IOS_DIR/build/Debug-$sdk/YummyLife.app"
# store leaves a link here to its archive's copy, which a plain build can't replace
[ -L "$app" ] && rm "$app"

# Debug, like Android: the game needs -O0 and keeps its asserts
cmake --build "$YL_IOS_DIR/build" --config Debug --target YummyLife_ios -- \
  -sdk $sdk $signing

if [ $sdk = iphonesimulator ]; then
  sim="${YL_IOS_SIM:-$(xcrun simctl list devices booted | grep -oE '[0-9A-F-]{36}' | head -1)}"
  sim="${sim:-$(xcrun simctl list devices available | grep iPhone | grep -oE '[0-9A-F-]{36}' | head -1)}"
  xcrun simctl boot "$sim" 2>/dev/null || true
  open -b com.apple.dt.Devices 2>/dev/null || open -b com.apple.iphonesimulator
  xcrun simctl install "$sim" "$app"
  xcrun simctl launch "$sim" com.yummylife.client
  exit 0
fi
if $release; then
  out=relbuild/YummyLife_ios.ipa
else
  out=devbuild/YummyLife_dev_ios.ipa
fi
$sign && out="${out%.ipa}_signed.ipa"
mkdir -p "$here/../$(dirname $out)"
rm -rf "$YL_IOS_DIR/Payload" "$here/../$out"
mkdir "$YL_IOS_DIR/Payload"
cp -R "$app" "$YL_IOS_DIR/Payload/"
(cd "$YL_IOS_DIR" && zip -qry "$here/../$out" Payload)
echo "Built $out"

if $install; then
  xcrun devicectl list devices --json-output "$YL_IOS_DIR/devices.json" > /dev/null
  phone="${YL_IOS_DEVICE:-$(python3 -c '
import json, sys
for d in json.load(open(sys.argv[1]))["result"]["devices"]:
    p = d["properties"]
    if p["hardware"].get("fidelity") != "simulated" and p["hardware"].get("osPlatform") == "iOS" \
            and p["connection"].get("pairingState") == "paired":
        print(d["identifier"]); break
' "$YL_IOS_DIR/devices.json")}"
  [ -n "$phone" ] || { echo "No paired iPhone found: pair it in Xcode > Window > Devices and Simulators" >&2; exit 1; }
  xcrun devicectl device install app --device "$phone" "$app"
  xcrun devicectl device process launch --device "$phone" com.yummylife.client \
    || echo "Installed, but could not start it: unlock the phone and open it there"
fi
