#!/bin/bash
set -e

# Copies the secrets release-ios.yml needs, one at a time, to paste into GitHub under
# Settings > Secrets and variables > Actions. Makes them from appstore.properties and the .p8 key.
#
#   ./githubSecrets.sh        copies to the clipboard
#   ./githubSecrets.sh show   prints instead

case "${1:-}" in
  ""|show) ;;
  *) echo "usage: ./githubSecrets.sh [show]" >&2; exit 1 ;;
esac

cd "$(dirname "$0")"
[ -f appstore.properties ] || { echo "No appstore.properties, see appstore.properties.example" >&2; exit 1; }
id=$(sed -n 's/^keyId=//p' appstore.properties | tr -d '[:space:]')
key="$HOME/.appstoreconnect/private_keys/AuthKey_$id.p8"
[ -f "$key" ] || { echo "No API key at $key" >&2; exit 1; }

show="${1:-}"
# secret NAME FILE
secret() {
  if [ "$show" = show ]; then
    printf '%s\n%s\n\n' "$1" "$(base64 < "$2" | tr -d '\n')"
    return
  fi
  base64 < "$2" | tr -d '\n' | pbcopy
  read -rp "$1 is copied. Paste it into GitHub, then press Enter "
}

secret IOS_PROPERTIES_B64 appstore.properties
secret IOS_KEY_B64 "$key"
[ "$show" = show ] && exit 0
pbcopy < /dev/null
echo "Done, clipboard cleared"
