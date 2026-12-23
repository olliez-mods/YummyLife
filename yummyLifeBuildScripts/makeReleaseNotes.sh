#!/bin/bash
set -e

# Prints the markdown body for a GitHub release to stdout.
#
#   ./yummyLifeBuildScripts/makeReleaseNotes.sh v438.1 artifacts owner/repo [preview]
#
# Asset sizes are read off the files in <artifact-dir>, so the tables always
# describe what is actually being uploaded. Any asset that is missing is dropped
# from its table rather than left as a dead link.

TAG=$1
ART_DIR=$2
REPO=$3
PREVIEW=${4:-false}

# TESTFLIGHT_URL in the environment is the app's public TestFlight link. The release
# workflow takes it from the repo variable of that name

if [ -z "$TAG" ] || [ -z "$ART_DIR" ] || [ -z "$REPO" ]; then
  echo "Usage: $0 <tag> <artifact-dir> <owner/repo> [preview]" >&2
  exit 1
fi

# stat and numfmt differ between GNU and BSD, so do it with wc and awk instead --
# this script runs on the Linux runner but is worth being able to run on a Mac too
humanSize() {
  wc -c < "$1" | awk '{
    n = $1; split("B KB MB GB", u, " "); i = 1
    while( n >= 1024 && i < 4 ) { n /= 1024; i++ }
    printf( (i == 1) ? "%d %s\n" : "%.0f %s\n", n, u[i] )
  }'
}

# Emits one table row, or nothing at all if that asset was not built
row() {
  # row <label> <asset-name> <note>
  label=$1; name=$2; note=$3
  path=$(find "$ART_DIR" -type f -name "$name" -print | head -1)
  [ -n "$path" ] || return 0
  printf '| %s | [%s](https://github.com/%s/releases/download/%s/%s) | %s | %s |\n' \
    "$label" "$name" "$REPO" "$TAG" "$name" "$(humanSize "$path")" "$note"
}

# "[name](url) - size", or nothing at all if that asset was not built. The
# servers table puts several of these in one row, which is why this is separate
# from row() above.
link() {
  # link <asset-name>
  name=$1
  path=$(find "$ART_DIR" -type f -name "$name" -print | head -1)
  [ -n "$path" ] || return 0
  printf '[%s](https://github.com/%s/releases/download/%s/%s) — %s' \
    "$name" "$REPO" "$TAG" "$name" "$(humanSize "$path")"
}

# One row of the servers table. Three downloads per platform rather than three
# tables of one: the bare binary for a folder you already have, and a complete
# folder for each game.
serverRow() {
  # serverRow <label> <binary> <ohol-zip> <ahap-zip>
  bin=$(link "$2"); ohol=$(link "$3"); ahap=$(link "$4")
  # nothing at all built for this platform, so no row for it
  [ -n "$bin$ohol$ahap" ] || return 0
  printf '| %s | %s | %s | %s |\n' "$1" "${bin:-—}" "${ohol:-—}" "${ahap:-—}"
}

if [ "$PREVIEW" = true ]; then
  cat <<'EOT'
# ⚠️ THIS IS A PREVIEW RELEASE

A mid-version build put up for testing, not a finished release — **it may be
unstable**. The window title says PREVIEW BUILD so you can tell it apart from a
normal one.

If something is broken, please report it. To go back, grab the newest normal
release from [the Releases page](https://github.com/olliez-mods/YummyLife/releases).

---

EOT
fi

# A stub to fill in on the draft before publishing. The game's update page
# shows everything above the "end of notes" comment as the release notes, so
# keep the notes above it. GitHub doesn't show the comment.
cat <<'EOT'
# Release!

Notes:
- note 1
- note 2

<!-- end of notes -->
---

### Drop-in — install over an existing OHOL/AHAP folder

Put the file in the same folder as the vanilla `OneLife.exe` and run it from there.

| Platform | Download | Size | Notes |
|---|---|---|---|
EOT

row "Windows" "YummyLife_windows.exe" "run it in place"
row "Linux"   "YummyLife_linux"       "\`chmod +x\` then run"
row "macOS"   "YummyLife_mac.zip"     "unzip to get \`YummyLife.app\` — see note below"

cat <<'EOT'

---

### Mobile

On Android, install the APK on your phone, allowing installs from your browser or files
app when it asks. The app downloads the OHOL, AHAP or 2HOL data itself when you pick a game.

| Platform | Download | Size | Notes |
|---|---|---|---|
EOT

row "Android" "YummyLife_android.apk" "installs over an older version, settings stay"
if [ -n "$TESTFLIGHT_URL" ]; then
  echo "| iOS | [Find it on TestFlight]($TESTFLIGHT_URL) | — | iPhone and iPad |"
else
  echo "| iOS | Not Avaliable on TestFlight | — | iPhone and iPad |"
fi

cat <<'EOT'

---

### YummyEditor — drop into an existing game folder

Put the file in the game folder, next to the game, the same way as the drop-in above.

| Platform | Download | Size | Notes |
|---|---|---|---|
EOT

row "Windows" "YummyEditor_windows.exe" "run it in place"
row "Linux"   "YummyEditor_linux"       "\`chmod +x\` then run"
row "macOS"   "YummyEditor_mac.zip"     "unzip to get \`YummyEditor.app\` — see note below"

cat <<'EOT'

---

The complete downloads below include the game, YummyEditor and the server.

### OHOL — complete download, nothing else needed

| Platform | Download | Size | Notes |
|---|---|---|---|
EOT

row "Windows" "YummyLife_OHOL_windows.zip" "run \`YummyLife_windows.exe\`"
row "Linux"   "YummyLife_OHOL_linux.zip"   "run \`./YummyLife_linux\`"
row "macOS"   "YummyLife_OHOL_mac.zip"     "keep the \`.app\` in the folder — see note below"

cat <<'EOT'

---

### AHAP — complete download, nothing else needed

| Platform | Download | Size | Notes |
|---|---|---|---|
EOT

row "Windows" "YummyLife_AHAP_windows.zip" "run \`YummyLife_windows.exe\`"
row "Linux"   "YummyLife_AHAP_linux.zip"   "run \`./YummyLife_linux\`"
row "macOS"   "YummyLife_AHAP_mac.zip"     "keep the \`.app\` in the folder — see note below"

cat <<'EOT'

---

### Servers — run your own

**Complete** is everything needed: unzip it and start the binary, which finds its own
folder wherever you put it.

**Server only** is the bare binary, for dropping into a server folder you already have.

| Platform | Server only | OHOL Server — complete | AHAP Server — complete |
|---|---|---|---|
EOT

serverRow "Windows" "OneLifeServer_windows.exe" "YummyLifeServer_OHOL_windows.zip" "YummyLifeServer_AHAP_windows.zip"
serverRow "Linux"   "OneLifeServer_linux"       "YummyLifeServer_OHOL_linux.zip"   "YummyLifeServer_AHAP_linux.zip"
serverRow "macOS"   "OneLifeServer_macos"       "YummyLifeServer_OHOL_mac.zip"     "YummyLifeServer_AHAP_mac.zip"

cat <<'EOT'

A server folder is not a game folder — keep it separate from a client install.

---

**macOS first run.** The app is not notarized, so macOS refuses to open it until you
clear the quarantine flag:

```
xattr -dr com.apple.quarantine YummyLife.app YummyEditor.app
```
EOT
