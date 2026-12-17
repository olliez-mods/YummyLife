# Picks what the app needs from an installed game. Sets $work and $list.
# Only what is named here is taken. Settings come from this repo, so no email,
# account key or password leaves the computer: log in on the device.

source="$(cd "$(dirname "${BASH_SOURCE[0]}")/../gameSource" && pwd)"
folders="animations categories contentSettings faces graphics ground groundTileCache
  languages music objects otherSounds overlays reverbCache scenes sounds sprites
  transitions tutorialMaps Phexessories YummyLiveResources"
files="dataVersionNumber.txt isAHAP.txt language.txt wordList.txt us_english_60.txt
  reverbImpulseResponse.aiff"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

list=()
for f in $folders $files; do
  if [ -e "$game/$f" ]; then list+=("$f"); else echo "no $f, skipping"; fi
done

mkdir "$work/settings"
cp "$source"/settings/*.ini "$work/settings/"
rm -f "$work"/settings/{email,accountKey,serverPassword}.ini
# without these the game measures the frame rate and may ask for a key press
echo 60 > "$work/settings/targetFrameRate.ini"
echo 0 > "$work/settings/countingOnVsync.ini"
echo 1 > "$work/settings/skipFPSMeasure.ini"

