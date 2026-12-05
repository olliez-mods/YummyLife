#!/bin/bash
set -e

# Adds what a server needs from this repo, on top of the game data, to a folder.
# Used by makeServerFolder.sh and makeReleaseFolder.sh.
#
#   bash ./yummyLifeBuildScripts/addServerFiles.sh <folder>

cd "$(dirname "$0")/.."

FOLDER=$1

if [ -z "$FOLDER" ] || [ ! -d "$FOLDER" ]; then
  echo "Usage: $0 <existing folder>" >&2
  exit 1
fi


##### Settings, from this repo's server/ folder
#
# As serverSettings/ rather than settings/: server.cpp prefers that folder when
# it exists (setUseServerSettings), and it means this package can be unzipped
# into an existing game folder without trampling the client's settings/.

mkdir -p "$FOLDER/serverSettings"
cp server/settings/*.ini "$FOLDER/serverSettings/"

# Never ship a developer's credentials, same as the client folder
rm -f "$FOLDER/serverSettings/email.ini" "$FOLDER/serverSettings/accountKey.ini"

# Settings a standalone server wants set differently from the values the repo
# carries, which are tuned for the live official servers.
#
#   use*Server        vanilla points these at Jason's central services, which a
#                     private server has no account on and should not call
#   allowVOGMode      shipped on, with vogAllowAccounts naming a live developer
#                     account -- that would be an admin on someone else's server
#   clientPassword    shipped as a placeholder; blank it rather than ship one
#   mapCellForgotten  the live servers forget map cells after a week, which is
#                     wrong for a small server that wants its world to persist
setSetting() {
  # setSetting <name> <value>, value may be empty
  printf '%s' "$2" > "$FOLDER/serverSettings/$1.ini"
}

setSetting useArcServer      0
setSetting useCurseServer    0
setSetting useFitnessServer  0
setSetting useLifeServer     0
setSetting useLineageServer  0
setSetting useStatsServer    0

setSetting allowVOGMode      0
setSetting vogAllowAccounts  ""
setSetting clientPassword    ""

setSetting mapCellForgottenSeconds 999999999999

# port stays at the 8005 the repo ships, and maxPlayers at its default


##### Server data files, from this repo's server/ folder
#
# firstNames.txt is deliberately not here: nothing reads it, names.cpp loads
# only the male, female and last name lists.

cp server/maleNames.txt \
   server/femaleNames.txt \
   server/lastNames.txt \
   server/curseWordList.txt \
   server/wordList.txt \
   "$FOLDER/"

# The client and server refuse each other when their code versions differ, so
# derive this rather than copy the checked-in server/serverCodeVersionNumber.txt,
# which goes stale silently.

# [0-9][0-9]* rather than [0-9]+, which BSD sed on the macOS runner does not take
SERVER_CODE_VERSION=$(sed -n 's/^int versionNumber *= *\([0-9][0-9]*\).*/\1/p' gameSource/game.cpp | head -1)
if [ -z "$SERVER_CODE_VERSION" ]; then
  echo "$0: could not read versionNumber out of gameSource/game.cpp" >&2
  exit 1
fi
echo "$SERVER_CODE_VERSION" > "$FOLDER/serverCodeVersionNumber.txt"
