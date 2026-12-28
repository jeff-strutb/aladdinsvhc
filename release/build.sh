#!/bin/sh
# release/build.sh: build the downloads: the finished game for each system, with none of the cartridge's data in it. The
# player's ROM is asked for on the first launch (native/setup). Runs on a Mac.
#
#   release/build.sh [macos] [windows] [linux]      (none named: all)
#
#   build/release/dist/
#     Aladdin-VERSION-macOS.zip             Aladdin.app, universal, signed and notarized
#     Aladdin-VERSION-Windows.zip           a folder with Aladdin.exe, x64
#     Aladdin-VERSION-Linux-x86_64.tar.gz   a folder with the program Aladdin
#     Aladdin-VERSION-Linux-arm64.tar.gz
#     REV                                       the commit they are all from (empty: not all)
#     NOT-READY                                 why they are not to be published; not there when they are
#
# It is built from a commit laid out in build/release/tree, never from the files being worked on, and from the commit of
# nativeshvc that release/ENGINE names, laid out in build/release/engine. Every program is looked through before it is
# packaged: check_payload.py finds none of the cartridge's data in it, and check_starts.py nothing that starts another
# program.
#
#   env: REV        the commit (default HEAD)
#        CLEAN=1    compile everything again, not only what changed since the last run
#        NSHVC      nativeshvc's checkout (default ../nativeshvc), 6.37 or later
#        ROM        your ROM (default "reference/aladdin/Aladdin (USA).sfc"): to check the data's MD5, and for check_payload.py
#        MAC_IDENTITY     what signs the Mac's app (default: the Developer ID Application certificate, by its
#                         fingerprint); "-": nothing but the machine's own mark
#        NOTARIZE=1       the Mac's app is notarized, sent to Apple with the account Xcode is signed in to (Xcode, Settings,
#                         Accounts); without it it is not, and macOS stops the player
#        LINUX_HOST, LINUX_KEEP   the Linux machine (default strutb@192.168.1.23) and the folder on it (aladdin-release)
#        AT_ONCE    systems built at the same time (default 3)
#
#        LLVM       llvm-nm's and llvm-readobj's folder (default: Homebrew's llvm)
#
# Needs Xcode, cmake, ninja, mingw-w64, llvm, the Vulkan headers, and for Linux a Linux machine over ssh
# (release/linux/build-linux.sh says what it needs on it). The game has no shaders of its own; the engine's are in it.
set -e
WANT=" $* "
[ $# -gt 0 ] || WANT=" macos windows linux "
for a in "$@"; do
    case $a in macos|windows|linux) ;; *) echo "build.sh: macos, windows or linux (got $a)" >&2; exit 2;; esac
done
want() { case $WANT in *" $1 "*) return 0;; *) return 1;; esac; }
cd "$(dirname "$0")/.."
ROOT=$PWD
B=$ROOT/build/release
DIST=$B/dist
TREE=$B/tree
ENGINE=$B/engine
LOG=$B/log
MAC_IDENTITY=${MAC_IDENTITY:-E9985B2397FCF7554ACB8A8EC73B3F4F292C92B1}      # Developer ID Application: Strut B, LLC
NSHVC=$(cd "${NSHVC:-../nativeshvc}" && pwd)
ROM=${ROM:-"$ROOT/reference/aladdin/Aladdin (USA).sfc"}
[ -f "$ROM" ] || { echo "build.sh: no ROM at $ROM (ROM)" >&2; exit 1; }
LLVM=${LLVM:-$(brew --prefix)/opt/llvm/bin}
[ -x "$LLVM/llvm-readobj" ] || { echo "build.sh: no llvm-readobj in $LLVM (LLVM)" >&2; exit 1; }

# ---- the source, and the engine's ----------------------------------------------------------------
[ -z "$CLEAN" ] || rm -rf "${B:?}/tree" "${B:?}/engine" "${B:?}"/game-*
rm -rf "${LOG:?}"
mkdir -p "$DIST" "$LOG"
lay() {     # REPOSITORY COMMIT DIR: the commit's files into DIR, where only what differs is written, and so compiled again
    rm -rf "${B:?}/new"
    mkdir -p "$B/new" "$3"
    git -C "$1" archive "$2" | tar -x -C "$B/new"
    rsync -rlp --checksum --delete --exclude /build "$B/new/" "$3/"
    rm -rf "${B:?}/new"
}
REV=$(git rev-parse "${REV:-HEAD}^{commit}")
lay "$ROOT" "$REV" "$TREE"
cd "$TREE"
NSHVC_REV=$(cat release/ENGINE)
lay "$NSHVC" "$NSHVC_REV" "$ENGINE"
number() { sed -n "s/^#define NSHVC_VERSION_$1 *//p" "$ENGINE/include/nshvc/nshvc.h"; }
[ $(($(number MAJOR) * 1000 + $(number MINOR))) -ge 6037 ] || { echo "build.sh: nativeshvc 6.37 or later is needed (release/ENGINE)" >&2; exit 1; }
VERSION=$(cat release/VERSION)
case $VERSION in [0-9]*.[0-9]*) ;; *) echo "build.sh: release/VERSION is like 1.2 (got $VERSION)" >&2; exit 2;; esac
export VERSION
NAME=Aladdin-$VERSION
PRODUCT="Aladdin"
echo "$PRODUCT $VERSION, from $REV, on nativeshvc $(number MAJOR).$(number MINOR).$(number PATCH)"

