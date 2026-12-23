#!/usr/bin/env bash
set -euo pipefail

preview=$(cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(dirname -- "$preview")
work="$preview/work/language-check"
engines="$preview/work/engines"
mkdir -p "$work/tmp" "$work/cache" "$work/config"
install -d -m 700 "$work/runtime"
export TMPDIR="$work/tmp"
. "$preview/tests/desktop-isolation.sh"
npp_isolate_begin "$work"
trap 'npp_isolate_end' EXIT
if [[ ! -e "$engines/libScintillaEditBase.so" || ! -e "$engines/liblexilla.so" ]]; then
    "$preview/build-engines.sh"
fi
# The generic User-Defined caption lookup needs the real nativeLang catalog:
# ui-language.h falls back to <applicationDirPath>/ui-languages.rcc, which the
# standalone binary directory does not carry.
[[ -e "$preview/work/ui-languages.rcc" ]] || python3 "$preview/ui-language-data.py"
export NPP_UI_CATALOGS="$preview/work/ui-languages.rcc"
python3 "$preview/language-data.py" > "$work/language-data.inc"
pkg-config --cflags --libs Qt6Widgets Qt6Xml > "$work/qt.flags"
c++ -std=c++20 -fPIC -DSCINTILLA_QT=1 -include cstdint -include cstring \
    -I"$preview" -I"$work" -I"$repo/scintilla/include" -I"$repo/scintilla/src" \
    -I"$repo/scintilla/qt/ScintillaEditBase" -I"$repo/lexilla/include" -I"$repo/lexilla/lexlib" \
    "$preview/tests/languages.cpp" "$repo/lexilla/lexers/LexUser.cxx" "$repo/lexilla/lexlib"/*.cxx \
    @"$work/qt.flags" -L"$engines" -lScintillaEditBase -llexilla \
    "-Wl,-rpath,\$ORIGIN/../engines" -o "$work/test-languages"
export QT_QPA_PLATFORM=offscreen QT_QPA_PLATFORMTHEME=generic XDG_CURRENT_DESKTOP=generic
"$work/test-languages" "$repo"
# Stage 74 rework: lexer termination scenarios run in a dedicated process
# under a hard timeout — a regression to unbounded scanning fails the suite
# here instead of hanging it (acceptance defect 3).
timeout 20s "$work/test-languages" "$repo" bsl-hang
