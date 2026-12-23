#!/usr/bin/env bash
# shellcheck disable=SC2016  # qmake and make expand the variables in their arguments.
set -euo pipefail

preview=$(cd -- "$(dirname -- "$0")" && pwd)
repo=$(dirname -- "$preview")
build="$preview/work/engines-build"
engines="$preview/work/engines"
mkdir -p -- "$build"/{lib,tmp} "$engines"
export TMPDIR="$build/tmp"
exec 9>"$build/build.lock"
flock 9

# No hand-written input checklist decides freshness here: the fast path IS
# the dependency graph of the real build. The upstream Qt backend is
# transformed into a patched copy by rtl-backend.py, which rewrites a file
# only when its content actually changes, so the timestamps make(1) compares
# are honest; the same holds for the content-compared Lexilla.cxx filter
# below. An unchanged run is then a quick make no-op covering EVERY real
# input — Scintilla core/UI headers and sources, the lexers, the lexlib,
# boostregex, the build files and this transformation — while a changed or
# corrupted input simply rebuilds exactly what the graph says. Nothing is
# ever stamped ready: an interrupted or failed run leaves no marker that a
# later run could mistake for completion, and the flock above serializes
# concurrent invocations.
backend="$repo/scintilla/qt/ScintillaEditBase"

# Patched copy of the Qt backend: the .pro references ../../src and
# ../../include, mirrored here with symlinks to the untouched upstream.
mirror="$build/scintilla-mirror"
mkdir -p -- "$mirror/qt"
ln -sfnT -- "$repo/scintilla/src" "$mirror/src"
ln -sfnT -- "$repo/scintilla/include" "$mirror/include"
python3 "$preview/rtl-backend.py" "$backend" "$mirror/qt/ScintillaEditBase"

if ! qmake=$(command -v qmake6 || command -v qmake-qt6); then
	printf '%s\n' 'Install Qt 6 qmake and the Qt Widgets and Core5Compat development files.' >&2
	exit 1
fi

# The object directories are versioned by everything that shapes the compile
# commands: qmake/make do not rebuild existing objects when only flags change,
# and the C++ standard itself lives in the upstream .pro/makefile (5.7.0/5.6.0
# moved the build to C++20 without touching any object input), so a flag or
# input edit must meet a fresh directory exactly once — afterwards the
# unchanged incremental profile stays the fast make no-op of the dependency
# graph above. The fingerprint covers the transformed .pro, the lexilla
# makefile and this script (home of every -after/override flag); a comment-only
# edit of this script costs one full rebuild, which is the conservative
# direction. Stale versioned directories are pure regenerated cache inside
# engines-build — never user data — and are cleaned here so the cache does
# not grow without bound; a cache being rebuilt is NOT deleted under a
# concurrent run because the flock above serializes every invocation.
fingerprint() {
	sha256sum -- "$@" | sha256sum | cut -c1-12
}
qtfp=$(fingerprint "$mirror/qt/ScintillaEditBase/ScintillaEditBase.pro" "$preview/build-engines.sh")
qtdir="$build/qt-O2-$qtfp"
for stale in "$build"/qt-O2 "$build"/qt-O2-*; do
	if [[ -e $stale && $stale != "$qtdir" ]]; then
		rm -rf -- "$stale"
	fi
done
mkdir -p -- "$qtdir"

qt_args=()
if [[ -n ${NPP_QT_CORE5COMPAT_INCLUDE:-} ]]; then
	if [[ ! -r "$NPP_QT_CORE5COMPAT_INCLUDE/QTextCodec" ]]; then
		printf 'Expected QTextCodec in NPP_QT_CORE5COMPAT_INCLUDE=%s\n' "$NPP_QT_CORE5COMPAT_INCLUDE" >&2
		exit 1
	fi
	if [[ ! -r "$("$qmake" -query QT_INSTALL_LIBS)/libQt6Core5Compat.so.6" ]]; then
		printf 'Missing libQt6Core5Compat.so.6 for %s\n' "$qmake" >&2
		exit 1
	fi
	headers=$(cd -- "$NPP_QT_CORE5COMPAT_INCLUDE" && pwd)
	mkdir -p -- "$qtdir/compat-sdk"
	ln -sfnT -- "$headers" "$qtdir/compat-sdk/QtCore5Compat"
	qt_args=('QT -= core5compat' 'INCLUDEPATH += $$quote($$OUT_PWD/compat-sdk/QtCore5Compat) $$quote($$OUT_PWD/compat-sdk)'
		'LIBS += $$quote($$[QT_INSTALL_LIBS]/libQt6Core5Compat.so.6)')
fi

cd -- "$qtdir"
ln -sfnT -- "$repo/boostregex" boostregex
"$qmake" "$mirror/qt/ScintillaEditBase/ScintillaEditBase.pro" -after \
	'DESTDIR = ../lib' 'QMAKE_CXXFLAGS_RELEASE = -O2' 'QMAKE_CXXFLAGS += -include stdint.h' \
	'DEFINES += SCI_OWNREGEX BOOST_REGEX_STANDALONE' \
	'INCLUDEPATH += $$quote($$OUT_PWD/boostregex)' \
	'SOURCES += $$quote($$OUT_PWD/boostregex/BoostRegExSearch.cxx) $$quote($$OUT_PWD/boostregex/UTF8DocumentIterator.cxx)' \
	"${qt_args[@]}"
make -j"${JOBS:-4}"

lexfp=$(fingerprint "$repo/lexilla/src/makefile" "$preview/build-engines.sh")
lexdir="$build/lexilla-$lexfp"
for stale in "$build"/lexilla "$build"/lexilla-*; do
	if [[ -e $stale && $stale != "$lexdir" ]]; then
		rm -rf -- "$stale"
	fi
done
mkdir -p -- "$lexdir/src"
cd -- "$lexdir/src"
ln -sfnT -- "$repo/scintilla" ../../scintilla
for dir in include lexlib lexers; do
	ln -sfnT -- "$repo/lexilla/$dir" "../$dir"
done
ln -sfnT -- "$repo/lexilla/src/deps.mak" deps.mak
# The fork's user-defined lexer includes windows.h. Filter just its registry entry in this copy.
sed '/\blmUserDefine\b/d' "$repo/lexilla/src/Lexilla.cxx" > Lexilla.pending
if ! cmp -s Lexilla.pending Lexilla.cxx; then
	mv -f -- Lexilla.pending Lexilla.cxx
else
	rm -f -- Lexilla.pending
fi
make -j"${JOBS:-4}" -f "$repo/lexilla/src/makefile" \
	'LEXERS=$(filter-out LexUser.cxx,$(notdir $(wildcard ../lexers/Lex*.cxx)))' \
	'CPPFLAGS=-include stdint.h' CXXFLAGS=-O0 DIR_BIN=../../lib ../../lib/liblexilla.so

for lib in libScintillaEditBase.so.5 liblexilla.so; do
	if ! cmp -s -- "$build/lib/$lib" "$engines/$lib"; then
		install -m755 -- "$build/lib/$lib" "$build/$lib.ready"
		mv -fT -- "$build/$lib.ready" "$engines/$lib"
	fi
done
ln -sfnT libScintillaEditBase.so.5 "$engines/libScintillaEditBase.so"
printf 'Built editor libraries in %s\n' "$engines"
