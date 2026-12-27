#!/usr/bin/env bash
set -euo pipefail
preview=$(cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(dirname -- "$preview")
probe=${1:-documents}
"$preview/run.sh" --build-only
case_dir=$(mktemp -d -- "$preview/work/documents.XXXXXX")
# Tearing down the print scheduler must reap the python supervisor and,
# through it, the private cupsd child before the case directory is removed —
# otherwise cupsd is still writing its spool while rm walks the tree.
# `wait` after an intentional TERM reports the death we asked for, so its
# status is not an error to propagate; the termination itself is what matters.
# Returns nonzero when the supervisor did not finish cleanly: a nonzero exit
# of the supervisor itself means the private queue died unexpectedly mid-test
# and the print evidence is not trustworthy, and a supervisor still alive past
# the bounded watch means the directory cleanup would race cupsd writes.
stop_scheduler() {
    [[ -n ${scheduler_pid:-} ]] || return 0
    local rc=0
    if kill -0 "$scheduler_pid" 2>/dev/null; then
        kill "$scheduler_pid" 2>/dev/null
    fi
    # Reap before returning, so the case directory is removed only after cupsd
    # finished writing. In a normal exit `wait` blocks until the supervisor is
    # gone; while the shell itself is dying of a signal it may return early, so
    # a bounded reactive watch covers the gap. The watch ends as soon as the
    # process is gone or a zombie (zombies still answer kill -0), never after a
    # fixed delay.
    wait "$scheduler_pid" 2>/dev/null || rc=$?
    for _ in $(seq 1 200); do
        stat=$(cat "/proc/$scheduler_pid/stat" 2>/dev/null) || break
        rest=${stat##*) }
        [[ ${rest:0:1} == Z ]] && break
        sleep 0.05
    done
    if stat=$(cat "/proc/$scheduler_pid/stat" 2>/dev/null); then
        rest=${stat##*) }
        [[ ${rest:0:1} != Z ]] && rc=1
    fi
    scheduler_pid=
    return $rc
}
trap 'npp_isolate_end; stop_scheduler || true; if [[ -n ${park_child_pid:-} ]]; then kill -9 "$park_child_pid" 2>/dev/null || true; wait "$park_child_pid" 2>/dev/null || true; fi; rm -rf -- "$case_dir"' EXIT
. "$preview/tests/desktop-isolation.sh"
# binary-clipboard proves the cross-process X11 clipboard on the private Xvfb
# the supervisor then owns. editor-context can opt into the same desktop for
# real XTest right-button input; every other probe is offscreen.
isolation_mode=offscreen
if [[ ($probe == system-tray || $probe == binary-clipboard || $probe == bsl-language || $probe == platform-language || ($probe == editor-context && "${NPP_CONTEXT_DESKTOP:-}" == x11) || ($probe == searching && "${NPP_SEARCHING_DESKTOP:-}" == x11) || ($probe == document-peeker && "${NPP_PEEKER_DESKTOP:-}" == x11)) ]] && command -v Xvfb >/dev/null; then
    isolation_mode=x11
fi
# The KDE file dialog probes run under the real minimal window manager of
# the user's desktop: without one the activation of a re-presented dialog is
# at the mercy of bare X11 focus semantics and the immediate confirming
# input never reaches the platform — the proven fasttype stall.
if [[ $probe == platform-language && $isolation_mode == x11 ]]; then
    npp_isolate_begin "$case_dir" "$isolation_mode" kwin
else
    npp_isolate_begin "$case_dir" "$isolation_mode"
fi
export TMPDIR="$case_dir"
if [[ ($probe == system-tray || $probe == editor-context || $probe == find-in-tabs || $probe == searching || $probe == document-peeker || $probe == bsl-language) && $isolation_mode == x11 ]]; then
    export QT_QPA_PLATFORM=xcb
    [[ $probe == editor-context ]] && export NPP_CONTEXT_XDOTOOL=1
else
    export QT_QPA_PLATFORM=offscreen
fi
export QT_QPA_PLATFORMTHEME=generic
unset NPP_PREVIEW_SNAPSHOT
probe_flags=()
if [[ $probe == binary-asis || $probe == data-safety || $probe == autocompletion || $probe == style-configurator || $probe == mute-sounds || $probe == backup-on-save || $probe == run || $probe == document-list || $probe == windows-dialog || $probe == window-order-session || $probe == file-status || $probe == monitoring || $probe == new-document || $probe == hash-tools || $probe == about-tools || $probe == search-extras || $probe == find-in-tabs || $probe == macros || $probe == document-map || $probe == function-list || $probe == character-panel || $probe == user-defined-languages || $probe == shortcut-mapper || $probe == indentation || $probe == language-menu || $probe == auto-insert || $probe == delimiter || $probe == searching || $probe == recent-history || $probe == default-directory || $probe == smart-highlight || $probe == tag-match || $probe == clickable-link || $probe == performance || $probe == long-lines || $probe == editing1 || $probe == editing2 || $probe == margins || $probe == document-peeker || $probe == short-title || $probe == dark-mode || $probe == platform-language ]]; then
    pkg-config --cflags --libs Qt6Test > "$case_dir/qt-test.flags"
    probe_flags+=("@$case_dir/qt-test.flags")
fi
if [[ $probe == system-tray ]]; then
    pkg-config --cflags --libs Qt6Test Qt6DBus > "$case_dir/qt-test.flags"
    probe_flags=("@$case_dir/qt-test.flags")
fi
if [[ $probe == print ]]; then
    pkg-config --cflags --libs Qt6PrintSupport > "$case_dir/qt-print.flags"
    probe_flags+=("@$case_dir/qt-print.flags")
fi
if [[ $probe == about-tools ]]; then
    # Expected engine pair read straight from the upstream version.txt files of
    # this tree — deliberately NOT from the product's own bridge-version.inc,
    # so the probe compares two independent derivations of the same fact.
    # Independent of run.sh on purpose: own extraction, own validation. The
    # upstream format contract is exactly three digits (570 means 5.7.0) —
    # anything else fails the probe build loudly instead of comparing garbage.
    engine_version() {
        local raw
        read -r raw < "$1"
        if [[ ! $raw =~ ^[0-9]{3}$ ]]; then
            printf 'expected exactly 3 digits in %s, got <%s>\n' "$1" "$raw" >&2
            exit 1
        fi
        printf '%s.%s.%s' "${raw:0:1}" "${raw:1:1}" "${raw:2:1}"
    }
    test_sciver=$(engine_version "$repo/scintilla/version.txt")
    test_lexver=$(engine_version "$repo/lexilla/version.txt")
    probe_flags+=("-DNPP_TEST_SCINTILLA_VERSION=\"$test_sciver\"" "-DNPP_TEST_LEXILLA_VERSION=\"$test_lexver\"")
fi
c++ -std=c++20 -fPIC -shared -Wall -Wextra -DSCINTILLA_QT=1 \
    -I"$repo/scintilla/qt/ScintillaEditBase" -I"$repo/scintilla/include" -I"$repo/scintilla/src" -I"$repo/lexilla/include" -I"$repo/lexilla/lexlib" \
    -I"$repo/PowerEditor/src" -I"$preview" -I"$preview/work" "$preview/tests/$probe.cpp" "@$preview/work/qt-widgets.flags" "${probe_flags[@]}" -o "$case_dir/test.so"
cd -- "$case_dir"
printf '\xFF\xFE\x2F\x04\x3C\xD8\x0D\xDF\x0D\x00\x0A\x00' > unicode.txt
touch second.txt
# ld.so treats spaces in LD_PRELOAD as separators even when the shell quotes the path.
probe_env=(env LD_LIBRARY_PATH="$case_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" LD_PRELOAD=test.so)
if [[ $probe == function-list ]]; then
    # Behavioural fixtures: two syntax families, Unicode identifiers, false
    # declarations inside comments and strings.
    cat > "классы.cpp" <<'CPPX'
#include <cstdio>
// class Fake { void notReal(); }
/* int ghostFunc() { return 0; } */
class Метео {
public:
	void измерить() { }
	int температура() const { return 1; }
};
struct Station {
	void read() { }
	void читать() { }
};
class Ελληνικά {
public:
	void μέτρο() { }
};
class  {
public:
	void () { }
};
static void helper() { }
int main() { return 0; }
const char *s = "void inString() { }";
CPPX
    cat > "датчики.py" <<'PYX'
# комментарий с ложным def призрак():
class Датчик:
	def измерить(self):
		return 1
	def имя(self):
		return "датчик"

def читать(путь):
	return open(путь)

def alpha():
	pass
PYX
    printf 'plain text without any parser association\n' > plain.txt
    # A large python document: thousands of functions, proves no crash and a
    # bounded parse time.
    python3 - <<'PYFIX'
with open("большой.py", "w", encoding="utf-8") as out:
    for i in range(4000):
        out.write(f"def функция_{i:04}(аргумент):\n    return аргумент + {i}\n\n")
PYFIX
    for language in english russian; do
        timeout 30s "${probe_env[@]}" PREVIEW_FL_STAGE=behave NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "классы.cpp" "датчики.py" plain.txt
    done
    timeout 40s "${probe_env[@]}" PREVIEW_FL_STAGE=big NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession "большой.py"

    # The original command-line language route: getLangIDFromStr resolves the
    # hidden embedded-JavaScript name "javascript" before the standalone
    # javascript.js row, and the Function List then sees all 18 fixture
    # entries. The extension-detection route of an adjacent .js file remains
    # covered by the same real executable and visible tree comparison.
    mkdir -p jscli
    cp -- "$repo/PowerEditor/Test/FunctionList/javascript/unitTest" jscli/unitTest
    cp -- "$repo/PowerEditor/Test/FunctionList/javascript/unitTest" jscli/unitTest.js
    cp -- "$repo/PowerEditor/Test/FunctionList/javascript/unitTest.expected.result" jscli/expected-cli.json
    python3 - <<'JSEXPECTED'
import json
from pathlib import Path
expected = json.loads(Path("jscli/expected-cli.json").read_text(encoding="utf-8-sig"))
expected["root"] = "unitTest.js"
Path("jscli/expected-extension.json").write_text(json.dumps(expected, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
JSEXPECTED
    timeout 30s "${probe_env[@]}" PREVIEW_FL_STAGE=cli-javascript PREVIEW_FL_ROUTE=cli \
        PREVIEW_FL_EXPECTED=jscli/expected-cli.json NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession -ljavascript jscli/unitTest
    timeout 30s "${probe_env[@]}" PREVIEW_FL_STAGE=cli-javascript PREVIEW_FL_ROUTE=extension \
        PREVIEW_FL_EXPECTED=jscli/expected-extension.json NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession jscli/unitTest.js

    # The user profile functionList directory wins over the installed rules
    # for its language; every other language keeps the installed definition.
    ovrcfg="$case_dir/ovrcfg"
    user_rules="$ovrcfg/kuspad-plus-plus/functionList"
    mkdir -m 700 -p "$user_rules"
    cat > "$user_rules/python.xml" <<'OVRX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<functionList>
		<parser displayName="Python" id="python_syntax" commentExpr="">
			<function mainExpr="^##\x20\K[^\r\n]+">
				<functionName>
					<nameExpr expr=".*" />
				</functionName>
			</function>
		</parser>
	</functionList>
</NotepadPlus>
OVRX
    printf '## MARKER-CUSTOM-RULE\ndef alpha():\n    pass\n' > "замена.py"
    printf 'int installedAlpha() { return 0; }\n' > "установленный.cpp"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$ovrcfg" PREVIEW_FL_STAGE=override NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession "замена.py" "установленный.cpp"

    # Layout boundary of the original in ordinary and temporary windows.
    cfg="$case_dir/flcfg"
    mkdir -m 700 -p "$cfg"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_FL_STAGE=layout NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" "классы.cpp"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_FL_STAGE=layout PREVIEW_FL_EXPECT_VISIBLE=1 NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_FL_STAGE=nosession-off NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession
    for language in english russian; do
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_FL_STAGE=layout PREVIEW_FL_EXPECT_VISIBLE=1 PREVIEW_FL_SET_KEEP=1 NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus"
    done
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_FL_STAGE=nosession-on NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession

    # Upstream fixture coverage: every language directory of
    # PowerEditor/Test/FunctionList with a unitTest pair is parsed through the
    # shipped definitions and the visible tree compared with the expected JSON.
    covered=0
    skipped=""
    for dir in "$repo/PowerEditor/Test/FunctionList"/*/; do
        name=$(basename -- "$dir")
        [[ $name == udl-* ]] && { skipped="$skipped $name(udl)"; continue; }
        [[ -f "$dir/unitTest" && -f "$dir/unitTest.expected.result" ]] || continue
        cov="$case_dir/cov-$name"
        mkdir -p "$cov"
        # The upstream harness generates the expected results from the CRLF
        # checkout of a Windows working copy; feeding the parser the same EOL
        # shape keeps zone-boundary artifacts (bash) and multi-line captures
        # (sql) byte-faithful to the reference environment.
        python3 -c "import sys; data = open(sys.argv[1], 'rb').read().replace(b'\r\n', b'\n'); open(sys.argv[2], 'wb').write(data.replace(b'\n', b'\r\n'))" "$dir/unitTest" "$cov/unitTest"
        cp -- "$dir/unitTest.expected.result" "$cov/expected.json"
        # The embedded-javascript directory exercises the parser association
        # the original reaches through the L_JS_EMBEDDED remap; the menu
        # language carrying it is the standalone javascript.js.
        langname="$name"
        [[ $name == javascript ]] && langname="javascript.js"
        if timeout 30s "${probe_env[@]}" PREVIEW_FL_STAGE=coverage PREVIEW_FL_LANG_NAME="$langname" \
            PREVIEW_FL_EXPECTED="$cov/expected.json" NPP_UI_LANGUAGE=english \
            "$preview/work/kuspad-plus-plus" -nosession "$cov/unitTest" > "$cov/out.log" 2>&1; then
            covered=$((covered + 1))
        else
            echo "COVERAGE-FAIL $name" >&2
            cat "$cov/out.log" >&2
            exit 1
        fi
    done
    # Byte-exact EOL sensitivity of the original Windows editor, confirmed by
    # its own export: the LF checkout of bash/unitTest produces six functions
    # and omits setenv, while the CRLF form above produces the seven entries
    # of the checked-in expected JSON. This is an original-engine boundary,
    # not a port normalization: compare the LF bytes against the independent
    # LF result as strictly as every other fixture.
    lf="$case_dir/cov-bash-lf"
    mkdir -p "$lf"
    cp -- "$repo/PowerEditor/Test/FunctionList/bash/unitTest" "$lf/unitTest"
    python3 - <<'LFEXPECTED' "$repo/PowerEditor/Test/FunctionList/bash/unitTest.expected.result" "$lf/expected.json"
import json, sys
from pathlib import Path
expected = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8-sig"))
expected["leaves"].remove("setenv")
Path(sys.argv[2]).write_text(json.dumps(expected, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
LFEXPECTED
    timeout 30s "${probe_env[@]}" PREVIEW_FL_STAGE=coverage PREVIEW_FL_LANG_NAME=bash \
        PREVIEW_FL_EXPECTED="$lf/expected.json" NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession "$lf/unitTest" > "$lf/out.log" 2>&1 || {
            echo "COVERAGE-FAIL bash-lf" >&2
            cat "$lf/out.log" >&2
            exit 1
        }
    echo "PASS coverage bash LF original boundary"
    echo "PASS coverage languages: $covered${skipped:+ skipped:$skipped}"
    exit 0
fi

if [[ $probe == document-map ]]; then
    python3 - <<'FIXTURE'
from pathlib import Path
for title, seed in [("Первый.txt", 3), ("Второй.txt", 11)]:
    lines = [("line " + str(i) + " " + ("mn" if i < 100 else "+") * (1 + (i * seed) % 58)) for i in range(560)]
    lines[115] += "\0with tail"
    Path(title).write_bytes(b"\xef\xbb\xbf" + "\r\n".join(lines).encode())
    Path("код.cpp").write_bytes(
        "// комментарий образца\n"
        "class Образец {\n"
        "public:\n"
        "\tint поле = 42;\n"
        "\tvoid метод() {\n"
        "\t\tif (поле) {\n"
        "\t\t\tполе = 7;\n"
        "\t\t}\n"
        "\t}\n"
        "\tconst char *текст = \"строка\";\n"
        "};\n".encode())
# Long lines that wrap into several sublines at ordinary editor widths; the
# wrap divergence between the editor and the miniature is what the document
# map navigation must survive. One more file is a single huge logical line.
wrap_lines = []
for i in range(900):
    wrap_lines.append("line-%04d " % i + "wrapping-words-fill-the-visual-line-with-more-text-" * 8 + " tail-%04d" % i)
Path("перенос.txt").write_bytes("\n".join(wrap_lines).encode() + b"\n")
Path("одна-строка.txt").write_bytes(("single-logical-line-segment-" * 1100).encode())
# Exact replica of the acceptance fixture: deep wrapping, CRLF, BOM — heavy
# enough for the initial reflow to still be in flight at the Ctrl+End below.
# Since stage 96 the stock Scintilla monospaced fast path measures pure-ASCII
# monospace text arithmetically — no ASCII fixture can ever rewrap slowly
# again, however large. The caret-watch race is content-independent, so the
# heavy copies carry the same shape in cyrillic: non-ASCII text genuinely
# takes the general measurement path (AllGraphicASCII fails), exactly like
# real cyrillic user documents. Measured on the accelerated build: essentially
# all wrapping of a scrolled-to document happens inside the synchronous burst
# of the scroll itself — the idle wrapper barely advances deep lines while the
# harness pumps events — so no fixture volume can keep the reflow running past
# the keypress, and the in-flight proof does not rely on that: it captures the
# freshly-reset heights before Ctrl+End and the burst movement after it. The
# volume — ten times the original 1100-line shape — keeps the burst itself a
# genuine multi-hundred-millisecond measurement, so the caret watch inside the
# keypress processing is as real as in the original acceptance race.
doc_lines = [("%04d  " % i) + "документация " * (72 + i % 5) + str(i) for i in range(5500)]
Path("карта-конец.txt").write_bytes(b"\xef\xbb\xbf" + "\r\n".join(doc_lines).encode())
# Three byte-identical copies: each caret-watch negative control needs its own
# pristine heavy document, because a once-measured document rewraps too fast
# for the reflow to still be in flight at the Ctrl+End.
Path("карта-конец-2.txt").write_bytes(b"\xef\xbb\xbf" + "\r\n".join(doc_lines).encode())
Path("карта-конец-3.txt").write_bytes(b"\xef\xbb\xbf" + "\r\n".join(doc_lines).encode())
Path("карта-конец-4.txt").write_bytes(b"\xef\xbb\xbf" + "\r\n".join(doc_lines).encode())
FIXTURE
    for clone in no yes; do
        for language in english russian; do
            timeout 150s "${probe_env[@]}" PREVIEW_MAP_STAGE=operate PREVIEW_MAP_CLONE="$clone" NPP_UI_LANGUAGE="$language" \
                "$preview/work/kuspad-plus-plus" -multiInst -nosession "Первый.txt" "Второй.txt" "код.cpp" "перенос.txt" "одна-строка.txt" "карта-конец.txt" "карта-конец-2.txt" "карта-конец-3.txt" "карта-конец-4.txt"
        done
    done
    # The docking boundary of the original on ordinary and temporary windows,
    # each chain in its own profile: ordinary open/verify, temporary with
    # keep off, ordinary again (layout preserved), keep on, temporary again;
    # plus the fresh-profile chain whose first-ever run is the temporary one.
    for language in english russian; do
        cfg="$case_dir/mapcfg-$language"
        mkdir -m 700 -p "$cfg"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MAP_STAGE=layoutopen NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" "Первый.txt"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MAP_STAGE=layoutverify NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MAP_STAGE=tempoff NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -nosession
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MAP_STAGE=layoutverify PREVIEW_MAP_SET_KEEP=1 NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MAP_STAGE=tempon NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -nosession
        fresh="$case_dir/mapfresh-$language"
        mkdir -m 700 -p "$fresh"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$fresh" PREVIEW_MAP_STAGE=freshtemp NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -nosession
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$fresh" PREVIEW_MAP_STAGE=layoutverify NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus"
    done
    exit 0
fi
if [[ $probe == window-order-session ]]; then
    mkdir -p kuspad-plus-plus
    printf '[Backup]\nIntervalSeconds=1\n' > kuspad-plus-plus/kuspad-plus-plus.ini
    touch -d '@1700000000.123456800' second.txt
    touch -d '@1700000000.123456700' unicode.txt
    timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE=english "$preview/work/kuspad-plus-plus" second.txt unicode.txt
    timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE=english PREVIEW_TEST_RESTART=1 "$preview/work/kuspad-plus-plus"
    exit 0
fi
if [[ $probe == dock-layout ]]; then
    for stage in save isolated keep-document keep-clipboard restore closed; do
        args=()
        case $stage in isolated|keep-document) args=(-nosession) ;; esac
        timeout 30s "${probe_env[@]}" PREVIEW_DOCK_STAGE="$stage" NPP_UI_LANGUAGE=english \
            "$preview/work/kuspad-plus-plus" "${args[@]}"
    done
    exit 0
fi
if [[ $probe == platform-language ]]; then
    mkdir -p -m 700 home
    # The KDE platformtheme probe keeps its own per-probe profile home and
    # desktop identity; the private runtime, bus and scrubbed session come
    # from the shared isolation — short enough for every socket already.
    export XDG_CACHE_HOME="$case_dir/home/.cache" XDG_DATA_HOME="$case_dir/home/.local/share" XDG_STATE_HOME="$case_dir/home/.local/state"
    export XDG_CURRENT_DESKTOP=KDE QT_QPA_PLATFORMTHEME=kde GVFS_DISABLE_FUSE=1
    for language in english russian; do
        desktop=ru_RU
        [[ $language == english ]] || desktop=en_US
        timeout 20s env HOME="$case_dir/home" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop" \
            NPP_UI_LANGUAGE="$language" "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    # The live EN→RU switch on the same private KDE session: a native chooser
    # is opened before and after the in-place language switch.
    timeout 25s env HOME="$case_dir/home" "${probe_env[@]}" LC_ALL=en_US.UTF-8 LANGUAGE=en_US         NPP_UI_LANGUAGE=english PREVIEW_PLATFORM_LIVE=first-use "$preview/work/kuspad-plus-plus" -nosession second.txt
    timeout 25s env HOME="$case_dir/home" "${probe_env[@]}" LC_ALL=en_US.UTF-8 LANGUAGE=en_US         NPP_UI_LANGUAGE=english PREVIEW_PLATFORM_LIVE=after-open "$preview/work/kuspad-plus-plus" -nosession second.txt
    # Stage 141: Shift at the confirming click of Save a Copy As through the
    # REAL native KDE KFileWidget opens and activates the written copy.
    for language in english russian; do
        desktop=ru_RU
        [[ $language == english ]] || desktop=en_US
        timeout 25s env HOME="$case_dir/home" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop" \
            NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_COPYOPEN=1 "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    # Stage 142a: a manually typed extension through the REAL native KDE
    # KFileWidget survives verbatim — no filter auto-switch mangling — and
    # the visible platform auto-extension checkbox is the authoritative
    # append state.
    # Stage 143c: the profile carries the collision user defined languages —
    # "Python file extra" extends the builtin label, "Python file" duplicates
    # it exactly — so every save case runs with the ambiguous rows present,
    # and the copyudl case picks the duplicate row itself.
    mangleudl="$case_dir/home/.config/kuspad-plus-plus/userDefineLangs"
    mkdir -p -m 700 "$mangleudl"
    cat > "$mangleudl/pyprefix.xml" <<'UDLPYPREFIX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file extra" ext="pyu" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPYPREFIX
    cat > "$mangleudl/pydup.xml" <<'UDLPYDUP'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file" ext="pdup" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPYDUP
    for language in english russian; do
        desktop=ru_RU
        [[ $language == english ]] || desktop=en_US
        # xcb with the real KFileWidget is the confirmed regression desktop —
        # offscreen only where no Xvfb exists at all.
        mangling_qpa=offscreen
        [[ $isolation_mode == x11 ]] && mangling_qpa=xcb
        timeout 160s env HOME="$case_dir/home" QT_QPA_PLATFORM="$mangling_qpa" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop" \
            NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_MANGLING=1 PREVIEW_FASTTYPE_SKIP=2,3 "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    # The immediate Save/Cancel rounds of the fast-retype probe run as separate
    # process starts with a clean profile each — the confirmed shape of the
    # passing external fastcheck: no accumulated platform state, no zombie
    # platform dialogs of the earlier scenarios inside the probe process.
    for language in english russian; do
        desktop=ru_RU
        [[ $language == english ]] || desktop=en_US
        for round in 2 3; do
            fasthome="$case_dir/home-fast$round-$language"
            mkdir -p -m 700 "$fasthome"
            # A fresh Xvfb+KWin session per round start — the exact shape of the
            # passing external fastcheck: no aged compositor, no leftover X11
            # state of the earlier probes, separate process with a clean profile.
            npp_isolate_end
            npp_isolate_begin "$case_dir" "$isolation_mode" kwin
            # A clean working directory per round too: the fasttype probe must
            # not depend on the file leftovers of the earlier scenarios.
            fastdir="$case_dir/fastdir$round-$language"
            mkdir -p "$fastdir"
            touch "$fastdir/second.txt"
            echo "fasttype isolated round $round $language starting"
            (cd -- "$fastdir" && timeout 150s env HOME="$fasthome" XDG_CACHE_HOME="$fasthome/.cache" XDG_DATA_HOME="$fasthome/.local/share" XDG_STATE_HOME="$fasthome/.local/state" \
                QT_QPA_PLATFORM="$mangling_qpa" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop" \
                NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_MANGLING=1 PREVIEW_FASTTYPE_ONLY="$round" "$preview/work/kuspad-plus-plus" -nosession second.txt)
            echo "fasttype isolated round $round $language rc=$?"
        done
    done
    # Stage 143: fileOpen of the original through the real dialog of both
    # platform shapes — the fixture profile carries the cpp user extension
    # zzopenx in stylers.xml and the mini user defined language.
    for shape in kde generic; do
        for language in english russian; do
            # The filter contract is language-independent — the localized
            # shapes of the Open button are covered once each.
            [[ $shape-$language != kde-russian && $language == russian ]] && continue
            desktop=ru_RU
            [[ $language == english ]] || desktop=en_US
            opencfg="$case_dir/opencfg-$shape-$language"
            mkdir -p -m 700 "$opencfg/kuspad-plus-plus/userDefineLangs"
            cp -- "$preview/work/stylers.xml" "$opencfg/kuspad-plus-plus/stylers.xml"
            python3 - "$opencfg/kuspad-plus-plus/stylers.xml" <<'PYOPENEXT'
import sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
data = data.replace('<LexerType name="cpp" desc="C++" ext=""', '<LexerType name="cpp" desc="C++" ext="zzopenx"', 1)
path.write_text(data, encoding="utf-8")
PYOPENEXT
            cat > "$opencfg/kuspad-plus-plus/userDefineLangs/mini.xml" <<'UDLMINI'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="mini" ext="mini" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLMINI
            openhome="$case_dir/home-open-$shape-$language"
            mkdir -p -m 700 "$openhome"
            npp_isolate_end
            npp_isolate_begin "$case_dir" "$isolation_mode" kwin
            opendir="$case_dir/opendir-$shape-$language"
            mkdir -p "$opendir"
            touch "$opendir/second.txt"
            opentheme=kde
            [[ $shape == kde ]] || opentheme=
            # The Qt generic shape runs offscreen: on bare xcb without the kde
            # theme the portal/gtk fallback is environment-dependent, while the
            # widget dialog under test is the identical Qt code either way.
            openqpa="$mangling_qpa"
            [[ $shape == kde ]] || openqpa=offscreen
            echo "openfilters $shape $language starting"
            (cd -- "$opendir" && timeout 90s env HOME="$openhome" XDG_CONFIG_HOME="$opencfg" XDG_CACHE_HOME="$openhome/.cache" XDG_DATA_HOME="$openhome/.local/share" XDG_STATE_HOME="$openhome/.local/state" \
                QT_QPA_PLATFORM="$openqpa" QT_QPA_PLATFORMTHEME="$opentheme" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop" \
                NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_OPENFILTERS=1 "$preview/work/kuspad-plus-plus" -nosession second.txt)
            echo "openfilters $shape $language rc=$?"
        done
        # Stage 143a: the onPreFileOk typed-name completion of fileOpen — bare
        # name + filter opens the existing file by Return and by the Open
        # button, All types literal, explicit extension and navigation
        # verbatim. Same isolation shape as the filter contract above.
        for language in english russian; do
            [[ $shape-$language != kde-russian && $language == russian ]] && continue
            desktop=ru_RU
            [[ $language == english ]] || desktop=en_US
            appendcfg="$case_dir/appendcfg-$shape-$language"
            mkdir -p -m 700 "$appendcfg/kuspad-plus-plus/userDefineLangs"
            # Stage 143c: user defined languages whose names collide with the
            # builtin Python filter label — one extends it ("Python file
            # extra"), one duplicates it exactly ("Python file"). Their rows
            # must resolve to their OWN first extension positionally.
            cat > "$appendcfg/kuspad-plus-plus/userDefineLangs/pyprefix.xml" <<'UDLPYPREFIX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file extra" ext="pyu" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPYPREFIX
            cat > "$appendcfg/kuspad-plus-plus/userDefineLangs/pydup.xml" <<'UDLPYDUP'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file" ext="pdup" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPYDUP
            appendhome="$case_dir/home-append-$shape-$language"
            mkdir -p -m 700 "$appendhome"
            npp_isolate_end
            npp_isolate_begin "$case_dir" "$isolation_mode" kwin
            appenddir="$case_dir/appenddir-$shape-$language"
            mkdir -p "$appenddir"
            touch "$appenddir/second.txt"
            appendtheme=kde
            [[ $shape == kde ]] || appendtheme=
            # Stage 143c: both shapes run on the real xcb windowing path of
            # the isolation — the typechange verification needs the genuine
            # focus transfer of the combo pick, which the offscreen platform
            # cannot perform (its completion popup hangs as the active window
            # and blocks every synthetic focus move). The widget dialog under
            # test is the identical Qt code; the desktop identity is neutral
            # so no platform theme is auto-loaded.
            appendqpa="$mangling_qpa"
            appenddesktop=KDE
            [[ $shape == kde ]] || appenddesktop=generic
            echo "openappend $shape $language starting"
            (cd -- "$appenddir" && timeout 280s env XDG_CURRENT_DESKTOP="$appenddesktop" HOME="$appendhome" XDG_CONFIG_HOME="$appendcfg" XDG_CACHE_HOME="$appendhome/.cache" XDG_DATA_HOME="$appendhome/.local/share" XDG_STATE_HOME="$appendhome/.local/state"                 QT_QPA_PLATFORM="$appendqpa" QT_QPA_PLATFORMTHEME="$appendtheme" "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop"                 NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_OPENAPPEND=1 "$preview/work/kuspad-plus-plus" -nosession second.txt)
            echo "openappend $shape $language rc=$?"
        done
        # Stage 143d: the keyboard filter pick of the native KDE save dialog —
        # the exact confirmed reproduction (combo focus, popup, End, Return on
        # the single user defined language row): the pick must stick, the
        # OnTypeChange of the original replaces the hand-typed extension, the
        # wildcard leaves the name untouched, and the bare retyped name lands
        # with the first extension of the PICKED filter. The bug was native
        # KDE only — the generic shape passes inherently — so kde shape only.
        if [[ $shape == kde ]]; then
            for language in english russian; do
                desktop=ru_RU
                [[ $language == english ]] || desktop=en_US
                pickcfg="$case_dir/pickcfg-$language"
                mkdir -p -m 700 "$pickcfg/kuspad-plus-plus/userDefineLangs"
                cp -- "$preview/work/stylers.xml" "$pickcfg/kuspad-plus-plus/stylers.xml"
                cat > "$pickcfg/kuspad-plus-plus/userDefineLangs/pfx.xml" <<'UDLPFX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file extra" ext="pfx" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPFX
                pickhome="$case_dir/home-pick-$language"
                mkdir -p -m 700 "$pickhome"
                npp_isolate_end
                npp_isolate_begin "$case_dir" "$isolation_mode" kwin
                pickdir="$case_dir/pickdir-$language"
                mkdir -p "$pickdir"
                touch "$pickdir/original.txt"
                echo "pickudl $language starting"
                (cd -- "$pickdir" && timeout 150s env XDG_CURRENT_DESKTOP=KDE HOME="$pickhome" XDG_CONFIG_HOME="$pickcfg" XDG_CACHE_HOME="$pickhome/.cache" XDG_DATA_HOME="$pickhome/.local/share" XDG_STATE_HOME="$pickhome/.local/state"                     QT_QPA_PLATFORM="$mangling_qpa" QT_QPA_PLATFORMTHEME=kde "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop"                     NPP_UI_LANGUAGE="$language" PREVIEW_PLATFORM_PICKUDL=1 "$preview/work/kuspad-plus-plus" -nosession original.txt)
                echo "pickudl $language rc=$?"
            done
        fi
    done
    # The widget dialog is the only form where the product owns the append
    # checkbox — the empty-name half of the OnTypeChange contract (the box
    # stays off when nothing was replaced) is observable only there. The
    # native KDE box re-checks itself inside the pick cascade whatever the
    # product does — proven by the evaluation-time trace.
    genpickcfg="$case_dir/pickcfg-generic"
    mkdir -p -m 700 "$genpickcfg/kuspad-plus-plus/userDefineLangs"
    cp -- "$preview/work/stylers.xml" "$genpickcfg/kuspad-plus-plus/stylers.xml"
    cat > "$genpickcfg/kuspad-plus-plus/userDefineLangs/pfx.xml" <<'UDLPFXG'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="Python file extra" ext="pfx" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLPFXG
    genpickhome="$case_dir/home-pick-generic"
    mkdir -p -m 700 "$genpickhome"
    npp_isolate_end
    npp_isolate_begin "$case_dir" "$isolation_mode" kwin
    genpickdir="$case_dir/pickdir-generic"
    mkdir -p "$genpickdir"
    touch "$genpickdir/original.txt"
    echo "pickudl generic starting"
    (cd -- "$genpickdir" && timeout 150s env XDG_CURRENT_DESKTOP=generic HOME="$genpickhome" XDG_CONFIG_HOME="$genpickcfg" XDG_CACHE_HOME="$genpickhome/.cache" XDG_DATA_HOME="$genpickhome/.local/share" XDG_STATE_HOME="$genpickhome/.local/state"                     QT_QPA_PLATFORM="$mangling_qpa" QT_QPA_PLATFORMTHEME= "${probe_env[@]}" LC_ALL=en_US.UTF-8 LANGUAGE=en_US                     NPP_UI_LANGUAGE=english PREVIEW_PLATFORM_PICKUDL_GENERIC=1 "$preview/work/kuspad-plus-plus" -nosession original.txt)
    echo "pickudl generic rc=$?"
    # Stage 145: path-carrying typed input through the native KDE save dialog —
    # KDE derives and appends its own extension even for absolute or
    # relative-with-directory input (the proven tabwrite.pdf.p write-off-target),
    # the product recovery must land the write at the typed path byte-exact.
    # QTest typing is ASCII-only and the project tree is Cyrillic, so the
    # absolute-path rounds target a self-created ASCII directory in /tmp —
    # removed by this very script right after the rounds.
    pathsave_area=$(mktemp -d -- /tmp/npppathsave.XXXXXX)
    for language in english russian; do
        desktop=ru_RU
        [[ $language == english ]] || desktop=en_US
        pathhome="$case_dir/home-pathsave-$language"
        mkdir -p -m 700 "$pathhome"
        npp_isolate_end
        npp_isolate_begin "$case_dir" "$isolation_mode" kwin
        pathsavedir="$case_dir/pathsavedir-$language"
        mkdir -p "$pathsavedir"
        printf 'SOURCE-BYTES-LINE-one\nLINE-two\n' > "$pathsavedir/second.txt"
        echo "pathsave $language starting"
        (cd -- "$pathsavedir" && timeout 150s env XDG_CURRENT_DESKTOP=KDE HOME="$pathhome" XDG_CONFIG_HOME="$case_dir/home/.config" XDG_CACHE_HOME="$pathhome/.cache" XDG_DATA_HOME="$pathhome/.local/share" XDG_STATE_HOME="$pathhome/.local/state"             QT_QPA_PLATFORM="$mangling_qpa" QT_QPA_PLATFORMTHEME=kde "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop"             NPP_UI_LANGUAGE="$language" PREVIEW_PATHSAVE_ABSDIR="$pathsave_area" PREVIEW_PLATFORM_PATHSAVE=1 "$preview/work/kuspad-plus-plus" -nosession second.txt)
        echo "pathsave $language rc=$?"
        # Stage 145b: the verbatim standalone blocker — the FIRST dialog of a
        # pristine process, typed sub.dir/copy.pdf, only the foreign decoy
        # present, dirty buffer, confirmed by Space on the focused Save
        # button and by its Alt accelerator. Both SIGSEGVed the platform
        # before the confirming-path coverage (proven rc=139 on the pre-fix
        # library) — the multi-round state never reproduces the shape.
        for single_method in space alt; do
            singlehome="$case_dir/home-pathsingle-$single_method-$language"
            mkdir -p -m 700 "$singlehome"
            npp_isolate_end
            npp_isolate_begin "$case_dir" "$isolation_mode" kwin
            singledir="$case_dir/pathsingledir-$single_method-$language"
            mkdir -p "$singledir/sub.dir"
            printf 'SOURCE-BYTES-LINE-one\nLINE-two\n' > "$singledir/second.txt"
            echo "pathsave-single $single_method $language starting"
            (cd -- "$singledir" && timeout 150s env XDG_CURRENT_DESKTOP=KDE HOME="$singlehome" XDG_CONFIG_HOME="$case_dir/home/.config" XDG_CACHE_HOME="$singlehome/.cache" XDG_DATA_HOME="$singlehome/.local/share" XDG_STATE_HOME="$singlehome/.local/state"             QT_QPA_PLATFORM="$mangling_qpa" QT_QPA_PLATFORMTHEME=kde "${probe_env[@]}" LC_ALL="$desktop.UTF-8" LANGUAGE="$desktop"             NPP_UI_LANGUAGE="$language" PREVIEW_PATHSAVE_ABSDIR="$pathsave_area" PREVIEW_PATHSAVE_SINGLE="$single_method" PREVIEW_PLATFORM_PATHSAVE=1 "$preview/work/kuspad-plus-plus" -nosession second.txt)
            echo "pathsave-single $single_method $language rc=$?"
        done
    done
    # The navigation fidelity of the snap-time normalization: after navigating
    # inside the dialog the relative input must resolve against the REAL
    # navigated directory — a wrong base would silently write into the initial
    # one. No localization surface — the probe never meets a captioned question.
    navhome="$case_dir/home-navrepro"
    mkdir -p -m 700 "$navhome"
    npp_isolate_end
    npp_isolate_begin "$case_dir" "$isolation_mode" kwin
    navdir="$case_dir/navdir"
    mkdir -p "$navdir/navA/inner"
    touch "$navdir/original.txt"
    echo "navrepro english starting"
    (cd -- "$navdir" && timeout 150s env XDG_CURRENT_DESKTOP=KDE HOME="$navhome" XDG_CACHE_HOME="$navhome/.cache" XDG_DATA_HOME="$navhome/.local/share" XDG_STATE_HOME="$navhome/.local/state"         QT_QPA_PLATFORM="$mangling_qpa" QT_QPA_PLATFORMTHEME=kde "${probe_env[@]}" LC_ALL=en_US.UTF-8 LANGUAGE=en_US         NPP_UI_LANGUAGE=english PREVIEW_PLATFORM_NAVREPRO=1 "$preview/work/kuspad-plus-plus" -nosession original.txt)
    echo "navrepro english rc=$?"
    rm -rf -- "$pathsave_area"
    exit 0
fi
if [[ $probe == new-document ]]; then
    for language in english russian german; do
        export NPP_UI_LANGUAGE="$language" XDG_CONFIG_HOME="$case_dir/$language"
        mkdir -m 700 "$XDG_CONFIG_HOME"
        for stage in setup restart; do
            timeout 30s "${probe_env[@]}" LC_ALL=C.UTF-8 PREVIEW_NEW_DOCUMENT_STAGE="$stage" "$preview/work/kuspad-plus-plus" -nosession
        done
    done
    if [[ $(LC_ALL=ru_RU.cp1251 locale charmap 2>/dev/null) == CP1251 ]]; then
        mkdir -m 700 "$case_dir/ansi"
        timeout 30s "${probe_env[@]}" LC_ALL=ru_RU.cp1251 NPP_UI_LANGUAGE=russian XDG_CONFIG_HOME="$case_dir/ansi" \
            PREVIEW_NEW_DOCUMENT_STAGE=ansi "$preview/work/kuspad-plus-plus" -nosession
    fi
    exit 0
fi
if [[ $probe == editor-context ]]; then
    custom_xml='<NotepadPlus><ScintillaContextMenu><Item MenuEntryName="Edit" MenuItemName="Paste"/><Item MenuEntryName="Edit" MenuItemName="Cut"/><Item id="0"/><Item MenuEntryName="Edit" MenuItemName="Copy" ItemNameAs="Copy Alias"/><Item FolderName="Style all occurrences of token" TranslateID="contextMenu-styleAlloccurrencesOfToken" id="43022" ItemNameAs="Mark Alias"/><Item FolderName="Style all occurrences of token" TranslateID="contextMenu-styleAlloccurrencesOfToken" PluginEntryName="XML Tools" PluginCommandItemName="Pretty print" ItemNameAs="Pretty Alias"/><Item FolderName="Операции QA" MenuEntryName="Edit" MenuItemName="Delete" ItemNameAs="Delete Alias"/><Item id="0"/><Item MenuEntryName="Edit" MenuItemName="Undo"/><Item MenuEntryName="Edit" MenuItemName="Redo"/><Item MenuEntryName="Edit" MenuItemName="Select all"/></ScintillaContextMenu></NotepadPlus>'''
    reordered_xml='<NotepadPlus><ScintillaContextMenu><Item MenuEntryName="Edit" MenuItemName="Undo"/><Item MenuEntryName="Edit" MenuItemName="Paste"/><Item MenuEntryName="Edit" MenuItemName="Cut"/><Item id="0"/><Item MenuEntryName="Edit" MenuItemName="Copy" ItemNameAs="Copy Alias"/><Item FolderName="Style all occurrences of token" TranslateID="contextMenu-styleAlloccurrencesOfToken" id="43022" ItemNameAs="Mark Alias"/><Item FolderName="Style all occurrences of token" TranslateID="contextMenu-styleAlloccurrencesOfToken" PluginEntryName="XML Tools" PluginCommandItemName="Pretty print" ItemNameAs="Pretty Alias"/><Item FolderName="Операции QA" MenuEntryName="Edit" MenuItemName="Delete" ItemNameAs="Delete Alias"/><Item id="0"/><Item MenuEntryName="Edit" MenuItemName="Redo"/><Item MenuEntryName="Edit" MenuItemName="Select all"/></ScintillaContextMenu></NotepadPlus>'''
    reordered_b64=$(printf '%s' "$reordered_xml" | base64 -w0)
    binary=${NPP_CONTEXT_BINARY:-$preview/work/kuspad-plus-plus}
    for language in english russian; do
        export XDG_CONFIG_HOME="$case_dir/$language/настройки с пробелами"
        config="$XDG_CONFIG_HOME/kuspad-plus-plus"
        mkdir -p "$config"
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$language" PREVIEW_CONTEXT_STAGE=default             "$binary" -nosession second.txt unicode.txt
        printf '%s' "$custom_xml" > "$config/contextMenu.xml"
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$language" PREVIEW_CONTEXT_STAGE=custom NPP_CONTEXT_REORDERED_B64="$reordered_b64"             "$binary" -nosession second.txt unicode.txt
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$language" PREVIEW_CONTEXT_STAGE=restart             "$binary" -nosession second.txt unicode.txt
        broken_profile="$case_dir/$language/битый профиль"
        export XDG_CONFIG_HOME="$broken_profile"
        mkdir -p "$broken_profile/kuspad-plus-plus"
        printf '<NotepadPlus><ScintillaContextMenu>' > "$broken_profile/kuspad-plus-plus/contextMenu.xml"
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$language" PREVIEW_CONTEXT_STAGE=broken             "$binary" -nosession second.txt unicode.txt
    done
    unset XDG_CONFIG_HOME
    exit 0
fi
if [[ $probe == preferences-language || $probe == file-language || $probe == document-list || $probe == windows-dialog || $probe == clipboard-history || $probe == encodings || $probe == file-status || $probe == monitoring ]]; then
    languages=(english russian)
    if [[ $probe == preferences-language ]]; then
        languages+=(german welsh)
    fi
    for index in "${!languages[@]}"; do
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="${languages[index]}" PREVIEW_FILE_DETECTION_STAGE="$((index + 1))" \
            "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt
    done
    if [[ $probe == encodings && $(LC_ALL=ru_RU.cp1251 locale charmap 2>/dev/null) == CP1251 ]]; then
        timeout 30s "${probe_env[@]}" LC_ALL=ru_RU.cp1251 NPP_UI_LANGUAGE=russian PREVIEW_TEST_SYSTEM_ANSI=1 \
            "$preview/work/kuspad-plus-plus" -nosession second.txt
    fi
    if [[ $probe == encodings ]]; then
        # The MISC autodetect checkbox: both languages exercise the real control
        # on independent fresh profiles, then the english profile is restarted —
        # the ui stage leaves the box unchecked on purpose, so the persist stage
        # proves the off state and its behavior survive a restart.
        echofresh() { local d; d=$(mktemp -d -p "$case_dir" ecfg.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
        encfg_en=$(echofresh)
        encfg_ru=$(echofresh)
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$encfg_en" PREVIEW_ENCODING_STAGE=ui NPP_UI_LANGUAGE=english             "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$encfg_ru" PREVIEW_ENCODING_STAGE=ui NPP_UI_LANGUAGE=russian             "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$encfg_en" PREVIEW_ENCODING_STAGE=persist NPP_UI_LANGUAGE=english             "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt
    fi
    exit 0
fi
if [[ $probe == general-preferences ]]; then
    runp() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        [[ $# -gt 0 ]] || set -- second.txt unicode.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_GENERAL_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    fresh() { local d; d=$(mktemp -d -p "$case_dir" cfg.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    for language in english russian; do
        runp "$(fresh)" ui "$language"
    done
    # Category column width: real title-vs-viewport measurement in both
    # languages, the live language switch and an enlarged dialog font.
    for language in english russian; do
        runp "$(fresh)" categorywidth "$language"
    done
    # The same measurement with a large dialog font already saved in the
    # profile: the column must be sized from the font the polish actually
    # applies, not from the construction-time default.
    for language in english russian; do
        bigcfg=$(fresh)
        printf '[Interface]\nDialogFontSize=14\n' > "$bigcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        runp "$bigcfg" categorywidth "$language"
    done
    # Seeded hidden profile: the persisted configuration of the ui stage, as
    # if the user had checked every Hide box in the real dialog.
    hiddencfg=$(fresh)
    cat > "$hiddencfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideMenuBar=true
HideMenuRightShortcuts=true
HideStatusBar=true
INI
    runp "$hiddencfg" persist english
    fontcfg=$(fresh)
    runp "$fontcfg" fontset english
    runp "$fontcfg" fontverify english
    runp "$(fresh)" modes english
    # Modal/alien refusal, user-bound F10 precedence, root navigation — each on
    # its own seeded hidden profile because the persist stage restores the
    # visibility of the shared one at its end.
    guardcfg=$(fresh)
    cat > "$guardcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideMenuBar=true
INI
    runp "$guardcfg" modal-guard english
    navcfg=$(fresh)
    cat > "$navcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideMenuBar=true
INI
    runp "$navcfg" navigation english
    # Independent font halves: size-only and family-only profiles, each written
    # through the real controls and verified after the restart.
    sizecfg=$(fresh)
    runp "$sizecfg" fontset-size english
    runp "$sizecfg" fontverify-size english
    namecfg=$(fresh)
    runp "$namecfg" fontset-name english
    runp "$namecfg" fontverify-name english
    # A vanished family degrades to the system family, the size survives.
    boguscfg=$(fresh)
    cat > "$boguscfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
DialogFontName=NoSuchFamilyAnywhere123
DialogFontSize=12
INI
    runp "$boguscfg" fontverify-bogus english
    # Live visibility changes inside the special modes, both directions.
    runp "$(fresh)" modes-live english
    # Fast independent F10 presses toggle the loop; copies of one press don't.
    togglecfg=$(fresh)
    cat > "$togglecfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideMenuBar=true
INI
    runp "$togglecfg" f10-toggle english
    # A Scintilla-only F10 binding in a trusted shortcuts.xml: VK delivery.
    printf 'Первый
' > cyrillic.txt
    scicfg=$(fresh)
    cat > "$scicfg/kuspad-plus-plus/shortcuts.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<ScintillaKeys>
		<ScintillaKey ScintID="2306" menuCmdID="0" Ctrl="no" Alt="no" Shift="no" Key="121" />
	</ScintillaKeys>
</NotepadPlus>
XML
    scihash=$(sha256sum "$scicfg/kuspad-plus-plus/shortcuts.xml" | cut -d' ' -f1)
    printf '[Interface]
HideMenuBar=true
[run]
shortcutsTrustedHash=%s
' "$scihash" > "$scicfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runp "$scicfg" scintilla-f10 english cyrillic.txt
    # ini font sizes: invalid 99 falls back to the system size, valid unlisted
    # 13 applies — displayed truth and settings integrity in both.
    for bad in 99 13; do
        badcfg=$(fresh)
        printf '[Interface]
DialogFontSize=%s
' "$bad" > "$badcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        runp "$badcfg" font-invalid english
    done
    # Zoom punctuation keys survive the F-key VK re-dispatch.
    runp "$(fresh)" zoom-keys english
    # Punctuation and keypad Scintilla bindings in a trusted shortcuts.xml:
    # Ctrl+semicolon walks the Cyrillic fixture one character per press, the
    # keypad divide resets the zoom the keypad plus raised, plain input is
    # intact and unbound modifier combinations stay inert.
    keyscfg=$(fresh)
    cat > "$keyscfg/kuspad-plus-plus/shortcuts.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<ScintillaKeys>
		<ScintillaKey ScintID="2306" menuCmdID="0" Ctrl="yes" Alt="no" Shift="no" Key="186" />
		<ScintillaKey ScintID="2333" menuCmdID="0" Ctrl="yes" Alt="no" Shift="no" Key="107" />
		<ScintillaKey ScintID="2334" menuCmdID="0" Ctrl="yes" Alt="no" Shift="no" Key="109" />
		<ScintillaKey ScintID="2373" menuCmdID="0" Ctrl="yes" Alt="no" Shift="no" Key="111" />
	</ScintillaKeys>
</NotepadPlus>
XML
    keyshash=$(sha256sum "$keyscfg/kuspad-plus-plus/shortcuts.xml" | cut -d' ' -f1)
    printf '[run]
shortcutsTrustedHash=%s
' "$keyshash" > "$keyscfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runp "$keyscfg" scintilla-keys english cyrillic.txt
    # Without the binding the same physical press is completely inert.
    runp "$(fresh)" scintilla-unbound english cyrillic.txt
    # The shifted-key class over the single-paragraph fixture x80: Qt hands
    # the shifted characters (BraceLeft/BraceRight/Question/Bar/Colon/Percent)
    # where the bindings live on the physical VKs. SCI_CHARRIGHT is
    # reassigned to Ctrl+Shift+semicolon with a NextKey of Ctrl+Shift+comma.
    python3 -c "
import sys
block = 'Первый\r\nsecond \U0001F600\r\n'
open('shifted.txt', 'w', encoding='utf-8', newline='').write(block * 80)
"
    shiftcfg=$(fresh)
    cat > "$shiftcfg/kuspad-plus-plus/shortcuts.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<ScintillaKeys>
		<ScintillaKey ScintID="2306" menuCmdID="0" Ctrl="yes" Alt="no" Shift="yes" Key="186">
			<NextKey Ctrl="yes" Alt="no" Shift="yes" Key="188" />
		</ScintillaKey>
	</ScintillaKeys>
</NotepadPlus>
XML
    shifthash=$(sha256sum "$shiftcfg/kuspad-plus-plus/shortcuts.xml" | cut -d' ' -f1)
    printf '[run]
shortcutsTrustedHash=%s
' "$shifthash" > "$shiftcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runp "$shiftcfg" scintilla-shifted english shifted.txt
    # F10 deep inside a submenu closes the whole transient chain.
    subcfg=$(fresh)
    cat > "$subcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideMenuBar=true
INI
    runp "$subcfg" f10-submenu english
    exit 0
fi
if [[ $probe == document-peeker ]]; then
    runp() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        [[ $# -gt 0 ]] || set -- second.txt unicode.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_PEEKER_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    fresh() { local d; d=$(mktemp -d -p "$case_dir" cfg.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # The preference block of the original in both languages: captions of the
    # catalog ids 6344-6346, factory-off defaults, independence, live writes.
    for language in english russian; do
        runp "$(fresh)" prefs "$language"
    done
    # Restart persistence: one profile, two runs of the binary.
    for language in english russian; do
        keep=$(fresh)
        runp "$keep" persistwrite "$language"
        runp "$keep" persistcheck "$language"
    done
    # The core tab peek: shared unsaved content, no side effects, hide paths;
    # live toggling; the temporary document map with its input protection;
    # both modes together; both views and clones; the lifecycle cleanup;
    # the screen-bounded geometry.
    for language in english russian; do
        runp "$(fresh)" behavior "$language"
        runp "$(fresh)" live "$language"
        runp "$(fresh)" map "$language"
        runp "$(fresh)" both "$language"
        runp "$(fresh)" views "$language"
        runp "$(fresh)" lifecycle "$language"
        runp "$(fresh)" geometry "$language"
    done
    # The regression block of the defect-fix pass: synchronous notifications
    # without any hover delay, empty-strip leave, drag and Ctrl+Tab
    # suppression, the consistent temporary map under real reload pressure
    # with the close mid-preview, and the write protection of the popup. The
    # last two stages open a real C++ document — the char-classes regression
    # of the shared-lexer attach needs a lexed language.
    printf 'int alpha_beta(int x) { return x + 1; }\n' > wordtest.cpp
    for language in english russian; do
        runp "$(fresh)" immediate "$language"
        runp "$(fresh)" drag "$language"
        runp "$(fresh)" ctrltab "$language"
        runp "$(fresh)" mapreload "$language" second.txt unicode.txt wordtest.cpp
        runp "$(fresh)" writeprotect "$language" second.txt wordtest.cpp
    done
    exit 0
fi
if [[ $probe == document-switcher ]]; then
    runp() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        [[ $# -gt 0 ]] || set -- second.txt unicode.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_SWITCHER_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    fresh() { local d; d=$(mktemp -d -p "$case_dir" cfg.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # The factory-default pair: full task list interaction and the unified
    # cross-view list in both languages, preferences block captions EN/RU.
    for language in english russian; do
        runp "$(fresh)" behavior "$language"
        runp "$(fresh)" prefs "$language"
    done
    runp "$(fresh)" crossview english
    runp "$(fresh)" crossview russian
    # Enable MRU behaviour cleared — the tab-order listing of the original.
    for language in english russian; do
        mruoff=$(fresh)
        printf 'DocumentSwitcherMRU=false\n' > "$mruoff/kuspad-plus-plus/kuspad-plus-plus.ini"
        runp "$mruoff" taborder "$language"
    done
    # Enable cleared — direct cyclic activation, no popup at all.
    for language in english russian; do
        listoff=$(fresh)
        printf 'DocumentSwitcher=false\n' > "$listoff/kuspad-plus-plus/kuspad-plus-plus.ini"
        runp "$listoff" direct "$language"
    done
    # Closing the active document: the MRU candidate of the same view with
    # the factory defaults, the right/left neighbour of Notepad_plus.cpp:4992
    # with MRU cleared while the task list itself stays enabled.
    runp "$(fresh)" closemru english
    runp "$(fresh)" closemru russian
    for language in english russian; do
        closecfg=$(fresh)
        printf 'DocumentSwitcherMRU=false\n' > "$closecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        runp "$closecfg" closetaborder "$language"
    done
    # The recent tag lives on the shared buffer of the clones.
    runp "$(fresh)" clonerecency english
    runp "$(fresh)" clonerecency russian
    # Full-path rows of the original list: same-named files in different
    # directories, ampersand and Unicode verbatim, untitled names, reorder.
    rowsdir="$case_dir/rowsfixture"
    mkdir -p "$rowsdir/один" "$rowsdir/dва&x"
    printf 'alpha\n' > "$rowsdir/один/samé&n.txt"
    printf 'beta\n' > "$rowsdir/dва&x/samé&n.txt"
    runp "$(fresh)" rows english "$rowsdir/один/samé&n.txt" "$rowsdir/dва&x/samé&n.txt"
    runp "$(fresh)" rows russian "$rowsdir/один/samé&n.txt" "$rowsdir/dва&x/samé&n.txt"
    # The modal absorption: clicks past the open list are eaten, the wheel
    # moves the selection only inside the owner window.
    runp "$(fresh)" inputmodal english
    runp "$(fresh)" inputmodal russian
    # Focus-only view activation feeds the recency of the original; a direct
    # click on another tab of the inactive view skips the false intermediate
    # bump; the modal barrier covers both views and the close buttons.
    runp "$(fresh)" focusrecency english
    runp "$(fresh)" focusrecency russian
    runp "$(fresh)" clicktabrecency english
    runp "$(fresh)" clicktabrecency russian
    runp "$(fresh)" barrier english
    runp "$(fresh)" barrier russian
    # The Left+Middle chord on the tab bar is eaten to the end of the
    # gesture in both release orders; a lost release never sticks.
    runp "$(fresh)" gesture english
    runp "$(fresh)" gesture russian
    exit 0
fi
if [[ $probe == toolbar-preferences ]]; then
    runp() {
        local cfg="$1" stage="$2" language="$3"
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_TOOLBAR_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt unicode.txt
    }
    fresh() { local d; d=$(mktemp -d -p "$case_dir" cfg.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # Page composition in both languages: exact captions, factory defaults,
    # the Standard-disabled colorization of the original.
    for language in english russian; do
        runp "$(fresh)" ui "$language"
    done
    # Live switching of every set, sizes and recoloring with real pixels.
    runp "$(fresh)" sets english
    # Live Hide, the in-mode toggles of fullscreen and post-it at the exits,
    # commands unduplicated while hidden.
    runp "$(fresh)" hide-modes english
    # The picker dialog: Cancel keeps everything exactly as it was.
    runp "$(fresh)" picker-cancel english
    # Seeded visual configuration applied at startup: hidden large toolbar
    # with complete purple recoloring.
    restartcfg=$(fresh)
    cat > "$restartcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[Interface]
HideToolBar=true
LightToolBarIconSet=1
LightToolBarColorMono=true
LightToolBarColorChoice=4
INI
    runp "$restartcfg" restart english
    # Theme flips while the settings stay open: the page follows the active
    # slot, the sync writes nothing, clicks hit the active slot only.
    runp "$(fresh)" theme-flip english
    # Custom=0 with distinct Accent/Highlight: the picker opens on the really
    # applied accent, unchanged OK writes nothing.
    runp "$(fresh)" picker-accent english
    # The dark-mode regression: under the tone override the picker opens on
    # the system accent of the pre-override desktop palette.
    runp "$(fresh)" picker-accent-dark english
    # The picker write across a mid-dialog theme flip: open-time slot only.
    runp "$(fresh)" picker-flip english
    exit 0
fi
if [[ $probe == data-safety ]]; then
    # Close-command fixtures: clean pair, one to be dirtied in the editor.
    printf 'alpha-first\n' > clean1.txt
    printf 'beta-second\n' > clean2.txt
    printf 'gamma-dirty\n' > dirty-file.txt
    timeout 30s "${probe_env[@]}" NPP_DS_STAGE=unchanged NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession clean1.txt clean2.txt dirty-file.txt
    # Right-of-current fixtures: r3 is dirtied in the editor, r4 clean.
    printf 'r1-left\n' > r1.txt
    printf 'r2-current-neighbour\n' > r2.txt
    printf 'r3-dirty\n' > r3.txt
    printf 'r4-clean\n' > r4.txt
    timeout 30s "${probe_env[@]}" NPP_DS_STAGE=toright NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession r1.txt r2.txt r3.txt r4.txt
    # Read-only fixtures.
    printf 'ro-one\n' > ro1.txt
    printf 'ro-two\n' > ro2.txt
    timeout 30s "${probe_env[@]}" NPP_DS_STAGE=readonly NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession ro1.txt ro2.txt
    # Encoding conversions write their fixtures inside the first run; the
    # second launch re-reads them through the real open path.
    # Clean non-empty UTF-8 fixture of the encoding-selection scenario.
    python3 -c 'open("utf8-select.txt", "wb").write("sel-Я-\U0001F30D\nrow2".encode("utf-8") + b"\x00tail")'
    timeout 30s "${probe_env[@]}" NPP_DS_STAGE=encodings NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession utf8-select.txt
    timeout 30s "${probe_env[@]}" NPP_DS_STAGE=verify NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession crlf-out.txt cr-out.txt utf16le-out.txt utf16be-out.txt utf8-select.txt
    exit 0
fi
if [[ $probe == session-recovery-display ]]; then
    # Stage-119b/119c reproduction fixtures: sessions live under profile paths
    # with Latin, Arabic, digit, Hebrew and angle-bracket segments. Reseeded
    # before every launch: a defect that writes the damage away must fail
    # visibly, not feed the next run.
    mixed="$case_dir/Test ملفات 21 שלום"
    cfg="$mixed/xdg_config_home"
    sess="$cfg/kuspad-plus-plus/session"
    marks='Test|xdg_config_home|kuspad-plus-plus|session'
    run_display() { # language stage [args...]
        local language="$1" stage="$2"
        shift 2
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$language" \
            NPP_SRD_STAGE="$stage" NPP_SRD_ROOT="$sess" NPP_SRD_SESSDIR="$sess" NPP_SRD_MARKS="$marks" \
            "$preview/work/kuspad-plus-plus" "$@"
    }
    # The recovery-failed error: both automatic generations damaged.
    for language in arabic hebrew russian; do
        rm -rf "$sess"
        mkdir -p "$sess"
        printf '<truncated' > "$sess/session.xml"
        printf 'broken backup' > "$sess/session.xml.bak"
        run_display "$language" "$language"
        # The clean shutdown after the dialog must not write the damaged
        # generations away either: both stay byte-exact on disk.
        printf '<truncated' | cmp -s - "$sess/session.xml"
        printf 'broken backup' | cmp -s - "$sess/session.xml.bak"
    done
    # The resume-failed error: the previous generation is a valid manifest and
    # the current name is a self-bind mountpoint, so accepting the recovery
    # archives the evidence and then fails the atomic write over the mountpoint.
    manifest='<NotepadPlus><Session linuxSnapshotVersion="2" activeView="0"><mainView activeIndex="0"></mainView><subView activeIndex="0"></subView></Session></NotepadPlus>'
    for language in arabic russian; do
        rm -rf "$sess"
        mkdir -p "$sess"
        printf 'corrupt current generation' > "$sess/session.xml"
        printf '%s' "$manifest" > "$sess/session.xml.bak"
        # A self-bind mount reads as a perfectly ordinary file, so the recovery
        # decision and the evidence archive both succeed — but renameat() cannot
        # replace a mountpoint, so the final atomic write of the resumed session
        # fails with the archive already preserved: the exact resume-failed case.
        cat > "$case_dir/resume-launcher.sh" <<LAUNCH
#!/bin/bash
mount --bind "$sess/session.xml" "$sess/session.xml" || exit 99
exec "$preview/work/kuspad-plus-plus"
LAUNCH
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$language" \
            NPP_SRD_STAGE="resume-$language" NPP_SRD_ROOT="$sess" NPP_SRD_SESSDIR="$sess" NPP_SRD_MARKS="$marks" \
            unshare -rm bash "$case_dir/resume-launcher.sh"
        printf 'corrupt current generation' | cmp -s - "$sess/session.xml"
        printf '%s' "$manifest" | cmp -s - "$sess/session.xml.bak"
        ls -d "$sess"/recovery-* >/dev/null
    done
    # The inaccessible-files question of a manually-saved session: the session
    # file itself lives in a directory whose name carries RTL segments and
    # angle brackets, and references one absent document.
    manual_dir="$case_dir/Test ملفات <b> שלום"
    manual="$manual_dir/сеанс-<1>.mysession"
    mkdir -p "$manual_dir" "$cfg/kuspad-plus-plus"
    cat > "$cfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'SEXTINI'
[GUI]
sessionExt=mysession
[Backup]
KeepSessionAbsentFileEntries=true
SEXTINI
    python3 - "$manual" "$case_dir" <<'SESXML'
import sys
manual, case = sys.argv[1], sys.argv[2]
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
    '<NotepadPlus><Session activeView="0"><mainView activeIndex="0">'
    f'<File filename="{case}/отсутствует.txt" />'
    '</mainView><subView activeIndex="-1"></subView></Session></NotepadPlus>\n')
open(manual, 'w', encoding='utf-8').write(xml)
SESXML
    cp "$manual" "$case_dir/manual-expected.mysession"
    for language in arabic russian; do
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$language" \
            NPP_SRD_STAGE="manual-$language" NPP_SRD_ROOT="$manual" NPP_SRD_SESSDIR="$sess" NPP_SRD_MARKS='Test|mysession' \
            "$preview/work/kuspad-plus-plus" -nosession "$manual"
        cmp -s "$case_dir/manual-expected.mysession" "$manual"
    done
    exit 0
fi
if [[ $probe == ui-language ]]; then
    unset NPP_UI_LANGUAGE LANGUAGE
    # UTF-16LE fixture with exactly two "fn" occurrences: the count check of the
    # probe still passes, while the integrity scenario edits and saves a document
    # in a non-trivial encoding through the live switch.
    python3 -c 'import sys; open("livetest.txt", "wb").write(b"\xff\xfe" + "alpha fn beta\ngamma fn delta\nomega\n".encode("utf-16-le"))'
    # Seeded user-defined language of the stage-91 live-retranslation scenario:
    # the panel edits its draft through every switch, but the language switch
    # itself never writes — the file must stay byte-exact across all launches.
    mkdir -p "$XDG_CONFIG_HOME/kuspad-plus-plus/userDefineLangs"
    cat > "$XDG_CONFIG_HOME/kuspad-plus-plus/userDefineLangs/mini.xml" <<'UDLMINI'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="mini" ext="mini" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLMINI
    # Seeded workspace of the stage-93 live-retranslation scenario: the probe
    # loads it into the first project panel and renames the node in place —
    # dirty work that must survive every language switch unsaved.
    cat > panel-ws.nppwsp <<'WSFIXTURE'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
    <Project name="Projekt-93">
        <File name="datei.rs" />
    </Project>
</NotepadPlus>
WSFIXTURE
    sha256sum "$XDG_CONFIG_HOME/kuspad-plus-plus/userDefineLangs/mini.xml" > udl-mini-before.sha
    # The switch chain of the probe — the single source of the chain; the probe
    # itself no longer carries a compiled copy and receives the expectation
    # target of every run as PREVIEW_TARGET_LANGUAGE. Each run starts in its
    # language and switches to the next entry.
    ui_language_chain=(german russian french ukrainian spanish spanish_ar portuguese brazilian_portuguese italian polish czech slovak belarusian bulgarian slovenian croatian bosnian serbian serbianCyrillic macedonian chineseSimplified taiwaneseMandarin hongKongCantonese japanese korean danish swedish norwegian nynorsk finnish dutch afrikaans luxembourgish estonian latvian lithuanian samogitian hungarian romanian greek albanian turkish azerbaijani uzbek uzbekCyrillic kazakh kyrgyz tatar tajikCyrillic hindi marathi nepali bengali gujarati punjabi tamil telugu kannada malayalam sinhala indonesian malay tagalog vietnamese thai lao georgian abkhazian mongolian zulu kabyle basque breton irish aragonese aranese catalan extremaduran galician occitan corsican friulian ligurian sardinian venetian english_customizable esperanto piglatin welsh arabic hebrew farsi urdu kurdish uyghur english)
    for (( chain_index = 0; chain_index < ${#ui_language_chain[@]}; chain_index++ )); do
        expected=${ui_language_chain[$chain_index]}
        choice=${ui_language_chain[$((chain_index + 1))]:-english}
        target=$choice
        # Restore the system language, then launch with an English locale: the
        # empty choice selects the system-language row, whose menus under the
        # de_DE locale are the german ones — the expectation target of that leg.
        if [[ $expected == uyghur ]]; then
            choice=""
            target=german
        fi
        locale_name=de_DE.UTF-8
        [[ $expected != english ]] || locale_name=en_US.UTF-8
        integrity_env=()
        [[ $expected != german ]] || integrity_env=(PREVIEW_INTEGRITY=1)
        timeout 30s "${probe_env[@]}" LC_ALL="$locale_name" PREVIEW_EXPECT_LANGUAGE="$expected" "${integrity_env[@]}" \
            PREVIEW_SELECT_LANGUAGE="$choice" PREVIEW_TARGET_LANGUAGE="$target" "$preview/work/kuspad-plus-plus" -nosession livetest.txt
    done
    # Byte-exact proof: neither the live retranslation nor the panel work of
    # the integrity chain ever wrote the seeded definition file.
    sha256sum -c udl-mini-before.sha
    exit 0
fi
if [[ $probe == auto-insert ]]; then
    printf 'plain text\n' > sample.txt
    cat > sample.cpp <<'CPP'
int main()
{
	return 0;
}
CPP
    printf '<html>\n</html>\n' > sample.html
    printf '<root>\n</root>\n' > sample.xml
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_AUTOINSERT_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    seed_all() {
        # Every auto-insert toggle of the page plus the first user pair, as if
        # the user enabled them all in the real dialog.
        cat > "$1/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[AutoInsert]
parentheses=true
brackets=true
curlyBrackets=true
quotes=true
doubleQuotes=true
htmlXmlTag=true
pair1/open=<
pair1/close=>
INI
    }
    # Page composition and exact EN/RU labels on factory profiles.
    for language in english russian; do
        uicfg="$case_dir/ai-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" sample.txt
    done
    # Factory default: nothing is inserted.
    offcfg="$case_dir/ai-offcfg"
    ini_env "$offcfg"
    run_probe "$offcfg" pairs-off english sample.txt
    # All pairs on: insertion, skip-over, user pairs — then once more on the
    # same profile to prove the settings persist across a restart.
    paircfg="$case_dir/ai-paircfg"
    ini_env "$paircfg"
    seed_all "$paircfg"
    run_probe "$paircfg" pairs english sample.txt
    run_probe "$paircfg" pairs english sample.txt
    # html/xml close tag in the matching languages and the language gate.
    # No user < > pair here: upstream applies the user pair first, so with one
    # seeded the typed < would already carry an inserted > and the close tag
    # would double it — the faithful conflict, not the scenario under test.
    for variant in html xml cpp; do
        tagcfg="$case_dir/ai-tagcfg-$variant"
        ini_env "$tagcfg"
        printf '[AutoInsert]\nhtmlXmlTag=true\n' > "$tagcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        PREVIEW_AUTOINSERT_FILE="$variant" run_probe "$tagcfg" tags english "sample.$variant"
    done
    # Interaction with maintainIndentation, undo, misc and the list icons.
    for stage in indent-combo undo misc icons; do
        scfg="$case_dir/ai-cfg-$stage"
        ini_env "$scfg"
        seed_all "$scfg"
        run_probe "$scfg" "$stage" english sample.cpp
    done
    exit 0
fi
if [[ $probe == delimiter ]]; then
    printf 'plain text\n' > sample.txt
    printf 'second tab\n' > tabtwo.txt
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_DELIM_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition, exact EN/RU labels, warning, live persistence.
    for language in english russian; do
        uicfg="$case_dir/delim-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" sample.txt
    done
    # Factory behaviour: the acceptance case and the preserved click paths.
    defcfg="$case_dir/delim-defcfg"
    ini_env "$defcfg"
    run_probe "$defcfg" factory english sample.txt
    run_probe "$defcfg" single-line english sample.txt
    run_probe "$defcfg" collapse english sample.txt
    offd="$case_dir/delim-offd"
    ini_env "$offd"
    printf '[Delimiter]\nleftmost=0\nrightmost=0\n' > "$offd/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$offd" collapse-disabled english sample.txt
    # Custom angle delimiters on several lines; then again after a restart.
    anglecfg="$case_dir/delim-anglecfg"
    ini_env "$anglecfg"
    printf '[Delimiter]\nleftmost=60\nrightmost=62\nonEntireDocument=true\n' > "$anglecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$anglecfg" custom english sample.txt
    run_probe "$anglecfg" custom english sample.txt
    # Identical quote delimiters with the escape rule.
    quotecfg="$case_dir/delim-quotecfg"
    ini_env "$quotecfg"
    printf '[Delimiter]\nleftmost=34\nrightmost=34\n' > "$quotecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$quotecfg" quotes english sample.txt
    # Word characters: default list vs the custom addition.
    wordcfg="$case_dir/delim-wordcfg"
    ini_env "$wordcfg"
    run_probe "$wordcfg" wordchars english sample.txt
    customcfg="$case_dir/delim-customcfg"
    ini_env "$customcfg"
    printf '[WordChars]\nuseDefault=false\ncharsAdded=-\n' > "$customcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_DELIM_VARIANT=custom run_probe "$customcfg" wordchars english sample.txt
    # Live broadcast across two open tabs and the misc preservation contracts.
    livecfg="$case_dir/delim-livecfg"
    ini_env "$livecfg"
    run_probe "$livecfg" live-apply english sample.txt tabtwo.txt
    misccfg="$case_dir/delim-misccfg"
    ini_env "$misccfg"
    run_probe "$misccfg" misc english sample.txt
    # Stage-131 durability: accepted edits reach the ini before any exit and
    # external keys survive in-app writes; then the forced-kill proof — the
    # probe parks after the mutations, the shell SIGKILLs it, and the bytes
    # already on the disk must carry every accepted setting.
    durcfg="$case_dir/delim-durability"
    ini_env "$durcfg"
    run_probe "$durcfg" durability english sample.txt
    killcfg="$case_dir/delim-killcfg"
    ini_env "$killcfg"
    killini="$killcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    # No timeout wrapper: env execs the editor in-place, so park_pid IS the
    # editor itself and SIGKILLing it really tests the forced kill — with the
    # wrapper the kill hit timeout(1) and the editor survived untouched,
    # making the whole proof vacuous. park_child_pid arms the EXIT-trap reap
    # for every failure or interruption path out of this block.
    PREVIEW_DELIM_PARK=1 "${probe_env[@]}" XDG_CONFIG_HOME="$killcfg" PREVIEW_DELIM_STAGE=durability NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession sample.txt > park.log 2>&1 &
    park_pid=$!
    park_child_pid=$park_pid
    for wait_pass in $(seq 1 80); do
        grep -q 'PASS preferences durability' park.log 2>/dev/null && break
        sleep 0.25
    done
    if ! grep -q 'PASS preferences durability' park.log; then
        echo "FAIL park probe never reached the parked state"; cat park.log
        kill -9 "$park_pid" 2>/dev/null || true
        wait "$park_pid" 2>/dev/null || true
        park_child_pid=
        exit 1
    fi
    # The kill must prove itself: the editor has to be alive for it and the
    # wait status must be exactly 137 (128+SIGKILL) — a self-exited probe or
    # any other death would mean nothing was force-killed at all.
    if ! kill -9 "$park_pid" 2>/dev/null; then
        echo "FAIL parked editor was not alive for the forced kill"
        wait "$park_pid" 2>/dev/null || true
        park_child_pid=
        exit 1
    fi
    kill_status=0
    wait "$park_pid" 2>/dev/null || kill_status=$?
    park_child_pid=
    if [[ $kill_status != 137 ]]; then
        echo "FAIL parked editor death was not the SIGKILL (wait status $kill_status)"
        exit 1
    fi
    # No leftover children: the reaped pid must be gone for good — kill -0
    # of a reaped process fails, anything else means the proof left debris.
    if kill -0 "$park_pid" 2>/dev/null; then
        echo "FAIL killed editor is still present after the reap"
        exit 1
    fi
    grep -q 'charsAdded=zq9' "$killini" || { echo "FAIL forced kill lost the accepted word characters"; exit 1; }
    grep -q 'onEntireDocument=false' "$killini" || { echo "FAIL forced kill lost the second accepted edit"; exit 1; }
    grep -q 'foreignProbe=keepme' "$killini" || { echo "FAIL forced kill lost the external merge"; exit 1; }
    echo "PASS forced kill after the preferences close loses no accepted setting"
    exit 0
fi
if [[ $probe == default-directory ]]; then
    mkdir -p dda ddb ddout ddlast
    printf 'alpha\n' > dda/one.txt
    printf 'beta\n' > ddb/two.txt
    printf 'OTHER\n' > ddout/two.txt
    abs() { printf '%s' "$(cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")"; }
    dira=$(abs dda); dirb=$(abs ddb); dirout=$(abs ddout); dirlast=$(abs ddlast)
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_DD_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            PREVIEW_DD_DIRA="$dira" PREVIEW_DD_DIRB="$dirb" PREVIEW_DD_DIROUT="$dirout" PREVIEW_DD_REMEMBER="$dirlast" \
            PREVIEW_DD_CWD="$(pwd)" NPP_DD_OUT="$dirout" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition EN/RU, factory defaults, wiring, raw persistence.
    for language in english russian; do
        uicfg="$case_dir/dd-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" ddb/two.txt
    done
    # Follow-current mode with tabs of different directories and untitled.
    fcfg="$case_dir/dd-fcfg"
    ini_env "$fcfg"
    run_probe "$fcfg" follow english dda/one.txt ddb/two.txt
    # Save As / Save a Copy As: cancellation, bytes, single overwrite confirmation.
    scfg="$case_dir/dd-scfg"
    ini_env "$scfg"
    run_probe "$scfg" save english dda/one.txt ddb/two.txt
    # Remember-last mode: seeded memory, confirmation reseeds, tabs irrelevant.
    rcfg="$case_dir/dd-rcfg"
    ini_env "$rcfg"
    printf '[DefaultDir]\nopenSaveDir=1\nlastUsedDir=%s\n' "$dirlast" > "$rcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$rcfg" remember english dda/one.txt ddb/two.txt
    # Custom mode: Windows-style env expansion, missing-path fallback.
    ccfg="$case_dir/dd-ccfg"
    ini_env "$ccfg"
    printf '[DefaultDir]\nopenSaveDir=2\ndefaultDir=%%NPP_DD_OUT%%\n' > "$ccfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$ccfg" custom english ddb/two.txt
    # Session dialogs share the directory rules in remember mode.
    xcfg="$case_dir/dd-xcfg"
    ini_env "$xcfg"
    printf '[DefaultDir]\nopenSaveDir=1\nlastUsedDir=%s\n' "$dirlast" > "$xcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$xcfg" sessions english ddb/two.txt
    # Project panel dialogs share the rules incl. the cancel memory.
    pcfg="$case_dir/dd-pcfg"
    ini_env "$pcfg"
    printf '[DefaultDir]\nopenSaveDir=1\nlastUsedDir=%s\n' "$dirlast" > "$pcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$pcfg" projects english ddb/two.txt
    exit 0
fi
if [[ $probe == recent-history ]]; then
    mkdir -p alpha beta deep
    printf 'x' > "alpha/одинаково.txt"
    printf 'y' > "beta/одинаково.txt"
    printf 'z' > 'a&b.txt'
    printf 'u' > 'файл-ё.txt'
    printf 'e' > exists.txt
    printf 'n' > neutral.txt
    # A path beyond 260 characters in total.
    deep=$(python3 -c "print('/'.join(['d'*40]*6))")
    mkdir -p "$deep"
    printf 'l' > "$deep/leaf.txt"
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_RECENT_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    abs() { printf '%s' "$(cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")"; }
    # Page composition, exact EN/RU labels, clamps, radio wiring, persistence.
    for language in english russian; do
        uicfg="$case_dir/recent-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" neutral.txt
    done
    # The launch-time existence check, default vs disabled.
    for variant in default check dontcheck; do
        scfg="$case_dir/recent-scfg-$variant"
        ini_env "$scfg"
        {
            printf '[History]\n'
            printf 'Files=%s, %s\n' "$(abs exists.txt)" "$case_dir/missing.txt"
            [[ $variant == check ]] && printf 'checkHistoryFiles=true\n'
            [[ $variant == dontcheck ]] && printf 'checkHistoryFiles=false\n'
        } > "$scfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        PREVIEW_RECENT_VARIANT=$variant run_probe "$scfg" startup-check english neutral.txt
    done
    # Display modes: duplicates, ampersand, unicode, long path, live switching.
    dcfg="$case_dir/recent-dcfg"
    ini_env "$dcfg"
    {
        printf '[History]\n'
        printf 'Files=%s, %s, %s, %s, %s\n' "$(abs "alpha/одинаково.txt")" "$(abs "beta/одинаково.txt")" "$(abs 'a&b.txt')" "$(abs 'файл-ё.txt')" "$(abs "$deep/leaf.txt")"
    } > "$dcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$dcfg" display english neutral.txt
    # The entries limit incl. shrinking without resurrection, and zero.
    lcfg="$case_dir/recent-lcfg"
    ini_env "$lcfg"
    {
        printf '[History]\n'
        printf 'nbMaxFile=5\n'
        printf 'Files='
        for n in 01 02 03 04 05 06 07 08 09 10 11 12; do
            printf '%s' "$(abs exists.txt)/../e$n.txt" | sed 's|/../|/|' >/dev/null
        done
        printf '\n'
    } > /dev/null
    # Build the 12-entry seed with real files.
    seeds=()
    for n in 01 02 03 04 05 06 07 08 09 10 11 12; do
        printf 'x' > "e$n.txt"
        seeds+=("$(abs "e$n.txt")")
    done
    joined=$(IFS=', '; printf '%s' "${seeds[*]}")
    printf '[History]\nnbMaxFile=5\nFiles=%s\n' "$joined" > "$lcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$lcfg" limit english neutral.txt
    zcfg="$case_dir/recent-zcfg"
    ini_env "$zcfg"
    printf '[History]\nnbMaxFile=0\nFiles=%s\n' "${seeds[0]}" > "$zcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$zcfg" limit-zero english neutral.txt
    # The submenu mode and the live switch.
    mcfg="$case_dir/recent-mcfg"
    ini_env "$mcfg"
    printf '[History]\ninSubMenu=true\nFiles=%s, %s\n' "${seeds[0]}" "${seeds[1]}" > "$mcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$mcfg" submenu english neutral.txt
    exit 0
fi
if [[ $probe == searching ]]; then
    printf 'plain text\n' > sample.txt
    printf 'second tab\n' > tabtwo.txt
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_SEARCHING_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition, exact EN/RU labels, clamps, gating and persistence.
    for language in english russian; do
        uicfg="$case_dir/search-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" sample.txt
    done
    # Fill behaviour with a seeded threshold of 3 characters.
    fillcfg="$case_dir/search-fillcfg"
    ini_env "$fillcfg"
    printf '[Search]\nfillFindWhatThreshold=3\n' > "$fillcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$fillcfg" fill english sample.txt
    # The select-caret gate off; then the master fill checkbox off.
    gatecfg="$case_dir/search-gatecfg"
    ini_env "$gatecfg"
    printf '[Search]\nfillFindWhatThreshold=12\nfillFindFieldSelectCaret=false\n' > "$gatecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$gatecfg" fill-gates english sample.txt
    offcfg="$case_dir/search-offcfg"
    ini_env "$offcfg"
    printf '[Search]\nfillFindFieldWithSelected=false\n' > "$offcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$offcfg" fill-disabled english sample.txt
    # In-selection auto-checking with a seeded threshold of 3, then disabled.
    selcfg="$case_dir/search-selcfg"
    ini_env "$selcfg"
    printf '[Search]\ninSelectionAutocheckThreshold=3\n' > "$selcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$selcfg" insel english sample.txt
    zerocfg="$case_dir/search-zerocfg"
    ini_env "$zerocfg"
    printf '[Search]\ninSelectionAutocheckThreshold=0\n' > "$zerocfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$zerocfg" insel-zero english sample.txt
    # Monospaced find field on the seeded profile.
    monocfg="$case_dir/search-monocfg"
    ini_env "$monocfg"
    printf '[Search]\nmonospacedFontFindDlg=true\n' > "$monocfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$monocfg" mono english sample.txt
    # Result merging on (factory) and off, each on its own profile.
    mergecfg="$case_dir/search-mergecfg"
    ini_env "$mergecfg"
    run_probe "$mergecfg" results-merge english sample.txt
    splitcfg="$case_dir/search-splitcfg"
    ini_env "$splitcfg"
    printf '[Search]\nfinderShowOnlyOneEntryPerFoundLine=false\n' > "$splitcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$splitcfg" results-split english sample.txt
    # Coordinate picking on merged rows with real mouse clicks, EN and RU.
    for language in english russian; do
        clickcfg="$case_dir/search-clickcfg-$language"
        ini_env "$clickcfg"
        run_probe "$clickcfg" results-click "$language" sample.txt
    done
    splitclick="$case_dir/search-splitclickcfg"
    ini_env "$splitclick"
    printf '[Search]\nfinderShowOnlyOneEntryPerFoundLine=false\n' > "$splitclick/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$splitclick" results-click-split english sample.txt
    # Scroll persistence across activations, EN and RU.
    for language in english russian; do
        scrollcfg="$case_dir/search-scrollcfg-$language"
        ini_env "$scrollcfg"
        run_probe "$scrollcfg" results-scroll "$language" sample.txt
    done
    # Invalid-regex Find All keeps its zero-hit group and the previous results.
    regexerrcfg="$case_dir/search-regexerrcfg"
    ini_env "$regexerrcfg"
    run_probe "$regexerrcfg" results-regex-error english sample.txt
    # The status tone keys on the real outcome: regex errors red, completed
    # scans blue — in-memory scopes and file scans, EN and RU.
    for language in english russian; do
        tonecfg="$case_dir/search-tonecfg-$language"
        ini_env "$tonecfg"
        run_probe "$tonecfg" status-tone "$language" sample.txt
    done
    # The invalid regex of a file scan keeps its zero-hit group with the full
    # planned file count, the previous results and a visible dialog.
    grpcfg="$case_dir/search-grpcfg"
    ini_env "$grpcfg"
    run_probe "$grpcfg" files-regex-group english sample.txt
    # Two views with independent files: the error header counts the main view.
    twoviewcfg="$case_dir/search-twoviewcfg"
    ini_env "$twoviewcfg"
    run_probe "$twoviewcfg" results-regex-twoview english sample.txt
    # The error-decision logic unit-tested through the shipped functions.
    decisioncfg="$case_dir/search-decisioncfg"
    ini_env "$decisioncfg"
    run_probe "$decisioncfg" results-error-decisions english sample.txt
    # Asymmetric geometry: two main tabs, one empty document in active other.
    asymcfg="$case_dir/search-asymcfg"
    ini_env "$asymcfg"
    run_probe "$asymcfg" results-regex-asym english sample.txt
    exit 0
fi
export NPP_UI_LANGUAGE=${NPP_UI_LANGUAGE:-russian}
if [[ $probe == autocompletion ]]; then
    mkdir -p "пути автодополнения/подкаталог"
    printf 'x' > "пути автодополнения/файл с пробелом.txt"
    printf 'x' > "пути автодополнения/подкаталог/внутри.txt"
    # CJK fixtures of the b32f629d8 regression: a plain component and one with a
    # space inside, file names multibyte as well.
    mkdir -p "補完パス" "補完 パス"
    printf 'x' > "補完パス/日本語ファイル.txt"
    printf 'x' > "補完 パス/副 ファイル.txt"
    mkdir -p "Зона набора" "abs зона"
    printf 'x' > "Зона набора/фигура.dat"
    printf 'x' > "Зона набора/фигура2.dat"
    printf 'x' > "abs зона/фигура.dat"
    printf 'x' > "abs зона/фигура2.dat"
    printf '\x09\xee\xef\x09\xfa\x40\x0d\x0a' > cp932ac.txt
    first=1
    for run in "${NPP_UI_LANGUAGE:-russian}" english; do
        restart_env=()
        [[ $first == 1 ]] || restart_env=(PREVIEW_AC_RESTART=1)
        timeout 120s "${probe_env[@]}" "${restart_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932ac.txt
        first=0
    done
    # Rowless first start: a profile whose user stylers.xml never carries the
    # styleID-32 row — the initial seven colours of the original must reach
    # the editors untouched (stage 86b).
    rm -rf cfg-norow && mkdir -p cfg-norow/kuspad-plus-plus
    sed '/<WidgetStyle name="Default Style" styleID="32"/d' "$preview/work/stylers.xml" > cfg-norow/kuspad-plus-plus/stylers.xml
    ! grep -q 'name="Default Style" styleID="32"' cfg-norow/kuspad-plus-plus/stylers.xml
    timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/cfg-norow" PREVIEW_AC_NOROW=1 NPP_UI_LANGUAGE=english "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932ac.txt
    exit 0
fi
if [[ $probe == multiselect ]]; then
    printf '\x09\xee\xef\x09\xfa\x40\x0d\x0a' > cp932ms.txt
    for run in "${NPP_UI_LANGUAGE:-russian}" english; do
        # cp1251ms.txt is re-created inside the loop: the probe saves it, so a
        # shared fixture would leak the mutations of the russian run into the
        # english one. Pure ASCII content — the probe selects Windows-1251
        # manually through the real menu, exactly like the user of the blocker.
        printf 'xXXx\nyyyYYy\n' > cp1251ms.txt
        printf 'xXXx\nyyyYYy\n' > cp932paste.txt
        timeout 60s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp1251ms.txt cp932paste.txt cp932ms.txt
    done
    exit 0
fi
if [[ $probe == binary-refusal ]]; then
    printf '\xef\xbb\xbfvalid start\n' > bomdoc.txt
    for run in "${NPP_UI_LANGUAGE:-russian}" english; do
        printf '\xef\xbb\xbfvalid start\n' > bomdoc.txt
        rm -rf "cfg-$run" && mkdir -p "cfg-$run/kuspad-plus-plus"
        printf '[Backup]\nIntervalSeconds=1\n' > "cfg-$run/kuspad-plus-plus/kuspad-plus-plus.ini"
        # Stage 1 hard-exits simulating a crash after the refusal proofs.
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/cfg-$run" NPP_UI_LANGUAGE="$run"             "$preview/work/kuspad-plus-plus" bomdoc.txt
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/cfg-$run" NPP_UI_LANGUAGE="$run" PREVIEW_REFUSAL_RESTART=1             "$preview/work/kuspad-plus-plus"
    done
    exit 0
fi
if [[ $probe == binary-asis ]]; then
    # The refined as-is policy of Save As: synthetic binary payload produced by
    # the real MIME Tools decode, never a file of the repository. One isolated
    # profile per interface language, no session involvement.
    printf 'plain fixture text\n' > plain.txt
    for run in english russian; do
        rm -rf "asicfg-$run" && mkdir -p "asicfg-$run"
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/asicfg-$run" NPP_UI_LANGUAGE="$run" \
            "$preview/work/kuspad-plus-plus" -nosession plain.txt
        rm -f decoded.pdf race.bin shift.bin copy.bin valid.txt enter.pdf
    done
    exit 0
fi
if [[ $probe == edit-extras ]]; then
    printf 'keep ab cd tail\n' > cp1251red.txt
    printf 'keep ab cd tail\n' > cp932red.txt
    printf 'keep ab cd tail\n' > big5red.txt
    for run in "${NPP_UI_LANGUAGE:-russian}" english; do
        printf 'keep ab cd tail\n' > cp1251red.txt
        printf 'keep ab cd tail\n' > cp932red.txt
        printf 'keep ab cd tail\n' > big5red.txt
        timeout 90s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp1251red.txt cp932red.txt big5red.txt
    done
    exit 0
fi
if [[ $probe == binary-clipboard ]]; then
    printf '\x09\xee\xef\x09\xfa\x40\x0d\x0a' > cp932bc.txt
    if [[ -n ${DISPLAY:-} ]]; then
        # The display belongs to the isolation supervisor: nonzero, proven
        # from the server's own displayfd before any client runs, reaped
        # with the supervisor. DISPLAY arrived through the environment
        # fragment already — this phase only flips the platform to xcb.
        # First pass: offscreen in-process semantics in both languages.
        for run in "${NPP_UI_LANGUAGE:-russian}" english; do
            timeout 60s env -u DISPLAY "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932bc.txt
        done
        # Cross-process proof on the real X11 clipboard: writer then reader.
        export QT_QPA_PLATFORM=xcb
        # Writer stays alive in the background holding the X11 selection.
        NPP_BINCLIP_WRITE=1 timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE=english "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt unicode.txt cp932bc.txt &
        writer_pid=$!
        sleep 8
        timeout 60s "${probe_env[@]}" NPP_BINCLIP_READ=1 NPP_UI_LANGUAGE=english "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt unicode.txt cp932bc.txt
        kill "$writer_pid" 2>/dev/null || true
        wait "$writer_pid" 2>/dev/null || true
    else
        for run in "${NPP_UI_LANGUAGE:-russian}" english; do
            timeout 60s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932bc.txt
        done
        echo "SKIP cross-process clipboard (Xvfb unavailable)"
    fi
    exit 0
fi
if [[ $probe == comments ]]; then
    for run in "$NPP_UI_LANGUAGE" english; do
        printf '\x09\xee\xef\x09\xfa\x40\x0d\x0a' > cp932c.txt
        printf '\x09\xa2\xa4\x09\xf9\xf9\x0d\x0a' > cp950c.txt
        printf '  #cS word #Ce\r\n' > a.au3
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932c.txt cp950c.txt a.au3
    done
    exit 0
fi
if [[ $probe == print ]]; then
    # The isolated profile has no cups server, so the print dialog offers only
    # Qt devices; printing is redirected into private pdf files by the probe.
    # When NPP_PRINT_TEST_CUPSD points at a test cupsd binary, a private
    # scheduler with a capturing backend is started and Print Now is validated
    # physically through the real cups transport — never any system queue.
    scheduler_pid=
    capture_env=()
    if [[ -n ${NPP_PRINT_TEST_CUPSD:-} && -x ${NPP_PRINT_TEST_CUPSD:-} ]]; then
        python3 "$preview/tests/print-scheduler.py" "$case_dir/scheduler" > "$case_dir/scheduler.sock" &
        scheduler_pid=$!
        for _ in $(seq 1 80); do [[ -s $case_dir/scheduler.sock ]] && break; sleep 0.1; done
        cups_sock=$(head -1 "$case_dir/scheduler.sock")
        if [[ -z $cups_sock ]]; then
            echo "FAIL private cups scheduler did not start" >&2
            stop_scheduler
            exit 1
        fi
        capture_env=(CUPS_SERVER="$cups_sock" PREVIEW_PRINT_CAPTURE="$case_dir/scheduler/received.prn")
    fi
    for run in "$NPP_UI_LANGUAGE" english; do
        # Two passes per language: the second proves the page layout survives a restart.
        for pass in first restart; do
            restart_env=()
            [[ $pass == restart ]] && restart_env=(PREVIEW_PRINT_RESTART=1)
            timeout 300s env "${capture_env[@]}" "${restart_env[@]}" LD_LIBRARY_PATH="$case_dir" LD_PRELOAD=test.so                 NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt || {
                stop_scheduler; exit 1; }
        done
    done
    stop_scheduler || {
        echo "FAIL private cups scheduler did not terminate cleanly" >&2; exit 1; }
    exit 0
fi
if [[ $probe == plugin-import ]]; then
    mkdir -p "исходники плагинов"
    c++ -std=c++20 -O2 -Wall -Wextra -fPIC -shared -I"$preview" \
        "$preview/tests/plugin-import-fixture.cpp" -o "исходники плагинов/импорт фикстура.so"
    c++ -std=c++20 -O2 -Wall -Wextra -fPIC -shared \
        "$preview/tests/plugin-import-plain.cpp" -o "исходники плагинов/plain library.so"
    printf 'MZ not a linux shared object\n' > "исходники плагинов/windows-plugin.dll"
    printf '<root><child атрибут="значение">текст</child></root>\r\n' > pretty.xml
    for run in "$NPP_UI_LANGUAGE" english; do
        cfg="$case_dir/plugcfg-$run"
        mkdir -p "$cfg"
        for phase in first restart; do
            rm -f "$case_dir/ctor-$run.log"
            timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$run" \
                PREVIEW_IMPORT_PHASE="$phase" NPP_IMPORT_FIXTURE_MARK="$case_dir/ctor-$run.log" \
                "$preview/work/kuspad-plus-plus" -nosession pretty.xml
        done
    done
    exit 0
fi
if [[ $probe == hash-tools ]]; then
    for run in "$NPP_UI_LANGUAGE" english; do
        python3 -c "
import sys
sys.stdout.buffer.write(bytes(range(256)) + b'\x00TAIL-AFTER-NUL\xff\xfe' + bytes(range(256)) * 3)" > 'hash binary.bin'
        printf 'spaces in name content\x00\x01\x02tail' > 'name with spaces.txt'
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    exit 0
fi
if [[ $probe == about-tools ]]; then
    # Headless regressions: --help/--version answer before Qt and its platform
    # plugin exist, so a terminal without any display must not abort.
    for args in --help --version; do
        env -u DISPLAY -u WAYLAND_DISPLAY -u QT_QPA_PLATFORM timeout 15s "$preview/work/kuspad-plus-plus" "$args" > "headless-$args.out" || {
            echo "FAIL headless $args" >&2; exit 1; }
    done
    cmp --silent "headless---help.out" "$preview/help-text.txt" || { echo "FAIL --help differs from canonical help-text.txt" >&2; exit 1; }
    grep -q '^Кусьпад++ ' "headless---version.out" || { echo "FAIL --version branded format" >&2; exit 1; }
    grep -q '8\.9\.9\.1' "headless---version.out" || { echo "FAIL --version upstream base missing" >&2; exit 1; }
    # A file literally called --help after the separator opens as a document:
    # the process keeps running the GUI instead of printing and exiting.
    touch -- ./--help
    if env -u DISPLAY -u WAYLAND_DISPLAY timeout 15s "$preview/work/kuspad-plus-plus" -nosession -- --help < /dev/null > /dev/null 2>&1; then
        echo "FAIL file named --help after the separator did not open as a document" >&2; exit 1
    fi
    for run in "$NPP_UI_LANGUAGE" english; do
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    # German upstream carries both a mnemonic and an ellipsis in 47010:
    # the title-only pass proves both are stripped outside EN/RU too.
    timeout 30s "${probe_env[@]}" PREVIEW_ABOUT_PROBE=title-only NPP_UI_LANGUAGE=german         "$preview/work/kuspad-plus-plus" -nosession second.txt
    exit 0
fi
if [[ $probe == run ]]; then
    # The receiver is the only payload the feature ever executes: a private
    # test binary in a directory with spaces and Cyrillic, recording argv as
    # delivered. No network, shell scripts or system services are involved.
    mkdir -p "probe bin"
    c++ -std=c++20 -O2 -Wall -Wextra "$preview/tests/run-receiver.cpp" -o "probe bin/receiver"
    cp -- "probe bin/receiver" before
    mkdir -p "документы probe"
    printf 'hello \xd0\xbc\xd0\xb8\xd1\x80 testword\n' > "документы probe/файл тест.txt"
    printf 'multi\n' > "документы probe/архив тест.tar.GZ"
    export NPP_RUN_RECEIVER="$case_dir/probe bin/receiver" RECEIVER_OUT="$case_dir/receiver.out" RECEIVER_LOG="$case_dir/receiver.log"
    export NPP_RUN_DOC="$case_dir/документы probe/файл тест.txt"
    export NPP_RUN_DOC2="$case_dir/документы probe/архив тест.tar.GZ"
    for run in english russian; do
        rm -rf "runprof-$run" && mkdir -p "runprof-$run/kuspad-plus-plus"
        for stage in main restart; do
            echo "run-harness: starting $run/$stage"
            timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-$run" NPP_UI_LANGUAGE="$run" \
                PREVIEW_RUN_STAGE="$stage" "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt" "документы probe/архив тест.tar.GZ"
            echo "run-harness: finished $run/$stage rc=$?"
        done
    done
    # Foreign profile: a hand-written shortcuts.xml with foreign sections and a
    # user command the instance never confirmed.
    rm -rf runprof-foreign && mkdir -p runprof-foreign/kuspad-plus-plus
    cat > runprof-foreign/kuspad-plus-plus/shortcuts.xml <<EOFXML
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<Macros>
		<Macro name="ForeignMacro" Ctrl="no" Alt="no" Shift="no" Key="0">
			<Action type="1" message="2170" wParam="0" lParam="0" s="z" />
		</Macro>
	</Macros>
	<UnknownSection keep="yes"><inner /></UnknownSection>
	<UserDefinedCommands>
		<Command name="Foreign Cmd" Ctrl="no" Alt="yes" Shift="yes" Key="71" customColour="синий">"$NPP_RUN_RECEIVER" foreign</Command>
	</UserDefinedCommands>
</NotepadPlus>
EOFXML
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-foreign" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=foreign "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # Corrupted file: never overwritten, commands never load.
    rm -rf runprof-corrupt && mkdir -p runprof-corrupt/kuspad-plus-plus
    printf '<<< broken xml not a document' > runprof-corrupt/kuspad-plus-plus/shortcuts.xml
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-corrupt" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=corrupt "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # Concurrent modification is never clobbered; peer-instance saves merge.
    rm -rf runprof-concurrent && mkdir -p runprof-concurrent/kuspad-plus-plus
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-concurrent" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=concurrent "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # Valid XML with a foreign root element: never replaced.
    rm -rf runprof-wrongroot && mkdir -p runprof-wrongroot/kuspad-plus-plus
    cat > runprof-wrongroot/kuspad-plus-plus/shortcuts.xml <<'EOFROOT'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlusPlus>
	<UserDefinedCommands>
		<Command name="Anywhere" Ctrl="no" Alt="no" Shift="no" Key="0">"ignore" x</Command>
	</UserDefinedCommands>
</NotepadPlusPlus>
EOFROOT
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-wrongroot" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=wrongroot "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # A correct but never confirmed file: listed, blocked, then validated.
    rm -rf runprof-unreviewed && mkdir -p runprof-unreviewed/kuspad-plus-plus
    cat > runprof-unreviewed/kuspad-plus-plus/shortcuts.xml <<EOFUNREV
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<UserDefinedCommands>
		<Command name="Legacy Cmd" Ctrl="no" Alt="yes" Shift="no" Key="76" customColour="синий">"$NPP_RUN_RECEIVER" legacy</Command>
	</UserDefinedCommands>
</NotepadPlus>
EOFUNREV
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-unreviewed" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=unreviewed "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # The file appears while the save dialog is open: never overwritten.
    rm -rf runprof-latecreate && mkdir -p runprof-latecreate/kuspad-plus-plus
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-latecreate" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=latecreate "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # The ordinary case: a pre-confirmed file gains exactly one node.
    rm -rf runprof-regular && mkdir -p runprof-regular/kuspad-plus-plus
    cat > runprof-regular/kuspad-plus-plus/shortcuts.xml <<EOFREG
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<Macros>
		<Macro name="ForeignMacro" Ctrl="no" Alt="no" Shift="no" Key="0">
			<Action type="1" message="2170" wParam="0" lParam="0" s="z" />
		</Macro>
	</Macros>
	<UserDefinedCommands>
		<!-- user review comment -->
		<Command name="Trusted Cmd" Ctrl="yes" Alt="no" Shift="no" Key="84" customColour="синий">"$NPP_RUN_RECEIVER" trusted</Command>
	</UserDefinedCommands>
</NotepadPlus>
EOFREG
    hash=$(sha256sum runprof-regular/kuspad-plus-plus/shortcuts.xml | cut -d' ' -f1)
    printf '[run]\nshortcutsTrustedHash=%s\n' "$hash" > runprof-regular/kuspad-plus-plus/kuspad-plus-plus.ini
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-regular" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=regular "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # Two real instances of one profile saving through their own dialogs.
    # Explicit -multiInst: the port defaults to mono-instance routing like the
    # original, so without the flag the second launch would forward into the
    # first instead of being the independent peer this scenario needs.
    rm -rf runprof-pair && mkdir -p runprof-pair/kuspad-plus-plus
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-pair" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=pair-a "$preview/work/kuspad-plus-plus" -multiInst -nosession "документы probe/файл тест.txt" &
    pair_a=$!
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-pair" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=pair-b "$preview/work/kuspad-plus-plus" -multiInst -nosession "документы probe/файл тест.txt" &
    pair_b=$!
    rc_a=0; rc_b=0
    wait "$pair_a" || rc_a=$?
    wait "$pair_b" || rc_b=$?
    echo "run-harness: pair instances rc=$rc_a/$rc_b"
    [[ $rc_a == 0 && $rc_b == 0 ]] || { echo "FAIL pair instances rc=$rc_a/$rc_b" >&2; exit 1; }
    # UTF-16 shortcuts.xml with BOM, cyrillic, macro, comment and foreign
    # whitespace: the saved file must stay consistently encoded.
    rm -rf runprof-utfxml && mkdir -p runprof-utfxml/kuspad-plus-plus
    NPP_RUN_RECEIVER="$NPP_RUN_RECEIVER" python3 - <<'EOFUTF'
import os
receiver = os.environ["NPP_RUN_RECEIVER"]
xml = """<?xml version="1.0" encoding="UTF-16" ?>
<NotepadPlus>
	<Macros>
		<Macro name="МакросКириллица" Ctrl="no" Alt="no" Shift="no" Key="0">
			<Action type="1" message="2170" wParam="0" lParam="0" s="я" />
		</Macro>
	</Macros>
	<!-- заметка пользователя -->
	<UnknownSection keep="yes">  <inner/>  </UnknownSection>
	<UserDefinedCommands>
		<Command name="Старая команда" Ctrl="no" Alt="yes" Shift="no" Key="83" customColour="синий">"%s" старое</Command>
	</UserDefinedCommands>
</NotepadPlus>
""" % receiver
data = b"\xff\xfe" + xml.encode("utf-16-le")
open("runprof-utfxml/kuspad-plus-plus/shortcuts.xml", "wb").write(data)
import hashlib
digest = hashlib.sha256(data).hexdigest()
open("runprof-utfxml/kuspad-plus-plus/kuspad-plus-plus.ini", "w").write("[run]\nshortcutsTrustedHash=%s\n" % digest)
EOFUTF
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-utfxml" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=utfxml "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    # Independent verification with python's expat: the file parses whole.
    python3 -c "
import xml.dom.minidom
with open('runprof-utfxml/kuspad-plus-plus/shortcuts.xml','rb') as f: data=f.read()
doc=xml.dom.minidom.parseString(data)
names=[n.getAttribute('name') for n in doc.getElementsByTagName('Command')]
assert any('Команда сохранена' in n for n in names), names
assert any('Старая команда' in n for n in names), names
macros=[n.getAttribute('name') for n in doc.getElementsByTagName('Macro')]
assert any('МакросКириллица' in m for m in macros), macros
print('PASS run utf16 independent expat parse')
"
    # Confirmed replacement racing an open save dialog: only the intended
    # command joins; execution binds the confirmed version.
    rm -rf runprof-reviewedreplace && mkdir -p runprof-reviewedreplace/kuspad-plus-plus
    NPP_RUN_RECEIVER="$NPP_RUN_RECEIVER" python3 - <<'EOFRR'
import os, hashlib
receiver = os.environ["NPP_RUN_RECEIVER"]
xml = """<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
	<UserDefinedCommands>
		<Command name="существующая" Ctrl="no" Alt="no" Shift="no" Key="0">"%s" stalearg</Command>
	</UserDefinedCommands>
</NotepadPlus>
""" % receiver
data = xml.encode("utf-8")
open("runprof-reviewedreplace/kuspad-plus-plus/shortcuts.xml", "wb").write(data)
digest = hashlib.sha256(data).hexdigest()
open("runprof-reviewedreplace/kuspad-plus-plus/kuspad-plus-plus.ini", "w").write("[run]\nshortcutsTrustedHash=%s\n" % digest)
EOFRR
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/runprof-reviewedreplace" NPP_UI_LANGUAGE=english \
        PREVIEW_RUN_STAGE=reviewedreplace "$preview/work/kuspad-plus-plus" -nosession "документы probe/файл тест.txt"
    exit 0
fi
if [[ $probe == blank-operations ]]; then
    for run in "$NPP_UI_LANGUAGE" english; do
        printf '\x09\xee\xef\x09\xfa\x40\x09\x0d\x0a' > cp932.txt
        printf '\x09\xa2\xa4\x09\xf9\xf9\x09\x0d\x0a' > cp950.txt
        timeout 30s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt cp932.txt cp950.txt
    done
    exit 0
fi
if [[ $probe == style-configurator ]]; then
    cat > sample.cpp <<'STYLECPP'
int answer = 42;
// комментарий
STYLECPP
    for language in english russian; do
        rm -rf -- "каталог с пробелами"
        cfg="$case_dir/stylecfg-$language"
        mkdir -p "$cfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=setup \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=verify \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        broken="$case_dir/stylecfg-broken-$language"
        mkdir -p "$broken"
        rm -rf -- "каталог с пробелами"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$broken" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=broken \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        racecfg="$case_dir/stylecfg-race-$language"
        racedir="$case_dir/style-race-$language"
        mkdir -p "$racecfg/kuspad-plus-plus/themes" "$racedir"
        cp -- "$preview/work/themes/Black board.xml" "$racecfg/kuspad-plus-plus/themes/Океан QA.xml"
        python3 - "$racecfg/kuspad-plus-plus/themes/Океан QA.xml" <<'PYRACE'
import sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_bytes()
data = data.replace(b"</NotepadPlus>", b'<ThirdParty owner="retain-me"/></NotepadPlus>', 1)
path.write_bytes(data)
PYRACE
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$racecfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=race-first \
            NPP_STYLE_RACE_DIR="$racedir" "$preview/work/kuspad-plus-plus" -multiInst -nosession sample.cpp >"$racedir/first.log" 2>&1 &
        first_pid=$!
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$racecfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=race-second \
            NPP_STYLE_RACE_DIR="$racedir" "$preview/work/kuspad-plus-plus" -multiInst -nosession sample.cpp >"$racedir/second.log" 2>&1 &
        second_pid=$!
        set +e
        wait "$second_pid"
        second_rc=$?
        wait "$first_pid"
        first_rc=$?
        set -e
        if [[ $first_rc != 0 || $second_rc != 0 ]]; then
            echo "style two-instance race failed first=$first_rc second=$second_rc" >&2
            cat -- "$racedir/first.log" "$racedir/second.log" >&2
            exit 1
        fi
        cat -- "$racedir/first.log" "$racedir/second.log"

        cleancfg="$case_dir/stylecfg-clean-$language"
        mkdir -p "$cleancfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$cleancfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=builtin-clean \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # Global override: own profile, seeded mini UDL, two launches —
        # the live stage persists the fixture, the restart stage verifies it.
        ovcfg="$case_dir/stylecfg-override-$language"
        mkdir -p "$ovcfg/kuspad-plus-plus/userDefineLangs"
        cat > "$ovcfg/kuspad-plus-plus/userDefineLangs/mini.xml" <<'MINIUDL'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="mini" ext="mini" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
MINIUDL
        printf 'alpha plain\n' > sample.mini
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ovcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp sample.mini
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ovcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp sample.mini

        # 79b conflict rollback: own profile, three launches — conflicted
        # save refused and cancelled, restart without premature colours,
        # resolution and a repeated save that persists exactly the intent.
        ovccfg="$case_dir/stylecfg-ovconflict-$language"
        mkdir -p "$ovccfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ovccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override-conflict \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ovccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override-conflict2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ovccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override-conflict3 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79c startup crash: a mode slot disagreeing with the selection key,
        # both directions, exact acceptance profile — survival plus the theme
        # actually reaching the document is the regression proof.
        slcfg="$case_dir/stylecfg-slotlight-$language"
        mkdir -p "$slcfg/kuspad-plus-plus"
        printf '[DarkMode]\nMode=0\nLightThemeName=Obsidian.xml\n' > "$slcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$slcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=slot-light \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession sample.cpp
        sdcfg="$case_dir/stylecfg-slotdark-$language"
        mkdir -p "$sdcfg/kuspad-plus-plus"
        printf '[DarkMode]\nMode=1\nDarkThemeName=Obsidian.xml\n' > "$sdcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sdcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=slot-dark \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession sample.cpp

        # Stage 134 / upstream 1c7b23e4e: a hostile theme with a negative
        # fontSize on the cpp instruction word — the live stage checks the
        # load, the blank dialog field and a clean edit round trip, the
        # restart stage verifies the lexer stays clean and the genuine edit
        # persists. The user copy shadows the installed default stylers.xml.
        nfcfg="$case_dir/stylecfg-negfont-$language"
        mkdir -p "$nfcfg/kuspad-plus-plus"
        python3 - "$preview/work/stylers.xml" "$nfcfg/kuspad-plus-plus/stylers.xml" <<'PYNEGFONT'
import re, sys
data = open(sys.argv[1]).read()
m = re.search(r'<WordsStyle name="INSTRUCTION WORD" styleID="5"[^>]*/>', data)
if not m:
    raise SystemExit("cpp INSTRUCTION WORD row not found in stylers.xml")
row = m.group(0).replace('fontSize=""', 'fontSize="-5"')
if row == m.group(0):
    raise SystemExit("fontSize attribute not patched")
open(sys.argv[2], 'w').write(data.replace(m.group(0), row))
PYNEGFONT
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$nfcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=negfont \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$nfcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=negfont2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79c slot discipline: preview writes neither slots nor selection,
        # cancel keeps the profile byte-clean, a real Save binds exactly once.
        tscfg="$case_dir/stylecfg-themeslots-$language"
        mkdir -p "$tscfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$tscfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=theme-slots \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$tscfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=theme-slots2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79d defect 1: a parallel instance's committed flags survive the
        # save of a dialog whose user never touched the override group.
        fpcfg="$case_dir/stylecfg-flagspar-$language"
        mkdir -p "$fpcfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$fpcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=flags-parallel \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79d defect 2: pre-seeded foreign boolean spelling italic=1 — the
        # conflicted save leaves the profile byte-identical end to end.
        fccfg="$case_dir/stylecfg-flagscfl-$language"
        mkdir -p "$fccfg/kuspad-plus-plus"
        printf '[Style]\nGlobalOverride\\italic=1\n' > "$fccfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$fccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=flags-conflict-bytes \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79d defect 3: pinned Light, live preview, simulated desktop palette
        # flip — the preview must survive while the modal dialog is open.
        pdcfg="$case_dir/stylecfg-paldefer-$language"
        mkdir -p "$pdcfg/kuspad-plus-plus"
        printf '[DarkMode]\nMode=0\n' > "$pdcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$pdcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=palette-defer \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79d session regression: seed a normal session, inject the exact
        # slot mismatch into the ini, restore — themed documents, no crash.
        sscfg="$case_dir/stylecfg-slotssn-$language"
        mkdir -p "$sscfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sscfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=slot-session-seed \
            "$preview/work/kuspad-plus-plus" sample.cpp
        python3 - "$sscfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'MISMATCHEOF'
import re, sys
path = sys.argv[1]
text = open(path, encoding='utf-8').read()
# The exact acceptance mismatch: the light slot names a theme while the
# selection key is absent entirely.
text = re.sub(r'(?m)^ThemeFile=.*\n', '', text)
if 'LightThemeName=' in text:
    text = re.sub(r'(?m)^LightThemeName=.*$', 'LightThemeName=Obsidian.xml', text)
elif '[DarkMode]' in text:
    text = text.replace('[DarkMode]\n', '[DarkMode]\nMode=0\nLightThemeName=Obsidian.xml\n', 1)
else:
    text = '[DarkMode]\nMode=0\nLightThemeName=Obsidian.xml\n\n' + text
if 'Mode=' not in text.split('[DarkMode]')[-1].split('[')[0]:
    text = text.replace('LightThemeName=Obsidian.xml', 'Mode=0\nLightThemeName=Obsidian.xml', 1)
open(path, 'w', encoding='utf-8').write(text)
MISMATCHEOF
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sscfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=slot-session \
            "$preview/work/kuspad-plus-plus"

        # 79e: only the ini blocked (empty directory at its path), profile
        # writable — no false success, published XML survives, no resurrection.
        srcfg="$case_dir/stylecfg-selrefuse-$language"
        mkdir -p "$srcfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$srcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-refuse \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79f: escaping round-trip — comma and quote in user theme names.
        sccfg="$case_dir/stylecfg-selcomma-$language"
        mkdir -p "$sccfg/kuspad-plus-plus/themes"
        cp -- "$preview/work/themes/Obsidian.xml" "$sccfg/kuspad-plus-plus/themes/Океан, QA.xml"
        cp -- "$preview/work/themes/Obsidian.xml" "$sccfg/kuspad-plus-plus/themes/Океан\" QA.xml"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-comma \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-comma2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79f: rollback restores the exact prior quoted value, active flags intact.
        srbcfg="$case_dir/stylecfg-selrb-$language"
        mkdir -p "$srbcfg/kuspad-plus-plus/themes"
        cp -- "$preview/work/themes/Obsidian.xml" "$srbcfg/kuspad-plus-plus/themes/prior, theme.xml"
        printf '[Style]\nThemeFile="%s/kuspad-plus-plus/themes/prior, theme.xml"\nGlobalOverride\\fg=true\n' "$srbcfg" > "$srbcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$srbcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-rollback \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79f: the Yes-path of the unsaved-theme switch hits the same honest refusal.
        sycfg="$case_dir/stylecfg-selyes-$language"
        mkdir -p "$sycfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sycfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-yesrefuse \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79g: foreign typed values survive the refusal byte-identically.
        stcfg="$case_dir/stylecfg-seltype-$language"
        mkdir -p "$stcfg/kuspad-plus-plus"
        python3 - "$stcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'TYPEEOF'
import sys
open(sys.argv[1], 'w', encoding='utf-8').write(
    '[Foreign]\nmyList=one, two, three\nmyBinary=@ByteArray(abc\\0def)\n')
TYPEEOF
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$stcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-typing \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79g: a parallel foreign edit after the dialog opened survives the save.
        spcfg="$case_dir/stylecfg-selpar-$language"
        mkdir -p "$spcfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$spcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-parallel \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79g ambient control: no dialog at all.
        sacfg="$case_dir/stylecfg-selamb-$language"
        mkdir -p "$sacfg/kuspad-plus-plus"
        printf '[Style]\nGlobalOverride\\fg=true\n' > "$sacfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$sacfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-ambient \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79h: a foreign QUOTED false survives the rollback of a refused publish.
        qrcfg="$case_dir/stylecfg-quotedrb-$language"
        mkdir -p "$qrcfg/kuspad-plus-plus/themes"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$qrcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=override-quoted-rollback \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 79i: capture honesty — unreadable refuses, empty means no keys.
        chcfg="$case_dir/stylecfg-capture-$language"
        mkdir -p "$chcfg/kuspad-plus-plus"
        printf '[Style]\nprobeSeed=1\n' > "$chcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$chcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=selection-capture \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 80: user ext/keywords — live preview, save, restart persistence.
        ekcfg="$case_dir/stylecfg-extkw-$language"
        mkdir -p "$ekcfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ekcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keywords \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ekcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keywords2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 80: cancel rollback and the clearing round-trip.
        eccfg="$case_dir/stylecfg-extcancel-$language"
        mkdir -p "$eccfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$eccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keycancel \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 80: the write refusal leaves nothing behind.
        ercfg="$case_dir/stylecfg-extrefuse-$language"
        mkdir -p "$ercfg/kuspad-plus-plus/themes"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$ercfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keyrefuse \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 80-fix: deterministic ordering — a crafted stylers.xml with python
        # before cpp, both naming confext; two instre1 rows, same-name rows
        # and a mixed-content row.
        okcfg="$case_dir/stylecfg-extorder-$language"
        mkdir -p "$okcfg/kuspad-plus-plus"
        cp -- "$preview/work/stylers.xml" "$okcfg/kuspad-plus-plus/stylers.xml"
        python3 - "$okcfg/kuspad-plus-plus/stylers.xml" <<'PYORDER'
import sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
# Both cpp and python name confext; python moves BEFORE cpp in document
# order — the alphabetical desc priority must still hand the win to cpp.
data = data.replace('<LexerType name="cpp" desc="C++" ext=""', '<LexerType name="cpp" desc="C++" ext="confext"', 1)
data = data.replace('<LexerType name="python" desc="Python" ext=""', '<LexerType name="python" desc="Python" ext="confext"', 1)
python_start = data.index('<LexerType name="python"')
python_end = data.index('</LexerType>', python_start) + len('</LexerType>')
python_block = data[python_start:python_end]
data = data[:python_start] + data[python_end:]
cpp_start = data.index('<LexerType name="cpp"')
data = data[:cpp_start] + python_block + '\n        ' + data[cpp_start:]
# Positions shifted with the insertion — recompute against the moved cpp.
cpp_start = data.index('<LexerType name="cpp"')
# Two instre1 rows: the LAST in document order must win the class.
# Two same-name rows and one mixed-content row exercise positional editing.
crafted = ('<WordsStyle name="CRAFTED FIRST" styleID="18" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" keywordClass="instre1">orderfirst</WordsStyle>\n'
           '            <WordsStyle name="CRAFTED SECOND" styleID="19" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" keywordClass="instre1">ordersecond</WordsStyle>\n'
           '            <WordsStyle name="DUPROW" styleID="20" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" keywordClass="instre2">dupfirst</WordsStyle>\n'
           '            <WordsStyle name="DUPROW" styleID="21" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" keywordClass="instre2">dupsecond</WordsStyle>\n'
           '            <WordsStyle name="MIXEDROW" styleID="22" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" keywordClass="instre2"><!--mixed-comment--><ForeignStyle keep="yes">foreignpayload</ForeignStyle><![CDATA[mixedcdata]]>shadowedtext</WordsStyle>\n'
           '            <WordsStyle name="MERGEONE" styleID="23" fgColor="FF0000" bgColor="111111" fontStyle="1" colorStyle="3" />\n'
           '            <WordsStyle name="MERGETWO" styleID="23" bgColor="00FF00" fontStyle="0" colorStyle="2" />\n'
           '            <WordsStyle name="MERGEFG1" styleID="25" fgColor="FF0000" colorStyle="3" />\n'
           '            <WordsStyle name="MERGEFG2" styleID="25" fontStyle="0" />\n'
           '            <WordsStyle name="BADID" styleID="abc" fgColor="FF00FF" fontStyle="0" />\n'
           '            <WordsStyle name="HEXROW" styleID="0x18" fgColor="123456" fontStyle="0" />\n'
           '            <WordsStyle name="ZEROROW" styleID="08" fgColor="234567" fontStyle="0" />\n'
           '            <WordsStyle name="OVERFLOWROW" styleID="4294967296" fgColor="FF00FF" fontStyle="0" />\n'
           '            <WordsStyle name="TRUNCROW" styleID="4294967301" fgColor="FF00FF" fontStyle="0" />\n'
           '        </LexerType>')
cpp_end = data.index('</LexerType>', cpp_start)
data = data[:cpp_end] + crafted + data[cpp_end + len('</LexerType>'):]
# A case-variant foreign lexer ahead of the real cpp exactly like the
# acceptance repro, an unknown lexer claiming the stock cs, and java naming
# udlconfext for the UDL priority check.
extra = ('<LexerType name="CPP" desc="C++ copy" ext="shadowext">\n'
         '            <WordsStyle name="SHADOWROW" styleID="30" fgColor="123456" bgColor="FFFFFF" fontStyle="0" keywordClass="instre1">shadowword</WordsStyle>\n'
         '        </LexerType>\n'
         '        <LexerType name="nosuchlexer" desc="NoSuchLexer" ext="cs">\n'
         '            <WordsStyle name="NOSTYLE" styleID="1" fgColor="000000" bgColor="FFFFFF" fontStyle="0" />\n'
         '        </LexerType>\n'
         '        ')
data = data[:cpp_start] + extra + data[cpp_start:]
data = data.replace('<LexerType name="java" desc="Java" ext=""', '<LexerType name="java" desc="Java" ext="udlconfext"', 1)
# Hex numeric attributes on a live stock row and a nameless lexer element.
# The row exists in several lexers — anchor the replacement inside cpp.
cpp_row_at = data.index('<WordsStyle name="INSTRUCTION WORD" styleID="5" fgColor="0000FF" bgColor="FFFFFF" fontName="" fontStyle="1" fontSize="" keywordClass="instre1" />', cpp_start)
cpp_row_end = cpp_row_at + len('<WordsStyle name="INSTRUCTION WORD" styleID="5" fgColor="0000FF" bgColor="FFFFFF" fontName="" fontStyle="1" fontSize="" keywordClass="instre1" />')
data = data[:cpp_row_at] + '<WordsStyle name="INSTRUCTION WORD" styleID="5" fgColor="0000FF" bgColor="FFFFFF" fontName="" fontStyle="0x5" fontSize="0xC" colorStyle="0x3" keywordClass="instre1" />' + data[cpp_row_end:]
data = data.replace('        <LexerType name="java"',
                    '<LexerType name="" desc="NoName" ext="nonameext"><WordsStyle name="NONAME" styleID="1" fgColor="000000" bgColor="FFFFFF" fontStyle="0" /></LexerType>\n        <LexerType name="java"', 1)
path.write_text(data, encoding="utf-8")
PYORDER
        cat > "$okcfg/kuspad-plus-plus/userDefineLang.xml" <<'UDLORDER'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="OrderUdl" ext="udlconfext" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">udlorderword</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLORDER
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$okcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keyorder \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$okcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keyorder2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$okcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keyduplex \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$okcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=ext-keyduplex2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # Transparency (stage 81): own profile, one launch — control identity,
        # localized captions, real alpha rendering, session memory across
        # reopening, dirty-neutrality and the lossless opaque restore.
        transcfg="$case_dir/stylecfg-trans-$language"
        mkdir -p "$transcfg"
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$transcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=transparency \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp

        # 82: model merge — a crafted OLD user stylers.xml (modelDate 20200101,
        # javascript.js lexer and cpp PREPROCESSOR row deleted, cpp NUMBER
        # bgColor dropped, Line-number-margin widget deleted, user colour/
        # keywords/ext customizations plus foreign content) must gain the
        # missing pieces in memory while every byte on disk stays untouched
        # until the explicit save.
        mdcfg="$case_dir/stylecfg-modelmerge-$language"
        mkdir -p "$mdcfg/kuspad-plus-plus"
        cp -- "$preview/work/stylers.xml" "$mdcfg/kuspad-plus-plus/stylers.xml"
        python3 - "$mdcfg/kuspad-plus-plus/stylers.xml" "$repo/PowerEditor/src/stylers.model.xml" <<'PYMERGE'
import re, sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
# The current date is never a written-down constant: it is read from the
# generated user copy itself and cross-checked against the shipped upstream
# model sample, so a version bump of the model can never strand this fixture,
# and a product carrying a stale model fails right here.
actual = re.search(r'modelDate="(\d{8})"', data)
assert actual, 'generated stylers.xml carries an 8-digit modelDate'
sample = re.search(r'modelDate="(\d{8})"', Path(sys.argv[2]).read_text(encoding="utf-8"))
assert sample and sample.group(1) == actual.group(1), 'product copy carries the shipped model date'
data = data.replace('modelDate="%s"' % actual.group(1), 'modelDate="20200101"', 1)
assert 'modelDate="20200101"' in data
# Delete the whole javascript.js lexer — the clone-back test.
js_start = data.index('<LexerType name="javascript.js"')
js_end = data.index('</LexerType>', js_start) + len('</LexerType>')
data = data[:js_start] + data[js_end:]
# Delete the cpp PREPROCESSOR row — the row-clone test. Every cpp-row
# edit is anchored inside the cpp block: identical rows exist in other
# lexers and an unanchored replace would hit those first.
cpp_at = data.index('<LexerType name="cpp"')
cpp_end0 = data.index('</LexerType>', cpp_at)
pre_row = '<WordsStyle name="PREPROCESSOR" styleID="9" fgColor="804000" bgColor="FFFFFF" fontName="" fontStyle="0" fontSize="" />'
pre_at = data.index(pre_row, cpp_at)
assert pre_at < cpp_end0
data = data[:pre_at] + data[pre_at + len(pre_row):]
# Drop bgColor from cpp NUMBER — the attribute re-add test.
cpp_at = data.index('<LexerType name="cpp"')
cpp_end0 = data.index('</LexerType>', cpp_at)
num_row = '<WordsStyle name="NUMBER" styleID="4" fgColor="FF8000" bgColor="FFFFFF" fontName="" fontStyle="0" fontSize="" />'
num_at = data.index(num_row, cpp_at)
assert num_at < cpp_end0
data = (data[:num_at]
    + '<WordsStyle name="NUMBER" styleID="4" fgColor="FF8000" fontName="" fontStyle="0" fontSize="" />'
    + data[num_at + len(num_row):])
# Customize the cpp INSTRUCTION WORD colour and carry user keyword text.
cpp_at = data.index('<LexerType name="cpp"')
ins_row = '<WordsStyle name="INSTRUCTION WORD" styleID="5" fgColor="0000FF" bgColor="FFFFFF" fontName="" fontStyle="1" fontSize="" keywordClass="instre1" />'
ins_at = data.index(ins_row, cpp_at)
data = (data[:ins_at]
    + '<WordsStyle name="INSTRUCTION WORD" styleID="5" fgColor="C0FFEE" bgColor="FFFFFF" fontName="" fontStyle="1" fontSize="" keywordClass="instre1">mergecustomkey</WordsStyle>'
    + data[ins_at + len(ins_row):])
# User extension on the cpp lexer itself.
data = data.replace('<LexerType name="cpp" desc="C++" ext="">', '<LexerType name="cpp" desc="C++" ext="mergeext">', 1)
# Foreign unknown content inside the cpp lexer.
cpp_end = data.index('</LexerType>', cpp_at)
data = data[:cpp_end] + '<ForeignMerge keep="yes">foreignMergePayload</ForeignMerge>\n        ' + data[cpp_end:]
# Delete the Line number margin widget — the widget clone-back test.
widget_row_at = data.index('<WidgetStyle name="Line number margin"')
widget_row_end = data.index('/>', widget_row_at) + 2
data = data[:widget_row_at] + data[widget_row_end:]
path.write_text(data, encoding="utf-8")
(path.parent.parent / 'crafted-copy.xml').write_text(data, encoding="utf-8")
PYMERGE
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$mdcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=model-merge \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$mdcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=model-merge2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        # 83: WidgetStyle colours of the theme reach the Qt widgets. The first
        # profile seeds a user stylers.xml with distinctive widget rows; the
        # second seeds a customized bank theme copy for the configurator
        # preview/cancel/save/restart path.
        wtcfg="$case_dir/stylecfg-widget-$language"
        mkdir -p "$wtcfg/kuspad-plus-plus"
        cp -- "$preview/work/stylers.xml" "$wtcfg/kuspad-plus-plus/stylers.xml"
        python3 - "$wtcfg/kuspad-plus-plus/stylers.xml" <<'PYWIDGET'
import re, sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
def recolor(data, name, attr, value):
    row_at = data.index('<WidgetStyle name="%s"' % name)
    row_end = data.index('/>', row_at)
    row = data[row_at:row_end]
    if attr + 'Color="' in row:
        row = re.sub(attr + 'Color="[0-9A-Fa-f]*"', attr + 'Color="' + value + '"', row, count=1)
    else:
        row += ' ' + attr + 'Color="' + value + '"'
    return data[:row_at] + row + data[row_end:]
data = recolor(data, 'Active tab focused indicator', 'fg', 'E600E6')
data = recolor(data, 'Active tab unfocused indicator', 'fg', '00E6E6')
data = recolor(data, 'Active tab text', 'fg', 'E60000')
data = recolor(data, 'Inactive tabs', 'fg', '00E600')
data = recolor(data, 'Inactive tabs', 'bg', '333333')
data = recolor(data, 'Tab color 1', 'bg', '123456')
data = recolor(data, 'Tab color dark mode 1', 'bg', '654321')
data = recolor(data, 'Find status: Not found', 'fg', 'C000FF')
data = recolor(data, 'Find status: Message', 'fg', '00C0FF')
data = recolor(data, 'Find status: Search end reached', 'fg', '00FF80')
path.write_text(data, encoding="utf-8")
PYWIDGET
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$wtcfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=widget-theme \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        # 83a: invalid hex colors collapse to the -1 sentinel exactly like a
        # missing attribute — the compiled fallbacks keep ownership, the
        # white artifact of the unguarded upstream paths is not copied.
        wicfg="$case_dir/stylecfg-widgetinv-$language"
        mkdir -p "$wicfg/kuspad-plus-plus"
        cp -- "$preview/work/stylers.xml" "$wicfg/kuspad-plus-plus/stylers.xml"
        python3 - "$wicfg/kuspad-plus-plus/stylers.xml" <<'PYWINV'
import re, sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
def corrupt(data, name, attr):
    row_at = data.index('<WidgetStyle name="%s"' % name)
    row_end = data.index('/>', row_at)
    row = re.sub(attr + 'Color="[0-9A-Fa-f]*"', attr + 'Color="ZZZZ"', data[row_at:row_end], count=1)
    return data[:row_at] + row + data[row_end:]
data = corrupt(data, 'Active tab unfocused indicator', 'fg')
data = corrupt(data, 'Tab color 1', 'bg')
data = corrupt(data, 'Find status: Not found', 'fg')
path.write_text(data, encoding="utf-8")
PYWINV
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$wicfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=widget-theme-invalid \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        wccfg="$case_dir/stylecfg-widgetcfg-$language"
        mkdir -p "$wccfg/kuspad-plus-plus/themes"
        cp -- "$preview/work/themes/Obsidian.xml" "$wccfg/kuspad-plus-plus/themes/Виджеты QA.xml"
        python3 - "$wccfg/kuspad-plus-plus/themes/Виджеты QA.xml" <<'PYWCFG'
import sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
row_at = data.index('<WidgetStyle name="Active tab focused indicator"')
row_end = data.index('/>', row_at)
row = data[row_at:row_end].replace('fgColor="FAAA3C"', 'fgColor="123123"', 1)
data = data[:row_at] + row + data[row_end:]
row_at = data.index('<WidgetStyle name="Tab color 1"')
row_end = data.index('/>', row_at)
row = data[row_at:row_end].replace('bgColor="F3F0CB"', 'bgColor="A1A2A3"', 1)
data = data[:row_at] + row + data[row_end:]
path.write_text(data, encoding="utf-8")
PYWCFG
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$wccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=widget-theme-cfg \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
        timeout 35s "${probe_env[@]}" XDG_CONFIG_HOME="$wccfg" NPP_UI_LANGUAGE="$language" PREVIEW_STYLE_STAGE=widget-theme-cfg2 \
            "$preview/work/kuspad-plus-plus" -nosession sample.cpp
    done
    exit 0
fi
if [[ $probe == user-defined-languages ]]; then
    cfg="$case_dir/udlcfg/kuspad-plus-plus"
    mkdir -m 700 -p "$cfg/functionList" "$cfg/userDefineLangs"
    cat > "$cfg/userDefineLangs/regexGlobalTest.xml" <<'UDLX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="regexGlobalTest" ext="rgt" udlVersion="2.1"><Settings><Global caseIgnored="no" allowFoldOfComments="no" foldCompact="no" forcePureLC="0" decimalSeparator="0" /><Prefix Keywords1="no" Keywords2="no" Keywords3="no" Keywords4="no" Keywords5="no" Keywords6="no" Keywords7="no" Keywords8="no" /></Settings><KeywordLists><Keywords name="Comments">00// 01 02 03/* 04*/</Keywords><Keywords name="Numbers, prefix1"></Keywords><Keywords name="Numbers, prefix2"></Keywords><Keywords name="Numbers, extras1"></Keywords><Keywords name="Numbers, extras2"></Keywords><Keywords name="Numbers, suffix1"></Keywords><Keywords name="Numbers, suffix2"></Keywords><Keywords name="Numbers, range"></Keywords><Keywords name="Operators1"></Keywords><Keywords name="Operators2"></Keywords><Keywords name="Folders in code1, open"></Keywords><Keywords name="Folders in code1, middle"></Keywords><Keywords name="Folders in code1, close"></Keywords><Keywords name="Folders in code2, open"></Keywords><Keywords name="Folders in code2, middle"></Keywords><Keywords name="Folders in code2, close"></Keywords><Keywords name="Folders in comment, open"></Keywords><Keywords name="Folders in comment, middle"></Keywords><Keywords name="Folders in comment, close"></Keywords><Keywords name="Keywords1">alpha beta</Keywords><Keywords name="Keywords2"></Keywords><Keywords name="Keywords3"></Keywords><Keywords name="Keywords4"></Keywords><Keywords name="Keywords5"></Keywords><Keywords name="Keywords6"></Keywords><Keywords name="Keywords7"></Keywords><Keywords name="Keywords8"></Keywords><Keywords name="Delimiters">00( 01 02) 03 04 05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="COMMENTS" fgColor="008000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="LINE COMMENTS" fgColor="008000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="NUMBERS" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /><WordsStyle name="KEYWORDS2" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS3" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS4" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS5" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS6" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS7" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS8" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="OPERATORS" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="FOLDER IN CODE1" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="FOLDER IN CODE2" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="FOLDER IN COMMENT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS1" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS2" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS3" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS4" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS5" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS6" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS7" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS8" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
UDLX
    python3 - "$cfg/userDefineLangs/regexGlobalTest.xml" <<'PYFOREIGN'
import sys
from pathlib import Path
path = Path(sys.argv[1])
text = path.read_text(encoding="utf-8")
text = text.replace('<NotepadPlus>', '<NotepadPlus rootKeep="yes"><!--root-comment--><ForeignRoot keep="yes" />', 1)
text = text.replace('</KeywordLists>', '</KeywordLists><!--inside-language-comment--><ForeignInLang keep="yes"><nested value="1" /></ForeignInLang>', 1)
path.write_text(text, encoding="utf-8")
# The common default file intentionally carries the same foreign data shape.
default = text.replace('name="regexGlobalTest"', 'name="DefaultLang"').replace('ext="rgt"', 'ext="dfu"')
(path.parent.parent / "userDefineLang.xml").write_text(default, encoding="utf-8")
PYFOREIGN
    cat > "$cfg/userDefineLangs/Sparse.xml" <<'SPARSEX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus sparseRoot="kept"><UserLang name="Sparse" ext="sps" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">sparseword</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>
SPARSEX
    cp "$repo/PowerEditor/installer/filesForTesting/overrideMap.xml" "$cfg/functionList/overrideMap.xml"
    cp "$repo/PowerEditor/installer/filesForTesting/regexGlobalTest.xml" "$cfg/functionList/regexGlobalTest.xml"
    printf 'alpha // note\n(outer (inner x))\n(second)\n' > sample.rgt
    python3 - "$cfg/userDefineLangs/regexGlobalTest.xml" "$cfg/userDefineLangs/NppExec.xml" <<'PYNPPUDL'
import sys
from pathlib import Path
text = Path(sys.argv[1]).read_text(encoding="utf-8")
text = text.replace('name="regexGlobalTest"', 'name="NppExec"').replace('ext="rgt"', 'ext=""')
Path(sys.argv[2]).write_text(text, encoding="utf-8")
PYNPPUDL
    mkdir regexcase nppexeccase
    cp "$repo/PowerEditor/Test/FunctionList/udl-regexGlobalTest/unitTest" regexcase/unitTest
    cp "$repo/PowerEditor/Test/FunctionList/udl-regexGlobalTest/unitTest.expected.result" regex-expected.json
    cp "$repo/PowerEditor/Test/FunctionList/udl-NppExec/unitTest" nppexeccase/unitTest
    cp "$repo/PowerEditor/Test/FunctionList/udl-NppExec/unitTest.expected.result" nppexec-expected.json
    cp "$repo/PowerEditor/bin/userDefineLangs/markdown._preinstalled.udl.xml" markdown-import.xml
    sha256sum "$cfg/userDefineLangs/regexGlobalTest.xml" "$cfg/userDefineLangs/NppExec.xml" "$cfg/functionList/overrideMap.xml" > xml-before.sha
    for run in english russian; do
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/udlcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=lex \
            "$preview/work/kuspad-plus-plus" -nosession sample.rgt
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/udlcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=function PREVIEW_UDL_NAME=regexGlobalTest PREVIEW_UDL_EXPECTED="$case_dir/regex-expected.json" \
            "$preview/work/kuspad-plus-plus" -nosession -udl=regexGlobalTest regexcase/unitTest
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/udlcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=function PREVIEW_UDL_NAME=NppExec PREVIEW_UDL_EXPECTED="$case_dir/nppexec-expected.json" \
            "$preview/work/kuspad-plus-plus" -nosession -udl=NppExec nppexeccase/unitTest
    done
    # Ordinary session round trip (not -nosession): the UDL is serialized by
    # its NAME, restored after restart, and the cloned second view is restored too.
    mkdir -p "$case_dir/sessionudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/sessionudlcfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sessionudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=lex \
        "$preview/work/kuspad-plus-plus" sample.rgt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sessionudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=lex \
        "$preview/work/kuspad-plus-plus"
    mkdir -p "$case_dir/editudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/editudlcfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/editudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=editor \
        "$preview/work/kuspad-plus-plus" -nosession sample.rgt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/editudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=preservation \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/editudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=restart \
        "$preview/work/kuspad-plus-plus" -nosession sample.rgt
    # Stage-131 durability: the accepted edit of the dock-close commit is on
    # the disk before any exit, the scratch draft is never silently written,
    # an untouched open + close writes nothing — and the forced-kill proof:
    # the probe parks after the mutations, the shell SIGKILLs it, and the
    # bytes already on the disk must carry the accepted edit.
    durudl="$case_dir/durudlcfg"
    mkdir -p "$durudl/kuspad-plus-plus/userDefineLangs"
    cat > "$durudl/kuspad-plus-plus/userDefineLangs/mini.xml" <<'MINISEED'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="mini" ext="mini" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
MINISEED
    printf 'plain\n' > dursample.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$durudl" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=durability \
        "$preview/work/kuspad-plus-plus" -nosession dursample.txt
    # The park profile needs the pristine seed, not the already-committed copy.
    durpark="$case_dir/durudlparkcfg"
    mkdir -p "$durpark/kuspad-plus-plus/userDefineLangs"
    cat > "$durpark/kuspad-plus-plus/userDefineLangs/mini.xml" <<'MINISEED2'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="mini" ext="mini" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" colorStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
MINISEED2
    durxml="$durpark/kuspad-plus-plus/userDefineLangs/mini.xml"
    # No timeout wrapper: env execs the editor in-place, so udlpark_pid IS
    # the editor itself and SIGKILLing it really tests the forced kill — the
    # wrapper made the kill hit timeout(1) while the editor survived, and the
    # proof was vacuous. park_child_pid arms the EXIT-trap reap for every
    # failure or interruption path out of this block.
    PREVIEW_UDL_PARK=1 "${probe_env[@]}" XDG_CONFIG_HOME="$durpark" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=durability \
        "$preview/work/kuspad-plus-plus" -nosession dursample.txt > udlpark.log 2>&1 &
    udlpark_pid=$!
    park_child_pid=$udlpark_pid
    for wait_pass in $(seq 1 80); do
        grep -q 'PASS UDL durability' udlpark.log 2>/dev/null && break
        sleep 0.25
    done
    if ! grep -q 'PASS UDL durability' udlpark.log; then
        echo "FAIL UDL park probe never reached the parked state"; cat udlpark.log
        kill -9 "$udlpark_pid" 2>/dev/null || true
        wait "$udlpark_pid" 2>/dev/null || true
        park_child_pid=
        exit 1
    fi
    # The kill must prove itself: the editor has to be alive for it and the
    # wait status must be exactly 137 (128+SIGKILL) — a self-exited probe or
    # any other death would mean nothing was force-killed at all.
    if ! kill -9 "$udlpark_pid" 2>/dev/null; then
        echo "FAIL parked UDL editor was not alive for the forced kill"
        wait "$udlpark_pid" 2>/dev/null || true
        park_child_pid=
        exit 1
    fi
    kill_status=0
    wait "$udlpark_pid" 2>/dev/null || kill_status=$?
    park_child_pid=
    if [[ $kill_status != 137 ]]; then
        echo "FAIL parked UDL editor death was not the SIGKILL (wait status $kill_status)"
        exit 1
    fi
    # No leftover children: the reaped pid must be gone for good — kill -0
    # of a reaped process fails, anything else means the proof left debris.
    if kill -0 "$udlpark_pid" 2>/dev/null; then
        echo "FAIL killed UDL editor is still present after the reap"
        exit 1
    fi
    grep -q 'durabilitee' "$durxml" || { echo "FAIL forced kill lost the accepted UDL edit"; exit 1; }
    ! grep -q 'scratchtoken' "$durxml" || { echo "FAIL scratch draft reached the disk"; exit 1; }
    echo "PASS forced kill after the UDL close loses no accepted edit"
    export RETAIN_CFG_DIR="$case_dir/retainxml"
    # Stage-100 retention fixture: a UDL 2.1 whose Keywords1 is exactly
    # 42005 UTF-16 units ("token0000 .. token4199 Финал") — far past the
    # 32767 ceiling that silently truncated every long list on open, close,
    # paste and unrelated edits. Keywords2 carries supplementary-plane and
    # cyrillic content across the historic barrier, Keywords3 embedded
    # newlines and repeated spaces, Operators1 a long symbol list, plus a
    # foreign node that must survive every rewrite.
    python3 - <<'PYRETAIN'
import os
from pathlib import Path
cfg = Path(os.environ["RETAIN_CFG_DIR"])
cfg.mkdir(parents=True, exist_ok=True)
tokens = ["token%04d" % i for i in range(4200)]
kw1 = " ".join(tokens) + " Финал"
assert len(kw1) == 42005, len(kw1)
kw2 = "k" * 32766 + "\U0001F600" + "ЯХвостΩ" + " z" * 200
kw3 = "line1word1\n  line2word2   spaced    multi  \nline3"
ops = ("+-*/%^~!?:;.," * 2600)[:33000]
styles = ('<WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
          '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" />')
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="RetainCase" ext="rtc" udlVersion="2.1">'
       '<Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists>'
       '<Keywords name="Keywords1">' + kw1 + '</Keywords>'
       '<Keywords name="Keywords2">' + kw2 + '</Keywords>'
       '<Keywords name="Keywords3">' + kw3 + '</Keywords>'
       '<Keywords name="Operators1">' + ops + '</Keywords>'
       '</KeywordLists><ForeignInRetain keep="yes" />'
       '<Styles>' + styles + '</Styles></UserLang></NotepadPlus>\n')
(cfg / "retainCase.xml").write_text(xml, encoding="utf-8")
# Stage-101 fixture: carriage returns enter keyword lists only through XML
# character references — the panel must keep an unedited list byte-exact even
# when a sibling field is edited and committed.
mc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="MultilineCase" ext="mlc" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>'
      '<Keywords name="Keywords1">seed</Keywords>'
      '<Keywords name="Keywords2">cralpha&#xD;crbeta tail</Keywords>'
      '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "multilineCase.xml").write_text(mc, encoding="utf-8")
# Stage-101a fixture: the exact adversarial acceptance content in all eight
# keyword lists — NBSP, U+2028, U+2029 literals, CR only as a &#13; reference,
# double spaces, a supplementary-plane wolf and empty lines.
body = 'A\u00a0\u0411\u2028C\u2029D&#13;E  \U0001F43A\n\nZ'
kw = ''.join('<Keywords name="Keywords%d">' % i + body + '</Keywords>' for i in range(1, 9))
mg = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="MergeCase" ext="mgc" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>' + kw + '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "mergeCase.xml").write_text(mg, encoding="utf-8")
# Stage-101b fixture: ShiftCase probes separator-origin tracking — a lone CR
# in Keywords1 (A&#13;B), a long Keywords2 with inherited U+2029/CR/CRLF/LF
# breaks deep in the middle and marker words at both ends.
longmid = (' '.join('word%d' % i for i in range(2000)))
longbody = 'HEAD\u2029' + longmid + '&#13;' + longmid + '&#13;\n' + longmid + '\nTAIL'
repblocks = ('blk&#13;' * 80) + 'end'
skw = ('<Keywords name="Keywords1">A&#13;B</Keywords>'
       '<Keywords name="Keywords2">' + longbody + '</Keywords>'
       '<Keywords name="Keywords3">' + repblocks + '</Keywords><Keywords name="Keywords4"></Keywords>'
       '<Keywords name="Keywords5"></Keywords><Keywords name="Keywords6"></Keywords>'
       '<Keywords name="Keywords7"></Keywords><Keywords name="Keywords8"></Keywords>')
sc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="ShiftCase" ext="shc" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>' + skw + '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "shiftCase.xml").write_text(sc, encoding="utf-8")
# Stage-101e fixtures: OrbitCase mirrors the reviewed blocker report — a copy
# of the preinstalled markdown UserLang shape (outside comment wrapper, the
# exact 98-char Keywords1) — replace-all paste must keep every pasted LF.
# OrbitCR seeds inherited lone CR / CRLF / U+2029 separators so undoing a
# full replacement must restore the original bytes exactly.
kw1orbit = '../ (../ http:// (http:// https:// (https:// mailto: (mailto: ftp:// (ftp:// ftps:// (ftps:// (/ /'
assert len(kw1orbit) == 98, len(kw1orbit)
oc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><!--outside--><UserLang name="Orbit QA" ext="npporbit" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>'
      '<Keywords name="Keywords1">' + kw1orbit + '</Keywords>'
      '<Keywords name="Keywords2">orbitalpha&#xD;orbitbeta</Keywords>'
      '<Keywords name="Keywords3">plainseed</Keywords>'
      '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "orbitCase.xml").write_text(oc, encoding="utf-8")
ocr = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="OrbitCR" ext="nppocr" udlVersion="2.1">'
       '<Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists>'
       '<Keywords name="Keywords1">crA&#13;crB&#13;&#xA;crC crD&#xA;crE</Keywords>'
       '</KeywordLists>'
       '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
       '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "orbitCr.xml").write_text(ocr, encoding="utf-8")
# Stage-103 fixture: DirectCase seeds the eighteen direct boxes with inherited
# lone CR / CRLF / U+2029 separators, NBSP and plain control content, so the
# no-WANTRETURN multiline port proves exact preservation, pasted line breaks
# and undo restoration through the reparsed XML.
opsbody = '+ - ops&#xD;crx&#xD;&#xA;crlfx u2029x'
dc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="DirectCase" ext="drc" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>'
      '<Keywords name="Operators1">' + opsbody + '</Keywords>'
      '<Keywords name="Operators2">plainops</Keywords>'
      '<Keywords name="Folders in code1, open">foldA&#xD;foldB</Keywords>'
      '<Keywords name="Numbers, prefix1">0x</Keywords>'
      '<Keywords name="Keywords1">seedkw</Keywords>'
      '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "directCase.xml").write_text(dc, encoding="utf-8")
# Stage-104 fixture: SpliceCase carries the exact reviewed indexed content —
# a ((group)) with inherited CRLF/NBSP/astral bytes, tab- and LF-glued token
# continuations, multi-space gaps, bare positional markers, alien tokens and
# unknown indices — plus full delimiter coverage to index 23.
cbody = '00((Лиса&#13;&#10;совa 🐺 край хвост))  00значение&#9;01x&#10;02Y   03 04'
dbody = ('00((Альфа&#13;&#10;бета 🐺 край))  00делим&#9;01x&#10;02Y   03 04 77чужой zzalien '
         '05 06 07 08 09 10 11 12 13 14 15 16 17 18 19 20 21 22 23')
sc4 = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="SpliceCase" ext="spc" udlVersion="2.1">'
       '<Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists>'
       '<Keywords name="Comments">' + cbody + '</Keywords>'
       '<Keywords name="Delimiters">' + dbody + '</Keywords>'
       '<Keywords name="Operators1">spliceops</Keywords>'
       '<Keywords name="Keywords1">seedkw</Keywords>'
       '</KeywordLists>'
       '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
       '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "spliceCase.xml").write_text(sc4, encoding="utf-8")
# Stage-104a fixtures: ArabicCase proves indices are strictly ASCII — the
# Arabic-Indic digits of the leading token are alien content (retrieve of the
# original compares exact characters against the _itow prefix) — and that
# newly created parts append in numeric order; NestedCase/NestedCaseB carry
# the ambiguous nested restart 23((a 01b)) where one byte range is visible in
# two part boxes at once.
abody = '\u0662\u0663foreign 23y 75unknown'
ac = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="ArabicCase" ext="arc" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>'
      '<Keywords name="Comments">00simple</Keywords>'
      '<Keywords name="Delimiters">' + abody + '</Keywords>'
      '<Keywords name="Keywords1">seedkw</Keywords>'
      '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
      '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "arabicCase.xml").write_text(ac, encoding="utf-8")
nbody = '23((a 01b))'
for nname, next_ in (("nestedCase", "ntc"), ("nestedCaseB", "ntb")):
    nc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
          '<NotepadPlus><UserLang name="' + nname + '" ext="' + next_ + '" udlVersion="2.1">'
          '<Settings><Global caseIgnored="no" /></Settings>'
          '<KeywordLists>'
          '<Keywords name="Comments">00simple</Keywords>'
          '<Keywords name="Delimiters">' + nbody + '</Keywords>'
          '<Keywords name="Keywords1">seedkw</Keywords>'
          '</KeywordLists>'
          '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
          '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
    (cfg / (nname + ".xml")).write_text(nc, encoding="utf-8")
# Stage-104b fixtures: nested restarts whose excision or relocation cannot be
# represented without silent loss — the reparse oracle must refuse the write.
# FuseCaseA: excising the 01 prefix re-forms a nested restart of the host
# itself (0123 -> 23 is content, not an index). FuseCaseB: the content digit
# pair re-forms a restart of the very part being edited. FuseCaseC: the
# relocated canonical of one nested part still nests another — relocation
# would duplicate it.
for fname, fext, fbody in (("fuseCaseA", "fca", "23((a 0123b))"),
                           ("fuseCaseB", "fcb", "23((a 0101b))"),
                           ("fuseCaseC", "fcc", "23((a 01((x 02y)) 01z))")):
    fc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
          '<NotepadPlus><UserLang name="' + fname + '" ext="' + fext + '" udlVersion="2.1">'
          '<Settings><Global caseIgnored="no" /></Settings>'
          '<KeywordLists>'
          '<Keywords name="Comments">00simple</Keywords>'
          '<Keywords name="Delimiters">' + fbody + '</Keywords>'
          '<Keywords name="Keywords1">seedkw</Keywords>'
          '</KeywordLists>'
          '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
          '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
    (cfg / (fname + ".xml")).write_text(fc, encoding="utf-8")
# Stage-104d fixture: the reviewed Orbit QA shape — ext npporbit with the
# ambiguous delimiter content of fuse case B, so externally inserting or
# substituting a neighbour language during a refusal proves the identity
# re-resolution of rename/save-as.
stc = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="Orbit QA" ext="npporbit" udlVersion="2.1">'
       '<Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists>'
       '<Keywords name="Comments">00simple</Keywords>'
       '<Keywords name="Delimiters">23((a 0101b))</Keywords>'
       '<Keywords name="Keywords1">orbitseed</Keywords>'
       '</KeywordLists>'
       '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" />'
       '<WordsStyle name="KEYWORDS1" fgColor="FF0000" bgColor="FFFFFF" fontStyle="1" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "staleCase.xml").write_text(stc, encoding="utf-8")
# Stage-104e fixture: Zeta in its own file — the ordinary successful-write
# resync proof edits Orbit QA, externally adds/removes neighbours in the same
# directory and switches here.
zt = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
      '<NotepadPlus><UserLang name="Zeta" ext="zeta" udlVersion="2.1">'
      '<Settings><Global caseIgnored="no" /></Settings>'
      '<KeywordLists>'
      '<Keywords name="Comments">00simple</Keywords>'
      '<Keywords name="Keywords1">zetaseed</Keywords>'
      '</KeywordLists>'
      '<Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>\n')
(cfg / "zetaCase.xml").write_text(zt, encoding="utf-8")
PYRETAIN
    printf 'token0000 x token4199 Финал\n' > sample.rtc
    for run in english russian; do
        rcfg="$case_dir/retaincfg-$run"
        mkdir -p "$rcfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$rcfg/"
        cp "$case_dir/retainxml/retainCase.xml" "$rcfg/kuspad-plus-plus/userDefineLangs/retainCase.xml"
        timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$rcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=retain             "$preview/work/kuspad-plus-plus" -nosession sample.rtc
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$rcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=retain-restart             "$preview/work/kuspad-plus-plus" -nosession sample.rtc
    done
    printf 'plain multiline probe document\n' > multiline-doc.txt
    for run in english russian; do
        mcfg="$case_dir/multilinecfg-$run"
        mkdir -p "$mcfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$mcfg/"
        cp "$case_dir/retainxml/multilineCase.xml" "$mcfg/kuspad-plus-plus/userDefineLangs/multilineCase.xml"
        timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$mcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=multiline \
            "$preview/work/kuspad-plus-plus" -nosession multiline-doc.txt
    done
    for run in english russian; do
        gcfg="$case_dir/mergecfg-$run"
        mkdir -p "$gcfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$gcfg/"
        cp "$case_dir/retainxml/mergeCase.xml" "$gcfg/kuspad-plus-plus/userDefineLangs/mergeCase.xml"
        cp "$case_dir/retainxml/shiftCase.xml" "$gcfg/kuspad-plus-plus/userDefineLangs/shiftCase.xml"
        cp "$case_dir/retainxml/orbitCase.xml" "$gcfg/kuspad-plus-plus/userDefineLangs/orbitCase.xml"
        cp "$case_dir/retainxml/orbitCr.xml" "$gcfg/kuspad-plus-plus/userDefineLangs/orbitCr.xml"
        timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$gcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=merge \
            "$preview/work/kuspad-plus-plus" -nosession multiline-doc.txt
    done
    for run in english russian; do
        dcfg="$case_dir/directcfg-$run"
        mkdir -p "$dcfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$dcfg/"
        cp "$case_dir/retainxml/directCase.xml" "$dcfg/kuspad-plus-plus/userDefineLangs/directCase.xml"
        timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$dcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=direct \
            "$preview/work/kuspad-plus-plus" -nosession multiline-doc.txt
        scfg="$case_dir/indexedcfg-$run"
        mkdir -p "$scfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$scfg/"
        cp "$case_dir/retainxml/spliceCase.xml" "$scfg/kuspad-plus-plus/userDefineLangs/spliceCase.xml"
        cp "$case_dir/retainxml/arabicCase.xml" "$scfg/kuspad-plus-plus/userDefineLangs/arabicCase.xml"
        cp "$case_dir/retainxml/nestedCase.xml" "$scfg/kuspad-plus-plus/userDefineLangs/nestedCase.xml"
        cp "$case_dir/retainxml/nestedCaseB.xml" "$scfg/kuspad-plus-plus/userDefineLangs/nestedCaseB.xml"
        cp "$case_dir/retainxml/fuseCaseA.xml" "$scfg/kuspad-plus-plus/userDefineLangs/fuseCaseA.xml"
        cp "$case_dir/retainxml/fuseCaseB.xml" "$scfg/kuspad-plus-plus/userDefineLangs/fuseCaseB.xml"
        cp "$case_dir/retainxml/fuseCaseC.xml" "$scfg/kuspad-plus-plus/userDefineLangs/fuseCaseC.xml"
        cp "$case_dir/retainxml/staleCase.xml" "$scfg/kuspad-plus-plus/userDefineLangs/staleCase.xml"
        cp "$case_dir/retainxml/zetaCase.xml" "$scfg/kuspad-plus-plus/userDefineLangs/zetaCase.xml"
        # Stage-131 measurement: stripped of the rejected per-write syncs the
        # probe still needs 46s in both languages (the colour round of 24
        # styler dialogs alone outlives the historical 45s — the stop inside
        # it was reproduced deterministically three times), so the cap is 60s:
        # enough for the fixed test pacing, still tight enough to catch hangs.
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$scfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=indexed \
            "$preview/work/kuspad-plus-plus" -nosession multiline-doc.txt
        # Stage-108a colour probe: a standalone process with minimal state —
        # the indexed rounds accumulate enough panel instances that sharing
        # one more round with them is pointer-unsafe; the coverage is the
        # strict manual hex validation of both fields, the lenient strtol XML
        # reading and the empty-attribute black/inheritance distinction.
        cfcfg="$case_dir/colourfixcfg-$run"
        mkdir -p "$cfcfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$cfcfg/"
        timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$cfcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=colourfix \
            "$preview/work/kuspad-plus-plus" -nosession multiline-doc.txt
    done
    # The complete public editor workflow is driven only through the modeless
    # panel buttons, modal name/export/import dialogs and the Language menu. The
    # first process leaves workflow-export.xml and workflow-transfer.xml in this
    # private case directory for restart and independent-profile transfer runs.
    mkdir -p "$case_dir/workflowudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/workflowudlcfg/"
    timeout 45s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/workflowudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=workflow \
        "$preview/work/kuspad-plus-plus" -nosession sample.rgt second.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/workflowudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=workflow-restart \
        "$preview/work/kuspad-plus-plus" -nosession sample.rgt
    mkdir -p "$case_dir/transferudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/transferudlcfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/transferudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=workflow-transfer \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/transferudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=workflow-transfer-restart \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    mkdir -p "$case_dir/workflowrucfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/workflowrucfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/workflowrucfg" NPP_UI_LANGUAGE=russian PREVIEW_UDL_MODE=workflow-russian \
        "$preview/work/kuspad-plus-plus" -nosession sample.rgt second.txt
    # The generic User-Defined command of the original menu: always visible,
    # always enabled, applying the dialog's unnamed live scratch definition.
    # Empty collection in both interface languages, populated collection in
    # English — caption, checkmark, scratch live preview, clone highlighting
    # and byte/undo/selection preservation, with a hard proof that no profile
    # file is ever written by using it.
    printf 'alpha note gamma\nsecond alpha line\n' > generic-sample.txt
    mkdir -p "$case_dir/genericemptycfg"
    for run in english russian; do
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/genericemptycfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=generic \
            "$preview/work/kuspad-plus-plus" -nosession generic-sample.txt second.txt
    done
    mkdir -p "$case_dir/genericudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/genericudlcfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/genericudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=generic \
        "$preview/work/kuspad-plus-plus" -nosession generic-sample.txt second.txt
    # Session round trip of the generic language: written under one interface
    # language, restored under the other — NppIO.cpp:2586 of the original
    # restores it as plain text in every combination. The saved session entry
    # must carry the localized menu caption of the writing language.
    for pair in english:russian russian:english; do
        writer="${pair%%:*}"; restorer="${pair##*:}"
        gcfg="$case_dir/gensession-$writer"
        mkdir -p "$gcfg"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$gcfg" NPP_UI_LANGUAGE="$writer" PREVIEW_UDL_MODE=generic \
            "$preview/work/kuspad-plus-plus" generic-sample.txt second.txt
        gsession=$(find "$gcfg" -name session.xml | head -1)
        [[ -n "$gsession" ]] || { echo "FAIL generic session file missing" >&2; exit 1; }
        if [[ $writer == english ]]; then
            grep -q 'User-Defined' "$gsession" || { echo "FAIL generic session caption missing (english)" >&2; exit 1; }
        else
            grep -q 'Пользовательский' "$gsession" || { echo "FAIL generic session caption missing (russian)" >&2; exit 1; }
        fi
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$gcfg" NPP_UI_LANGUAGE="$restorer" PREVIEW_UDL_MODE=generic-restart \
            "$preview/work/kuspad-plus-plus"
    done
    # Collision contract of getLangFromMenuName (Notepad_plus.cpp:7369-7392):
    # a named language literally carrying the generic caption of the running
    # localization is shadowed by the generic item at restore; under another
    # interface language the same caption is an ordinary named entry again.
    # Unrelated named languages survive in both. Then the manual-flag rule:
    # the generic downgrade must release Save As re-detection after restart,
    # while an explicit built-in pick keeps its manual language.
    mkdir -p "$case_dir/collisioncfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/collisioncfg/"
    python3 - "$case_dir/collisioncfg/kuspad-plus-plus/userDefineLangs/Colliding.xml" <<'PYCOLLIDE'
import sys
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="User-Defined" ext="cud" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists><Keywords name="Keywords1">collidingkeyword</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>\n')
open(sys.argv[1], 'w', encoding='utf-8').write(xml)
PYCOLLIDE
    printf 'collide-sample text\n' > collide.txt
    # Separate profiles: every restart rewrites the session, and the shadowed
    # English restore would otherwise destroy the colliding caption needed by
    # the cross-language proof.
    for target in english russian; do
        ccfg="$case_dir/collisioncfg-$target"
        mkdir -p "$ccfg"
        cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$ccfg/"
        cp "$case_dir/collisioncfg/kuspad-plus-plus/userDefineLangs/Colliding.xml" "$ccfg/kuspad-plus-plus/userDefineLangs/"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$ccfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=generic-collision \
            "$preview/work/kuspad-plus-plus" collide.txt sample.rgt
        # Both interface iterations prove the kept-collision Save As under one
        # fixed name in this shared directory: the previous proof output must
        # not trigger the overwrite confirmation of the real Save As dialog.
        rm -f collision-kept.cpp
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$ccfg" NPP_UI_LANGUAGE="$target" PREVIEW_UDL_MODE=generic-collision-restart \
            "$preview/work/kuspad-plus-plus"
    done
    printf 'saveas-plain text\n' > saveas-plain.txt
    printf 'saveas-control text\n' > saveas-control.txt
    mkdir -p "$case_dir/saveascfg"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/saveascfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=generic-saveas \
        "$preview/work/kuspad-plus-plus" saveas-plain.txt saveas-control.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/saveascfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=generic-saveas-restart \
        "$preview/work/kuspad-plus-plus"
    # Positional drift of a named user language across restarts (the .435
    # acceptance): the numeric command is the collection index at capture
    # time, so deletion, case-change or a mere move of definitions must never
    # assign the foreign numeric occupier — the exact name decides, a lost
    # name downgrades to plain text and releases the manual flag for the Save
    # As re-detection, while colliding captions follow the current-menu
    # priority of the original. Real restarts in both interface languages,
    # with dirty edits, a clone and byte-exact disk files.
    printf 'drift-doc-body plain text\n' > drift-doc.txt
    sha256sum drift-doc.txt > drift-doc.sha
    seed_drift_collection() {
        mkdir -p "$1/kuspad-plus-plus/userDefineLangs"
        python3 - "$1/kuspad-plus-plus/userDefineLangs" <<'PYDRIFT'
import sys
from pathlib import Path
folder = Path(sys.argv[1])
def udl(name, ext):
    return ('<?xml version="1.0" encoding="UTF-8" ?>\n'
            '<NotepadPlus><UserLang name="%s" ext="%s" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings>'
            '<KeywordLists><Keywords name="Keywords1">driftkeyword</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>\n' % (name, ext))
(folder / 'aaa-before.xml').write_text(udl('AlphaBefore', 'abfr'), encoding='utf-8')
(folder / 'orbit-qa.xml').write_text(udl('Orbit QA', 'oqa'), encoding='utf-8')
(folder / 'zzz-after.xml').write_text(udl('ZuluAfter', 'zaf'), encoding='utf-8')
(folder / 'collide-en.xml').write_text(udl('None (Normal Text)', 'nnt'), encoding='utf-8')
(folder / 'collide-ru.xml').write_text(udl('Обычный Текст', 'obt'), encoding='utf-8')
PYDRIFT
    }
    drift_write() { # cfg ui-language pick
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE=drift-write PREVIEW_UDL_PICK="$3" PREVIEW_UDL_CASE="$case_dir" \
            "$preview/work/kuspad-plus-plus" drift-doc.txt
    }
    drift_restart() { # cfg ui-language expect pick
        # The downgrade proof saves under a fixed new name: scenarios share this
        # case directory, so the previous proof output must not trigger the
        # overwrite confirmation of the real Save As dialog.
        rm -f drift-renamed.cpp
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE=drift-restart PREVIEW_UDL_EXPECT="$3" PREVIEW_UDL_PICK="${4:-Orbit QA}" PREVIEW_UDL_CASE="$case_dir" \
            "$preview/work/kuspad-plus-plus"
    }
    # 1. The definition is gone entirely: plain text, no foreign id.
    seed_drift_collection "$case_dir/driftcfg-deleted"
    drift_write "$case_dir/driftcfg-deleted" english "Orbit QA" || { echo "FAIL drift write (deleted)" >&2; exit 1; }
    rm "$case_dir/driftcfg-deleted/kuspad-plus-plus/userDefineLangs/orbit-qa.xml"
    drift_restart "$case_dir/driftcfg-deleted" english orbit-plain || { echo "FAIL drift restart (deleted)" >&2; exit 1; }
    # 2. Only the letter case of the name changed: still a foreign language.
    seed_drift_collection "$case_dir/driftcfg-cased"
    drift_write "$case_dir/driftcfg-cased" english "Orbit QA" || { echo "FAIL drift write (cased)" >&2; exit 1; }
    sed -i 's/name="Orbit QA"/name="orbit qa"/' "$case_dir/driftcfg-cased/kuspad-plus-plus/userDefineLangs/orbit-qa.xml"
    drift_restart "$case_dir/driftcfg-cased" english orbit-plain || { echo "FAIL drift restart (cased)" >&2; exit 1; }
    # 3. The definition merely moved inside the collection: exact-name keep.
    seed_drift_collection "$case_dir/driftcfg-moved"
    drift_write "$case_dir/driftcfg-moved" english "Orbit QA" || { echo "FAIL drift write (moved)" >&2; exit 1; }
    rm "$case_dir/driftcfg-moved/kuspad-plus-plus/userDefineLangs/aaa-before.xml"
    drift_restart "$case_dir/driftcfg-moved" english orbit-moved || { echo "FAIL drift restart (moved)" >&2; exit 1; }
    # 4. XML session files of the original format carry no linux typing at
    # all — the caption alone decides on the -openSession import path: the
    # exact named user language restores by name, and a user language
    # carrying the plain-text caption of the OTHER interface language is not
    # downgraded by the cross-localization fallback tables either.
    printf 'drift-collide-body plain text\n' > drift-collide.txt
    seed_drift_collection "$case_dir/driftcfg-legacy"
    python3 - "$case_dir" <<'PYLEGACY'
import sys
from pathlib import Path
case = sys.argv[1]
entry = ('<File firstVisibleLine="0" xOffset="0" scrollWidth="1" startPos="0" endPos="0" selMode="0" offset="0" wrapCount="1" '
         'lang="%s" encoding="-1" userReadOnly="no" filename="%s" backupFilePath="" tabPinned="no" RTL="no" wordWrap="no" tabColourId="-1"/>')
body = ('<?xml version="1.0" encoding="UTF-8"?>\n<NotepadPlus>\n    <Session activeView="0">\n        <mainView activeIndex="0">\n            '
        + entry % ('Orbit QA', case + '/drift-doc.txt') + '\n            '
        + entry % ('Обычный Текст', case + '/drift-collide.txt')
        + '\n        </mainView>\n        <subView activeIndex="0"/>\n    </Session>\n</NotepadPlus>\n')
Path(case, 'legacy-session.xml').write_text(body, encoding='utf-8')
PYLEGACY
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/driftcfg-legacy" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=drift-import PREVIEW_UDL_CASE="$case_dir" \
        "$preview/work/kuspad-plus-plus" -nosession -openSession legacy-session.xml || { echo "FAIL drift legacy import" >&2; exit 1; }
    # 5. Written under English, restored under Russian: the exact name is
    # localization-independent.
    seed_drift_collection "$case_dir/driftcfg-locale"
    drift_write "$case_dir/driftcfg-locale" english "Orbit QA" || { echo "FAIL drift write (locale)" >&2; exit 1; }
    drift_restart "$case_dir/driftcfg-locale" russian orbit-kept || { echo "FAIL drift restart (locale)" >&2; exit 1; }
    # 6/7. A user language carrying the PLAIN-TEXT caption of the OTHER
    # interface language is no current menu item — it survives, never
    # downgraded by the cross-localization fallback tables.
    seed_drift_collection "$case_dir/driftcfg-collide-ru"
    drift_write "$case_dir/driftcfg-collide-ru" english "Обычный Текст" || { echo "FAIL drift write (collide-ru)" >&2; exit 1; }
    drift_restart "$case_dir/driftcfg-collide-ru" english collide-survive "Обычный Текст" || { echo "FAIL drift restart (collide-ru)" >&2; exit 1; }
    seed_drift_collection "$case_dir/driftcfg-collide-en"
    drift_write "$case_dir/driftcfg-collide-en" russian "None (Normal Text)" || { echo "FAIL drift write (collide-en)" >&2; exit 1; }
    drift_restart "$case_dir/driftcfg-collide-en" russian collide-survive "None (Normal Text)" || { echo "FAIL drift restart (collide-en)" >&2; exit 1; }
    # 8. The same caption under its OWN interface language is the upstream
    # 255987b08 priority reversal: the user-language loop of getLangFromMenuName
    # moved before the built-in loop, so even the plain-text caption of the
    # current menu no longer shadows a named user language — it survives.
    seed_drift_collection "$case_dir/driftcfg-collide-current"
    drift_write "$case_dir/driftcfg-collide-current" english "None (Normal Text)" || { echo "FAIL drift write (collide-current)" >&2; exit 1; }
    drift_restart "$case_dir/driftcfg-collide-current" english collide-survive "None (Normal Text)" || { echo "FAIL drift restart (collide-current)" >&2; exit 1; }
    # Session-pinned languages of AUTO-detected files — no manual pick anywhere
    # (the 99a acceptance): a restored entry never re-detects. A plain-text
    # document stays plain even when a user language receives its extension
    # only while the editor is closed; an auto-detected user language gone
    # from the collection downgrades to plain text instead of the foreign
    # binding now carrying that extension.
    printf 'auto-doc-body text\n' > auto-doc.npporbit
    sha256sum auto-doc.npporbit > auto-doc.sha
    auto_write() { # cfg ui-language initial
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE=drift-auto-write PREVIEW_UDL_INITIAL="$3" \
            "$preview/work/kuspad-plus-plus" auto-doc.npporbit
    }
    auto_restart() { # cfg ui-language expect binding
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE=drift-auto-restart PREVIEW_UDL_EXPECT="$3" PREVIEW_UDL_BINDING="$4" PREVIEW_UDL_PATH="$case_dir/auto-doc.npporbit" \
            "$preview/work/kuspad-plus-plus"
    }
    # A1. Plain-text pin vs a LATER binding carrying the colliding plain-text
    # caption of the other interface language — RU UI, the confirmed case.
    seed_drift_collection "$case_dir/autocfg-pin"
    auto_write "$case_dir/autocfg-pin" russian plain || { echo "FAIL auto write (pin)" >&2; exit 1; }
    sed -i 's/ext="nnt"/ext="npporbit"/' "$case_dir/autocfg-pin/kuspad-plus-plus/userDefineLangs/collide-en.xml"
    auto_restart "$case_dir/autocfg-pin" russian pin-plain "None (Normal Text)" || { echo "FAIL auto restart (pin)" >&2; exit 1; }
    # A2. Same pin under English with a non-colliding binding owner.
    seed_drift_collection "$case_dir/autocfg-pin-en"
    auto_write "$case_dir/autocfg-pin-en" english plain || { echo "FAIL auto write (pin-en)" >&2; exit 1; }
    sed -i 's/ext="zaf"/ext="npporbit"/' "$case_dir/autocfg-pin-en/kuspad-plus-plus/userDefineLangs/zzz-after.xml"
    auto_restart "$case_dir/autocfg-pin-en" english pin-plain "ZuluAfter" || { echo "FAIL auto restart (pin-en)" >&2; exit 1; }
    # B. The auto-detected user language is replaced by a foreign binding with
    # the same extension: plain text, never the foreign dictionary — EN and RU.
    for target in english russian; do
        acfg="$case_dir/autocfg-gone-$target"
        seed_drift_collection "$acfg"
        sed -i 's/ext="oqa"/ext="npporbit"/' "$acfg/kuspad-plus-plus/userDefineLangs/orbit-qa.xml"
        auto_write "$acfg" "$target" udl || { echo "FAIL auto write (gone-$target)" >&2; exit 1; }
        rm "$acfg/kuspad-plus-plus/userDefineLangs/orbit-qa.xml"
        python3 - "$acfg/kuspad-plus-plus/userDefineLangs/another.xml" <<'PYANOTHER'
import sys
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="Another" ext="npporbit" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists><Keywords name="Keywords1">driftkeyword</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>\n')
open(sys.argv[1], 'w', encoding='utf-8').write(xml)
PYANOTHER
        auto_restart "$acfg" "$target" pin-gone "Another" || { echo "FAIL auto restart (gone-$target)" >&2; exit 1; }
    done
    # C. Original-format XML import: L"" of Parameters.cpp:3537 — the caption
    # empty or absent in the format is no menu item either, so plain text
    # exactly like the unresolvable non-empty caption; only the explicit
    # caption applies — four fixtures in one imported session.
    printf 'autoimport-deleted text\n' > autoimp1.cpp
    printf 'autoimport-hintless text\n' > autoimp2.cpp
    printf 'autoimport-pinned text\n' > autoimp3.txt
    printf 'autoimport-emptyattr text\n' > autoimp4.cpp
    python3 - "$case_dir" <<'PYAUTOIMP'
import sys
from pathlib import Path
case = sys.argv[1]
entry = ('<File firstVisibleLine="0" xOffset="0" scrollWidth="1" startPos="0" endPos="0" selMode="0" offset="0" wrapCount="1" '
         '%s encoding="-1" userReadOnly="no" filename="%s" backupFilePath="" tabPinned="no" RTL="no" wordWrap="no" tabColourId="-1"/>')
body = ('<?xml version="1.0" encoding="UTF-8"?>\n<NotepadPlus>\n    <Session activeView="0">\n        <mainView activeIndex="0">\n            '
        + entry % ('lang="Deleted UDL"', case + '/autoimp1.cpp') + '\n            '
        + entry % ('', case + '/autoimp2.cpp') + '\n            '
        + entry % ('lang="C++"', case + '/autoimp3.txt') + '\n            '
        + entry % ('lang=""', case + '/autoimp4.cpp')
        + '\n        </mainView>\n        <subView activeIndex="0"/>\n    </Session>\n</NotepadPlus>\n')
Path(case, 'autoimport-session.xml').write_text(body, encoding='utf-8')
PYAUTOIMP
    seed_drift_collection "$case_dir/autocfg-import"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/autocfg-import" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=drift-auto-import \
        "$preview/work/kuspad-plus-plus" -nosession -openSession autoimport-session.xml || { echo "FAIL auto import" >&2; exit 1; }
    sha256sum -c auto-doc.sha || { echo "FAIL auto fixture file changed on disk" >&2; exit 1; }
    # The snapshot backup never touches the disk file behind the document.
    sha256sum -c drift-doc.sha || { echo "FAIL drift fixture file changed on disk" >&2; exit 1; }
    # Same-name UDL vs built-in priority of session restoration (110, the
    # 255987b08 reversal of the original): a user language literally named
    # "PowerShell" — the caption is not localized, so the collision is live
    # in EN and RU alike — wins every caption-only resolution (foreign XML
    # import included), while the numeric id of the port's own snapshot keeps
    # the explicit built-in pick from any substitution. Extension conflicts
    # resolve user-first exactly like Buffer.cpp:322 of the original.
    printf 'prio-udl-body plain text\n' > prio-udl.txt
    printf 'prio-builtin-body plain text\n' > prio-builtin.txt
    printf 'prio-ext-body comment\n' > prio-ext.ps1
    printf 'prio-control body\n' > prio-control.cpp
    printf 'prio-import-body plain\n' > prio-imp.txt
    printf 'prio-import-control body\n' > prio-impctl.txt
    python3 - <<'PYPRIOFIX'
from pathlib import Path
Path('prio-unicode.txt').write_bytes(b'\xef\xbb\xbf' + 'prio-unicode-body привет\r\nмир\r\n'.encode('utf-8'))
PYPRIOFIX
    sha256sum prio-unicode.txt prio-udl.txt prio-builtin.txt prio-ext.ps1 prio-control.cpp > prio-fixtures.sha
    seed_prio_collection() {
        mkdir -p "$1/kuspad-plus-plus/userDefineLangs"
        python3 - "$1/kuspad-plus-plus/userDefineLangs/powershell-udl.xml" <<'PYPRIOUDL'
import sys
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="PowerShell" ext="ps1" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists><Keywords name="Keywords1">priokw</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>\n')
open(sys.argv[1], 'w', encoding='utf-8').write(xml)
PYPRIOUDL
    }
    prio_write() { # cfg ui-language
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE=priority-write \
            "$preview/work/kuspad-plus-plus" prio-udl.txt prio-builtin.txt prio-ext.ps1 prio-control.cpp prio-unicode.txt
    }
    prio_restart() { # cfg ui-language mode
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE="$3" \
            "$preview/work/kuspad-plus-plus"
    }
    # EN and RU native snapshots: both explicit picks survive the restart,
    # the extension fixture keeps its auto-detected UDL, unicode/BOM/EOL,
    # the dirty edit and the clone all survive; the C++ control is untouched.
    for target in english russian; do
        pcfg="$case_dir/priocfg-$target"
        seed_prio_collection "$pcfg"
        prio_write "$pcfg" "$target" || { echo "FAIL priority write ($target)" >&2; exit 1; }
        prio_restart "$pcfg" "$target" priority-restart || { echo "FAIL priority restart ($target)" >&2; exit 1; }
    done
    # Cross-language: written under English, restored under Russian.
    pcfg="$case_dir/priocfg-cross"
    seed_prio_collection "$pcfg"
    prio_write "$pcfg" english || { echo "FAIL priority write (cross)" >&2; exit 1; }
    prio_restart "$pcfg" russian priority-restart || { echo "FAIL priority restart (cross)" >&2; exit 1; }
    # The definition gone from the collection: no document is lost, the
    # caption is a valid built-in menu item again, content and edits intact.
    pcfg="$case_dir/priocfg-gone"
    seed_prio_collection "$pcfg"
    prio_write "$pcfg" english || { echo "FAIL priority write (gone)" >&2; exit 1; }
    rm "$pcfg/kuspad-plus-plus/userDefineLangs/powershell-udl.xml"
    prio_restart "$pcfg" english priority-gone || { echo "FAIL priority restart (gone)" >&2; exit 1; }
    # Foreign XML import of the original format: no numeric ids at all — the
    # ambiguous caption alone resolves user-first; unknown attributes of the
    # entries are inert; the built-in control caption is unaffected. And the
    # control WITHOUT the coincidence — an empty collection — keeps the very
    # same caption on the built-in, proving the reversal is no blanket capture.
    python3 - "$case_dir" <<'PYPRIOIMP'
import sys
from pathlib import Path
case = sys.argv[1]
entry = ('<File firstVisibleLine="0" xOffset="0" scrollWidth="1" startPos="0" endPos="0" selMode="0" offset="0" wrapCount="1" '
         'lang="%s" encoding="-1" userReadOnly="no" filename="%s" backupFilePath="" tabPinned="no" RTL="no" wordWrap="no" tabColourId="-1" futureUnknown="x"/>')
body = ('<?xml version="1.0" encoding="UTF-8"?>\n<NotepadPlus>\n    <Session activeView="0">\n        <mainView activeIndex="0">\n            '
        + entry % ('PowerShell', case + '/prio-imp.txt') + '\n            '
        + entry % ('C++', case + '/prio-impctl.txt')
        + '\n        </mainView>\n        <subView activeIndex="0"/>\n    </Session>\n</NotepadPlus>\n')
Path(case, 'prio-import-session.xml').write_text(body, encoding='utf-8')
PYPRIOIMP
    seed_prio_collection "$case_dir/priocfg-import"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/priocfg-import" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=priority-import \
        "$preview/work/kuspad-plus-plus" -nosession -openSession prio-import-session.xml || { echo "FAIL priority import" >&2; exit 1; }
    mkdir -p "$case_dir/priocfg-importctl/kuspad-plus-plus/userDefineLangs"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/priocfg-importctl" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=priority-import PREVIEW_UDL_CONTROL=1 \
        "$preview/work/kuspad-plus-plus" -nosession -openSession prio-import-session.xml || { echo "FAIL priority import control" >&2; exit 1; }
    sha256sum -c prio-fixtures.sha || { echo "FAIL priority fixture files changed on disk" >&2; exit 1; }
    # Generic-caption collision at the real Save As of an imported session
    # (110a): with the 255987b08 priority the generic caption itself resolves
    # to a user language literally carrying it — a genuine named pick that
    # must survive the Save As re-detection exactly like any other caption;
    # without such a user language the unnamed fallback still re-detects.
    printf 'gensa-body driftkeyword note\n' > gensa-target.txt
    seed_gensa_collection() { # cfg udl-name
        mkdir -p "$1/kuspad-plus-plus/userDefineLangs"
        python3 - "$1/kuspad-plus-plus/userDefineLangs/collide-generic.xml" "$2" <<'PYGENSEED'
import sys
xml = ('<?xml version="1.0" encoding="UTF-8" ?>\n'
       '<NotepadPlus><UserLang name="%s" ext="gqzz" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings>'
       '<KeywordLists><Keywords name="Keywords1">driftkeyword</Keywords></KeywordLists><Styles /></UserLang></NotepadPlus>\n') % sys.argv[2]
open(sys.argv[1], 'w', encoding='utf-8').write(xml)
PYGENSEED
    }
    python3 - "$case_dir" <<'PYGENSA'
import sys
from pathlib import Path
case = sys.argv[1]
entry = ('<File firstVisibleLine="0" xOffset="0" scrollWidth="1" startPos="0" endPos="0" selMode="0" offset="0" wrapCount="1" '
         'lang="%s" encoding="-1" userReadOnly="no" filename="%s" backupFilePath="" tabPinned="no" RTL="no" wordWrap="no" tabColourId="-1"/>')
for suffix, caption in (('en', 'User-Defined'), ('ru', 'Пользовательский')):
    body = ('<?xml version="1.0" encoding="UTF-8"?>\n<NotepadPlus>\n    <Session activeView="0">\n        <mainView activeIndex="0">\n            '
            + entry % (caption, case + '/gensa-target.txt')
            + '\n        </mainView>\n        <subView activeIndex="0"/>\n    </Session>\n</NotepadPlus>\n')
    Path(case, 'gensa-session-' + suffix + '.xml').write_text(body, encoding='utf-8')
PYGENSA
    gensa_import() { # cfg ui-language target session mode extra...
        rm -f "$3"
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$1" NPP_UI_LANGUAGE="$2" PREVIEW_UDL_MODE="$5" PREVIEW_UDL_TARGET="$3" \
            "$preview/work/kuspad-plus-plus" -nosession -openSession "$4"
    }
    # EN and RU — the exact reproduction conditions of the owner.
    seed_gensa_collection "$case_dir/gsacfg-en" "User-Defined"
    gensa_import "$case_dir/gsacfg-en" english changed-en.cpp gensa-session-en.xml gensa-import || { echo "FAIL generic saveas import (english)" >&2; exit 1; }
    seed_gensa_collection "$case_dir/gsacfg-ru" "Пользовательский"
    gensa_import "$case_dir/gsacfg-ru" russian changed-ru.cpp gensa-session-ru.xml gensa-import || { echo "FAIL generic saveas import (russian)" >&2; exit 1; }
    # Control without the user language in BOTH interface languages: the
    # unnamed fallback still leaves the Save As re-detection free.
    mkdir -p "$case_dir/gsacfg-ctl-en/kuspad-plus-plus/userDefineLangs"
    gensa_import "$case_dir/gsacfg-ctl-en" english changed-ctl-en.cpp gensa-session-en.xml gensa-control || { echo "FAIL generic saveas control (english)" >&2; exit 1; }
    mkdir -p "$case_dir/gsacfg-ctl-ru/kuspad-plus-plus/userDefineLangs"
    gensa_import "$case_dir/gsacfg-ctl-ru" russian changed-ctl-ru.cpp gensa-session-ru.xml gensa-control || { echo "FAIL generic saveas control (russian)" >&2; exit 1; }
    # The restart chain: a NORMAL instance (-openSession without -nosession)
    # writes its native snapshot on exit — the genuine pick must survive the
    # whole way through the port's own session format too.
    seed_gensa_collection "$case_dir/gsacfg-chain" "User-Defined"
    rm -f changed-chain.cpp
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/gsacfg-chain" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=gensa-import PREVIEW_UDL_TARGET=changed-chain.cpp \
        "$preview/work/kuspad-plus-plus" -openSession gensa-session-en.xml || { echo "FAIL generic saveas chain write" >&2; exit 1; }
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/gsacfg-chain" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=gensa-restart \
        "$preview/work/kuspad-plus-plus" || { echo "FAIL generic saveas chain restart" >&2; exit 1; }
    # Two simultaneous editor processes sharing one profile. A holds an open
    # dirty dialog, B commits first; A must get a freshness refusal without
    # erasing B's accepted edit or exposing neither input nor foreign bytes.
    mkdir -p "$case_dir/concurrentudlcfg" "$case_dir/udl-sync"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/concurrentudlcfg/"
    timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/concurrentudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=concurrent PREVIEW_UDL_ROLE=a PREVIEW_UDL_SYNC="$case_dir/udl-sync" \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt >proc-a.log 2>&1 & pid_a=$!
    timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/concurrentudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=concurrent PREVIEW_UDL_ROLE=b PREVIEW_UDL_SYNC="$case_dir/udl-sync" \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession second.txt >proc-b.log 2>&1 & pid_b=$!
    rc_a=0; rc_b=0
    wait "$pid_a" || rc_a=$?
    wait "$pid_b" || rc_b=$?
    cat proc-a.log proc-b.log
    [[ $rc_a == 0 && $rc_b == 0 ]] || { echo "FAIL concurrent UDL processes rc_a=$rc_a rc_b=$rc_b" >&2; cat proc-a.log proc-b.log >&2; exit 1; }
    mkdir -p "$case_dir/operationudlcfg"
    cp -a "$case_dir/udlcfg/kuspad-plus-plus" "$case_dir/operationudlcfg/"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/operationudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=operation-safety \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    # Destructive-file boundaries in separate profiles: malformed XML is never
    # rewritten, and a refused write rolls back instead of leaving a memory-only UDL.
    printf '<NotepadPlus><UserLang name="broken"' > invalid-import.xml
    badroot="$case_dir/badudlcfg/kuspad-plus-plus"
    mkdir -m 700 -p "$badroot"
    printf '<NotepadPlus><UserLang name="broken"' > "$badroot/userDefineLang.xml"
    badbefore=$(sha256sum "$badroot/userDefineLang.xml" | cut -d' ' -f1)
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/badudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=safety PREVIEW_UDL_SAFETY=malformed \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    badafter=$(sha256sum "$badroot/userDefineLang.xml" | cut -d' ' -f1)
    [[ $badbefore == $badafter ]] || { echo "FAIL malformed UDL XML was rewritten" >&2; exit 1; }
    nowriteroot="$case_dir/nowriteudlcfg/kuspad-plus-plus"
    mkdir -m 700 -p "$nowriteroot"
    printf '<NotepadPlus/>\n' > "$nowriteroot/userDefineLang.xml"
    writebefore=$(sha256sum "$nowriteroot/userDefineLang.xml" | cut -d' ' -f1)
    chmod 555 "$nowriteroot"
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/nowriteudlcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=safety PREVIEW_UDL_SAFETY=nowrite \
        "$preview/work/kuspad-plus-plus" -nosession second.txt
    write_rc=$?
    chmod 700 "$nowriteroot"
    [[ $write_rc == 0 ]] || exit "$write_rc"
    writeafter=$(sha256sum "$nowriteroot/userDefineLang.xml" | cut -d' ' -f1)
    [[ $writebefore == $writeafter ]] || { echo "FAIL unwritable UDL XML was changed" >&2; exit 1; }
    sha256sum "$cfg/userDefineLangs/regexGlobalTest.xml" "$cfg/userDefineLangs/NppExec.xml" "$cfg/functionList/overrideMap.xml" > xml-after-readonly.sha
    python3 - <<'PYUDLCMP'
from pathlib import Path
before = {line.split()[1]: line.split()[0] for line in Path("xml-before.sha").read_text().splitlines()}
after = {line.split()[1]: line.split()[0] for line in Path("xml-after-readonly.sha").read_text().splitlines()}
for key, digest in after.items():
    assert before[key] == digest, f"opening/editing rewrote {key}"
PYUDLCMP
    # Stage 134 robustness boundaries (upstream 59deaaefd/5b8f339e2/b8579aa2a):
    # pre-2.0 UDL without udlVersion — the SHORT packed Delimiters that once
    # read out of bounds upstream, a full packed reference, the singular
    # pre-2.0 Comment list — plus a versioned negative control that must keep
    # its payload verbatim. The probe removes the middle language; the shell
    # then verifies the survivors and the foreign bytes of the rewritten XML.
    robcfg="$case_dir/robcfg"
    mkdir -m 700 -p "$robcfg/kuspad-plus-plus/userDefineLangs"
    cat > "$robcfg/kuspad-plus-plus/userDefineLangs/pre20pack.xml" <<'PRE20X'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><ForeignRoot keep="yes" /><UserLang name="pre20full" ext="p20"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Comment">0// 1/* 2*/</Keywords><Keywords name="Delimiters">abcABC</Keywords><Keywords name="Words1">packedkw</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /><WordsStyle name="DELIMITERS1" fgColor="0000FF" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="pre20short" ext="p2s"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Delimiters">{</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
PRE20X
    cat > "$robcfg/kuspad-plus-plus/userDefineLangs/ver21.xml" <<'VER21X'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="ver21lang" ext="v21" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Delimiters">abcABC</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
VER21X
    printf 'plain\n' > robsample.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$robcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=robust         "$preview/work/kuspad-plus-plus" -nosession robsample.txt
    python3 - "$robcfg/kuspad-plus-plus/userDefineLangs/pre20pack.xml" <<'PYROB'
import sys
data = open(sys.argv[1], encoding="utf-8").read()
assert 'name="pre20short"' not in data, "removed middle language survived the rewrite"
assert 'name="pre20full"' in data, "surviving language lost in the rewrite"
assert '<ForeignRoot keep="yes"' in data, "foreign root bytes lost in the removal rewrite"
# Byte-preservation architecture: the untouched survivor keeps its original
# pre-2.0 packed payload verbatim. That is lossless — the conversion is
# deterministic and reapplied on every load (the probe verified the converted
# in-memory form byte-exact and the live lexer styling). Canonicalizing
# untouched languages on removal would break the preservation guarantees.
assert '<Keywords name="Delimiters">abcABC</Keywords>' in data, "survivor original bytes not preserved in the removal rewrite"
print("PASS robust removal rewrite keeps survivors, foreign bytes and original payloads")
PYROB
    # Stage 134 continuation: legacy pre-2.0 prefix attributes (words1..4 vs
    # Keywords1..8 by udlVersion), element-name aliases, the whitespace-only
    # duplicate that both parsers skip, astral packed delimiters, then an
    # edit of a different field — the write migrates the node to 2.1 and the
    # restart probe re-reads it in a fresh process.
    legcfg="$case_dir/legcfg"
    mkdir -m 700 -p "$legcfg/kuspad-plus-plus/userDefineLangs"
    cat > "$legcfg/kuspad-plus-plus/userDefineLangs/pre20legacy.xml" <<'LEGACYX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><ForeignRoot keep="yes" /><UserLang name="pre20prefix" ext="p2x"><Settings><Global caseIgnored="no" /><Prefix words1="yes" words2="yes" words3="no" words4="yes" Keywords1="no" Keywords5="yes" /></Settings><KeywordLists><Keywords name="Words1">alpha beta</Keywords><Keywords name="Delimiters">abcABC</Keywords><Keywords name="Comment">0// 1/* 2*/</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="ver21prefix" ext="v2p" udlVersion="2.1"><Settings><Global caseIgnored="no" /><Prefix words1="yes" Keywords2="yes" /></Settings><KeywordLists><Keywords name="Keywords1">gamma</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="bothcomments" ext="bc1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Comments">00zz 01 02</Keywords><Keywords name="Comment">0// 1/* 2*/</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="bothcomments2" ext="bc2"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Comment">0// 1/* 2*/</Keywords><Keywords name="Comments">00zz 01 02</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="dupwhite" ext="dw1" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">alpha</Keywords><Keywords name="Keywords1"> </Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="astradelim" ext="ad1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Delimiters">😀</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
LEGACYX
    printf 'plain\n' > legsample.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$legcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=legacy         "$preview/work/kuspad-plus-plus" -nosession legsample.txt
    python3 - "$legcfg/kuspad-plus-plus/userDefineLangs/pre20legacy.xml" <<'PYLEG'
import sys, xml.etree.ElementTree as ET
data = open(sys.argv[1], encoding="utf-8").read()
ET.fromstring(data)  # the migrated file must stay valid XML — no lone surrogates
assert '<ForeignRoot keep="yes"' in data, "foreign root bytes lost in the migration rewrite"
assert 'name="bothcomments"' in data and '00zz 01 02' in data, "untouched language harmed by the rewrite"
assert 'name="dupwhite"' in data, "untouched duplicate-fixture language harmed"
root = ET.fromstring(data)
langs = {n.get('name'): n for n in root.iter('UserLang')}
pre = langs['pre20prefix']
assert pre.get('udlVersion') == '2.1', f"migrated node not 2.1: {pre.get('udlVersion')}"
prefix = pre.find('Settings/Prefix')
assert prefix is not None, "Prefix node lost in migration"
vals = {k: v for k, v in prefix.attrib.items()}
assert vals.get('Keywords1') == 'yes' and vals.get('Keywords2') == 'yes', f"prefix migration lost bits: {vals}"
assert vals.get('Keywords3') == 'no' and vals.get('Keywords4') == 'yes', f"prefix migration lost bits: {vals}"
assert 'words1' not in vals and 'words4' not in vals, f"legacy attribute names leaked into 2.1 write: {vals}"
kws = {k.get('name'): (k.text or '') for k in pre.find('KeywordLists')}
assert kws.get('Keywords1') == 'alpha beta', f"keyword row lost: {kws.get('Keywords1')!r}"
assert kws.get('Delimiters', '').startswith('00a 01 02A'), "converted delimiters not in migrated form"
assert kws.get('Comments') == '00// 03/* 04*/ 01 02', f"converted comments wrong: {kws.get('Comments')!r}"
astral = langs['astradelim']
akws = {k.get('name'): (k.text or '') for k in astral.find('KeywordLists')}
assert akws.get('Delimiters', '').startswith('00\U0001F600 '), "astral delimiter corrupted in the write"
print("PASS legacy migration write keeps valid XML, foreign bytes, prefixes and converted rows")
PYLEG
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$legcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=legacy-restart         "$preview/work/kuspad-plus-plus" -nosession legsample.txt
    # Neighbour protection of the SHARED userDefineLang.xml: a versionless
    # legacy neighbour with a packed payload, legacy prefix attributes and
    # inactive duplicates must stay structurally untouched when an unrelated
    # language is created, renamed and edited next to it.
    nbcfg="$case_dir/nbcfg"
    mkdir -m 700 -p "$nbcfg/kuspad-plus-plus/userDefineLangs"
    cat > "$nbcfg/kuspad-plus-plus/userDefineLang.xml" <<'NEIGHX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><ForeignRoot keep="yes" /><UserLang name="OrbitQA" ext="orb" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">orbitkw</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="Legacy" ext="old"><Settings><Global caseIgnored="no" /><Prefix words1="yes" Keywords5="yes" /></Settings><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles><KeywordLists><Keywords name="Delimiters">ab</Keywords><Keywords name="Comment">0// 1/* 2*/</Keywords><Keywords name="Words1">legacykw</Keywords><Keywords name="Keywords1">dupshadow</Keywords></KeywordLists></UserLang></NotepadPlus>
NEIGHX
    cp "$nbcfg/kuspad-plus-plus/userDefineLang.xml" neigh-original.xml
    cat > "$nbcfg/kuspad-plus-plus/userDefineLangs/multi.xml" <<'MULTIX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="MultiA" ext="mua" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">aaa</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="MultiB" ext="mub"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Delimiters">xy</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
MULTIX
    cp "$nbcfg/kuspad-plus-plus/userDefineLangs/multi.xml" multi-original.xml
    printf 'plain\n' > neighsample.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$nbcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=neighbors         "$preview/work/kuspad-plus-plus" -nosession neighsample.txt
    python3 - neigh-original.xml "$nbcfg/kuspad-plus-plus/userDefineLang.xml" multi-original.xml "$nbcfg/kuspad-plus-plus/userDefineLangs/multi.xml" <<'PYNEIGH'
import sys, xml.etree.ElementTree as ET

def canon(elem):
    # Structural fingerprint: tag, sorted attributes, text, children in
    # order — formatting and empty-element spelling are QDom's business,
    # but no value, attribute, node or ordering may differ.
    return (elem.tag, dict(sorted(elem.attrib.items())), (elem.text or '').strip(),
            [canon(c) for c in elem])

def lang(rootfile, name):
    root = ET.parse(rootfile).getroot()
    for node in root.iter('UserLang'):
        if node.get('name') == name:
            return node
    return None

before_legacy = canon(lang(sys.argv[1], 'Legacy'))
after_root = ET.parse(sys.argv[2]).getroot()  # must stay valid XML
after_legacy_node = lang(sys.argv[2], 'Legacy')
assert after_legacy_node is not None, "Legacy neighbour lost"
assert canon(after_legacy_node) == before_legacy,     "Legacy neighbour rewritten by create/rename/edit of another language: " + repr(canon(after_legacy_node))[:400]
assert canon(lang(sys.argv[1], 'OrbitQA')) == canon(lang(sys.argv[2], 'OrbitQA')), "OrbitQA neighbour rewritten"
assert after_legacy_node.get('udlVersion') is None, "neighbour migrated to 2.1"
assert after_root.find('ForeignRoot') is not None, "foreign root lost"
renamed = lang(sys.argv[2], 'Renamed1')
assert renamed is not None, "renamed language missing"
assert lang(sys.argv[2], 'Created1') is None, "pre-rename name survived"
assert renamed.get('udlVersion') == '2.1', "new language not written as 2.1"
kws = {k.get('name'): (k.text or '') for k in renamed.find('KeywordLists')}
assert kws.get('Keywords1') == 'editedword', f"edited Keywords1 wrong: {kws.get('Keywords1')!r}"
# The separate-file neighbour: MultiB keeps its versionless packed payload.
before_b = canon(lang(sys.argv[3], 'MultiB'))
after_b = lang(sys.argv[4], 'MultiB')
assert after_b is not None and canon(after_b) == before_b, "separate-file neighbour MultiB rewritten"
assert after_b.get('udlVersion') is None, "separate neighbour migrated"
multi_a = lang(sys.argv[4], 'MultiA')
akws = {k.get('name'): (k.text or '') for k in multi_a.find('KeywordLists')}
assert akws.get('Keywords1') == 'multiword', f"separate edit wrong: {akws.get('Keywords1')!r}"
print("PASS neighbors write leaves legacy neighbours structurally untouched in both files")
PYNEIGH
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$nbcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=neighbors-restart         "$preview/work/kuspad-plus-plus" -nosession neighsample.txt
    # Exact targeting: an invalid same-name node (no KeywordLists/Styles) is
    # skipped at load, so writes/removals must hit the valid namesake — never
    # the foreign one. Plus the cleared-row foreign comment must not become
    # a keyword on re-read.
    tgcfg="$case_dir/tgcfg"
    mkdir -m 700 -p "$tgcfg/kuspad-plus-plus/userDefineLangs"
    cat > "$tgcfg/kuspad-plus-plus/userDefineLang.xml" <<'TARGETX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><ForeignRoot keep="yes" /><UserLang name="Dupe" ext="d1"><Settings><Global caseIgnored="no" /></Settings></UserLang><UserLang name="Dupe" ext="d2" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">origvalid</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang><UserLang name="Commented" ext="cm" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">word<!--keep--></Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
TARGETX
    cp "$tgcfg/kuspad-plus-plus/userDefineLang.xml" target-original.xml
    cat > "$tgcfg/kuspad-plus-plus/userDefineLangs/dupsep.xml" <<'DUPSEPX'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus><UserLang name="SepDupe" ext="s1"><Settings><Global caseIgnored="no" /></Settings></UserLang><UserLang name="SepDupe" ext="s2" udlVersion="2.1"><Settings><Global caseIgnored="no" /></Settings><KeywordLists><Keywords name="Keywords1">sepvalid</Keywords></KeywordLists><Styles><WordsStyle name="DEFAULT" fgColor="000000" bgColor="FFFFFF" fontStyle="0" nesting="0" /></Styles></UserLang></NotepadPlus>
DUPSEPX
    cp "$tgcfg/kuspad-plus-plus/userDefineLangs/dupsep.xml" dupsep-original.xml
    printf 'plain\n' > tgsample.txt
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$tgcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=targeting         "$preview/work/kuspad-plus-plus" -nosession tgsample.txt
    python3 - target-original.xml "$tgcfg/kuspad-plus-plus/userDefineLang.xml" dupsep-original.xml "$tgcfg/kuspad-plus-plus/userDefineLangs/dupsep.xml" <<'PYTGT'
import sys, xml.etree.ElementTree as ET

def langs(path, name):
    root = ET.parse(path).getroot()
    return [n for n in root.iter('UserLang') if (n.get('name') or '').lower() == name.lower()]

def canon(elem):
    return (elem.tag, dict(sorted(elem.attrib.items())), (elem.text or '').strip(),
            [canon(c) for c in elem])

# Shared file: the invalid foreign namesake survived removal structurally
# untouched — still present, still invalid, never edited.
data = open(sys.argv[2], encoding='utf-8').read()
ET.fromstring(data)
dupes_after = langs(sys.argv[2], 'Dupe')
assert len(dupes_after) == 1, f"expected exactly the invalid Dupe left, got {len(dupes_after)}"
survivor = dupes_after[0]
assert survivor.get('ext') == 'd1', f"wrong Dupe survivor ext: {survivor.get('ext')}"
assert survivor.find('Styles') is None and survivor.find('KeywordLists') is None, "invalid node gained content"
dupes_before = langs(sys.argv[1], 'Dupe')
assert canon(survivor) == canon(dupes_before[0]), "invalid foreign node altered by edit/removal"
assert '<ForeignRoot keep="yes"' in data, "foreign root lost"
# The cleared row keeps its comment AND pins explicit emptiness.
assert '<!--keep-->' in data, "foreign comment lost in the clearing write"
assert '<![CDATA[' in data, "explicit emptiness missing from the cleared row"
# Separate file: invalid first intact, valid second carries the first edit only.
sep_data = open(sys.argv[4], encoding='utf-8').read()
seps = langs(sys.argv[4], 'SepDupe')
assert len(seps) == 2, f"separate pair broken: {len(seps)}"
seps_before = langs(sys.argv[3], 'SepDupe')
assert canon(seps[0]) == canon(seps_before[0]), "invalid separate namesake altered"
assert seps[0].get('ext') == 's1' and seps[1].get('ext') == 's2', "separate order/names wrong"
kws = {k.get('name'): (k.text or '') for k in seps[1].find('KeywordLists')}
assert kws.get('Keywords1') == 'sephit', f"separate edit wrong node or lost: {kws.get('Keywords1')!r}"
assert 'never' not in sep_data, "refused write landed anyway"
print("PASS targeting write/remove spare invalid namesakes in both files, comment pinned empty")
PYTGT
    timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$tgcfg" NPP_UI_LANGUAGE=english PREVIEW_UDL_MODE=targeting-restart         "$preview/work/kuspad-plus-plus" -nosession tgsample.txt
    # Stage 139 shell extras: the floating-panel transparency pair lifecycle
    # and the Documentation online-help link — the probe captures the desktop
    # request in-process through the registered-URL-handler interceptor, no
    # browser or network anywhere. The
    # language XML checksums bracket the whole run: the probe closes the
    # panel at the end, so any control that wrongly marked the draft edited
    # would surface as a commit write here.
    (cd "$cfg" && find userDefineLangs functionList -type f -print0 2>/dev/null | sort -z | xargs -0 sha256sum; sha256sum userDefineLang.xml 2>/dev/null) > "$case_dir/udl-shell-before.sha"
    for run in english russian; do
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/udlcfg" NPP_UI_LANGUAGE="$run" PREVIEW_UDL_MODE=shell \
            "$preview/work/kuspad-plus-plus" -nosession sample.rgt
    done
    (cd "$cfg" && find userDefineLangs functionList -type f -print0 2>/dev/null | sort -z | xargs -0 sha256sum; sha256sum userDefineLang.xml 2>/dev/null) > "$case_dir/udl-shell-after.sha"
    diff "$case_dir/udl-shell-before.sha" "$case_dir/udl-shell-after.sha" >/dev/null || { echo "FAIL udl shell run altered the language XML on disk" >&2; diff "$case_dir/udl-shell-before.sha" "$case_dir/udl-shell-after.sha" >&2; exit 1; }
    echo "PASS driver: udl shell extras — transparency lifecycle, draft neutrality, online-help URL in both locales"
    exit 0
fi
if [[ $probe == shortcut-mapper ]]; then
    printf 'alpha beta gamma\nsecond line\n' > sm-doc.txt
    for lang in english russian; do
        cfg="$case_dir/sm-$lang/kuspad-plus-plus"
        mkdir -m 700 -p "$cfg"
        cat > "$cfg/shortcuts.xml" <<'EOFSM'
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus foreignRoot="kept">
    <!--root-comment-->
    <ForeignSection keep="yes"><Nested answer="42" /></ForeignSection>
    <InternalCommands />
    <Macros>
        <Macro name="Macro Edit" Ctrl="yes" Alt="yes" Shift="yes" Key="66" custom="keep">
            <Action type="1" message="2170" wParam="0" lParam="0" sParam="X" />
        </Macro>
        <Macro name="Macro Clear" Ctrl="yes" Alt="no" Shift="yes" Key="115" custom="keep">
            <Action type="1" message="2170" wParam="0" lParam="0" sParam="Y" />
        </Macro>
        <Macro name="Macro Delete" Ctrl="no" Alt="no" Shift="no" Key="0" custom="keep">
            <Action type="1" message="2170" wParam="0" lParam="0" sParam="Z" />
        </Macro>
    </Macros>
    <UserDefinedCommands>
        <Command name="Run Edit" Ctrl="no" Alt="no" Shift="no" Key="0" custom="keep">/bin/echo fixture</Command>
        <Command name="Run Clear" Ctrl="yes" Alt="yes" Shift="no" Key="116" custom="keep">/bin/echo fixture</Command>
        <Command name="Run Delete" Ctrl="no" Alt="no" Shift="no" Key="0" custom="keep">/bin/echo fixture</Command>
    </UserDefinedCommands>
    <PluginCommands />
    <ScintillaKeys />
</NotepadPlus>
EOFSM
        hash=$(sha256sum "$cfg/shortcuts.xml" | cut -d' ' -f1)
        printf '[run]\nshortcutsTrustedHash=%s\n' "$hash" > "$cfg/kuspad-plus-plus.ini"
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sm-$lang" LC_ALL=C.UTF-8 \
            NPP_UI_LANGUAGE="$lang" PREVIEW_SM_STAGE=main \
            "$preview/work/kuspad-plus-plus" -nosession sm-doc.txt
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sm-$lang" LC_ALL=C.UTF-8 \
            NPP_UI_LANGUAGE="$lang" PREVIEW_SM_STAGE=restart \
            "$preview/work/kuspad-plus-plus" -nosession sm-doc.txt
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sm-$lang" LC_ALL=C.UTF-8 \
            NPP_UI_LANGUAGE="$lang" PREVIEW_SM_STAGE=cleared \
            "$preview/work/kuspad-plus-plus" -nosession sm-doc.txt

        # Applied-conflict acceptance of the accelerator order: three isolated
        # profiles seeding InternalCommands collisions straight into trusted
        # shortcuts.xml — no mapper driving needed to create the conflicts.
        for scenario in a b c focus-new focus-copy focus-cut focus-paste paste-menu empty-paste oneshot-paste rebound-paste virtual-paste focus-incfind focus-incfind-default; do
            ccfg="$case_dir/sm-cfl$scenario-$lang/kuspad-plus-plus"
            mkdir -m 700 -p "$ccfg"
            case $scenario in
            a)  # toggle onto Ctrl+Shift+P — collides with the default Playback binding
                inner='<Shortcut id="50005" Ctrl="yes" Alt="no" Shift="yes" Key="80" />'
                stage=conflict-a ;;
            b)  # Copy onto Ctrl+Shift+R — collides with the default toggle binding
                inner='<Shortcut id="42002" Ctrl="yes" Alt="no" Shift="yes" Key="82" />'
                stage=conflict-b ;;
            c)  # Copy and Wrap both onto Ctrl+Shift+F12 — two ordinary commands
                inner='<Shortcut id="42002" Ctrl="yes" Alt="no" Shift="yes" Key="123" /><Shortcut id="44022" Ctrl="yes" Alt="no" Shift="yes" Key="123" />'
                stage=conflict-c ;;
            focus-new)  # New onto F3 — collides with the default Find Next binding
                inner='<Shortcut id="41001" Ctrl="no" Alt="no" Shift="no" Key="114" />'
                stage=focus-new ;;
            focus-copy) # Wrap onto Ctrl+C — collides with Copy; the field copy must win by focus
                inner='<Shortcut id="44022" Ctrl="yes" Alt="no" Shift="no" Key="67" />'
                stage=focus-copy ;;
            focus-cut)  # Wrap onto Ctrl+X — collides with Cut; the field cut must win by focus
                inner='<Shortcut id="44022" Ctrl="yes" Alt="no" Shift="no" Key="88" />'
                stage=focus-cut ;;
            focus-paste) # Wrap onto Ctrl+V — collides with Paste; the field paste must win by focus
                inner='<Shortcut id="44022" Ctrl="yes" Alt="no" Shift="no" Key="86" />'
                stage=focus-paste ;;
            paste-menu) # no conflict: the bare menu QAction paste must reach the focused field
                inner=''
                stage=paste-menu ;;
            empty-paste) # no conflict: textless clipboard must paste nothing anywhere
                inner=''
                stage=empty-paste ;;
            oneshot-paste) # no conflict: read-limited clipboard sources paste once and in full
                inner=''
                stage=oneshot-paste ;;
            rebound-paste) # Undo onto Shift+Insert — the empty clipboard must not swallow it
                inner='<Shortcut id="42003" Ctrl="no" Alt="no" Shift="yes" Key="45" /><Shortcut id="42005" Ctrl="yes" Alt="no" Shift="no" Key="86" />'
                stage=rebound-paste ;;
            virtual-paste) # no conflict: virtual space paste pads exactly like the engine
                inner=''
                stage=virtual-paste ;;
            focus-incfind)  # New onto Ctrl+Alt+I — collides with the default Find Increment binding
                inner='<Shortcut id="41001" Ctrl="yes" Alt="yes" Shift="no" Key="73" />'
                stage=focus-incfind ;;
            focus-incfind-default)  # pure default bindings — no conflict at all
                inner=''
                stage=focus-incfind-default ;;
            esac
            cat > "$ccfg/shortcuts.xml" <<EOFCFL
