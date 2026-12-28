#!/bin/sh
# data.sh BIN: the game's data ready for a check's runs of BIN, side by side: made from the ROM the first time, in BIN's
# own folder (native/setup/setup.h), or in ALADDIN_DATADIR where that is set. ROM is the player's, by default
# reference/aladdin/Aladdin (USA).sfc. It says the folder of game.dat; of a build up to 1.06, which has it beside itself or
# in its app and is told so by PORT_RESDIR, that one.
bin=$1
at=$(cd "$(dirname "$bin")" && pwd)
top=$(cd "$(dirname "$0")/../.." && pwd)
for d in "$at/../Resources" "$at"; do
    [ ! -f "$d/game.dat" ] || { (cd "$d" && pwd); exit 0; }
done
tmp=$(mktemp -d)
"$at/$(basename "$bin")" --headless --updates 1 --rom "${ROM:-$top/reference/aladdin/Aladdin (USA).sfc}" > /dev/null 2> "$tmp/err" ||
    { cat "$tmp/err" >&2; rm -rf "$tmp"; exit 1; }
rm -rf "$tmp"
case $at in
    */Contents/MacOS) beside=$(cd "$at/../../.." && pwd)/"Aladdin Data" ;;
    *) [ "$(uname)" = Darwin ] && beside="$at/Aladdin Data" || beside=$at ;;
esac
echo "${ALADDIN_DATADIR:-$beside/data}"
