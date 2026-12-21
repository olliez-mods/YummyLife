# The game server

The headless server (`OneLifeServer`) builds from this tree too, for all three
platforms:

```
./build.sh dev mac server       # devbuild/OneLifeServer_macos
./build.sh dev linux server     # devbuild/OneLifeServer_linux
./build.sh dev windows server   # devbuild/OneLifeServer_windows.exe
```

Unlike the client, the server carries the platform in its name in both modes. Every
platform builds it to a bare binary, so without that suffix a machine that builds both
natively and through Docker would have the two silently overwrite each other.

It links no SDL, OpenGL or OpenSSL, so it needs none of the client's libraries. The
Windows build is a console program rather than a windowed one, so it keeps its stdout,
and it uses the `select()`-based `SocketPollUnix.cpp` — despite the folder that file
lives in, it is not poll-based and carries its own `WIN32` branch. Only Linux gets the
epoll implementation. Winsock's `FD_SETSIZE` of 64 is smaller than the Unix 1024, so a
Windows server makes more `select` calls per wait, which that file already batches for.

Running it takes a little more than building it. The server reads everything relative
to its working directory, so it wants a folder holding `serverSettings/` (copy
`server/settings`) and the game data — `objects`, `categories`, `transitions` and
`tutorialMaps`, which upstream symlinks in from a data checkout. It also wants the
name lists (`maleNames.txt`, `femaleNames.txt`, `lastNames.txt`) and `contentSettings/`.
The scripts in `server/` (`runServerTestMap.sh` and friends) assume they are run from
such a folder with the binary sitting in it.

Unlike upstream, the binary does not have to be launched from that folder. If the
working directory holds no `objects`, the server moves to the directory the executable
itself sits in and runs from there, printing which folder it picked — so dropping
the server binary into a prepared server folder and running it by absolute path works
from anywhere. A working directory that *does* have data always wins, which keeps the
usual "run from the server folder" setup unchanged. If neither has data, the server
now exits with an error instead of starting up empty; an empty object bank used to
leave it serving `displayID = -1`, which segfaults every client that connects.

Note that a server folder is not a game folder: point it at your `YummyLife.app`
folder and its `settings/` and `.db` files will collide with the client's.