<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
    <InternalCommands>$inner</InternalCommands>
    <Macros />
    <UserDefinedCommands />
    <PluginCommands />
    <ScintillaKeys />
</NotepadPlus>
EOFCFL
            hash=$(sha256sum "$ccfg/shortcuts.xml" | cut -d' ' -f1)
            printf '[run]\nshortcutsTrustedHash=%s\n' "$hash" > "$ccfg/kuspad-plus-plus.ini"
            timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sm-cfl$scenario-$lang" LC_ALL=C.UTF-8 \
                NPP_UI_LANGUAGE="$lang" PREVIEW_SM_STAGE="$stage" \
                "$preview/work/kuspad-plus-plus" -nosession sm-doc.txt
        done

        corrupt_cfg="$case_dir/sm-corrupt-$lang/kuspad-plus-plus"
        mkdir -m 700 -p "$corrupt_cfg"
        printf '<<< broken xml not a document' > "$corrupt_cfg/shortcuts.xml"
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$case_dir/sm-corrupt-$lang" LC_ALL=C.UTF-8 \
            NPP_UI_LANGUAGE="$lang" PREVIEW_SM_STAGE=corrupt \
            "$preview/work/kuspad-plus-plus" -nosession sm-doc.txt
    done
    exit 0
fi
if [[ $probe == compareplus ]]; then
    for lang in english russian; do
        export XDG_CONFIG_HOME="$case_dir/cmp-$lang"
        mkdir -m 700 -p "$XDG_CONFIG_HOME"
        timeout 30s "${probe_env[@]}" LC_ALL=C.UTF-8 NPP_UI_LANGUAGE="$lang" \
            "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt
    done
    exit 0
