# What is YummyLife?

YummyLife is a mod for OHOL and AHAP based on [hetuw](https://github.com/hetuw/OneLife).
The goals of this mod are to stay up to date with the latest changes to the vanilla
OHOL and AHAP client, fix bugs, and occasionally add useful features.
YummyLife (by OliverZ) was originally forked from YumLife (By Selb) to reintroduce Phex support and more.

## Contents

- **[Installing (and updating)](#installing-and-updating)** — [Steam](#steam-users) · [direct download](#direct-download-users) · [no game installed?](#no-game-installed)
- **[Usage](#usage)**
- **[Logging in through Steam](#logging-in-through-steam)**
- **[Troubleshooting](#troubleshooting)**

For developers, in [`docs/`](docs):

- **[Building from source](docs/building.md)** — `./build.sh`, setup, Docker, macOS, Android
- **[Android](docs/android.md)** — setup, signing, versions
- **[YummyEditor](docs/editor.md)**
- **[The game server](docs/server.md)**
- **[Making a release](docs/releasing.md)** — including preview builds
- **[Merging upstream changes](docs/upstream.md)**

# Installing (and updating)

## Steam users:

1. Make sure the game is fully updated in Steam.
2. Run the game from Steam once to ensure the Steam login details are properly set up.
3. Download the latest version of the mod from [the Releases page](https://github.com/olliez-mods/YummyLife/releases). For Windows this is YummyLife_windows.exe, for Linux YummyLife_linux, and for macOS YummyLife_mac.zip (unzip it to get YummyLife.app).
4. Install the mod into the OHOL/AHAP installation folder (Steam users: right click game > Manage > Browse local files)
5. Run the mod from the OHOL/AHAP installation folder.

If you would rather not run vanilla first, or you play the macOS or Linux build where
vanilla cannot set your account up at all, the mod can fetch the details itself — see
[logging in through Steam](#logging-in-through-steam).

## Direct download users:

1. Download the latest version of the mod from [the Releases page](https://github.com/olliez-mods/YummyLife/releases). For Windows this is YummyLife_windows.exe, for Linux YummyLife_linux, and for macOS YummyLife_mac.zip (unzip it to get YummyLife.app).
2. Install the mod into the OHOL/AHAP installation folder (same folder as the vanilla `OneLife.exe`).
3. Run the mod from the OHOL/AHAP installation folder.

## No game installed?

Each release also carries **full downloads** — a complete, ready-to-play folder with
the game data already in it, one per platform for OHOL and for AHAP. Unzip it anywhere
and run it; nothing else is needed.

These are much larger than the drop-in builds, and they ship without an account key, so
you will be asked to log in on first launch. If you own the game on Steam, the mod can
fetch the details for you instead — see
[logging in through Steam](#logging-in-through-steam).

macOS note: the app is not notarized, so the first launch needs a right-click > Open
instead of a double-click (or `xattr -dr com.apple.quarantine YummyLife.app`).

# Usage

Press `H` in-game to see everything the mod can do. A `yummylife.cfg` file is
generated in the OHOL/AHAP install folder and can be tweaked to your liking.

# Logging in through Steam

If you own OHOL or AHAP on Steam, the mod can fetch your server account details for you
instead of you typing an email and account key. Press **GENERATE CREDS** on the settings
page. Steam only needs to be **running and logged in** — it does not have to be the
thing that launched the mod, and you do not have to run the vanilla game first.

It works by doing the same thing vanilla's `steamGateClient.exe` does: it asks Steam
for an authentication ticket, sends it to `onehouronelife.com`, and gets back the same
account you would have got by launching the base game through Steam.

Family-shared copies resolve to the account of whoever owns the game, which is Valve's
behaviour and matches vanilla.

# Troubleshooting

## Make sure the base game is updated

If using Steam, launch Steam and make sure there isn't a pending update on the
base game.

Non-Steam installs will generally update themselves properly, but older installs
may have subtly corrupt data files due to the way YumLife/hetuw updating used to
work. See Reinstall below.

## Clear cache files

Search the OHOL/AHAP installation folder (Steam users: right click game > Manage >
Browse local files) for any `.fcz` files and delete all of them. They will be
regenerated automatically the next time you launch the game.

## Reinstall

Especially with non-Steam installs, there are a variety of issues past and present
that can subtly corrupt data files and leave your game directory in a state that isn't
salvageable. Uninstalling, reinstalling, and then following the
"Installation" section again carefully is the closest thing available to a 100%
certain fix.

The non-Steam version can be re-downloaded from: `http://onehouronelife.com/ticketServer/server.php?action=show_downloads&ticket_id=YOURKEYHERE`
(Note the 'YOURKEYHERE' in the url)

## Still not working?

Open a bug report using the Issues tab above.
