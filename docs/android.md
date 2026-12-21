# Android

The Android app is the same client, built from the same `CMakeLists.txt` with the
Android NDK, on top of SDL3. Everything Android-only lives in `android/`, and
`android/build.sh` drives it. `./build.sh android` from the repo root hands off to that
same script, so either works:

```
./build.sh android          # devbuild/YummyLife_dev_android.apk
./build.sh rel android      # relbuild/YummyLife_android.apk, signed
```

It builds on Linux, WSL or macOS. Windows has to go through WSL, and the Docker image
does not carry the Android tools. Only the game builds for Android: there is no
editor or server, and `run` is not supported yet.

## Setup

You need **JDK 17**, the **Android SDK command line tools**, `curl`, `unzip` and
`python3`, plus the repo's own one-time setup (`yummyLifeBuildScripts/setup-libs.sh`,
see [Setup](building.md#setup)), which fetches `cpp-httplib` and the other vendored
libraries.

The script looks for the SDK in `~/android-sdk`, with the command line tools at
`cmdline-tools/latest/`. Elsewhere, point `ANDROID_HOME` at it. On a Mac with Android
Studio that is:

```
ANDROID_HOME=~/Library/Android/sdk ./build.sh android
```

The first run installs the NDK, CMake, build tools and platform it needs through
`sdkmanager`, then downloads SDL3 and Gradle and cross-compiles OpenSSL for each ABI.
That takes a while; later runs skip it all. None of it goes in the repo:

| variable | what | default |
| --- | --- | --- |
| `ANDROID_HOME` | the SDK | `~/android-sdk` |
| `YL_ANDROID_DIR` | downloads, libraries and build output | `~/yl-android` |
| `YL_ABIS` | which ABIs to build | `arm64-v8a,x86_64` |

`x86_64` is for the emulator; `YL_ABIS=arm64-v8a` builds for phones only and is
quicker. A release build always uses `arm64-v8a` alone.

If OpenSSL fails to build, its full log is `~/yl-android/dl/openssl-<abi>.log`.

## Our own files

The game data is not in the app: the game downloads it on the phone. What the app does
carry is this repo's own files, the graphics, sounds, settings and certificates a
desktop release folder also gets. `android/bundleData.sh` packs them into
`~/yl-android/bundle/client.zip`, and the next build picks that up:

```
./android/bundleData.sh
./build.sh rel android
```

Run it before a build that is meant for someone else, and again whenever those files
change. A build without it still works on a phone that already has the files.

No email, account key or server password is packed: players log in on the device.

To skip the download while testing, `android/pushData.sh <game folder>` copies the data
of an installed game onto a phone or emulator over `adb` (`ADB=adb.exe` from WSL for a
phone plugged into Windows).

## Release signing

A release build needs `android/keystore.properties`, which git ignores. Copy
`android/keystore.properties.example` and fill it in; `storeFile` is relative to
`android/`. The release workflow writes its own from the `ANDROID_KEYSTORE_B64`
secret.

The key cannot change once players have the app installed: Android refuses an update
signed with a different key.

## Versions

The app version comes from `gameSource/game.cpp`, same as the desktop release, plus
`androidPatch` in `android/gradle.properties` for Android-only fixes. `v438.10` with
`androidPatch=2` is version `438.10.2`. Set `androidPatch` back to 0 with each new
`yumSubVersion`.

`PREVIEW_BUILD=true` marks a [preview build](releasing.md), as on desktop.