fi
if [[ $probe == mimetools || $probe == converter || $probe == jsontools || $probe == nppexport ]]; then
    for lang in english russian; do
        export XDG_CONFIG_HOME="$case_dir/$probe-$lang"
        mkdir -m 700 -p "$XDG_CONFIG_HOME"
        timeout 30s "${probe_env[@]}" LC_ALL=C.UTF-8 NPP_UI_LANGUAGE="$lang" \
            "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
    exit 0
fi
if [[ $probe == character-panel ]]; then
    python3 - <<'EOFCHARFIX'
from pathlib import Path
Path("target.txt").write_bytes(b"\xef\xbb\xbfTARGET\r\n")
EOFCHARFIX
    for run in russian english; do
        rm -f legacy.txt
        timeout 60s "${probe_env[@]}" LC_ALL=C.UTF-8 NPP_UI_LANGUAGE="$run" \
            "$preview/work/kuspad-plus-plus" -nosession second.txt target.txt
    done
    exit 0
fi
if [[ $probe == regex-unicode ]]; then
    make_user_fixtures() {
        python3 - <<'EOFUSERFIX'
from pathlib import Path
text = "Latin_42 Привет мир Δείγμα 和文 —!?"
Path("regexwords.txt").write_bytes(b"\xef\xbb\xbf" + (text + "\r\n").encode("utf-8"))
Path("second-regex.txt").write_bytes("second\r\n".encode("utf-8"))
EOFUSERFIX
    }
    make_macro_fixtures() {
        rm -rf unicode-macro-targets
        python3 - <<'EOFMACROFIX'
from pathlib import Path
text = "Latin_42 Привет мир Δείγμα 和文 —!?"
Path("regexmacro-doc.txt").write_bytes((text + "\r\n").encode("utf-8"))
root = Path("unicode-macro-targets")
root.mkdir(exist_ok=True)
(root / "Первый.txt").write_bytes(b"\xef\xbb\xbf" + (text + "\r\n").encode("utf-8"))
(root / "Второй.txt").write_bytes("βeta 和文 123.\n".encode("utf-8"))
EOFMACROFIX
    }
    for run in russian english; do
        make_user_fixtures
        timeout 60s "${probe_env[@]}" NPP_UI_LANGUAGE="$run" PREVIEW_REGEX_STAGE=user \
            "$preview/work/kuspad-plus-plus" -nosession regexwords.txt second-regex.txt
        make_macro_fixtures
        prof="$case_dir/macroprof-$run"
        mkdir -p -m 700 "$prof/kuspad-plus-plus"
        python3 - "$PWD" "$prof" <<'EOFMACROXML'
