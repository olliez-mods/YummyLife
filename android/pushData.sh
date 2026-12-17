#!/bin/bash
set -e

# Copies the data of an installed game onto a phone or emulator for the app to use.
#
#   ./pushData.sh <game folder>
#
#   ADB   which adb to use, adb.exe for a phone plugged into Windows   default: adb
#
# gameData.sh says what is copied.

game="${1:?usage: ./pushData.sh <game folder>}"
adb="${ADB:-adb}"
app=com.yummylife.client
target=/sdcard/Android/data/$app/files

. "$(dirname "$0")/gameData.sh"

echo Packing
# the app is a different user than adb, and has to write here too
tar cf "$work/data.tar" --mode=a+rwX -C "$game" "${list[@]}"
tar rf "$work/data.tar" --mode=a+rwX -C "$work" settings

# one archive, since pushing 30000 small files takes forever
echo Copying
tar="$work/data.tar"
case "$adb" in *.exe) tar="$(wslpath -w "$tar")" ;; esac
"$adb" shell mkdir -p "$target"
"$adb" push "$tar" /data/local/tmp/yummylife.tar
"$adb" shell "cd $target && tar xf /data/local/tmp/yummylife.tar; rm /data/local/tmp/yummylife.tar; ls"
