#!/bin/sh
# release/publish.sh: build the downloads (build.sh) and publish them on the repository's Releases page as vVERSION
# (release/VERSION).
#
# The release is tagged at HEAD as it is when this starts, which must already be on GitHub. Running it
# again at the same version replaces that release's files.
#
# Usage: release/publish.sh [--dry-run] [--no-build]
#   --dry-run   the notes and the files, nothing published
#   --no-build  publish what is in build/release/dist, which must have been built from HEAD
#               (build.sh writes the commit to dist/REV): for files checked before the release
# It needs Xcode signed in to the team's account, which notarizes the Mac's app.
set -e
cd "$(dirname "$0")/.."
DRY=0 BUILD=1
for a in "$@"; do
    case $a in
        --dry-run) DRY=1 ;;
        --no-build) BUILD=0 ;;
        *) echo "publish: unknown argument $a" >&2; exit 2 ;;
    esac
done
VERSION=$(cat release/VERSION)
TAG=v$VERSION
DIST=build/release/dist
NAME=Aladdin-$VERSION
set -- "$DIST/$NAME-macOS.zip" "$DIST/$NAME-Windows.zip" "$DIST/$NAME-Linux-x86_64.tar.gz" "$DIST/$NAME-Linux-arm64.tar.gz"

if [ $DRY = 0 ] && [ -n "$(git status --porcelain -- release native)" ]; then
    echo "publish: release/ or native/ has uncommitted changes; commit them first" >&2
    exit 1
fi
REV=$(git rev-parse HEAD)          # the commit checked here is the one tagged, whatever lands meanwhile
if [ $DRY = 0 ]; then
    git fetch -q origin
    git merge-base --is-ancestor "$REV" origin/main || { echo "publish: HEAD is not on origin/main; push it first" >&2; exit 1; }
fi
if [ $BUILD = 1 ]; then
    CLEAN=1 NOTARIZE=1 REV=$REV VERSION=$VERSION release/build.sh
fi
if [ $DRY = 0 ]; then
    [ "$(cat $DIST/REV 2>/dev/null)" = "$REV" ] || { echo "publish: the files in $DIST are not built from HEAD ($REV); build them first" >&2; exit 1; }
    [ ! -f $DIST/NOT-READY ] || { echo "publish: not to be published:" >&2; cat $DIST/NOT-READY >&2; exit 1; }
    for f in "$@"; do [ -f "$f" ] || { echo "publish: no $f" >&2; exit 1; }; done
fi

NOTES=$(mktemp)
cat > "$NOTES" <<EOF
**Aladdin** (Super Nintendo, 1993) as a native game: the game as C, decompiled from the cartridge and compiled for your machine, running on nativeshvc, with nothing emulated and everything drawn by the GPU.

**The download is the finished game; there is no Builder any more.** The first time you start it, it asks for your own ROM of the cartridge, checks it by MD5 and makes the game's data from it in a moment. **The ROM is asked for once**: after that you can archive or remove it, and new versions do not ask for it again. The game's data is copyrighted, so it is not included.

