#!/bin/bash
set -e

# Packs our own files from this repo for build.sh to put in the app: graphics, sounds,
# settings and so on, the same ones a desktop release folder gets (makeReleaseFolder.sh).
# The game data, contentSettings included, is downloaded on the phone.
#
#   ./bundleData.sh

here="$(cd "$(dirname "$0")" && pwd)"
src="$here/../gameSource"
out="${YL_ANDROID_DIR:-$HOME/yl-android}/bundle/client.zip"
mkdir -p "$(dirname "$out")"
rm -f "$out"

# for HTTPS from C++, the system's own bundle of Mozilla's certificates
certs=/etc/ssl/certs/ca-certificates.crt
[ -f "$certs" ] || certs=/etc/ssl/cert.pem # macOS
[ -f "$certs" ] || { echo "missing $certs, install ca-certificates" >&2; exit 1; }

# 2HOL's servers go first, the app keeps whichever settings file it writes first
python3 - "$out" "$src" "$here/settings2hol" "$certs" <<'END'
import glob, os, sys, zipfile
out, src, thol, certs = sys.argv[1:]
files = []
for pattern in ['graphics/*.tga', 'otherSounds/*.aiff', 'languages/*.txt', 'settings/*.ini']:
    files += sorted(glob.glob(os.path.join(src, pattern)))
for name in ['language.txt', 'us_english_60.txt', 'wordList.txt', 'liveTriggers.txt',
             'reverbImpulseResponse.aiff', 'eqImpulseResponse.aiff']:
    files.append(os.path.join(src, name))
# log in on the phone
secret = {'settings/email.ini', 'settings/accountKey.ini', 'settings/serverPassword.ini'}
# without these the game measures the frame rate and may ask for a key press
fixed = {'settings/targetFrameRate.ini': '60', 'settings/countingOnVsync.ini': '0',
         'settings/skipFPSMeasure.ini': '1'}
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
    for f in sorted(os.listdir(thol)):
        z.write(os.path.join(thol, f), 'settings2hol/' + f)
    z.write(certs, 'cacert.pem')
    for path in files:
        name = os.path.relpath(path, src).replace(os.sep, '/')
        if name in secret or name in fixed: continue
        z.write(path, name)
    for name, value in fixed.items():
        z.writestr(name, value + '\n')
END
ls -lh "$out"
