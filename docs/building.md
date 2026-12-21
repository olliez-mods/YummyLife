# Building from source

Everything is driven by one script, `./build.sh`, on every platform. Name a mode, any
number of OSes and any number of targets, in any order; anything you leave out takes
its default:

| | values | default |
| --- | --- | --- |
| mode | `dev`, `rel` (or `release`) | `dev` |
| OS | `mac` (or `macos`), `linux`, `windows`, `android` | what this host builds, never `android` |
| target | `game`, `editor`, `server` | `game` |
| run | `run` | off |

```
./build.sh                           # a dev build of the client, for this host
./build.sh rel                       # the same, as a release build
./build.sh mac editor run            # just the editor, then launch it
./build.sh rel linux windows game    # the release clients for both
./build.sh linux game server run     # two targets, launched together
./build.sh rel android               # the signed APK, through android/build.sh
```

Android has its own toolchain and setup, see [Android](android.md).

The OS default is what this host can produce: `mac` on a Mac, and `linux windows` on a
Linux host, so a bare `./build.sh` there cross-compiles the Windows client too, as it
always has. Defaults apply per kind, so naming a target leaves the OS defaulted and the
other way round — `./build.sh server` is the server for this host, not the game as well.

The OSes and targets in play are built as a full **cross product**, because all three
targets build for all three platforms — `linux windows game server` is four binaries.
`./build.sh --help` prints the summary.

| target | what it is |
| --- | --- |
| `game` | the client — `YummyLife.app` on a Mac, a bare binary otherwise |
| `editor` | Jason's object/sprite/animation editor (see [YummyEditor](editor.md)) |
| `server` | the headless game server (see [the game server](server.md)) |

The one thing you cannot ask for is an OS this host cannot compile for, and the script
says so rather than building something else. macOS binaries only build on a Mac, because
no container or VM can produce them; the Linux and Windows builds are the ones Docker and
WSL provide, the Windows one by cross-compiling with mingw, since Windows is never the
host.

Here is where each one lands:

| | dev build | release build | packaged folder |
| --- | --- | --- | --- |
| `mac game` | `devbuild/YummyLife_dev_mac.app` | `relbuild/YummyLife.app` + `YummyLife_mac.zip` | `YummyLife_<game>_mac.zip` |
| `linux game` | `devbuild/YummyLife_dev_linux` | `relbuild/YummyLife_linux` | `YummyLife_<game>_linux.zip` |
| `windows game` | `devbuild/YummyLife_dev_windows.exe` | `relbuild/YummyLife_windows.exe` | `YummyLife_<game>_windows.zip` |
| `mac editor` | `devbuild/YummyEditor.app` | `relbuild/YummyEditor.app` + `YummyEditor_mac.zip` | — |
| `linux editor` | `devbuild/YummyEditor_linux` | `relbuild/YummyEditor_linux` | — |
| `windows editor` | `devbuild/YummyEditor_windows.exe` | `relbuild/YummyEditor_windows.exe` | — |
| `mac server` | `devbuild/OneLifeServer_macos` | `relbuild/OneLifeServer_macos` | `YummyLifeServer_<game>_mac.zip` |
| `linux server` | `devbuild/OneLifeServer_linux` | `relbuild/OneLifeServer_linux` | `YummyLifeServer_<game>_linux.zip` |
| `windows server` | `devbuild/OneLifeServer_windows.exe` | `relbuild/OneLifeServer_windows.exe` | `YummyLifeServer_<game>_windows.zip` |

The packaged folders are what the Releases page carries; `<game>` is `OHOL` or `AHAP`,
and they are built by the two scripts described under [Making a release](releasing.md).

A dev build is compiled with `DEV_BUILD`, which marks the window title and enables
test-only features; a release build is what the Releases page carries. Release builds
start clean every time, dev builds reuse the previous one and are much faster. Only the
client is renamed per mode: the editor and the server keep one name in both, so that a
rebuild replaces the copy already sitting in a game folder.

If you symlink your AHAP and/or OHOL directories to `~/ahap` and `~/ohol`, everything a
run builds is copied there automatically — and only what that run built, so building
the server does not also push a client left over from last time. Adding `run` then
launches every copy that this host can execute, all at once, out of that folder; a
Ctrl-C stops the lot. Nothing cross-compiled for Windows can be launched, on either
host.

## Which platform builds what

All three targets — game, editor and server — exist for all three platforms. What
decides which you can build is the host, not the target: Windows and Linux binaries are
both built on Linux, the Windows ones by cross-compiling with mingw, and macOS binaries
can only be built on a Mac, because no container or VM can produce them.

So:

- **On Windows** — use Docker (below). It builds both the Windows and Linux binaries.
- **On Linux** — build natively, or use Docker. Naming `windows` cross-compiles.
- **On macOS** — build the mac app natively with Homebrew. Docker will also give you
  Linux and Windows binaries, with the caveat noted below.

