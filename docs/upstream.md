# Merging upstream changes

First, set up remotes for Jason's OneLife and minorGems repos. This only needs to be
done once. Note that upstream OHOL is two repos, which YummyLife condenses into one for
easier forking.

```
$ git remote add OneLife git@github.com:jasonrohrer/OneLife.git
$ git remote add minorGems git@github.com:jasonrohrer/minorGems.git
```

To merge in changes from the OneLife repo, do a `git pull OneLife master` and resolve any
merge conflicts carefully.

Similarly, the minorGems repo can be merged with `git pull minorGems master`. Note that you
will need to move (as in `git mv`) any _new_ files added to that repo into the `minorGems`
directory.

Since YummyLife uses CMake instead of Jason's build scripts, manual updates are needed when
upstream source files are added, removed, or moved. The source lists are the only part that
changes for that, and they live beside the build rather than in it:

| file | what it holds |
| --- | --- |
| `cmake/MinorGemsSources.cmake` | which parts of `minorGems/` each program compiles |
| `cmake/GameSources.cmake` | the client, editor and server source lists |
| `cmake/MacBundle.cmake` | the `.app` icon, plist and signing machinery |
| `CMakeLists.txt` | compile options, the per-platform branch, and the targets |

`cmake/GameSources.cmake` mirrors upstream's `makeFileList`, `makeFileListEditor` and
`server/makeFileList`, and each list says so in a comment, so the two can be checked against
each other after a merge.
