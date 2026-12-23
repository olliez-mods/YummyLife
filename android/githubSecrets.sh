#!/bin/bash
set -e

# Copies the secret release.yml needs, to paste into GitHub under
# Settings > Secrets and variables > Actions. Makes it from the key in keystore.properties.
#
#   ./githubSecrets.sh        copies to the clipboard
#   ./githubSecrets.sh show   prints instead

case "${1:-}" in
  ""|show) ;;
  *) echo "usage: ./githubSecrets.sh [show]" >&2; exit 1 ;;
esac

cd "$(dirname "$0")"
[ -f keystore.properties ] || { echo "No keystore.properties, see keystore.properties.example" >&2; exit 1; }
property() { sed -n "s/^$1=//p" keystore.properties | tr -d '\r'; }
key=$(property storeFile)
[ -f "$key" ] || { echo "No key at $key" >&2; exit 1; }

# release.yml has these written in it
for name in storePassword keyAlias keyPassword; do
  [ "$(property $name)" = yummylife ] || echo "Your $name isn't yummylife, so change it in release.yml too" >&2
done

if [ "${1:-}" = show ]; then
  printf 'ANDROID_KEYSTORE_B64\n%s\n' "$(base64 < "$key" | tr -d '\n')"
  exit 0
fi

# macOS, WSL, Wayland, X11
for copy in pbcopy clip.exe wl-copy "xclip -selection clipboard" ""; do
  command -v ${copy%% *} > /dev/null && break
done
[ -n "$copy" ] || { echo "Nothing to copy with, install xclip or wl-clipboard" >&2; exit 1; }

base64 < "$key" | tr -d '\n' | $copy
read -rp "ANDROID_KEYSTORE_B64 is copied. Paste it into GitHub, then press Enter "
printf '' | $copy
echo "Done, clipboard cleared"