## Setup

Clone the repo, then do the one-time setup for your platform. Either way this fetches
the vendored libraries (SDL for the Windows cross-build, a prebuilt 32-bit OpenSSL,
`cpp-httplib` and `nlohmann/json`) into the repo root.

### Docker

Needs Docker installed, nothing else. From the `yummyLifeBuildScripts` folder:

```
docker compose run --rm setup
```

(On older Docker installs the command is `docker-compose` with a hyphen.)

### macOS

Install [Homebrew](https://brew.sh/), then from the `yummyLifeBuildScripts` folder:

```
./setup-libs.sh
```

That installs `cmake`, `sdl12-compat`, `openssl@3` and `libpng` through Homebrew and
downloads the header-only libraries and the voice chat libraries (miniaudio and Opus). SDL 1.2 itself is unmaintained and no longer builds
on modern macOS; [sdl12-compat](https://github.com/libsdl-org/sdl12-compat) provides the
same API on top of SDL2, and is what Homebrew ships.

### Linux

Install the build dependencies:

```
sudo apt install g++ make cmake libsdl1.2-dev libglu-dev libgl-dev libpng-dev libssl-dev curl
```

Add this if you also want to cross-compile the Windows binary:

```
sudo apt install g++-mingw-w64-i686-win32
```

Then from the `yummyLifeBuildScripts` folder:

```
./setup-libs.sh
```

Package names above are Debian/Ubuntu. `mingw-cross-toolchain.cmake` hardcodes
Debian's `/usr/bin/i686-w64-mingw32-*` paths, so on another distro either edit that file
or use Docker for the Windows build.

## Building with Docker

Run from the `yummyLifeBuildScripts` folder. Anything after `build` goes straight to
`build.sh`, so every command in the reference at the top of this page works here too:

```
docker compose run --rm build                         # Linux + Windows clients
docker compose run --rm build linux game              # just the Linux client
docker compose run --rm build windows server          # the Windows server
docker compose run --rm build rel linux windows game  # both release clients
docker compose run --rm shell                  # a shell in the container, to poke around
```

Binaries land in `devbuild/` or `relbuild/` in the repo, same as a native build.

Two things worth knowing:

- The container runs as root, so on a Linux host the build output ends up root-owned.
  To build as yourself instead:
  `DOCKER_USER="$(id -u):$(id -g)" docker compose run --rm build`
- On an Apple Silicon Mac, Docker produces **arm64** Linux binaries, not the x86_64 ones
  the Releases page carries. Fine for checking that something compiles, not for shipping.

WSL works too if you would rather not use Docker on Windows — it is an ordinary Linux
environment, so follow the Linux instructions inside it. Native Windows toolchains such
as MSYS2 are not supported: they link against DLLs that the shipped build does not have.

## Building on macOS

```
./build.sh dev mac game   # devbuild/YummyLife_dev_mac.app
./build.sh rel mac game   # relbuild/YummyLife.app + relbuild/YummyLife_mac.zip
```

The result is a self-contained bundle: SDL and OpenSSL are copied into
`Contents/Frameworks` and the icon is generated from `mac_icon.png`, so it runs on a Mac
with no Homebrew installed. The release form also zips it with `ditto`, which preserves
the bundle's symlinks and code signature where a plain `zip` would not.

To sign with a real Developer ID instead of the default ad-hoc signature, set
`YUMMYLIFE_CODESIGN` to the identity name before building.

The macOS build also picks up `mac/libsteam_api.dylib` if you put one there, and copies
it into `YummyLife.app/Contents/Frameworks` so that GENERATE CREDS works for players who
own the game on Steam (see [logging in through Steam](../README.md#logging-in-through-steam)). The
file is not in the repository — grab the macOS one from the Steamworks SDK
redistributables, or copy it out of any Steam game you already have. Leave it out and
the build still works; GENERATE CREDS just has nothing to talk to.

### Running it

Copy `YummyLife.app` next to the game data folders — the mac OHOL distribution is a
folder holding `animations/`, `objects/`, `sprites/` and so on, alongside
`OneLife_v###.app` — and double-click. The app sets its working directory to the folder
it sits in, so it finds the game data by itself.

Because the release is not notarized, macOS refuses to open it the first time. Either
right-click the app and pick Open, or clear the quarantine flag:

```
xattr -dr com.apple.quarantine YummyLife.app
```

If you don't own the Steam/mac version, the same data folders can be obtained from
[OneLifeData7](https://github.com/jasonrohrer/OneLifeData7) (checkout the latest
`OneLife_v*` tag), plus the `graphics/`, `otherSounds/`, `languages/`, `settings/`,
`language.txt`, `us_english_60.txt`, `wordList.txt` and the two `*.aiff` files from this
repo's `gameSource/`.