import hashlib
import sys
from pathlib import Path
cwd, prof = map(Path, sys.argv[1:])
folder = cwd / "unicode-macro-targets"
xml = f'''<?xml version="1.0" encoding="UTF-8" ?>
<NotepadPlus>
    <InternalCommands />
    <Macros>
        <Macro name="unicode-current-regex" Ctrl="no" Alt="no" Shift="no" Key="0">
            <Action type="3" message="1700" wParam="0" lParam="0" sParam="" />
            <Action type="3" message="1601" wParam="0" lParam="0" sParam="\\w+" />
            <Action type="3" message="1625" wParam="0" lParam="2" sParam="" />
            <Action type="3" message="1602" wParam="0" lParam="0" sParam="X" />
            <Action type="3" message="1702" wParam="0" lParam="768" sParam="" />
            <Action type="3" message="1701" wParam="0" lParam="1609" sParam="" />
        </Macro>
        <Macro name="unicode-files-regex" Ctrl="no" Alt="no" Shift="no" Key="0">
            <Action type="3" message="1700" wParam="0" lParam="0" sParam="" />
            <Action type="3" message="1601" wParam="0" lParam="0" sParam="\\w+" />
            <Action type="3" message="1625" wParam="0" lParam="2" sParam="" />
            <Action type="3" message="1602" wParam="0" lParam="0" sParam="X" />
            <Action type="3" message="1653" wParam="0" lParam="0" sParam="{folder}" />
            <Action type="3" message="1652" wParam="0" lParam="0" sParam="*.txt" />
            <Action type="3" message="1702" wParam="0" lParam="32" sParam="" />
            <Action type="3" message="1701" wParam="0" lParam="1660" sParam="" />
        </Macro>
        <Macro name="unicode-current-standard" Ctrl="no" Alt="no" Shift="no" Key="0">
            <Action type="3" message="1700" wParam="0" lParam="0" sParam="" />
            <Action type="3" message="1601" wParam="0" lParam="0" sParam="[[:punct:]]" />
            <Action type="3" message="1625" wParam="0" lParam="2" sParam="" />
            <Action type="3" message="1602" wParam="0" lParam="0" sParam="X" />
            <Action type="3" message="1702" wParam="0" lParam="768" sParam="" />
            <Action type="3" message="1701" wParam="0" lParam="1609" sParam="" />
        </Macro>
        <Macro name="unicode-files-standard" Ctrl="no" Alt="no" Shift="no" Key="0">
            <Action type="3" message="1700" wParam="0" lParam="0" sParam="" />
            <Action type="3" message="1601" wParam="0" lParam="0" sParam="[[:punct:]]" />
            <Action type="3" message="1625" wParam="0" lParam="2" sParam="" />
            <Action type="3" message="1602" wParam="0" lParam="0" sParam="X" />
            <Action type="3" message="1653" wParam="0" lParam="0" sParam="{folder}" />
            <Action type="3" message="1652" wParam="0" lParam="0" sParam="*.txt" />
            <Action type="3" message="1702" wParam="0" lParam="32" sParam="" />
            <Action type="3" message="1701" wParam="0" lParam="1660" sParam="" />
        </Macro>
    </Macros>
    <UserDefinedCommands />
    <PluginCommands />
    <ScintillaKeys />
</NotepadPlus>
'''
data = xml.encode("utf-8")
target = prof / "kuspad-plus-plus"
(target / "shortcuts.xml").write_bytes(data)
digest = hashlib.sha256(data).hexdigest()
(target / "kuspad-plus-plus.ini").write_text("[run]\nshortcutsTrustedHash=%s\n" % digest, encoding="utf-8")
EOFMACROXML
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$prof" NPP_UI_LANGUAGE="$run" PREVIEW_REGEX_STAGE=macro \
            "$preview/work/kuspad-plus-plus" -nosession regexmacro-doc.txt
    done
    exit 0