# ---- the data, once: is it what the game expects? --------------------------------------------------
cc -O1 -Inative/aladdin/src -Inative/setup -Inative/setup/convert "-I$ENGINE/include" -o "$B/convert" native/setup/convert/*.c \
    native/aladdin/src/data/store.c native/aladdin/src/data/pool.c native/setup/md5.c
"$B/convert" "$ROM" "$B/game.dat" > "$B/data_md5.h"
grep -E 'ALADDIN_DATA_(MD5|SIZE)' native/setup/convert/data_md5.h | cmp -s - "$B/data_md5.h" ||
    { echo "build.sh: the converter makes other data than native/setup/convert/data_md5.h names ($B/data_md5.h)" >&2; exit 1; }

# ---- the game, for every system ----------------------------------------------------------------------
# game NAME CMAKE-ARGS...: in a folder of its own, all it says in a file
AT_ONCE=${AT_ONCE:-3}
JOBS=$((($(sysctl -n hw.ncpu) + AT_ONCE - 1) / AT_ONCE))
game() {
    name=$1; shift
    if ! { cmake -S native/aladdin -B "$B/game-$name" -G Ninja -DCMAKE_BUILD_TYPE=Release -DNSHVC_ROOT="$ENGINE" \
               "-DCMAKE_C_FLAGS=-ffile-prefix-map=$B/=" "$@" &&
           cmake --build "$B/game-$name" -j $JOBS; } > "$LOG/$name.log" 2>&1; then
        grep -E "error|Error" "$LOG/$name.log" | head -20 >&2
        echo "build.sh: $name did not build ($LOG/$name.log)" >&2
        return 1
    fi
    echo "built $name"
}
mac() { game macos-$1 -DNSHVC_HOST=macos -DNSHVC_RENDER=metal -DCMAKE_OSX_ARCHITECTURES=$1 -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 "-DCMAKE_OBJC_FLAGS=-ffile-prefix-map=$B/="; }
windows() { game windows -DNSHVC_HOST=windows -DNSHVC_RENDER=d3d12 -DCMAKE_SYSTEM_NAME=Windows \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres; }
# on the Linux machine, against Ubuntu 22.04's C library
linux() {
    H=${LINUX_HOST:-strutb@192.168.1.23} W=${LINUX_KEEP:-aladdin-release}
    if ! { ssh -o BatchMode=yes "$H" "mkdir -p $W/src $W/nshvc $W/vk" &&
           rsync -a --delete --exclude /build --include /native/ --include '/native/aladdin/***' --include '/native/setup/***' --include '/release/***' \
               --exclude '*' "$TREE/" "$H:$W/src/" &&
           rsync -a --delete --exclude /build --exclude /docs "$ENGINE/" "$H:$W/nshvc/" &&
           rsync -aL --delete "$(brew --prefix)/include/vulkan" "$(brew --prefix)/include/vk_video" "$H:$W/vk/" &&
           ssh -o BatchMode=yes "$H" "sh $W/src/release/linux/build-linux.sh $W" &&
           rsync -a --delete "$H:$W/out-amd64/" "$B/game-linux-x86_64/" &&
           rsync -a --delete "$H:$W/out-arm64/" "$B/game-linux-arm64/"; } > "$LOG/linux.log" 2>&1; then
        tail -20 "$LOG/linux.log" >&2
        echo "build.sh: Linux did not build ($LOG/linux.log)" >&2
        return 1
    fi
    grep "needs glibc" "$LOG/linux.log"
}
LINES=$B/games.txt
{
    if want macos; then echo "mac arm64"; echo "mac x86_64"; fi
    ! want windows || echo "windows"
} > "$LINES"
# AT_ONCE of them side by side; Linux beside them, on its own machine
rm -f "$B/failed"
! want linux || { linux || echo linux >> "$B/failed"; } &
i=0
while [ $i -lt "$AT_ONCE" ]; do
    awk -v n="$AT_ONCE" -v i=$i 'NR % n == i' "$LINES" | while read -r what arch; do
        "$what" $arch < /dev/null || echo "$what $arch" >> "$B/failed"
    done &
    i=$((i + 1))
done
wait
[ ! -f "$B/failed" ] || exit 1

# ---- packaged ----------------------------------------------------------------------------------------
P=$B/packed                             # what goes into the downloads, in the open: what is looked through
if [ -d "$P" ] && [ -n "$(find "$P" -type d \( -name saves -o -name saves.old \) | head -1)" ]; then
    echo "build.sh: a game was played from $P and its saves are there; move them away first" >&2
    exit 1
fi
rm -rf "${P:?}"
mkdir -p "$P"
WHY=                                    # why they are not to be published
why() { WHY="$WHY$1
"; echo "build.sh: $1" >&2; }
[ $# = 0 ] || why "not all of them"

readme() {      # README.txt of a folder: for Windows and Linux. PROGRAM NEEDS OWN-FOLDER
    cat <<EOF
ALADDIN $VERSION

$2

Start "$1". The first time, it asks for your own ROM of the Super Nintendo cartridge,
Aladdin (USA), .sfc or .smc, checks it by MD5
(8e00910312b30663768d907114d301c2) and makes the game's data from it, in the folder "data"
here. The ROM is asked for once: it is not needed after that, and you can archive or
remove it.

A keyboard or a game controller plays. Escape, or a controller's Start, opens the menu,
which shows and changes what every key and button does, saves, and loads. F11 or Alt+Enter
switches between full screen and a window.

YOUR SAVES
Your saved games and settings are in the folder "saves" here. Deleting this folder deletes
them.

A NEW VERSION
Unpack it over this folder, and it goes on with your data and saves. Or unpack it somewhere
else and start it once BEFORE you delete this folder: it copies both from here.

A GAME MADE BY ALADDIN BUILDER
Unpack this over its folder, or start this one once while the old one is still there: it
copies your saves. The old ones, in "save", stay as they are. If it does not find them, copy
what is in the old game's folder "save" into "saves" here.

If this folder cannot be written, the data and the saves are in
$3 until it can.
EOF
}

APP="$P/macos/$PRODUCT.app"
if want macos; then
    mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
    M=aladdin.app/Contents
    lipo -create "$B/game-macos-arm64/$M/MacOS/aladdin" "$B/game-macos-x86_64/$M/MacOS/aladdin" -output "$APP/Contents/MacOS/$PRODUCT"
    strip -S "$APP/Contents/MacOS/$PRODUCT"
    cp "$B/game-macos-arm64/$M/Resources/AppIcon.icns" "$APP/Contents/Resources/"
    sed "s/@VERSION@/$VERSION/g" release/macos-Info.plist > "$APP/Contents/Info.plist"
    plutil -lint -s "$APP/Contents/Info.plist"
    printf 'APPL????' > "$APP/Contents/PkgInfo"
    if [ "$MAC_IDENTITY" = - ]; then
        why "the Mac's app is not signed (MAC_IDENTITY)"
        codesign --force --sign - "$APP"
    else
        codesign --force --sign "$MAC_IDENTITY" --options runtime --timestamp "$APP"
    fi
    codesign --verify --deep --strict "$APP"
fi
if want windows; then
    F="$P/windows/$PRODUCT"
    mkdir -p "$F"
    x86_64-w64-mingw32-strip -o "$F/$PRODUCT.exe" "$B/game-windows/aladdin.exe"
    readme "$PRODUCT.exe" "For Windows 10 or later, 64-bit, with a graphics driver for Direct3D 12 or 11." \
        '%APPDATA%\aladdin' | sed 's/$/\r/' > "$F/README.txt"
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        F="$P/linux-$ARCH/$PRODUCT"
        mkdir -p "$F"
        cp "$B/game-linux-$ARCH/aladdin" "$F/$PRODUCT"
        cp "$B/game-linux-$ARCH/icon.png" "$B/game-linux-$ARCH/icon.argb" "$F/"
        chmod 755 "$F/$PRODUCT"
        readme "$PRODUCT" "For Linux with glibc 2.35 or later, X11 or XWayland and a Vulkan driver; GTK 3 for the first launch." \
            '~/.local/share/aladdin' > "$F/README.txt"
    done
fi

# ---- looked through -------------------------------------------------------------------------------------
rm -f "$B/failed"
for d in "$P"/*; do
    n=$(basename "$d")
    { python3 release/check_payload.py "$ROM" native/aladdin/tools/assets.csv "$B/game.dat" "$d" > "$LOG/check-$n.log" 2>&1 &&
          python3 release/check_starts.py "$LLVM" "$d" >> "$LOG/check-$n.log" 2>&1 || echo "$n" >> "$B/failed"
      sed "s/^/$n: /" "$LOG/check-$n.log"; } &
done
wait
[ ! -f "$B/failed" ] || { echo "build.sh: not packaged" >&2; exit 1; }

# the Mac's app sent to Apple's notary service and fetched back with its ticket, into notary/done: as an archive Xcode
# would make, which it sends with the Apple account it is signed in to, so no password or key is kept for this
notarize() {
    W=$B/notary
    AR="$W/aladdin.xcarchive"
    rm -rf "${W:?}"
    mkdir -p "$AR/Products/Applications"
    ditto "$APP" "$AR/Products/Applications/Aladdin.app"
    TEAM=$(codesign -dvv "$APP" 2>&1 | sed -n 's/^TeamIdentifier=//p')
    HEAD='<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>'
    cat > "$AR/Info.plist" <<EOF
$HEAD
<key>ApplicationProperties</key><dict>
<key>ApplicationPath</key><string>Applications/Aladdin.app</string>
<key>CFBundleIdentifier</key><string>com.strutb.aladdin</string>
<key>CFBundleShortVersionString</key><string>$VERSION</string>
<key>CFBundleVersion</key><string>$VERSION</string>
<key>Team</key><string>$TEAM</string>
</dict>
<key>ArchiveVersion</key><integer>2</integer>
<key>CreationDate</key><date>$(date -u +%Y-%m-%dT%H:%M:%SZ)</date>
<key>Name</key><string>Aladdin</string>
<key>SchemeName</key><string>Aladdin</string>
</dict></plist>
EOF
    cat > "$W/options.plist" <<EOF
$HEAD
<key>method</key><string>developer-id</string>
<key>destination</key><string>upload</string>
<key>teamID</key><string>$TEAM</string>
<key>signingStyle</key><string>manual</string>
<key>signingCertificate</key><string>$MAC_IDENTITY</string>
</dict></plist>
EOF
    xcodebuild -exportArchive -archivePath "$AR" -exportOptionsPlist "$W/options.plist" -exportPath "$W/sent" || return 1
    for n in $(seq 1 60); do            # (usually a minute; it fails until Apple has answered)
        xcodebuild -exportNotarizedApp -archivePath "$AR" -exportPath "$W/done" && return 0
        sleep 10
    done
    return 1
}

# ---- the downloads ----------------------------------------------------------------------------------------
drop() { rm -f "${DIST:?}"/Aladdin-*-"$1"; }      # (an earlier version's)
if want macos; then
    drop macOS.zip
    Z=$DIST/$NAME-macOS.zip
    if [ -n "$NOTARIZE" ] && [ "$MAC_IDENTITY" != - ]; then
        notarize > "$LOG/notary.log" 2>&1 || { tail -30 "$LOG/notary.log" >&2; echo "build.sh: not notarized ($LOG/notary.log)" >&2; exit 1; }
        APP="$B/notary/done/$PRODUCT.app"
        codesign --verify --deep --strict "$APP"
        xcrun stapler validate -q "$APP"
        echo "notarized"
    else
        why "the Mac's app is not notarized (NOTARIZE=1)"
    fi
    ditto -c -k --norsrc --noextattr --noacl --keepParent "$APP" "$Z"      # (no ._ files: it unpacks whole with any tool)
fi
if want windows; then
    drop Windows.zip
    (cd "$P/windows" && zip -qrX "$DIST/$NAME-Windows.zip" "$PRODUCT")
fi
if want linux; then
    for ARCH in x86_64 arm64; do
        drop Linux-$ARCH.tar.gz
        COPYFILE_DISABLE=1 tar --no-xattrs --no-mac-metadata --uid 0 --gid 0 --uname root --gname root -czf "$DIST/$NAME-Linux-$ARCH.tar.gz" \
            -C "$P/linux-$ARCH" "$PRODUCT"
    done
fi
if [ $# = 0 ]; then echo "$REV" > "$DIST/REV"; else : > "$DIST/REV"; fi
if [ -n "$WHY" ]; then printf '%s' "$WHY" > "$DIST/NOT-READY"; else rm -f "$DIST/NOT-READY"; fi
ls -la "$DIST"
