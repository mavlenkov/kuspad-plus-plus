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

# The manifest is the deletion authority, so a corrupted or hostile one must
# never cause ANY removal outside the package payload. EVERYTHING is validated
# before the first mutation — a single bad entry refuses the whole run with
# nothing deleted:
#   * the manifest itself must not be a symlink, and no intermediate component
#     of its path inside the prefix may be one either;
#   * every entry must be a relative path without empty, "." or ".." components
#     and must match the package footprint exactly — absolute or otherwise
#     disallowed paths refuse the run instead of being silently skipped;
#   * no intermediate component of an entry inside the prefix may be a symlink
#     (an attacker- or accident-planted link would redirect the removal outside
#     the package). The FINAL component may legitimately be the package's own
#     symlink (bin/kuspad-plus-plus): rm never follows final links, it removes
#     the link itself.
refuse() {
	echo "refusing uninstall: $1" >&2
	exit 1
}

shape_ok() {
	case "$1" in
		lib/kuspad-plus-plus/*|bin/kuspad-plus-plus|share/applications/kuspad-plus-plus.desktop|share/icons/hicolor/*/apps/kuspad-plus-plus.png|share/mime/packages/kuspad-plus-plus.xml|share/doc/kuspad-plus-plus/*) return 0;;
	esac
	return 1
}

components_clean() {
	# Reject absolute paths, empty components (leading/trailing/double slash),
	# and "." or ".." in any component position (whole, prefix, middle, suffix).
	case "$1" in
		/*|*//*|*/) return 1;;
		.|..|./*|../*|*/.|*/..|*/./*|*/../*) return 1;;
	esac
	return 0
}

no_intermediate_symlink() {
	# Walk every component of the relative path except the final one inside
	# the target; any symlink there redirects removal outside the package.
	local rest=$1 part path="$target"
	while [[ $rest == */* ]]; do
		part=${rest%%/*}
		path="$path/$part"
		rest=${rest#*/}
		[[ -L $path ]] && return 1
		[[ -e $path ]] || return 0  # nothing below a missing component can exist
	done
	return 0
}

components_clean "lib/kuspad-plus-plus/install-manifest.txt" || refuse "internal manifest path shape"
[[ -L $list ]] && refuse "manifest $list is a symlink"
no_intermediate_symlink "lib/kuspad-plus-plus/install-manifest.txt" || \
	refuse "an intermediate component of the manifest path inside the prefix is a symlink"

# Structural integrity of the deletion authority itself, byte-exact — bash
# command substitution silently DROPS NUL bytes, so none of this may use $():
#   * non-empty — an empty manifest would "succeed" having removed nothing;
#   * no NUL bytes anywhere — they smuggle textual differences past read;
#   * the final byte is exactly 0a — a truncated final line is never iterated
#     by read at all and would leave a half-install behind;
#   * the final line is the mandatory self-entry exactly as install.sh writes
#     it (printf '%s\n%s\n' "$payload" "$manifest_rel") — a tear at a line
#     boundary cannot masquerade as a complete manifest.
[[ -s $list ]] || refuse "manifest is empty"
cmp -s -- "$list" <(LC_ALL=C tr -d '\000' < "$list") || refuse "manifest contains NUL bytes"
[[ $(tail -c 1 -- "$list" | od -An -tx1 | tr -d ' \n') == "0a" ]] || refuse "manifest truncated: final byte is not LF"
[[ $(tail -n 1 -- "$list") == "lib/kuspad-plus-plus/install-manifest.txt" ]] || \
	refuse "manifest truncated or foreign: final entry is not the manifest itself"

while read -r entry; do
	[[ -z $entry ]] && refuse "empty entry in the manifest"
	components_clean "$entry" || refuse "entry with absolute, empty, . or .. components: $entry"
	shape_ok "$entry" || refuse "entry outside the package footprint: $entry"
	no_intermediate_symlink "$entry" || refuse "intermediate symlink inside the prefix for: $entry"
	# A real directory passes every textual check above, but rm -f on it errors
	# out mid-loop — tearing the removal in half. Refuse it up front; a final
	# symlink is never a problem because rm unlinks the link itself.
	[[ -d $target/$entry && ! -L $target/$entry ]] && refuse "entry is a directory, not a payload file: $entry"
done < "$list"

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
