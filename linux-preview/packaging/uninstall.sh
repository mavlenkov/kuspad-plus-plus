#!/usr/bin/env bash
# Remove exactly the files recorded by install.sh in the package manifest.
# User settings, sessions, backups and projects under ~/.config/kuspad-plus-plus
# are never removed, and neither is any file that does not belong to the package
# payload: foreign files in a shared prefix are outside the manifest by design.
# Shared freedesktop caches are regenerated, never deleted.
set -euo pipefail

prefix="$HOME/.local"
destdir=""
while [[ $# -gt 0 ]]; do
	case "$1" in
		--prefix) prefix=$2; shift 2;;
		--destdir) destdir=$2; shift 2;;
		*) echo "unknown option: $1" >&2; exit 1;;
	esac
done

target="$destdir$prefix"
list="$target/lib/kuspad-plus-plus/install-manifest.txt"
if [[ ! -f "$list" ]]; then
	echo "no install manifest at $list - nothing to remove" >&2
	exit 1
fi

# Compute the owned directories FIRST: the manifest itself is a payload file
# and disappears in the removal loop below, so it cannot be re-read afterwards.
dirs=$(
	while read -r entry; do
		case "$entry" in
			lib/kuspad-plus-plus/*)
				dir=$(dirname -- "$entry")
				while :; do
					printf '%s\n' "$dir"
					[[ $dir == lib/kuspad-plus-plus ]] && break
					case "$dir" in lib/kuspad-plus-plus/*) ;; *) break;; esac
					dir=$(dirname -- "$dir")
				done;;
			share/doc/kuspad-plus-plus/*)
				printf '%s\n' share/doc/kuspad-plus-plus;;
		esac
	done < "$list" | sort -ur
)

# Entries are relative paths recorded at install time; only paths inside the
# package's own footprint are accepted, everything else is skipped.
while read -r entry; do
	case "$entry" in
		lib/kuspad-plus-plus/*|bin/kuspad-plus-plus|share/applications/kuspad-plus-plus.desktop|share/icons/hicolor/*/apps/kuspad-plus-plus.png|share/mime/packages/kuspad-plus-plus.xml|share/doc/kuspad-plus-plus/*)
			rm -f -- "$target/$entry";;
	esac
done < "$list"

# Drop only directories owned by this installation and only when empty: every
# parent directory of a payload entry inside the package footprint, deepest
# first (reverse lexicographic order places children before their parents).
# Derived from the manifest itself, so a payload layout change never leaves
# empty husks like functionList/ or themes/ behind; foreign files keep their
# directories alive because rmdir only succeeds on empty ones.
while read -r dir; do
	[[ -n $dir ]] && rmdir -- "$target/$dir" 2>/dev/null || true
done <<< "$dirs"

# Shared caches are regenerated to drop our entries; the cache files themselves
# belong to the prefix, not to this package.
if command -v update-desktop-database >/dev/null && [[ -d "$target/share/applications" ]]; then
	update-desktop-database "$target/share/applications" 2>/dev/null || true
fi
if command -v update-mime-database >/dev/null && [[ -d "$target/share/mime" ]]; then
	update-mime-database "$target/share/mime" 2>/dev/null || true
fi
if command -v gtk-update-icon-cache >/dev/null && [[ -d "$target/share/icons/hicolor" ]]; then
	gtk-update-icon-cache -q "$target/share/icons/hicolor" 2>/dev/null || true
fi
echo "Removed installed files. User settings and sessions in ~/.config/kuspad-plus-plus were kept."