### New in $VERSION
- **Beam Scan is your choice.** The filter now goes through Off, Cathode and Cathode (Beam Scan) in the pause menu. Beam Scan draws the picture from the top down as a television's beam does, which keeps motion sharper, but it flickers on some displays. So the picture is steady unless you pick it, and the filter stays on or off as you had it. Beam Scan needs a display at 120 Hz or more, and the game tells you if yours isn't. Two causes of its flicker on MacBook Pros are fixed too. I haven't seen it on a real 120 Hz display yet, so please say in an [issue](https://github.com/jeff-strutb/aladdinsvhc/issues) how it looks.
- **A tidier pause menu:** the list is at the left, the controls are at the right, and along the foot it says how each setting stands.
- **Intel graphics:** Sprites that were cut off, missing or flickering on some Intel graphics should be whole again ([#9](https://github.com/jeff-strutb/aladdinsvhc/issues/9)). I don't have one here to try it on.
- \`settings.txt\`, in the folder with your saves, does nothing any more. You can delete it.

New in 1.12: the game takes a lot less of the graphics chip, with the filter on or off. New in 1.11: the filter is faster, and its light holds steady on displays faster than 60 Hz. New in 1.10: the filter blends dithered shading all the way, to its edges and where it is narrow. New in 1.09: with the filter on, the game no longer stops on Linux with an NVIDIA card.

**1.07 and 1.08 have been taken down.** In both, turning the Cathode Ray filter on could stop the game on Linux with an NVIDIA card, and in 1.07 also on Windows with Direct3D 11. If you have either one, please update: your saves and settings stay, and it does not ask for the ROM again.

Saved games from 1.06 and later load in $VERSION. Those from 1.05 and earlier do not; the levels you have beaten and your settings carry over.

### Download
- **macOS** (12 or later, Apple silicon and Intel): \`$NAME-macOS.zip\`. Unzip it, move Aladdin to a folder of its own or to Applications, and open it.
- **Windows** (10 or later, 64-bit, Direct3D 12 or 11): \`$NAME-Windows.zip\`. Unzip all of it and open \`Aladdin.exe\`. It is not signed: if SmartScreen stops it, choose More info, then Run anyway.
- **Linux** (glibc 2.35 or later, which is Ubuntu 22.04, Debian 12, Fedora 36 and anything newer; X11 or XWayland; Vulkan; GTK 3 for the first launch): \`$NAME-Linux-x86_64.tar.gz\` for PCs and the Steam Deck, \`$NAME-Linux-arm64.tar.gz\` for 64-bit ARM. Unpack it and open \`Aladdin\`. Add to Applications, at the end of the setup, puts it in your desktop's menu, where Steam's Add a Non-Steam Game finds it.

### Your saves, and updating
- **Your saved games, settings and progress are in the folder \`saves\`**: in the game's folder on Windows and Linux, in \`Aladdin Data\` beside the app on the Mac. **Deleting the game's folder deletes them** (on the Mac, \`Aladdin Data\`).
- **Updating on Windows and Linux**: unpack the new version over the old folder. Or unpack it somewhere else and start the new one once before you delete the old one: it copies your saves and data from there.
- **Updating on the Mac**: put the new app in place of the old one, and leave \`Aladdin Data\` where it is.
- If the game's folder cannot be written (an app opened straight from Downloads on the Mac, a locked folder), saves and data are in the system's folder until it can (Application Support, AppData, \`~/.local/share\`), and then come over by themselves.

### If you have a game made by Aladdin Builder
- **Windows and Linux**: unpack this over the old game's folder. **Mac**: put this app where the old one is. The first start copies your saves into the new folder. The old ones stay as they are.
- Anywhere else, it finds them the first time where the Builder puts the game by itself (Applications on the Mac, \`Documents\\Games\` on Windows, \`~/Games\` on Linux). If yours was in another place, copy what is in its save folder (\`save\`, or \`aladdin-save\` on the Mac) into \`saves\`.

### What it needs
| Your dump | MD5 |
|---|---|
| The No-Intro ROM of Aladdin (USA), \`.sfc\` (a \`.smc\` with a copier's 512-byte header is accepted) | \`8e00910312b30663768d907114d301c2\` |

The European and Japanese cartridges are not supported.

### Features
- **Native**: the game's own C for your machine, no emulator; drawn by the GPU (Metal on the Mac, Direct3D 12 on Windows (Direct3D 11 where there is no Direct3D 12), Vulkan on Linux).
- **Widescreen at any shape**, 4:3 to ultrawide: a wider window shows more of the level, filled past its edges from its own art; play keeps the original's distances.
- **Smooth motion at any refresh rate**: the original's 60 Hz logic, every picture eased between updates.
- **Runahead**: a press shows one update sooner; the game itself is untouched.
- **Save games**: 24 slots, each the exact moment with a picture of it; save from the pause menu, load from there or the title.
- **Level select**: all 19 levels with their pictures; the ones you have beaten can be started.
- **A pause menu** in the game's own lettering (Start or Escape): controller and key remapping, save and load, full screen, filter, quit.

The original's password screens and options screen are gone in their place.

### Playing
- A keyboard or a game controller; the pause menu shows and changes what each key and button does.
- Full screen is the default; the pause menu's FULL SCREEN switches to a window and back, as do View, Enter Full Screen (Control-Command-F) on a Mac and Alt+Enter or F11 on Windows and Linux.

Source: [native/](https://github.com/jeff-strutb/aladdinsvhc/tree/$REV/native).
EOF

if [ $DRY = 1 ]; then
    cat "$NOTES"
    ls -la "$@" || true
    [ ! -f $DIST/NOT-READY ] || { echo "not to be published yet:"; cat $DIST/NOT-READY; }
    rm -f "$NOTES"
    exit 0
fi
if gh release view "$TAG" >/dev/null 2>&1; then
    # the same version again: its tag moves to the source these files are from
    git tag -f "$TAG" "$REV" >/dev/null
    git push -q -f origin "refs/tags/$TAG"
    gh release upload "$TAG" "$@" --clobber
    gh release edit "$TAG" --notes-file "$NOTES"
else
    gh release create "$TAG" "$@" --target "$REV" --title "Aladdin $VERSION" --notes-file "$NOTES"
fi
rm -f "$NOTES"
gh release view "$TAG" --json url -q .url