fi
if [[ $probe == system-readonly ]]; then
    make_system_fixtures() {
        rm -rf -- blockeddir foreign.txt link.txt
        printf 'cycle bytes\n' > cycle.txt
        chmod 0640 cycle.txt
        printf 'group bytes\n' > group.txt
        chmod 0664 group.txt
        printf 'exec bytes\n' > exec.txt
        chmod 0751 exec.txt
        printf 'unknown bytes\n' > unknown.txt
        chmod 0440 unknown.txt
        printf 'other bytes\n' > other.txt
        chmod 0644 other.txt
        printf 'linked bytes\n' > target.txt
        chmod 0664 target.txt
        ln -s target.txt link.txt
        mkdir -m 0700 blockeddir
        printf 'denied bytes\n' > blockeddir/denied.txt
        chmod 0644 blockeddir/denied.txt
    }
    fixture_args=(cycle.txt group.txt exec.txt unknown.txt other.txt link.txt blockeddir/denied.txt)
    make_system_fixtures
    timeout 60s "${probe_env[@]}" PREVIEW_SYSTEM_STAGE=full NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -nosession "${fixture_args[@]}"
    make_system_fixtures
    timeout 30s "${probe_env[@]}" PREVIEW_SYSTEM_STAGE=errors NPP_UI_LANGUAGE=russian \
        "$preview/work/kuspad-plus-plus" -nosession "${fixture_args[@]}"
    exit 0
