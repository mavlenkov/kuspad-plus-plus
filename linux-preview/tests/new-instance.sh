#!/usr/bin/env bash
# Two-instance handoff and view-in-browser: the probe rides inside the real
# editor binary (and inside every second instance it launches) through
# LD_PRELOAD; browsers are real registered executables — test doubles reached
# through the desktop-entry registration or PATH that log their exact argv.
# Every failure, timeout, missing child report or nonzero exit fails the run.
set -euo pipefail
preview=$(cd -- "$(dirname -- "$0")/.." && pwd)
repo=$(dirname -- "$preview")
probe=new-instance
"$preview/run.sh" --build-only
case_dir=$(mktemp -d -- "$preview/work/new-instance.XXXXXX")
trap 'npp_isolate_end; rm -rf -- "$case_dir"' EXIT
. "$preview/tests/desktop-isolation.sh"
npp_isolate_begin "$case_dir"
export TMPDIR="$case_dir"
export XDG_DATA_DIRS="$case_dir/xdg-data-dirs"
mkdir -p "$XDG_DATA_DIRS"
export QT_QPA_PLATFORMTHEME=generic
unset NPP_PREVIEW_SNAPSHOT
mkdir -p "$XDG_DATA_HOME/applications"

# Browser registration — two independent real registration mechanisms:
#  * firefox ONLY as a desktop entry whose Exec is an absolute path outside
#    PATH (the ordinary desktop integration),
#  * chrome ONLY as a plain executable on PATH.
# Both are actual executable files logging their argv verbatim; the log names
# double as the exact expectation. Edge and IE stay unregistered — their
# honest localized missing path is part of the verification.
mkdir -p "$case_dir/programs" "$case_dir/bin" "$case_dir/browserlog"
make_logger() {
    # $1 — file to create, $2 — log name; logs argc and every argument, one per line
    cat > "$1" <<PROG
#!/usr/bin/env bash
{
printf 'argc=%s\n' "\$#"
for argument in "\$@"; do printf '%s\n' "\$argument"; done
} > "$case_dir/browserlog/$2"
PROG
    chmod +x "$1"
}
make_logger "$case_dir/programs/firefox-real" firefox.log
# Desktop-entry quoting of the Exec argument: the specification requires
# double quotes around any argument containing whitespace, with the four
# special characters backslash-escaped inside them — otherwise a checkout or
# scratch path with a space silently misparses the registered command line.
desktop_quote() {
    local s="$1"
    s=${s//\\/\\\\}
    s=${s//\"/\\\"}
    s=${s//\`/\\\`}
    s=${s//\$/\\$}
    printf '"%s"' "$s"
}
cat > "$XDG_DATA_HOME/applications/org.mozilla.firefox.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Firefox Test Double
Exec=$(desktop_quote "$case_dir/programs/firefox-real") @@u %u @@
DESKTOP
make_logger "$case_dir/bin/google-chrome" chrome.log
export PATH="$case_dir/bin:/usr/bin:/bin"

c++ -std=c++20 -fPIC -shared -Wall -Wextra -DSCINTILLA_QT=1 \
    -I"$repo/scintilla/qt/ScintillaEditBase" -I"$repo/scintilla/include" -I"$repo/scintilla/src" \
    -I"$repo/PowerEditor/src" -I"$repo/lexilla/include" -I"$repo/lexilla/lexlib" -I"$preview" -I"$preview/work" "$preview/tests/$probe.cpp" "@$preview/work/qt-widgets.flags" -I/usr/include/qt6/QtTest -lQt6Test -o "$case_dir/test.so"

# The fixtures: cyrillic, spaces and a hash in the file names.
subdir="$case_dir/папка с пробелами"
mkdir -p "$subdir"
doc="$subdir/документ с пробелами #1.txt"
printf 'alpha\nbeta\ngamma\n' > "$doc"
doc2="$subdir/второй файл.txt"
printf 'keep\n' > "$doc2"
# A third fixture exclusively for the external-interference cases: they replace
# its disk bytes underneath the editor, so it can never double as the clean
# victim of the drag-out transfer checks — that role stays with doc2, which
# nothing else in the probe ever disturbs.
doc3="$subdir/третий файл.txt"
printf 'keep\n' > "$doc3"

export NPP_TEST_DIR="$case_dir" NPP_TEST_DOC="$doc" NPP_TEST_DOC2="$doc2" NPP_TEST_DOC3="$doc3" \
    NPP_TEST_CHILD_REPORT="$case_dir/child-report.txt" NPP_TEST_BROWSERLOG="$case_dir/browserlog"
cd -- "$case_dir"

failures=0
run_probe() {
    local language="$1" rc=0
    rm -f "$case_dir/child-report-$language.txt" "$case_dir/browserlog"/*.log 2>/dev/null || true
    printf 'alpha\nbeta\ngamma\n' > "$doc"
    printf 'keep\n' > "$doc2"
    printf 'keep\n' > "$doc3"
    rm -f "$doc3.moved-away"
    QT_QPA_PLATFORM="${NPP_TEST_QPA:-offscreen}" timeout 90s env \
        LD_LIBRARY_PATH="$case_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" LD_PRELOAD=test.so \
        NPP_TEST_CHILD_REPORT="$case_dir/child-report-$language.txt" \
        NPP_TT_TRACE="${NPP_TT_TRACE:-}" \
        NPP_UI_LANGUAGE="$language" "$preview/work/kuspad-plus-plus" -nosession "$doc" "$doc2" "$doc3" >"$case_dir/out-$language.log" 2>&1 || rc=$?
    cat "$case_dir/out-$language.log"
    if [ "$rc" -ne 0 ]; then
        echo "FAIL driver: probe $language exited rc=$rc" >&2
        failures=$((failures + 1))
        return
    fi
    if ! grep -q "ALL PASS" "$case_dir/out-$language.log"; then
        echo "FAIL driver: probe $language did not reach ALL PASS" >&2
        failures=$((failures + 1))
    fi
    if [ ! -s "$case_dir/child-report-$language.txt" ]; then
        echo "FAIL driver: no child report for $language" >&2
        failures=$((failures + 1))
    fi
    if ! grep -q "caret=stable" "$case_dir/child-report-$language.txt" 2>/dev/null; then
        echo "FAIL driver: child caret stability missing for $language" >&2
        failures=$((failures + 1))
    fi
}
for language in english russian; do
    echo "== $language =="
    run_probe "$language"
done

# Moving out the LAST document closes the window itself — the process must
# end with rc==0 AND the actual receiving instance must have confirmed its
# own correct outcome before the scratch goes away.
verify_move_last() {
    # $1 — parent exit code, $2 — child report file; nonzero return means RED
    local parent_rc="$1" report="$2"
    [ "$parent_rc" -eq 0 ] || return 1
    [ -s "$report" ] || return 1
    grep -q "caret=stable" "$report" 2>/dev/null || return 1
    return 0
}
rm -f "$case_dir/browserlog"/*.log "$case_dir/child2-report.txt" 2>/dev/null || true
printf 'alpha\nbeta\ngamma\n' > "$doc"
rc=0
QT_QPA_PLATFORM="${NPP_TEST_QPA:-offscreen}" timeout 30s env \
    LD_LIBRARY_PATH="$case_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" LD_PRELOAD=test.so \
    NPP_TEST_MOVEONLY=1 NPP_TEST_DIR="$case_dir" NPP_TEST_DOC="$doc" NPP_TEST_DOC2="$doc2" \
    NPP_TEST_CHILD_REPORT="$case_dir/child2-report.txt" NPP_TEST_BROWSERLOG="$case_dir/browserlog" \
    NPP_UI_LANGUAGE=english "$preview/work/kuspad-plus-plus" -nosession "$doc" >"$case_dir/out-moveonly.log" 2>&1 &
moveonly=$!
wait "$moveonly" 2>/dev/null || rc=$?
# wait for the receiver's own report — polling the result file, not guessing
waited=0
while [ ! -s "$case_dir/child2-report.txt" ] && [ "$waited" -lt 30 ]; do
    sleep 0.5
    waited=$((waited + 1))
done
sleep 1  # let the stability tail land in the report
while ! grep -q "caret=" "$case_dir/child2-report.txt" 2>/dev/null && [ "$waited" -lt 60 ]; do
    sleep 0.5
    waited=$((waited + 1))
done
if verify_move_last "$rc" "$case_dir/child2-report.txt"; then
    echo "PASS move-last: window closed with its last document (rc==0), receiver confirmed its correct outcome"
else
    echo "FAIL move-last: parent rc=$rc or missing/incorrect receiver report" >&2
    failures=$((failures + 1))
fi
# Reversible negative control: this very verdict logic must go RED on a wrong
# status and on a missing answer — otherwise the PASS above proves nothing.
if verify_move_last 1 "$case_dir/child2-report.txt" 2>/dev/null; then
    echo "FAIL negative control: wrong status accepted" >&2
    failures=$((failures + 1))
elif verify_move_last 0 "$case_dir/absent-report.txt" 2>/dev/null; then
    echo "FAIL negative control: missing answer accepted" >&2
    failures=$((failures + 1))
else
    echo "PASS negative control: wrong status and missing answer both make move-last red"
fi

# --- Stage 137a: session resurrection regression ---
# Parents WITH the session enabled, each in its own dedicated config home.
# The transferred document must never land back into session.xml — before the
# fix the window close wrote the session while the transferred page was still
# open, and the file resurrected at the next launch.
victim="$subdir/жертва переноса.txt"
keep="$subdir/оставшийся файл.txt"
missing="$subdir/отсутствующий файл.txt"
printf 'victim bytes\n' > "$victim"
printf 'keep bytes\n' > "$keep"
rm -f -- "$missing"  # the absent-file placeholder entry: never on disk

run_session_parent() {
    # $1 mode, $2 config home, rest — editor arguments; returns the process rc
    local mode="$1" home="$2"
    shift 2
    local rc=0
    env XDG_CONFIG_HOME="$home" QT_QPA_PLATFORM="${NPP_TEST_QPA:-offscreen}"         LD_LIBRARY_PATH="$case_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" LD_PRELOAD=test.so         NPP_TEST_SESSION_MODE="$mode" NPP_TEST_VICTIM="$victim" NPP_TEST_KEEP="$keep" NPP_TEST_MISSING="$missing"         NPP_TEST_SESSION_REPORT="$case_dir/session-report-$mode.txt"         NPP_TEST_CHILD_REPORT="$case_dir/child-unused-$mode.txt" NPP_TEST_BROWSERLOG="$case_dir/browserlog"         NPP_TEST_SESSIONDIR="${NPP_TEST_SESSIONDIR:-}" \
        NPP_UI_LANGUAGE=english timeout 60s "$preview/work/kuspad-plus-plus" "$@" \
        >"$case_dir/out-session-$mode.log" 2>&1 || rc=$?
    cat "$case_dir/out-session-$mode.log"
    return "$rc"
}

session_fail() {
    echo "FAIL session: $1" >&2
    failures=$((failures + 1))
}

wait_victim_report() {
    # $1 — report path: the receiver writes caret stability seconds after the
    # parent exits — poll the result file instead of guessing a fixed delay.
    local waited=0
    while ! grep -q "caret=" "$1" 2>/dev/null && [ "$waited" -lt 24 ]; do
        sleep 0.5
        waited=$((waited + 1))
    done
}

# move-last through the menu and through the genuine drag gesture: the window
# closes itself, the writeback at exit must NOT carry the victim, and the real
# relaunch must NOT resurrect it.
for mode in move-last-menu move-last-drag; do
    home="$case_dir/sessionhome-$mode"
    mkdir -p "$home"
    rm -f "$case_dir/session-report-verify.txt"
    rm -f "$case_dir/child-unused-$mode.txt.victim"
    rc=0
    run_session_parent "$mode" "$home" "$victim" || rc=$?
    xml="$home/kuspad-plus-plus/session/session.xml"
    wait_victim_report "$case_dir/child-unused-$mode.txt.victim"
    if ! grep -q "caret=stable" "$case_dir/child-unused-$mode.txt.victim" 2>/dev/null; then
        session_fail "$mode: victim receiver never reported a stable genuine load"
    elif [ "$rc" -ne 0 ]; then
        session_fail "$mode: parent exited rc=$rc"
    elif [ ! -s "$xml" ]; then
        session_fail "$mode: no session.xml written at exit — the writeback itself is unproven"
    elif grep -qF "$victim" "$xml"; then
        session_fail "$mode: session.xml carries the transferred victim — resurrection not fixed"
    else
        # The real relaunch into the same profile: the restore must not open it.
        rc=0
        run_session_parent verify "$home" || rc=$?
        if [ "$rc" -ne 0 ]; then
            session_fail "$mode: relaunch probe exited rc=$rc"
        elif [ ! -s "$case_dir/session-report-verify.txt" ]; then
            session_fail "$mode: no relaunch report"
        elif grep -qF "$(basename -- "$victim")" "$case_dir/session-report-verify.txt"; then
            session_fail "$mode: victim resurrected at relaunch"
        else
            echo "PASS session $mode: victim absent from session.xml and from the real relaunch"
        fi
    fi
done

# Seed once for the preservation scenarios: genuine store entries for victim
# and keep written by the editor's own close path, then the absent-file entry
# injected by template-copy — the loader-validated structure stays intact.
seedhome="$case_dir/sessionhome-seed"
mkdir -p "$seedhome"
rc=0
run_session_parent exit "$seedhome" "$victim" "$keep" || rc=$?
seedxml="$seedhome/kuspad-plus-plus/session/session.xml"
if [ "$rc" -ne 0 ] || [ ! -s "$seedxml" ]; then
    session_fail "seed: exit rc=$rc or no session.xml — preservation scenarios impossible"
elif [ "$(grep -c '<File ' "$seedxml")" -ne 2 ]; then
    session_fail "seed: expected exactly 2 store entries, got $(grep -c '<File ' "$seedxml")"
else
    echo "PASS session seed: genuine victim+keep entries written by the editor itself"
fi

inject_missing() {
    # $1 — target session.xml: template-copy the keep entry as the absent one
    python3 - "$1" "$missing" <<'INJECT'
import re, sys, uuid
xml_path, missing = sys.argv[1], sys.argv[2]
xml = open(xml_path).read()
entries = re.findall(r'            <File [^>]*/>', xml)
assert entries, 'no template entry'
template = entries[-1]
entry = template
entry = re.sub(r'filename="[^"]*"', 'filename="%s"' % missing, entry)
entry = re.sub(r'linuxId="[^"]*"', 'linuxId="%s"' % uuid.uuid4(), entry)
entry = re.sub(r'linuxDiskStamp="[^"]*"', 'linuxDiskStamp=""', entry)
xml = xml.replace('</mainView>', entry + '</mainView>')
open(xml_path, 'w').write(xml)
INJECT
}

for mode in preserve clone-keep dirty-keep late-edit; do
    home="$case_dir/sessionhome-$mode"
    mkdir -p "$home/kuspad-plus-plus"
    cp -r "$seedhome/kuspad-plus-plus/session" "$home/kuspad-plus-plus/session" 2>/dev/null
    rm -f "$home/kuspad-plus-plus/session/.lock"
    printf '[Backup]\nKeepSessionAbsentFileEntries=true\n' > "$home/kuspad-plus-plus/kuspad-plus-plus.ini"
    if ! inject_missing "$home/kuspad-plus-plus/session/session.xml"; then
        session_fail "$mode: absent-entry injection failed"
        continue
    fi
    rm -f "$case_dir/child-unused-$mode.txt.victim"
    rc=0
    run_session_parent "$mode" "$home" || rc=$?
    xml="$home/kuspad-plus-plus/session/session.xml"
    [ "$mode" = preserve ] && wait_victim_report "$case_dir/child-unused-$mode.txt.victim"
    if [ "$mode" = preserve ] && ! grep -q "caret=stable" "$case_dir/child-unused-$mode.txt.victim" 2>/dev/null; then
        session_fail "$mode: victim receiver never reported a stable genuine load"
        continue
    fi
    if [ "$rc" -ne 0 ]; then
        session_fail "$mode: parent exited rc=$rc"
        continue
    fi
    if grep -q "FAILURES\|FAIL new-instance" "$case_dir/out-session-$mode.log"; then
        session_fail "$mode: probe red, see out-session-$mode.log"
        continue
    fi
    if [ ! -s "$xml" ]; then
        session_fail "$mode: no session.xml at exit"
        continue
    fi
    ok=yes
    grep -qF "$keep" "$xml" || { session_fail "$mode: keep entry lost"; ok=no; }
    grep -qF "$missing" "$xml" || { session_fail "$mode: absent-file placeholder entry lost"; ok=no; }
    if [ "$mode" = preserve ]; then
        if grep -qF "$victim" "$xml"; then
            session_fail "$mode: moved victim still in session.xml"
            ok=no
        fi
    else
        if ! grep -qF "$victim" "$xml"; then
            session_fail "$mode: victim wrongly dropped (clone/refusal/late-edit must keep it)"
            ok=no
        fi
    fi
    [ "$ok" = yes ] && echo "PASS session $mode: session.xml exactly reflects the transfer outcome"
done

# The refused close: the victim transfer empties the window, but closeEvent
# ignores the close because the loaded-session writeback fails — the manual
# session file sits in a read-only directory. The living window must not stay
# tab-less: the probe verifies the restored draft, real keyboard input, and the
# correct next exit after the directory becomes writable again.
refdir="$case_dir/refuse-dir"
mkdir -p "$refdir"
manual="$refdir/ручная сессия.xml"
cat > "$manual" <<XML
<?xml version="1.0" encoding="UTF-8"?>
<NotepadPlus>
<Session activeView="0">
<mainView activeIndex="0">
<File filename="$victim" />
</mainView>
<subView activeIndex="0" />
</Session>
</NotepadPlus>
XML
chmod 555 "$refdir"
home="$case_dir/sessionhome-refuse"
mkdir -p "$home/kuspad-plus-plus"
# The writeback of a command-line-loaded session is only tracked in the
# session-in-instance mode of the original — anything else is a trivially
# passing close and proves nothing about the refused path.
printf '[MultiInstance]\nMode=1\n' > "$home/kuspad-plus-plus/kuspad-plus-plus.ini"
rm -f "$case_dir/child-unused-refuse-close.txt.victim"
NPP_TEST_SESSIONDIR="$refdir"
export NPP_TEST_SESSIONDIR
rc=0
run_session_parent refuse-close "$home" -openSession "$manual" || rc=$?
unset NPP_TEST_SESSIONDIR
chmod 755 "$refdir" 2>/dev/null || true
if [ "$rc" -ne 0 ]; then
    session_fail "refuse-close: parent exited rc=$rc"
elif grep -q "FAILURES\|FAIL new-instance" "$case_dir/out-session-refuse-close.log"; then
    session_fail "refuse-close: probe red, see out-session-refuse-close.log"
elif ! { wait_victim_report "$case_dir/child-unused-refuse-close.txt.victim"; grep -q "caret=stable" "$case_dir/child-unused-refuse-close.txt.victim" 2>/dev/null; }; then
    session_fail "refuse-close: victim receiver never reported a stable genuine load"
elif grep -qF "$victim" "$manual"; then
    session_fail "refuse-close: rewritten manual session still carries the transferred victim"
elif [ "$(grep -c '<File ' "$manual")" -ne 0 ]; then
    session_fail "refuse-close: rewritten manual session carries unexpected entries"
else
    echo "PASS session refuse-close: ignored close left no tab-less window, draft takes input, next exit correct, victim not resurrected in the manual session"
fi

# The -nosession children must never write or alter the user session stores.
# The real store artifacts of the port: session.xml plus buffer-*.utf8 backup
# payloads — a -nosession instance must never create either in the profile.
if find "$XDG_CONFIG_HOME" \( -name "session.xml" -o -name "buffer-*.utf8" \) 2>/dev/null | grep -q .; then
    echo "FAIL session protection: nosession instances wrote session files or backups" >&2
    find "$XDG_CONFIG_HOME" \( -name "session.xml" -o -name "buffer-*.utf8" \) 2>/dev/null >&2
    failures=$((failures + 1))
else
    echo "PASS session protection: no session.xml and no buffer-*.utf8 backups written by -nosession instances"
fi

if [ "$failures" -ne 0 ]; then
    echo "DRIVER FAILURES $failures" >&2
    exit 1
fi
echo "DRIVER ALL PASS"
