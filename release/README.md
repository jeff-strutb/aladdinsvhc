# The downloads

What is on the repository's Releases page: the finished game (`native/aladdin` on nativeshvc) for each system, with none
of the cartridge's data in it. The first time it is started it asks for the player's own ROM and makes its data from it.
No program is made on the player's machine, and the game starts no other program.

| download | for |
|---|---|
| `Aladdin-VERSION-macOS.zip` | `Aladdin.app`, Apple silicon and Intel, macOS 12 or later; signed with a Developer ID and notarized |
| `Aladdin-VERSION-Windows.zip` | a folder with `Aladdin.exe`, x64, Windows 10 or later, Direct3D 12 or 11; unsigned |
| `Aladdin-VERSION-Linux-x86_64.tar.gz` | a folder with the program `Aladdin`, glibc 2.35 or later, Vulkan; the Steam Deck too |
| `Aladdin-VERSION-Linux-arm64.tar.gz` | the same for 64-bit ARM |

## The first launch

1. The ROM: the No-Intro dump of Aladdin (USA), `.sfc` (a `.smc` with a copier's 512-byte header is taken without it),
   MD5 `8e00910312b30663768d907114d301c2`. The MD5 expected is shown beside the file's own, and it goes on only when they
   match.
2. The data is made, in a moment, inside the game's own process. The level select's pictures are made by the game's own
   level loader, in its first update.
3. It says that the ROM can be archived or removed and where the data and the saves are, and Play starts the game.

Every later start only checks the data, by its MD5. Damaged data, or a new version that wants it in another form, is made
again from the ROM kept in the data folder, with nothing asked. The stamp that says the data is whole is written last.

## Where the saves and the data are

| | the game's own folder | where that cannot be written, until it can |
|---|---|---|
| Windows | `saves` and `data` beside `Aladdin.exe` | the same two in `%APPDATA%\aladdin` |
| Linux | `saves` and `data` beside the program | the same two in `~/.local/share/aladdin` |
| macOS | `saves` and `data` in `Aladdin Data`, beside the app | the same two in `~/Library/Application Support/aladdin` |

Deleting the game's folder deletes them. A new version unpacked over the old one, or an app put in place of the old one,
finds both. A copy in another place takes them from the one played last, the first time it is started, if that is still
there. Where that is stands in two notes, `data-folder.txt` and `save-folder.txt`, the only thing kept in the system's
folder.

The saves of a game made by the Builder (up to 1.06) are copied the first time: from `save` beside the game
(`aladdin-save` on the Mac), from where the Builder put its games by itself, and from the system's folder. What is copied
is never moved, changed or deleted. A copy is made under another name and renamed when it is whole.

How it works: `native/setup/setup.h`.

## Making them

| path | what |
|---|---|
| `VERSION` | the version of the game |
| `ENGINE` | the commit of nativeshvc it is built on, 6.37 or later |
| `build.sh` | builds the downloads into `build/release/dist/` |
| `linux/` | the Linux builds: `build-linux.sh` (run on a Linux machine by `build.sh`, over ssh), `sysroot.py` and `toolchain.cmake` (Ubuntu 22.04's C library) |
| `macos-Info.plist` | what the Mac's app says about itself |
| `publish.sh` | builds and publishes them as a GitHub release |
| `check_payload.py` | proves that they hold none of the cartridge's data |
| `check_starts.py` | proves that nothing in them can start another program |

```sh
release/build.sh                 # all, from HEAD; or name some: macos windows linux
release/publish.sh --dry-run     # the release notes and the files, nothing published
release/publish.sh               # tag vVERSION at HEAD (already pushed) and publish
```

It runs on a Mac and builds from a commit (`REV`, default HEAD), never from the files being worked on. The head of
`build.sh` says what it needs, your own ROM among it.

**Notarization** asks for Xcode signed in to the team's account (Settings, Accounts), and `NOTARIZE=1`, which `publish.sh`
sets by itself. `build.sh` sends the app through Xcode, so no password is kept for it. Without it the files are made all the
same, `dist/NOT-READY` says what is missing, and `publish.sh` does not publish them.

## Without a hand on it

`--rom FILE` names the ROM beforehand, and `--go` (or the engine's `--headless`) sets up without a window and goes on to
play. `ALADDIN_DATADIR` is another place for the data and `PORT_SAVEDIR` for the saves; `ALADDIN_HOMEDIR` is another
home than the player's, for a test. Without it a run without a window leaves the player's own folder alone. `ALADDIN_SNAPSHOT=1` makes the first
launch's window go on by itself; on the Mac it is a folder's name, which gets a picture of each page, and no window is
shown.
