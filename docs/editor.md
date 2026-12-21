# YummyEditor

YummyEditor, our version of Jason's object/sprite/animation editor, builds from this
tree too, for all three platforms:

```
./build.sh dev mac editor       # devbuild/YummyEditor.app
./build.sh dev linux editor     # devbuild/YummyEditor_linux
./build.sh dev windows editor   # devbuild/YummyEditor_windows.exe
```

It needs a PNG decoder, which is the one dependency it has over the client — it imports
sprites from PNG files. The native builds use the system libpng (Homebrew's on macOS,
`libpng-dev` on Linux); the Windows build has no system copy to use, so `setup-libs.sh`
fetches the zlib and libpng sources and they are compiled straight into the binary.

It reads its data folders from wherever it sits, so it goes in the game folder next to
the game. Releases carry it both inside the complete downloads and as a drop-in file.
It draws with art in `graphics/`; if an install comes up with missing buttons, copy
`gameSource/graphics/` across.

See [`documentation/EditorAndServerBuildNotes.txt`](../documentation/EditorAndServerBuildNotes.txt) for what the editor actually does.