fi

if [[ $probe == bsl-language ]]; then
    # Behavioural fixtures: real BSL content under script extensions of both
    # letter cases, binary junk under the 1C container extensions and BSL
    # content under a neutral .txt name for the manual-choice session proof.
    printf '%s\n' 'Процедура Основная()' 'Если Истина Тогда' 'Сообщить("привет");' 'КонецЕсли;' 'КонецПроцедуры' > "модуль.bsl"
    printf '%s\n' 'Перем Счёт;' 'Для Каждого Строка Из Таблица Цикл' 'Продолжить;' 'КонецЦикла;' > script.OS
    printf '\x00\x01\x02binary-container' > data.1cd
    printf '\x00\x03container' > notes.epf
    printf '%s\n' 'Если Ложь Тогда' 'Возврат;' 'КонецЕсли;' > draft.txt
    bsl_env() {
        local cfg="$1"
        mkdir -m 700 -p "$cfg/kuspad-plus-plus"
        printf '[Backup]\nIntervalSeconds=1\n' > "$cfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    }
    bsl_run() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_BSL_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" "$@"
    }
    # Detection and the exact menu caption on factory profiles, EN and RU.
    for language in english russian; do
        cfg="$case_dir/bsl-detect-$language"
        bsl_env "$cfg"
        bsl_run "$cfg" detect "$language" -nosession "модуль.bsl" script.OS data.1cd notes.epf
    done
    # Manual menu selection on a new document, EN and RU.
    for language in english russian; do
        cfg="$case_dir/bsl-manual-$language"
        bsl_env "$cfg"
        bsl_run "$cfg" manual "$language" -nosession
    done
    # Session round trip: manual choice on an extensionless file and the
    # detected .bsl both survive the restart of one profile.
    cfg="$case_dir/bsl-session"
    bsl_env "$cfg"
    bsl_run "$cfg" session-save english draft.txt "модуль.bsl"
    bsl_run "$cfg" session-restore english
    # Clone and document map share the lexer without disturbing the document.
    cfg="$case_dir/bsl-clone"
    bsl_env "$cfg"
    bsl_run "$cfg" clone english -nosession "модуль.bsl"
    # Stage 74 rework (acceptance defect 1): the ACTUAL configured colours,
    # read from the live style table after the window is shown — on the
    # factory light theme and on the seeded DarkModeDefault.xml alike, in
    # both localizations. The dark XML under the default light Qt palette is
    # exactly the combination the acceptance found broken.
    for language in english russian; do
        for theme in light dark; do
            cfg="$case_dir/bsl-colors-$theme-$language"
            bsl_env "$cfg"
            if [[ $theme == dark ]]; then
                cp "$preview/work/themes/DarkModeDefault.xml" "$cfg/kuspad-plus-plus/stylers.xml"
            fi
            env PREVIEW_BSL_THEME="$theme" timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_BSL_STAGE=colors NPP_UI_LANGUAGE="$language"                 "$preview/work/kuspad-plus-plus" -nosession "модуль.bsl"
        done
    done
    exit 0
fi

if [[ $probe == language-menu ]]; then
    printf "SELECT * FROM records WHERE name = 'x';
" > demo.sql
    lm_env() {
        local cfg="$1"
        mkdir -m 700 -p "$cfg/kuspad-plus-plus"
    }
    lm_run() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_LM_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition and exact EN/RU labels on factory profiles.
    for language in english russian; do
        uicfg="$case_dir/lm-uicfg-$language"
        lm_env "$uicfg"
        lm_run "$uicfg" ui "$language"
    done
    # Moves live-update the menu and persist across a restart of the profile.
    movecfg="$case_dir/lm-movecfg"
    lm_env "$movecfg"
    lm_run "$movecfg" move english demo.sql
    lm_run "$movecfg" move-restart english demo.sql
    # The compact checkbox warns and applies only on the next launch, in both
    # localizations; the second start of the same profile replays the exact
    # flat static layout of the resource.
    for language in english russian; do
        compactcfg="$case_dir/lm-compactcfg-$language"
        lm_env "$compactcfg"
        lm_run "$compactcfg" compact-toggle "$language"
    done
    lm_run "$case_dir/lm-compactcfg-english" flat-restart english
    # sql.backslash.escapes live highlighting effect through the real lexer.
    sqlcfg="$case_dir/lm-sqlcfg"
    lm_env "$sqlcfg"
    lm_run "$sqlcfg" sql english demo.sql
    # Letter-group ownership lifecycle: emptying a group neither destroys the
    # commands inside it nor loses their usability, loose XML/YAML restore as
    # real letter groups, a fully hidden group starts absent yet revivable.
    groupcfg="$case_dir/lm-groupcfg"
    lm_env "$groupcfg"
    lm_run "$groupcfg" group english demo.sql
    xmlcfg="$case_dir/lm-xmlcfg"
    lm_env "$xmlcfg"
    lm_run "$xmlcfg" xml-group english
    hiddencfg="$case_dir/lm-hiddencfg"
    lm_env "$hiddencfg"
    lm_run "$hiddencfg" hidden-seed english
    lm_run "$hiddencfg" hidden-verify english demo.sql
    # Stage 133 regression: the underscore digit separator language set of
    # upstream 3fad6159e (positive cs/java/actionscript/swift/go/javascript/
    # typescript, negative c/cpp/rc/objc/embedded-html) with leakage controls
    # switching languages back and forth on one document, and the R substyles
    # of upstream 148c1e17d — real byte styles, theme colors, then the user
    # keywords of a patched profile theme.
    digcfg="$case_dir/lm-digcfg"
    lm_env "$digcfg"
    lm_run "$digcfg" digitsep english demo.sql
    printf 'x <- 1\n' > probe.r
    rcfg="$case_dir/lm-rcfg"
    lm_env "$rcfg"
    lm_run "$rcfg" rsubst english probe.r
    rucfg="$case_dir/lm-rucfg"
    lm_env "$rucfg"
    python3 - "$preview/work/stylers.xml" "$rucfg/kuspad-plus-plus/stylers.xml" <<'PYRUSER'
import re, sys
data = open(sys.argv[1]).read()
needle = re.search(r'<WordsStyle name="USER OBJECTS"[^/]*keywordClass="substyle2" />', data)
if not needle:
    raise SystemExit("USER OBJECTS row of the installed stylers.xml not found")
row = needle.group(0).replace(' />', '>mytestobj</WordsStyle>')
open(sys.argv[2], 'w').write(data.replace(needle.group(0), row))
PYRUSER
    PREVIEW_LM_RUSER=1 lm_run "$rucfg" rsubst english probe.r
    # Live locale switch with an exclusion in force, started in both languages.
    for language in english russian; do
        localecfg="$case_dir/lm-localecfg-$language"
        lm_env "$localecfg"
        lm_run "$localecfg" locale "$language"
    done
    exit 0
fi
if [[ $probe == indentation ]]; then
    cat > sample.cpp <<'CPP'
int main()
{
	return 0;
}
CPP
    cat > sample.py <<'PYEOF'
def main():
    pass
PYEOF
    printf 'key: value\n' > sample.yaml
    ini_env() {
        local cfg="$1"
        mkdir -m 700 -p "$cfg/kuspad-plus-plus"
    }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_INDENT_STAGE="$stage" NPP_UI_LANGUAGE="$language"             "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition and exact EN/RU labels on a factory profile.
    for language in english russian; do
        uicfg="$case_dir/indent-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language"
    done
    # Driving the real controls: live application and persisted layering.
    editcfg="$case_dir/indent-editcfg"
    ini_env "$editcfg"
    run_probe "$editcfg" ui-edit english
    # Factory document state and the .232 indent regression.
    defcfg="$case_dir/indent-defcfg"
    ini_env "$defcfg"
    run_probe "$defcfg" defaults english
    # Language layering on fresh profiles.
    for variant in py cpp yaml; do
        lcfg="$case_dir/indent-lang-$variant"
        ini_env "$lcfg"
        PREVIEW_INDENT_FILE="$variant" run_probe "$lcfg" perlang english "sample.$variant"
    done
    ovcfg="$case_dir/indent-lang-override"
    ini_env "$ovcfg"
    printf "[Indentation/lang/cpp]\nuseDefault=false\nsize=2\nreplaceBySpace=true\nbackspaceUnindent=false\n" > "$ovcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_INDENT_FILE=cpp-override run_probe "$ovcfg" perlang english sample.cpp
    # Behavioural typing probes: autocompletion off, so the completion list
    # never steals Return mid-scenario.
    noauto='[AutoCompletion]\nenabled=false\n'
    typecfg="$case_dir/indent-typecpp"
    ini_env "$typecfg"
    printf "$noauto" > "$typecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$typecfg" typing-cpp english sample.cpp
    pycfg="$case_dir/indent-typepy"
    ini_env "$pycfg"
    printf "$noauto" > "$pycfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$pycfg" typing-python english sample.py
    for mode in none basic; do
        mcfg="$case_dir/indent-mode-$mode"
        ini_env "$mcfg"
        if [[ $mode == none ]]; then value=0; else value=1; fi
        printf "[Indentation]\nautoIndent=$value\n$noauto" > "$mcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        PREVIEW_INDENT_MODE="$mode" run_probe "$mcfg" modes english sample.cpp
    done
    offcfg="$case_dir/indent-unindent-off"
    ini_env "$offcfg"
    printf "$noauto" > "$offcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_INDENT_VARIANT=off run_probe "$offcfg" unindent english sample.cpp
    oncfg="$case_dir/indent-unindent-on"
    ini_env "$oncfg"
    printf "[Indentation]\nbackspaceUnindent=true\n$noauto" > "$oncfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_INDENT_VARIANT=on run_probe "$oncfg" unindent english sample.cpp
    misccfg="$case_dir/indent-misc"
    ini_env "$misccfg"
    printf "$noauto" > "$misccfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$misccfg" misc english sample.cpp
    clonecfg="$case_dir/indent-clone"
    ini_env "$clonecfg"
    printf "$noauto" > "$clonecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$clonecfg" clone english sample.cpp
    # The acceptance scenario: two already-open tabs, python active, edits
    # through the real Preferences controls must reach both tabs without a
    # restart and persist across one — customized and inherit variants.
    for variant in customized inherit; do
        lacfg="$case_dir/indent-live-$variant"
        ini_env "$lacfg"
        printf "$noauto" > "$lacfg/kuspad-plus-plus/kuspad-plus-plus.ini"
        PREVIEW_INDENT_VARIANT="$variant" run_probe "$lacfg" live-apply english sample.cpp sample.py
        PREVIEW_INDENT_VARIANT="$variant" run_probe "$lacfg" live-apply-restart english sample.cpp sample.py
    done
    exit 0
fi

if [[ $probe == backup-on-save ]]; then
    # Fixtures: cp1251 Cyrillic with CRLF and a UTF-16LE BOM document prove the
    # backup copies the previous on-disk bytes verbatim, not a re-encoded
    # serialization of the edited document.
    python3 - <<'FIXTURE'
from pathlib import Path
cp = "ПРИВЕТ\r\nСТРОКА\r\n".encode("cp1251")
Path("simple.txt").write_bytes(cp)
Path("expected-simple.bin").write_bytes(cp)
Path("none.txt").write_bytes(cp)
vb = "\ufeffВЕРСИЯ\r\nодна\r\n".encode("utf-16-le")
vb = b"\xff\xfe" + vb
Path("verbose.txt").write_bytes(vb)
Path("expected-verbose.bin").write_bytes(vb)
Path("custom.txt").write_bytes(cp)
Path("saveas.txt").write_bytes(cp)
Path("fragile.txt").write_bytes(cp)
victim = "невинные байты\r\n".encode("cp1251")
Path("victim.txt").write_bytes(victim)
Path("expected-victim.bin").write_bytes(victim)
Path("linkdoc.txt").write_bytes(cp)
Path("expected-linkdoc.bin").write_bytes(cp)
Path("restart.txt").write_bytes(cp)
Path("fifodoc.txt").write_bytes(cp)
Path("dirlinkdoc.txt").write_bytes(cp)
alpha = "АЛЬФА проект\r\n".encode("cp1251")
beta = "БЕТА проект\r\n".encode("cp1251")
Path("Папка с пробелами").mkdir(exist_ok=True)
Path("Другой проект").mkdir(exist_ok=True)
Path("Папка с пробелами/файл QA.txt").write_bytes(alpha)
Path("Другой проект/файл QA.txt").write_bytes(beta)
Path("expected-dup-alpha.bin").write_bytes(b"Z" + alpha)
Path("expected-dup-beta.bin").write_bytes(b"Z" + beta)
Path("vblinktest").mkdir(exist_ok=True)
Path("vblinktest/vbdoc.txt").write_bytes(cp)
FIXTURE
    chmod 0640 simple.txt
    mkdir -p custompool
    ini_env() {
        local cfg="$1"
        mkdir -m 700 -p "$cfg/kuspad-plus-plus"
    }
    run_probe() {
        local cfg="$1" stage="$2" language="$3" file="$4"
        shift 4
        timeout 30s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_BACKUP_STAGE="$stage" NPP_UI_LANGUAGE="$language"             "$preview/work/kuspad-plus-plus" -multiInst -nosession "$file"
    }
    for language in english russian; do
        uicfg="$case_dir/uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" simple.txt
    done
    # None is the factory default: the same typed save must not produce a copy.
    nonecfg="$case_dir/nonecfg"
    ini_env "$nonecfg"
    run_probe "$nonecfg" none english none.txt
    # Restart chain in one shared profile: the ui stage sets simple mode through
    # the real dialog, the second launch restores it and still backs up.
    sharedcfg="$case_dir/sharedcfg"
    ini_env "$sharedcfg"
    run_probe "$sharedcfg" ui english restart.txt
    run_probe "$sharedcfg" restart english restart.txt
    # Simple mode seeded directly: exact previous bytes, permission bits, rotation.
    simcfg="$case_dir/simcfg"
    ini_env "$simcfg"
    printf '[Backup]\nOnSave=1\n' > "$simcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$simcfg" simple english simple.txt
    # Verbose with two saves inside one timestamp second.
    vercfg="$case_dir/vercfg"
    ini_env "$vercfg"
    printf '[Backup]\nOnSave=2\n' > "$vercfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$vercfg" verbose english verbose.txt
    # Custom directory.
    custcfg="$case_dir/custcfg"
    ini_env "$custcfg"
    printf '[Backup]\nOnSave=1\nUseCustomDir=true\nCustomDir=%s\n' "$case_dir/custompool" > "$custcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$custcfg" custom english custom.txt
    # A symlinked backup destination is replaced, never followed into the victim.
    ln -s victim.txt linkdoc.txt.bak
    slcfg="$case_dir/slcfg"
    ini_env "$slcfg"
    printf '[Backup]\nOnSave=1\n' > "$slcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_BACKUP_NEEDLE=linkdoc.txt.bak run_probe "$slcfg" symlink english linkdoc.txt
    # Save As of a different path must not back anything up even in simple mode.
    sacfg="$case_dir/sacfg"
    ini_env "$sacfg"
    printf '[Backup]\nOnSave=1\n' > "$sacfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$sacfg" saveas english saveas.txt
    # Backup failure: the custom directory path is a regular file. No aborts the
    # save keeping everything; an explicit Yes saves without a copy. One run in
    # russian proves the exact localized FileBackupFailed title.
    printf 'not a directory\n' > broken-target
    failcfg="$case_dir/failcfg"
    ini_env "$failcfg"
    printf '[Backup]\nOnSave=1\nUseCustomDir=true\nCustomDir=%s\n' "$case_dir/broken-target" > "$failcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    printf 'ПРИВЕТ\r\nСТРОКА\r\n' | iconv -f utf-8 -t cp1251 > fragile.txt
    cp fragile.txt fragile-keep.bin
    run_probe "$failcfg" fail-no russian fragile.txt
    cmp -s fragile.txt fragile-keep.bin || { echo "FAIL: No answer must keep the file bytes" >&2; exit 1; }
    run_probe "$failcfg" fail-yes english fragile.txt
    # A fifo occupying the backup slot is a foreign object too: it survives,
    # and an explicit Yes saves without a copy.
    mkfifo fifodoc.txt.bak
    fifocfg="$case_dir/fifocfg"
    ini_env "$fifocfg"
    printf '[Backup]\nOnSave=1\n' > "$fifocfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_BACKUP_NEEDLE=fifodoc.txt.bak PREVIEW_BACKUP_ANSWER=yes run_probe "$fifocfg" fifo english fifodoc.txt
    # Symlinked custom backup directory: nothing is written through it.
    mkdir -p elsewhere-pool
    ln -s elsewhere-pool poollink
    dlinkcfg="$case_dir/dlinkcfg"
    ini_env "$dlinkcfg"
    printf '[Backup]\nOnSave=1\nUseCustomDir=true\nCustomDir=%s\n' "$case_dir/poollink" > "$dlinkcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_BACKUP_NEEDLE=poollink PREVIEW_BACKUP_ANSWER=no run_probe "$dlinkcfg" dirlink english dirlinkdoc.txt
    PREVIEW_BACKUP_NEEDLE=poollink PREVIEW_BACKUP_ANSWER=yes run_probe "$dlinkcfg" dirlink english dirlinkdoc.txt
    # Symlinked nppBackup subfolder in verbose mode: same refusal.
    mkdir -p elsewhere-vb
    ln -s ../elsewhere-vb vblinktest/nppBackup
    vlinkcfg="$case_dir/vlinkcfg"
    ini_env "$vlinkcfg"
    printf '[Backup]\nOnSave=2\n' > "$vlinkcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_BACKUP_NEEDLE=nppBackup PREVIEW_BACKUP_DOC=vblinktest/vbdoc.txt PREVIEW_BACKUP_FOREIGN=elsewhere-vb PREVIEW_BACKUP_ANSWER=no run_probe "$vlinkcfg" dirlink english vblinktest/vbdoc.txt
    # Two same-named documents sharing one custom pool across separate
    # processes: each keeps its own slot, stable across restarts.
    mkdir -p custompool2
    dupcfg="$case_dir/dupcfg"
    ini_env "$dupcfg"
    printf '[Backup]\nOnSave=1\nUseCustomDir=true\nCustomDir=%s\n' "$case_dir/custompool2" > "$dupcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$dupcfg" customdup english "Папка с пробелами/файл QA.txt"
    run_probe "$dupcfg" customdup english "Папка с пробелами/файл QA.txt"
    run_probe "$dupcfg" customdup english "Другой проект/файл QA.txt"
    run_probe "$dupcfg" customdup english "Другой проект/файл QA.txt"
    python3 - <<'DUPCHECK'
import sys
from pathlib import Path
pool = Path("custompool2")
files = sorted(p.name for p in pool.iterdir() if p.is_file())
print("FACT pool-slots=%s" % ",".join(files))
if len(files) != 2:
    sys.exit("FAIL: exactly two backup slots expected in the shared pool, got %r" % files)
if "файл QA.txt.bak" not in files:
    sys.exit("FAIL: the first free slot must keep the upstream <name>.bak shape")
alpha = Path("expected-dup-alpha.bin").read_bytes()
beta = Path("expected-dup-beta.bin").read_bytes()
bodies = {p.name: p.read_bytes() for p in pool.iterdir() if p.is_file()}
if bodies.get("файл QA.txt.bak") != alpha:
    sys.exit("FAIL: the first-document slot must carry the first document previous bytes")
other = [n for n in files if n != "файл QA.txt.bak"][0]
if bodies[other] != beta:
    sys.exit("FAIL: the second document must keep its own slot with its own previous bytes")
print("PASS custom pool: two same-named sources keep separate slots across processes and restarts")
DUPCHECK
    exit 0
fi
if [[ $probe == mute-sounds ]]; then
    runm() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        [[ $# -gt 0 ]] || set -- second.txt unicode.txt
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MUTE_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    freshm() { local d; d=$(mktemp -d -p "$case_dir" cfgm.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # Exact captions of the MISC checkbox in both localizations.
    for language in english russian; do
        runm "$(freshm)" ui "$language"
    done
    # The interposed sound counter: factory default rings on every original
    # path, the live checkbox silences and returns them, operations intact.
    runm "$(freshm)" behave english
    # FSNotFound of the find dialog: exact single rings per miss and invalid
    # regex, silent wraps/bulk/incremental, live muting, operation survival.
    runm "$(freshm)" find english
    # Restart persistence straight from the seeded profile.
    restartsync=$(freshm)
    printf 'MuteSounds=true\n' > "$restartsync/kuspad-plus-plus/kuspad-plus-plus.ini"
    runm "$restartsync" restart english
    # Corrupted content falls back to the unmuted default, no crash.
    corruptcfg=$(freshm)
    printf 'MuteSounds=garbage\n' > "$corruptcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runm "$corruptcfg" corrupt english
    exit 0
fi
if [[ $probe == system-tray ]]; then
    # The tray regression shapes of the stage: watcher-driven hide/restore,
    # spontaneous close interception, service loss and fallbacks.
    printf 'fixture content\n' > tray-fixture.txt
    printf 'forwarded content\n' > forwarded-document.txt
    runs() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 70s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_SYSTEMTRAY_STAGE="$stage" NPP_UI_LANGUAGE="$language"             "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    freshs() { local d; d=$(mktemp -d -p "$case_dir" cfgt.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    seededi() { local d; d=$(freshs); printf 'TrayMode=%s\n' "$1" > "$d/kuspad-plus-plus/kuspad-plus-plus.ini"; printf '%s' "$d"; }
    # Shipped decision logic: numeric round-trip, corruption fallback, bits.
    runs "$(freshs)" unit english tray-fixture.txt
    # Preference controls: exact order and localization of the four positions.
    for language in english russian; do
        runs "$(freshs)" ui "$language" tray-fixture.txt
    done
    # Seeded and corrupted selections on the combo.
    PREVIEW_TRAY_SEEDED=3 runs "$(seededi 3)" ui english tray-fixture.txt
    garbagecfg=$(freshs)
    printf 'TrayMode=garbage\n' > "$garbagecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_TRAY_SEEDED=garbage runs "$garbagecfg" ui english tray-fixture.txt
    # sta_none default: plain minimize, plain close, no tray object.
    runs "$(freshs)" none english tray-fixture.txt
    # The full minimize round trip: activation, maximized, middle click,
    # undo, modeless dialogs — tray menu checked against the original XML.
    runs "$(seededi 1)" minimize english tray-fixture.txt
    runs "$(seededi 1)" minimize russian tray-fixture.txt
    # sta_close: spontaneous close hides, explicit Exit stays real.
    runs "$(seededi 2)" close english tray-fixture.txt
    # Service loss under a hidden window restores it immediately.
    runs "$(seededi 1)" serviceloss english tray-fixture.txt
    # No watcher anywhere: nothing ever hides, close is the real close.
    runs "$(seededi 3)" unavailable english tray-fixture.txt
    # Mono-instance file handoff reactivates the hidden window.
    timeout 70s "${probe_env[@]}" XDG_CONFIG_HOME="$(seededi 1)" PREVIEW_SYSTEMTRAY_STAGE=forward NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -nosession tray-fixture.txt
    # The registration-failure shapes of the real world: every one must end
    # with the window back on screen, never invisible with unsaved work.
    PREVIEW_TRAYWATCHER_MODE=regerror runs "$(seededi 1)" regerror english tray-fixture.txt
    PREVIEW_TRAYWATCHER_MODE=hostless runs "$(seededi 1)" hostless english tray-fixture.txt
    PREVIEW_TRAYWATCHER_MODE=hung runs "$(seededi 1)" hung english tray-fixture.txt
    PREVIEW_TRAYWATCHER_MODE=foreign runs "$(seededi 1)" foreign english tray-fixture.txt
    # Item and host loss underneath an already hidden, already verified window.
    runs "$(seededi 1)" unregistered english tray-fixture.txt
    runs "$(seededi 1)" hostunreg english tray-fixture.txt
    # Bare unique-name entries without the service/path normalization.
    PREVIEW_TRAYWATCHER_MODE=forms-bare runs "$(seededi 1)" forms english tray-fixture.txt
    # The nonconformant watcher of the release blocker: accepts registrations,
    # answers ServiceUnknown to its own properties — the window must come back.
    PREVIEW_TRAYWATCHER_MODE=brokenprops runs "$(seededi 1)" brokenprops english tray-fixture.txt
    # Service loss in the race window before the first verification.
    runs "$(seededi 1)" vanish english tray-fixture.txt
    # Repeated cycles keep exactly one menu object with a stable action set.
    runs "$(seededi 1)" menuleak english tray-fixture.txt
    # The legacy XEmbed path with a real xcb selection owner on the test
    # display: owner alive keeps the hidden state, owner death and owner
    # replacement both restore the window with its unsaved work.
    runs "$(seededi 1)" legacy english tray-fixture.txt
    exit 0
fi
if [[ $probe == dark-mode ]]; then
    # The Dark Mode regression shapes: page composition in both catalog
    # languages, live switching with exact tone colors, the customized twelve
    # with the reset split menu, seeded restarts, follow-system resolution
    # and the migration of profiles that predate the page.
    rundm() {
        local cfg="$1" stage="$2" language="$3"
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_DARKMODE_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession unicode.txt
    }
    freshdm() { local d; d=$(mktemp -d -p "$case_dir" cfgd.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # The ini validation of Parameters.cpp: tone tables, mode/tone fallbacks,
    # the customized round-trip through the original attribute names.
    rundm "$(freshdm)" unit english
    # Page composition in both catalog languages.
    for language in english russian; do
        rundm "$(freshdm)" ui "$language"
    done
    # Live switching: exact palette colors of the black/red tones, editor
    # theme swap, data/undo/selection survival.
    rundm "$(freshdm)" switch english
    # The customized twelve: picker cancel/OK, live recoloring, the reset
    # split button and its seven-entry dropdown.
    rundm "$(freshdm)" custom english
    # Seeded dark blue startup: applied before the window, page reads back.
    restartcfg=$(freshdm)
    cat > "$restartcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[DarkMode]
Mode=1
ColorTone=3
INI
    rundm "$restartcfg" restart english
    # Follow-system: live scheme-change resolution in both directions,
    # no recursion.
    rundm "$(freshdm)" follow english
    # The pins: readable explicit light over a dark desktop, the dark pin
    # holding the desktop flip, follow returning the tracked actual palette.
    rundm "$(freshdm)" pin english
    # Live enablement on the OPEN page in both directions and repeated
    # cycles; the tone write never resets the follow mode.
    rundm "$(freshdm)" enablement english
    # A dark Qt style (proxy with a dark standardPalette plus a dark startup
    # polish): a pinned Light is readable at startup and across round trips.
    darkstylecfg=$(freshdm)
    cat > "$darkstylecfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[DarkMode]
Mode=0
INI
    rundm "$darkstylecfg" darkstyle english
    # Stage 83a: live tone ownership of the tab channels, the hidden
    # darkTabUseTheme key and the dark bank fills — one live session.
    rundm "$(freshdm)" tabtheme english
    # The decisive channel ownership: a seeded dark slot theme with
    # unmistakable row colors — red active text, blue inactive fill.
    seedcfg=$(freshdm)
    mkdir -p "$seedcfg/kuspad-plus-plus/themes"
    cp -- "$preview/work/themes/DarkModeDefault.xml" "$seedcfg/kuspad-plus-plus/themes/TabQA.xml"
    python3 - "$seedcfg/kuspad-plus-plus/themes/TabQA.xml" <<'PYTABQA'
import re, sys
from pathlib import Path
path = Path(sys.argv[1])
data = path.read_text(encoding="utf-8")
def recolor(data, name, attr, value):
    row_at = data.index('<WidgetStyle name="%s"' % name)
    row_end = data.index('/>', row_at)
    row = re.sub(attr + 'Color="[0-9A-Fa-f]*"', attr + 'Color="' + value + '"', data[row_at:row_end], count=1)
    return data[:row_at] + row + data[row_end:]
data = recolor(data, 'Active tab text', 'fg', 'FF0000')
data = recolor(data, 'Inactive tabs', 'bg', '0000FF')
path.write_text(data, encoding="utf-8")
PYTABQA
    cat > "$seedcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[DarkMode]
Mode=1
DarkThemeName=TabQA.xml
INI
    rundm "$seedcfg" tabseeded english
    # The customized-light-background corner: dark mode active with light
    # tone colors — the banks follow the real mode, not the palette.
    tabcfg=$(freshdm)
    cat > "$tabcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[DarkMode]
Mode=1
ColorTone=32
CustomColorMain=14803425
CustomColorActive=3684408
CustomColorMenuHotTrack=4539717
CustomColorTop=2105376
CustomColorError=11534336
CustomColorText=14737632
CustomColorDarkText=12632256
CustomColorDisabledText=8421504
CustomColorLinkText=16776960
CustomColorEdge=6579300
CustomColorHotEdge=10197915
CustomColorDisabledEdge=4737096
INI
    rundm "$tabcfg" tabcustom english
    # The written find status re-resolves across light/dark flips when both
    # mode slots carry the same theme file — no new search, both directions.
    flipcfg=$(freshdm)
    cat > "$flipcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<'INI'
[DarkMode]
Mode=0
DarkThemeName=stylers.xml
INI
    rundm "$flipcfg" findflip english
    # The close/pin icon geometry keys on the real mode, never the palette:
    # customized light tone in dark mode, round trips and the safe click.
    btnscfg=$(freshdm)
    printf '[DarkMode]\nMode=0\n' > "$btnscfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    rundm "$btnscfg" tabbuttons english
    # Migration: a pre-page profile with a user theme keeps it across mode
    # round trips — the light slot inherits the choice exactly once.
    migcfg=$(freshdm)
    cat > "$migcfg/kuspad-plus-plus/kuspad-plus-plus.ini" <<INI
[Style]
ThemeFile="$preview/work/themes/Obsidian.xml"
INI
    rundm "$migcfg" migration english
    # The split areas restyle together.
    rundm "$(freshdm)" both-views english
    exit 0
fi
if [[ $probe == short-title ]]; then
    # The same-name pair of the reported scenario: one file name living in
    # two directories, plus a Unicode name and a literal modification marker.
    mkdir -p a b
    printf 'alpha shared\n' > a/shared.txt
    printf 'beta shared\n' > b/shared.txt
    printf 'unicode content\n' > "uni-имя-файла.txt"
    printf 'bracket content\n' > 'bracket[*]name.txt'
    # The leading-marker regression shapes: a name starting with one literal
    # marker, a repeated pair and a middle marker inside a marked directory.
    printf 'leading\n' > '[*]начало.txt'
    printf 'repeated\n' > '[*][*]двойной.txt'
    # Markers separated by a single character each — the acceptance shape.
    printf 'separated\n' > '[*]x[*]y[*].txt'
    mkdir -p 'd[*]ir'
    printf 'middle\n' > 'd[*]ir/mid[*]name.txt'
    runs() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_SHORTTITLE_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    freshs() { local d; d=$(mktemp -d -p "$case_dir" cfgs.XXXXXX); mkdir -m 700 -p "$d/kuspad-plus-plus"; printf '%s' "$d"; }
    # Exact captions of the MISC checkbox in both localizations.
    for language in english russian; do
        runs "$(freshs)" ui "$language" second.txt
    done
    # The shipped decision logic: corruption fallback, file-name extraction.
    runs "$(freshs)" unit english second.txt
    # The integration pass: full/short captions of every document kind.
    runs "$(freshs)" behave english a/shared.txt b/shared.txt "uni-имя-файла.txt" 'bracket[*]name.txt'
    # The exact native captions of the literal-marker names, clean and dirty.
    runs "$(freshs)" markers english '[*]начало.txt' '[*][*]двойной.txt' 'd[*]ir/mid[*]name.txt' '[*]x[*]y[*].txt'
    # The behave pass renamed the first fixture away — restore it for the
    # startup-caption checks.
    printf 'alpha shared\n' > a/shared.txt
    # Restart persistence straight from the seeded profile.
    restartcfg=$(freshs)
    printf 'ShortTitleBar=true\n' > "$restartcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runs "$restartcfg" restart english a/shared.txt
    # Corrupted content falls back to the full path, no crash.
    corruptcfg=$(freshs)
    printf 'ShortTitleBar=garbage\n' > "$corruptcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    runs "$corruptcfg" corrupt english a/shared.txt
    exit 0
fi
if [[ $probe == smart-highlight ]]; then
    cat > smart-alpha.txt <<'SMARTA'
alpha beta alpha
ALPHA gamma alpha
betaalpha alpha beta
SMARTA
    cat > smart-other.txt <<'SMARTB'
alpha in another view
more alpha here
SMARTB
    # The tall fixture: one anchor alpha in line 0, no tokens in lines 1-699,
    # then an alpha at column 0 of every line 700-1199. The large fixture is
    # the same shape scaled past the 1MB restriction threshold, the alpha band
    # starting at line 40000.
    python3 - <<'PYFIX'
lines = ["alpha top anchor\n"]
lines += ["filler line %04d here\n" % n for n in range(1, 700)]
lines += ["alpha filler line\n"] * 500
with open("smart-tall.txt", "w") as fh:
    fh.write("".join(lines))
big = ["alpha top anchor\n"]
big += ["filler line %05d here\n" % n for n in range(1, 40000)]
big += ["alpha filler line\n"] * 20000
with open("smart-large.txt", "w") as fh:
    fh.write("".join(big))
PYFIX
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_SMART_STAGE="$stage" NPP_UI_LANGUAGE="$language"             "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition, exact EN/RU labels, factory defaults, dependencies.
    for language in english russian; do
        uicfg="$case_dir/smart-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" smart-alpha.txt
    done
    # The token-style match modes clear the live smart highlight like
    # NPPM_INTERNAL_CLEARINDICATOR of the original, in both localizations.
    for language in english russian; do
        macfg="$case_dir/smart-macfg-$language"
        ini_env "$macfg"
        run_probe "$macfg" markall-clear "$language" smart-alpha.txt
    done
    # Behavioural stages, each on its own profile.
    basecfg="$case_dir/smart-basecfg"
    ini_env "$basecfg"
    run_probe "$basecfg" basic english smart-alpha.txt
    casecfg="$case_dir/smart-casecfg"
    ini_env "$casecfg"
    printf '[SmartHighlight]\nMatchCase=true\n' > "$casecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$casecfg" case english smart-alpha.txt
    nonwordcfg="$case_dir/smart-nonwordcfg"
    ini_env "$nonwordcfg"
    printf '[SmartHighlight]\nWholeWordOnly=false\n' > "$nonwordcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$nonwordcfg" nonword english smart-alpha.txt
    findcfg="$case_dir/smart-findcfg"
    ini_env "$findcfg"
    printf '[SmartHighlight]\nUseFindSettings=true\n[Search]\nMatchCase=true\nMatchWord=false\n' > "$findcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$findcfg" findsettings english smart-alpha.txt
    unicfg="$case_dir/smart-unicfg"
    ini_env "$unicfg"
    run_probe "$unicfg" unicode english smart-alpha.txt
    scrollcfg="$case_dir/smart-scrollcfg"
    ini_env "$scrollcfg"
    run_probe "$scrollcfg" scroll english smart-alpha.txt
    # Scroll beyond last line with CRLF rows: the exact acceptance fixture —
    # rows past the document end must not resurrect scrolled-away tokens.
    run_probe "$scrollcfg" scroll-crlf english smart-alpha.txt
    # The same window contract with scrollBeyondLastLine off, plus wrapped rows.
    run_probe "$scrollcfg" scroll-nobeyond english smart-alpha.txt
    # Two views: clone with the option on, different documents off and on.
    clonecfg="$case_dir/smart-clonecfg"
    ini_env "$clonecfg"
    printf '[SmartHighlight]\nAnotherView=true\n' > "$clonecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$clonecfg" views-clone english smart-alpha.txt
    offcfg="$case_dir/smart-offcfg"
    ini_env "$offcfg"
    run_probe "$offcfg" views-off english smart-alpha.txt smart-other.txt
    mirrorcfg="$case_dir/smart-mirrorcfg"
    ini_env "$mirrorcfg"
    printf '[SmartHighlight]\nAnotherView=true\n' > "$mirrorcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$mirrorcfg" views-mirror english smart-alpha.txt smart-other.txt
    # The unfocused view repaints its visible share on its own scroll: deep
    # scroll without a focus change lights up the fresh lines, in a different
    # document and in a clone, with the large-file gate of the notifying view.
    run_probe "$mirrorcfg" views-scroll english smart-alpha.txt smart-tall.txt
    run_probe "$mirrorcfg" views-scroll-clone english smart-tall.txt
    denycfg="$case_dir/smart-denycfg"
    ini_env "$denycfg"
    printf '[SmartHighlight]\nAnotherView=true\n[Performance]\nFileSizeMB=1\n' > "$denycfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$denycfg" views-large english smart-alpha.txt smart-large.txt
    largecfg="$case_dir/smart-largecfg"
    ini_env "$largecfg"
    printf '[SmartHighlight]\nAnotherView=true\n[Performance]\nFileSizeMB=1\nAllowSmartHilite=true\n' > "$largecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    PREVIEW_SMART_ALLOW=1 run_probe "$largecfg" views-large english smart-alpha.txt smart-large.txt
    # Zooming the visible unfocused view widens its window: the fresh band
    # lines pick up the focused selection's highlight, with sync zoom off
    # and on; the synchronised cascade from the focused view repaints too.
    run_probe "$mirrorcfg" views-zoom english smart-alpha.txt smart-tall.txt
    zsynccfg="$case_dir/smart-zsynccfg"
    ini_env "$zsynccfg"
    printf '[SmartHighlight]\nAnotherView=true\n[View]\nSyncZoom=true\n' > "$zsynccfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$zsynccfg" views-zoom english smart-alpha.txt smart-tall.txt
    # The reverse-direction probe above legitimately persists the synchronised
    # zoom now; the focused cascade starts from factory zoom in its own profile.
    zsyncfocuscfg="$case_dir/smart-zsyncfocuscfg"
    ini_env "$zsyncfocuscfg"
    printf '[SmartHighlight]\nAnotherView=true\n[View]\nSyncZoom=true\n' > "$zsyncfocuscfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$zsyncfocuscfg" views-zoom-sync english smart-alpha.txt smart-tall.txt
    # Independence of the other indicators and the one-shot jump suppression.
    indcfg="$case_dir/smart-indcfg"
    ini_env "$indcfg"
    run_probe "$indcfg" independence english smart-alpha.txt
    supcfg="$case_dir/smart-supcfg"
    ini_env "$supcfg"
    run_probe "$supcfg" suppress english smart-alpha.txt
    # Disabled master switch.
    discfg="$case_dir/smart-discfg"
    ini_env "$discfg"
    printf '[SmartHighlight]\nEnable=false\n' > "$discfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$discfg" disable english smart-alpha.txt
    # Theme colour of the indicator from a seeded user stylers.xml.
    themecfg="$case_dir/smart-themecfg"
    ini_env "$themecfg"
    sed 's/<WidgetStyle name="Smart Highlighting" styleID="29" bgColor="00FF00" \/>/<WidgetStyle name="Smart Highlighting" styleID="29" bgColor="A1B2C3" \/>/' \
        "$preview/work/stylers.xml" > "$themecfg/kuspad-plus-plus/stylers.xml"
    run_probe "$themecfg" theme english smart-alpha.txt
    # Persistence across a restart: the first run flips match case in the UI,
    # the second verifies behaviour and checkboxes.
    restcfg="$case_dir/smart-restcfg"
    ini_env "$restcfg"
    run_probe "$restcfg" seed-case english smart-alpha.txt
    run_probe "$restcfg" restart english smart-alpha.txt
    exit 0
fi

if [[ $probe == margins ]]; then
    fixdir="$case_dir/marginsfix"
    mkdir -m 700 -p "$fixdir"
    printf 'alpha beta gamma\nsecond line words here\n' > "$fixdir/plain.txt"
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_MARGINS_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    basecfg="$case_dir/margins-basecfg"
    ini_env "$basecfg"
    # Page composition, exact EN/RU captions, factory defaults and ranges.
    for language in english russian; do
        uicfg="$case_dir/margins-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" "$fixdir/plain.txt"
    done
    # Factory observable state on an untouched profile.
    freshcfg="$case_dir/margins-freshcfg"
    ini_env "$freshcfg"
    run_probe "$freshcfg" defaults english "$fixdir/plain.txt"
    # Live fold margin styles incl. the hiding NONE mode, undo intact.
    run_probe "$basecfg" fold-live english "$fixdir/plain.txt"
    # Dynamic/constant line number widths following the scroll position.
    run_probe "$basecfg" linenumber-live english "$fixdir/plain.txt"
    # Bookmark margin visibility preserving the manual markers.
    run_probe "$basecfg" bookmark-live english "$fixdir/plain.txt"
    # Change history margin/text combinations, live disable keeping undo,
    # deferred re-enable with the one-time restart warning.
    run_probe "$basecfg" changehistory english "$fixdir/plain.txt"
    # Vertical edge columns: multiline/background modes, invalid input.
    run_probe "$basecfg" edge-live english "$fixdir/plain.txt"
    # Border width and padding composition in both views with a clone.
    run_probe "$basecfg" padding-border english "$fixdir/plain.txt"
    # Distraction free margins with the configured divisor, exact restore.
    run_probe "$basecfg" distraction english "$fixdir/plain.txt"
    # Edge column boundary: 8191/8192 valid, beyond 2^13 ignored, 5-digit dropped.
    run_probe "$basecfg" edge-boundary english "$fixdir/plain.txt"
    # Distraction free entry/update alignment inside the mode, no exit.
    run_probe "$basecfg" distraction-live english "$fixdir/plain.txt"
    # Disabling change history hits every document, view, clone and later tab.
    chmulti="$case_dir/margins-chmulti"
    ini_env "$chmulti"
    printf 'second document content here\n' > "$fixdir/second.txt"
    run_probe "$chmulti" ch-multidoc english "$fixdir/plain.txt" "$fixdir/second.txt"
    # A session starting disabled is blocked for the whole session; the
    # persisted re-enable applies after the restart only.
    choff="$case_dir/margins-choff"
    ini_env "$choff"
    printf '[Margins]\nchangeHistory=0\n' > "$choff/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$choff" ch-startdisabled english "$fixdir/plain.txt"
    run_probe "$choff" ch-startdisabled-verify english "$fixdir/plain.txt"
    # Real frame pixels: on/off repaint, blit-scroll smearing, resize, RTL,
    # clone and undo — on a multiline document with a hidden caret.
    run_probe "$basecfg" border-pixels english "$fixdir/plain.txt"
    # Stage-102 flicker regression: folded XML with huge Base64 lines, wrap
    # on, wheel steps near the 999/1000 boundary — width/top line must settle.
    python3 - "$fixdir" <<'FLICKGEN'
import sys, os, base64, random
rng = random.Random(2033)
def sample(rows):
    block = b'<record>\n<blob>' + base64.b64encode(rng.randbytes(1300000)) + b'</blob>\n</record>\n'
    return b'<root>\n' + b'<row>hello</row>\n' * rows + block + (b'<item/>\n' * 7 + block) * 2 + b'<end/>\n' * 3 + b'</root>\n'
with open(os.path.join(sys.argv[1], "sample.xml"), "wb") as fh:
    fh.write(sample(986))
with open(os.path.join(sys.argv[1], "sample10k.xml"), "wb") as fh:
    fh.write(sample(9986))
FLICKGEN
    timeout 150s "${probe_env[@]}" XDG_CONFIG_HOME="$basecfg" PREVIEW_MARGINS_STAGE=flicker NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession "$fixdir/sample.xml" "$fixdir/sample10k.xml"
    # A fresh process over the same profile: the stability survives a restart.
    timeout 150s "${probe_env[@]}" XDG_CONFIG_HOME="$basecfg" PREVIEW_MARGINS_STAGE=flicker NPP_UI_LANGUAGE=english \
        "$preview/work/kuspad-plus-plus" -multiInst -nosession "$fixdir/sample.xml" "$fixdir/sample10k.xml"
    # Restart persistence: non-default values seeded into the ini.
    rstcfg="$case_dir/margins-rstcfg"
    ini_env "$rstcfg"
    printf '[Margins]\nfoldStyle=2\nlineNumberMargin=false\nbookmarkMargin=false\nchangeHistory=2\nedgeColumns=72\nborderWidth=4\npaddingLeft=6\npaddingRight=8\n' > "$rstcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$rstcfg" restart english "$fixdir/plain.txt"
    echo "PASS driver: margins scenarios complete"
    exit 0
fi

if [[ $probe == editing2 ]]; then
    fixdir="$case_dir/editfix"
    mkdir -m 700 -p "$fixdir"
    python3 - "$fixdir" <<'FIXGEN'
import sys, os
d = sys.argv[1]
txt = b"alpha beta gamma\nsecond line words here\n"
with open(os.path.join(d, "plain.txt"), "wb") as fh:
    fh.write(txt)
FIXGEN
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_EDITING2_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    basecfg="$case_dir/edit2-basecfg"
    ini_env "$basecfg"
    # Page composition, exact EN/RU captions, factory defaults and tooltips.
    for language in english russian; do
        uicfg="$case_dir/edit2-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" "$fixdir/plain.txt"
    done
    # Factory observable state on an untouched profile.
    freshcfg="$case_dir/edit2-freshcfg"
    ini_env "$freshcfg"
    run_probe "$freshcfg" defaults english "$fixdir/plain.txt"
    # Live EOL representation modes through the real dialog, both views.
    run_probe "$basecfg" eol-live english "$fixdir/plain.txt"
    # Live NPC appearance modes, custom colour, include switch, hide/show cycle.
    run_probe "$basecfg" npc-live english "$fixdir/plain.txt"
    # C0 input prevention through IME commit events, Unicode input, undo.
    run_probe "$basecfg" noinputc0 english "$fixdir/plain.txt"
    # The style-configurator launch buttons with upstream preselection.
    run_probe "$basecfg" launch english "$fixdir/plain.txt"
    # Refused IME commits: no deletion/selection/undo/dirty damage, intentional
    # empty commits and preedit composition intact, atomic replacement undo.
    run_probe "$basecfg" ime-reject english "$fixdir/plain.txt"
    # The real two-step Ctrl+Shift+U sequence: preedit digits then the refused commit.
    run_probe "$basecfg" ime-compose english "$fixdir/plain.txt"
    # Composition interrupted by the read-only toggle; refused input must not
    # split typing coalescing; tab/CR/LF in commits and multi-selection typing.
    run_probe "$basecfg" ime-ro-toggle english "$fixdir/plain.txt"
    # Composition in the clone of the second view interrupted by the real
    # read-only toggle; the real save afterwards must write exact bytes.
    roclone="$fixdir/roclone.txt"
    printf 'alpha beta gamma\nsecond line words here\n' > "$roclone"
    timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$basecfg" PREVIEW_EDITING2_STAGE=ime-ro-clone NPP_UI_LANGUAGE=english \
        PREVIEW_ROCLONE_FILE="$roclone" "$preview/work/kuspad-plus-plus" -multiInst -nosession "$roclone"
    run_probe "$basecfg" ime-coalesce english "$fixdir/plain.txt"
    run_probe "$basecfg" ime-multicrlf english "$fixdir/plain.txt"
    imecfg="$case_dir/edit2-imecfg"
    ini_env "$imecfg"
    printf '[Editing]\nnpcNoInputC0=false\n' > "$imecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$imecfg" ime-atomic english "$fixdir/plain.txt"
    # Restart persistence: non-default values seeded into the ini.
    rstcfg="$case_dir/edit2-rstcfg"
    ini_env "$rstcfg"
    printf '[Editing]\neolMode=2\nnpcMode=2\nnpcCustomColor=true\nnpcIncludeCcUniEol=true\nnpcNoInputC0=false\n' > "$rstcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$rstcfg" restart english "$fixdir/plain.txt"
    echo "PASS driver: editing2 scenarios complete"
    exit 0
fi

if [[ $probe == editing1 ]]; then
    fixdir="$case_dir/editfix"
    mkdir -m 700 -p "$fixdir"
    python3 - "$fixdir" <<'FIXGEN'
import sys, os
d = sys.argv[1]
cpp = b"int main()\n{\n\tint line1 = 1;\n\tint line2 = 2;\n\tint line3 = 3;\n\treturn line1 + line2 + line3;\n}\nvoid tail() {}\n"
with open(os.path.join(d, "fold.cpp"), "wb") as fh:
    fh.write(cpp)
txt = b"alpha beta gamma\n" + b"second line words here\n" * 8
with open(os.path.join(d, "copy.txt"), "wb") as fh:
    fh.write(txt)
large = b"large head words\n" + b"fill words here\n" * (1024 * 1024 // 16 + 40)
with open(os.path.join(d, "large.txt"), "wb") as fh:
    fh.write(large)
FIXGEN
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_EDITING1_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    basecfg="$case_dir/edit1-basecfg"
    ini_env "$basecfg"
    # Page composition, exact EN/RU captions (including the upstream russian.xml
    # fallback for 6280), factory defaults and the frame-width gating.
    for language in english russian; do
        uicfg="$case_dir/edit1-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" "$fixdir/copy.txt"
    done
    # Factory observable state on an untouched profile.
    freshcfg="$case_dir/edit1-freshcfg"
    ini_env "$freshcfg"
    run_probe "$freshcfg" defaults english "$fixdir/copy.txt"
    # Live application through the real dialog: caret, blink, frame, wrap method,
    # smooth font, virtual space, scroll-beyond, drag/drop.
    run_probe "$basecfg" live english "$fixdir/copy.txt"
    livecfg="$case_dir/edit1-livecfg"
    ini_env "$livecfg"
    run_probe "$livecfg" clone-live english "$fixdir/copy.txt"
    # Copy/Cut line without selection: behavior, menu gating, live toggle.
    cccfg="$case_dir/edit1-cccfg"
    ini_env "$cccfg"
    run_probe "$cccfg" copycut english "$fixdir/copy.txt"
    # Toggleable current-level folding.
    foldcfg="$case_dir/edit1-foldcfg"
    ini_env "$foldcfg"
    run_probe "$foldcfg" fold english "$fixdir/fold.cpp"
    # Right-click keeping the selection.
    rccfg="$case_dir/edit1-rccfg"
    ini_env "$rccfg"
    run_probe "$rccfg" rightclick english "$fixdir/copy.txt"
    # Word wrap by default: fresh documents wrapped, manual toggle unaffected;
    # the large-file deactivate-wrap restriction still wins.
    wrapcfg="$case_dir/edit1-wrapcfg"
    ini_env "$wrapcfg"
    printf '[Editing]\nwordWrapByDefault=true\n' > "$wrapcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$wrapcfg" wrapdefault english "$fixdir/copy.txt"
    wlcfg="$case_dir/edit1-wlcfg"
    ini_env "$wlcfg"
    printf '[Editing]\nwordWrapByDefault=true\n[Performance]\nFileSizeMB=1\n' > "$wlcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$wlcfg" wrap-large english "$fixdir/large.txt"
    nowrapcfg="$case_dir/edit1-nowrapcfg"
    ini_env "$nowrapcfg"
    run_probe "$nowrapcfg" nowrap-default english "$fixdir/copy.txt"
    # Restart persistence: non-default values seeded into the ini.
    rstcfg="$case_dir/edit1-rstcfg"
    ini_env "$rstcfg"
    printf '[Editing]\ncaretWidth=3\ncaretBlinkRate=120\nlineWrapMethod=2\nsmoothFont=true\nvirtualSpace=true\nscrollBeyondLastLine=false\ndisableSelectedTextDragDrop=true\ncurrentLineHiliteMode=2\ncurrentLineFrameWidth=4\n' > "$rstcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$rstcfg" restart english "$fixdir/copy.txt"
    # Clone/language/regression stages of stage 48a: current-line None must
    # survive cloning, language switches and restarts; Ctrl+X/C must not wait
    # for the idle-queued menu update.
    run_probe "$basecfg" clone-none english "$fixdir/copy.txt"
    nonecfg="$case_dir/edit1-nonecfg"
    ini_env "$nonecfg"
    printf '[Editing]\ncurrentLineHiliteMode=0\n' > "$nonecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$nonecfg" language-none english "$fixdir/copy.txt"
    framecfg="$case_dir/edit1-framecfg"
    ini_env "$framecfg"
    printf '[Editing]\ncurrentLineHiliteMode=2\ncurrentLineFrameWidth=5\n' > "$framecfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$framecfg" language-frame english "$fixdir/copy.txt"
    run_probe "$basecfg" cutrace english "$fixdir/copy.txt"
    # Regression of stage 128a: the deferred focus restoration must respect a
    # newer deliberate focus move — Ctrl+X stays in the incremental field.
    run_probe "$basecfg" focusguard english "$fixdir/copy.txt"
    # Stage-131 close-boundary persistence, the exact owner reproducer: real
    # click, accept in the same stack, byte check with zero queue pumping —
    # then a fresh process on the same profile must read the persisted false.
    for language in english russian; do
        cpcfg="$case_dir/edit1-cpcfg-$language"
        ini_env "$cpcfg"
        run_probe "$cpcfg" closepersist "$language" "$fixdir/copy.txt"
        grep -q 'lineCopyCutWithoutSelection=false' "$cpcfg/kuspad-plus-plus/kuspad-plus-plus.ini" || { echo "FAIL closepersist bytes missing after exit ($language)"; exit 1; }
        run_probe "$cpcfg" closepersist-verify "$language" "$fixdir/copy.txt"
        escfg="$case_dir/edit1-escfg-$language"
        ini_env "$escfg"
        run_probe "$escfg" closepersist-esc "$language" "$fixdir/copy.txt"
    done
    echo "PASS driver: editing1 scenarios complete"
    exit 0
fi

if [[ $probe == long-lines ]]; then
    fixdir="$case_dir/longfix"
    mkdir -m 700 -p "$fixdir"
    python3 - "$fixdir" <<'LONGFIX'
import sys, os, random
d = sys.argv[1]
random.seed(20261221)
alpha = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
def long_line(target):
    head, tail = "<d>", "</d>"
    payload = target - len(head) - len(tail) - 1
    return head + "".join(random.choice(alpha) for _ in range(payload)) + tail + "\n"
lines = ["<root>\n"]
targets = {989: 2016128, 999: 1765524, 1009: 1736692}
for n in range(2, 1013):
    if n in targets:
        lines.append(long_line(targets[n]))
    else:
        lines.append('<item id="%d">x</item>\n' % n)
lines.append("</root>\n")
with open(os.path.join(d, "длинные.xml"), "w", encoding="ascii") as fh:
    fh.write("".join(lines))
with open(os.path.join(d, "small.txt"), "w", encoding="utf-8") as fh:
    fh.write("small document\nс короткими строками\nend\n")
LONGFIX
    cfg="$case_dir/longlines-cfg"
    mkdir -m 700 -p "$cfg/kuspad-plus-plus"
    timeout 180s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" NPP_UI_LANGUAGE=english         "$preview/work/kuspad-plus-plus" -multiInst -nosession "$fixdir/длинные.xml" "$fixdir/small.txt"
    exit 0
fi

if [[ $probe == performance ]]; then
    fixdir="$case_dir/perffix"
    mkdir -m 700 -p "$fixdir"
    export PREVIEW_PERF_FIXTURES="$fixdir"
    python3 - "$fixdir" <<'FIXGEN'
import sys, os
d = sys.argv[1]
mib = 1024 * 1024
def sized(name, size, head):
    body = head + b"\n// " + b"x" * size
    with open(os.path.join(d, name), "wb") as fh:
        fh.write(body[:size])
sized("below.cpp", mib - 1, b"int main() { return 0; }")
sized("exact.cpp", mib, b"int main() { return 0; }")
sized("above.cpp", mib + 1, b"int main() { return 0; }")
shared = b"target alpha target beta (braces) http://example.com/x end\n"
with open(os.path.join(d, "small.txt"), "wb") as fh:
    fh.write(shared)
with open(os.path.join(d, "large.txt"), "wb") as fh:
    fh.write(shared + b"fill " * ((mib // 5) + 10))
with open(os.path.join(d, "large-shrink.txt"), "wb") as fh:
    fh.write(shared + b"fill " * ((mib // 5) + 10))
with open(os.path.join(d, "large-backup.txt"), "wb") as fh:
    fh.write(shared + b"fill " * ((mib // 5) + 10))
with open(os.path.join(d, "small-backup.txt"), "wb") as fh:
    fh.write(shared)
for name in ("close-save.txt", "close-discard.txt", "large-mixed.txt", "first-tx.txt", "second-tx.txt"):
    with open(os.path.join(d, name), "wb") as fh:
        fh.write(shared + b"fill " * ((mib // 5) + 10))
with open(os.path.join(d, "small-mixed.txt"), "wb") as fh:
    fh.write(shared)
with open(os.path.join(d, "snapshot-small.txt"), "wb") as fh:
    fh.write(shared + b"fill " * ((3 * mib // 2) // 5))
# 3 GiB sparse: apparent size without data blocks.
with open(os.path.join(d, "huge.bin"), "wb") as fh:
    fh.truncate(3 * 1024 * 1024 * 1024)
FIXGEN
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    perf_ini() {
        ini_env "$1"
        printf '[Performance]\nFileSizeMB=1\n' > "$1/kuspad-plus-plus/kuspad-plus-plus.ini"
    }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_PERF_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Pure logic: the 2GB boundary predicate and the ini clamping.
    basecfg="$case_dir/perf-basecfg"
    ini_env "$basecfg"
    run_probe "$basecfg" unit english
    # Page composition, exact EN/RU labels, defaults, gating, validation.
    for language in english russian; do
        uicfg="$case_dir/perf-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language"
    done
    # The on-disk byte threshold at 1 MiB: below/exact/above.
    thrcfg="$case_dir/perf-thrcfg"
    perf_ini "$thrcfg"
    run_probe "$thrcfg" threshold english "$fixdir/below.cpp" "$fixdir/exact.cpp" "$fixdir/above.cpp"
    # Disabled restriction: the same sizes load fully featured.
    discfg="$case_dir/perf-discfg"
    ini_env "$discfg"
    printf '[Performance]\nEnabled=false\nFileSizeMB=1\n' > "$discfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$discfg" disabled english "$fixdir/exact.cpp"
    # Per-feature gates with an unaffected small neighbour, live allowances, clones.
    run_probe "$thrcfg" gates english "$fixdir/large.txt" "$fixdir/small.txt"
    run_probe "$thrcfg" live-allow english "$fixdir/large.txt"
    run_probe "$thrcfg" clone english "$fixdir/large.txt"
    run_probe "$thrcfg" reload english "$fixdir/large-shrink.txt"
    # Backup-on-save skipped for the large file only.
    bakcfg="$case_dir/perf-bakcfg"
    ini_env "$bakcfg"
    printf '[Performance]\nFileSizeMB=1\n[Backup]\nOnSave=1\n' > "$bakcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$bakcfg" backup english "$fixdir/large-backup.txt" "$fixdir/small-backup.txt"
    # Verbose mode with a custom directory: the same skip applies to the large
    # file only, and the small neighbour's timestamped copy lands in the slot.
    vbcfg="$case_dir/perf-vbcfg"
    ini_env "$vbcfg"
    printf '[Performance]\nFileSizeMB=1\n[Backup]\nOnSave=2\nUseCustomDir=1\nCustomDir=%s\n' "$case_dir/vbslot" > "$vbcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    mkdir -p "$case_dir/vbslot"
    run_probe "$vbcfg" backup-verbose english "$fixdir/large-backup.txt" "$fixdir/small-backup.txt"
    ls "$case_dir/vbslot" | grep -q '^small-backup.txt\..*\.bak$' || { echo "backup verbose: small copy missing in custom slot"; exit 1; }
    if ls "$case_dir/vbslot" | grep -q '^large-backup.txt'; then echo "backup verbose: large copy must not exist"; exit 1; fi
    echo "PASS driver: verbose custom-slot backup skipped for large only"
    # The 2GB warning on a sparse file, refused before any reading happens.
    run_probe "$basecfg" huge-warning english "$fixdir/huge.bin"
    # Persistence across a restart.
    restcfg="$case_dir/perf-restcfg"
    ini_env "$restcfg"
    run_probe "$restcfg" seed english
    run_probe "$restcfg" restart english
    # The protection notice bar: visibility per active tab, exact EN/RU text,
    # per-document dismissal; no false warning without the restriction.
    run_probe "$thrcfg" banner english "$fixdir/large.txt" "$fixdir/small.txt"
    run_probe "$thrcfg" banner russian "$fixdir/large.txt" "$fixdir/small.txt"
    run_probe "$discfg" banner-disabled english "$fixdir/exact.cpp"
    # Closing with unsaved large edits in session mode: the snapshot does not
    # protect them, so the regular save/discard/cancel prompt is mandatory.
    run_session_probe() {
        local cfg="$1" stage="$2"
        shift 2
        timeout 90s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_PERF_STAGE="$stage" NPP_UI_LANGUAGE=english \
            "$preview/work/kuspad-plus-plus" -multiInst "$@"
    }
    # Cancel keeps the editor open and the edits in memory.
    canccfg="$case_dir/perf-canccfg"
    perf_ini "$canccfg"
    run_session_probe "$canccfg" close-cancel "$fixdir/close-save.txt"
    # Save writes the exact bytes to disk and the application exits by itself.
    savecfg="$case_dir/perf-savecfg"
    perf_ini "$savecfg"
    cp "$fixdir/close-save.txt" "$case_dir/close-save-work.txt"
    run_session_probe "$savecfg" close-save "$case_dir/close-save-work.txt"
    head -c 9 "$case_dir/close-save-work.txt" | grep -q '^EDITMARK ' || { echo "close-save: disk bytes missing"; exit 1; }
    # Discard abandons the edits: disk unchanged and restore does not revive them.
    disccfg="$case_dir/perf-disccfg"
    perf_ini "$disccfg"
    cp "$fixdir/close-discard.txt" "$case_dir/close-discard-work.txt"
    before_sum=$(sha256sum "$case_dir/close-discard-work.txt" | cut -d' ' -f1)
    run_session_probe "$disccfg" close-discard "$case_dir/close-discard-work.txt"
    after_sum=$(sha256sum "$case_dir/close-discard-work.txt" | cut -d' ' -f1)
    [[ $before_sum == "$after_sum" ]] || { echo "close-discard: disk bytes changed"; exit 1; }
    run_session_probe "$disccfg" post-discard
    # Mixed dirty tabs: the small one is snapshot-protected silently, the large
    # one is saved through the prompt; the restart proves both states.
    mixcfg="$case_dir/perf-mixcfg"
    perf_ini "$mixcfg"
    mkdir -p "$case_dir/mix"
    cp "$fixdir/large-mixed.txt" "$fixdir/small-mixed.txt" "$case_dir/mix/"
    run_session_probe "$mixcfg" close-mixed "$case_dir/mix/large-mixed.txt" "$case_dir/mix/small-mixed.txt"
    head -c 10 "$case_dir/mix/large-mixed.txt" | grep -q '^LARGEEDIT ' || { echo "close-mixed: large bytes missing"; exit 1; }
    ! head -c 10 "$case_dir/mix/small-mixed.txt" | grep -q '^SMALLEDIT ' || { echo "close-mixed: small file must stay unwritten"; exit 1; }
    run_session_probe "$mixcfg" post-mixed
    # Transactional refusal regression: discard of the first and cancel of the
    # second must leave every dirty state intact; the repeated exit asks again.
    txcfg="$case_dir/perf-txcfg"
    perf_ini "$txcfg"
    mkdir -p "$case_dir/tx"
    cp "$fixdir/first-tx.txt" "$fixdir/second-tx.txt" "$case_dir/tx/"
    tx_before=$(sha256sum "$case_dir/tx/first-tx.txt" "$case_dir/tx/second-tx.txt")
    run_session_probe "$txcfg" close-transactional "$case_dir/tx/first-tx.txt" "$case_dir/tx/second-tx.txt"
    tx_after=$(sha256sum "$case_dir/tx/first-tx.txt" "$case_dir/tx/second-tx.txt")
    [[ $tx_before == "$tx_after" ]] || { echo "close-transactional: disk bytes must be untouched by discards"; exit 1; }
    echo "PASS driver: transactional close left the disk bytes untouched"
    run_session_probe "$txcfg" post-transactional
    # Snapshot taken while the file was small survives a lowered threshold.
    lowcfg="$case_dir/perf-lowcfg"
    ini_env "$lowcfg"
    run_session_probe "$lowcfg" small-snapshot "$fixdir/snapshot-small.txt"
    printf '[Performance]\nFileSizeMB=1\n' >> "$lowcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_session_probe "$lowcfg" restore-lowered
    exit 0
fi
if [[ $probe == clickable-link ]]; then
    # The fake desktop handler: xdg-open as a shell script logging every URI
    # into a file; no real application, no network, PATH-local substitution.
    fakebin="$case_dir/linkbin"
    mkdir -m 700 -p "$fakebin"
    cat > "$fakebin/xdg-open" <<FAKEOPEN
#!/bin/sh
printf '%s\n' "\$1" >> "\$PREVIEW_LINK_LOG"
FAKEOPEN
    chmod +x "$fakebin/xdg-open"
    cat > link-plain.txt <<'LINKTXT'
Visit http://example.com/ now.
LINKTXT
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 60s "${probe_env[@]}" PATH="$fakebin:$PATH" XDG_CONFIG_HOME="$cfg" PREVIEW_LINK_STAGE="$stage" PREVIEW_LINK_LOG="$case_dir/link-$stage.log" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition, exact EN/RU labels, factory defaults, gating and the mode matrix.
    for language in english russian; do
        uicfg="$case_dir/link-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" link-plain.txt
    done
    basecfg="$case_dir/link-basecfg"
    ini_env "$basecfg"
    run_probe "$basecfg" basic english link-plain.txt
    run_probe "$basecfg" edges english link-plain.txt
    run_probe "$basecfg" unicode english link-plain.txt
    actcfg="$case_dir/link-actcfg"
    ini_env "$actcfg"
    run_probe "$actcfg" activate english link-plain.txt
    # Seeded modes: no-underline foreground, underline background, disabled.
    fgcfg="$case_dir/link-fgcfg"
    ini_env "$fgcfg"
    printf '[ClickableLink]
urlMode=1
' > "$fgcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$fgcfg" styles english link-plain.txt
    bgcfg="$case_dir/link-bgcfg"
    ini_env "$bgcfg"
    printf '[ClickableLink]
urlMode=4
' > "$bgcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$bgcfg" styles-bg english link-plain.txt
    discfg="$case_dir/link-discfg"
    ini_env "$discfg"
    printf '[ClickableLink]
urlMode=0
' > "$discfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$discfg" disable english link-plain.txt
    # Scrolling, megabyte lines, neutrality, live toggling, clone views.
    run_probe "$basecfg" scroll english link-plain.txt
    run_probe "$basecfg" longline english link-plain.txt
    run_probe "$basecfg" neutrality english link-plain.txt
    livecfg="$case_dir/link-livecfg"
    ini_env "$livecfg"
    run_probe "$livecfg" live english link-plain.txt
    run_probe "$basecfg" clone english link-plain.txt
    # Persistence across a restart: the first run flips fullbox in the UI,
    # the second verifies behaviour and checkboxes.
    restcfg="$case_dir/link-restcfg"
    ini_env "$restcfg"
    run_probe "$restcfg" seed-mode english link-plain.txt
    run_probe "$restcfg" restart english link-plain.txt
    exit 0
fi
if [[ $probe == tag-match ]]; then
    printf '<html><body>text</body></html>\n' > tags.html
    printf '<div>x</div>\n' > tags.xml
    printf '<div>x</div>\n' > tags.xhtml
    printf '<div><?php echo "x"; ?></div>\n' > tags.php
    printf '<div>x</div>\n' > tags.txt
    ini_env() { mkdir -m 700 -p "$1/kuspad-plus-plus"; }
    run_probe() {
        local cfg="$1" stage="$2" language="$3"
        shift 3
        timeout 40s "${probe_env[@]}" XDG_CONFIG_HOME="$cfg" PREVIEW_TAGMATCH_STAGE="$stage" NPP_UI_LANGUAGE="$language" \
            "$preview/work/kuspad-plus-plus" -multiInst -nosession "$@"
    }
    # Page composition, exact EN/RU labels, factory defaults, gating.
    for language in english russian; do
        uicfg="$case_dir/tag-uicfg-$language"
        ini_env "$uicfg"
        run_probe "$uicfg" ui "$language" tags.html
    done
    # Behavioural stages, each on its own isolated profile.
    for stage in basic nested selfclosing attributes case-html errors unicode independence; do
        cfg="$case_dir/tag-$stage"
        ini_env "$cfg"
        run_probe "$cfg" "$stage" english tags.html
    done
    xmlcfg="$case_dir/tag-xml"
    ini_env "$xmlcfg"
    run_probe "$xmlcfg" case-xml english tags.xml
    phpcfg="$case_dir/tag-php"
    ini_env "$phpcfg"
    run_probe "$phpcfg" php english tags.php
    txtcfg="$case_dir/tag-txt"
    ini_env "$txtcfg"
    run_probe "$txtcfg" nonmarkup english tags.txt
    # Options off.
    attrcfg="$case_dir/tag-attrcfg"
    ini_env "$attrcfg"
    printf '[TagMatch]\nAttributes=false\n' > "$attrcfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$attrcfg" attrs-off english tags.html
    discfg="$case_dir/tag-discfg"
    ini_env "$discfg"
    printf '[TagMatch]\nEnable=false\n' > "$discfg/kuspad-plus-plus/kuspad-plus-plus.ini"
    run_probe "$discfg" disable english tags.html
    # Theme colours of both indicators from a seeded user stylers.xml.
    themecfg="$case_dir/tag-themecfg"
    ini_env "$themecfg"
    python3 - "$preview/work/stylers.xml" "$themecfg/kuspad-plus-plus/stylers.xml" <<'PYTHEME'
import re, sys
data = open(sys.argv[1], encoding='utf-8').read()
def colour(match):
    return match.group(0)
for name, hexval in (("Tags match highlighting", "112233"), ("Tags attribute", "445566")):
    pattern = re.compile(r'(<WidgetStyle name="%s" styleID="\d+" bgColor=")[0-9A-Fa-f]{6}' % re.escape(name))
    data, count = pattern.subn(r'\g<1>%s' % hexval, data)
    if count != 1:
        sys.exit("theme row missing: " + name)
open(sys.argv[2], 'w', encoding='utf-8').write(data)
PYTHEME
    run_probe "$themecfg" theme english tags.html
    # Persistence across a restart.
    restcfg="$case_dir/tag-restcfg"
    ini_env "$restcfg"
    run_probe "$restcfg" seed-attrs english tags.html
    run_probe "$restcfg" restart english tags.html
    exit 0
fi
probe_timeout=30s
if [[ $probe == macros ]]; then
    probe_timeout=160s
    # IDC_EDIT_TOGGLEMACRORECORDING acceptance on pinned EN/RU profiles: the
    # generic run below follows the ambient locale, these two pin the
    # interface language explicitly. Isolated profiles — the stage writes a
    # named macro into the profile shortcuts.xml.
    for toggle_lang in english russian; do
        togglecfg="$case_dir/mactoggle-$toggle_lang"
        mkdir -m 700 -p "$togglecfg"
        timeout 60s "${probe_env[@]}" XDG_CONFIG_HOME="$togglecfg" LC_ALL=C.UTF-8 NPP_UI_LANGUAGE="$toggle_lang" PREVIEW_MACRO_TOGGLE=1 \
            "$preview/work/kuspad-plus-plus" -nosession second.txt
    done
fi
timeout "$probe_timeout" "${probe_env[@]}" "$preview/work/kuspad-plus-plus" -nosession second.txt unicode.txt
if [[ $probe == file-history || $probe == find-history || $probe == column-editor || $probe == mark-styles || $probe == search-extras || $probe == macros ]]; then
    timeout "$probe_timeout" "${probe_env[@]}" PREVIEW_TEST_RESTART=1 "$preview/work/kuspad-plus-plus" -nosession
fi
if [[ $probe == find-history ]]; then
    for limit in 0 30; do
        timeout 30s "${probe_env[@]}" PREVIEW_FIND_HISTORY_LIMIT="$limit" "$preview/work/kuspad-plus-plus" -nosession
    done
fi
