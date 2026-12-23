"""Regression test: bare Enter in the Save As as-is warning never writes the file.

The .432 acceptance found the hazard on the native KDE path: activation handed the
initial focus of the warning to the write button and autoDefault made it the Enter
target, so Enter without any mouse movement or manual focusing wrote the document.
Drives the real application on an isolated Xvfb through the real Save As dialog —
native KDE KFileWidget in the kde mode, the standard Qt dialog in the qt mode —
with QTest key input, exactly like the acceptance trials, in both languages.
"""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
import private_desktop

sys.dont_write_bytecode = True

preview = Path(__file__).resolve().parents[1]
work = preview / "work"

ITERATIONS = 4


def kde_theme_available():
    for pattern in ("/usr/lib*/qt6/plugins/platformthemes/KDEPlasmaPlatformTheme*.so",
                    "/usr/lib/*/qt6/plugins/platformthemes/KDEPlasmaPlatformTheme*.so"):
        if list(Path("/").glob(pattern.lstrip("/"))):
            return True
    return False


def compile_probe(root, env):
    probe = root / "save-asis-focus.so"
    scintilla = preview.parent / "scintilla"
    subprocess.run(["c++", "-std=c++20", "-fPIC", "-shared", "-Wall", "-Wextra", "-DSCINTILLA_QT=1",
                    "-I" + str(scintilla / "qt/ScintillaEditBase"),
                    "-I" + str(scintilla / "include"), "-I" + str(scintilla / "src"),
                    "-I" + str(preview.parent / "lexilla/include"),
                    "-I" + str(preview.parent / "lexilla/lexlib"),
                    "-I" + str(preview.parent / "PowerEditor/src"),
                    "-I" + str(preview), "-I" + str(work),
                    str(preview / "tests/save-asis-focus.cpp"),
                    "@" + str(work / "qt-widgets.flags"),
                    "-lQt6Test",
                    "-L" + str(work / "engines"), "-lScintillaEditBase", "-llexilla",
                    "-Wl,--enable-new-dtags,-rpath," + str(work / "engines"),
                    "-o", probe], env=env, check=True)
    return probe


def isolated_env(root, base, display, mode, language):
    env = dict(base)
    for var, sub in (("HOME", "home"), ("XDG_CONFIG_HOME", "config"), ("XDG_CACHE_HOME", "cache"),
                     ("XDG_STATE_HOME", "state"), ("XDG_DATA_HOME", "data")):
        path = root / sub
        path.mkdir(mode=0o700, exist_ok=True)
        env[var] = str(path)
    for sub in ("runtime", "tmp"):
        (root / sub).mkdir(mode=0o700, exist_ok=True)
    env["XDG_RUNTIME_DIR"] = f"/proc/{os.getpid()}/cwd/runtime"
    env["TMPDIR"] = f"/proc/{os.getpid()}/cwd/tmp"
    env.update(DISPLAY=display, QT_QPA_PLATFORM="xcb", LC_ALL="C.UTF-8", LANGUAGE="en_US",
               GVFS_DISABLE_FUSE="1", NO_AT_BRIDGE="1", NPP_UI_LANGUAGE=language,
               NPP_UI_CATALOGS=str(work / "ui-languages.rcc"))
    for var in ("WAYLAND_DISPLAY", "SESSION_MANAGER", "GTK_USE_PORTAL", "QT_USE_PORTAL"):
        env.pop(var, None)
    if mode == "kde":
        env.update(QT_QPA_PLATFORMTHEME="kde", XDG_CURRENT_DESKTOP="KDE")
        env.pop("DBUS_SESSION_BUS_ADDRESS", None)
    else:
        env.update(QT_QPA_PLATFORMTHEME="generic", XDG_CURRENT_DESKTOP="generic")
        env["DBUS_SESSION_BUS_ADDRESS"] = "unix:path=" + str(root / "no-bus")
    return env


def probe_env(env, root):
    # The preload belongs to the editor client only — never to the harness
    # children (the bus daemon must start with a clean loader environment).
    child = dict(env)
    child["LD_PRELOAD"] = "save-asis-focus.so"
    child["LD_LIBRARY_PATH"] = str(root) + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    return child


def run_mode(mode, language, probe, root, base_env):
    mode_root = root / f"{mode}-{language}"
    mode_root.mkdir()
    shutil.copy2(probe, mode_root / probe.name)
    (mode_root / "plain.txt").write_text("plain fixture text\n", encoding="utf-8")
    results = []
    bus = None
    server, display = None, None
    sockdir = None
    ascii_dir = None
    output = ""
    returncode = None
    try:
        log = open(mode_root / "xvfb.log", "w+b")
        server, display = private_desktop.start_xvfb(dict(base_env), log)
        log.close()
        env = isolated_env(mode_root, base_env, display, mode, language)
        if mode == "kde":
            # A private bus owned by this harness, without service directories:
            # the real KDE platformtheme only needs the address, and nothing
            # activatable ever appears on it.
            sockdir = Path(tempfile.mkdtemp(prefix="npdbus-", dir="/tmp"))
            bus, bus_address = private_desktop.start_bus(env, mode_root, runtime=sockdir)
            env["DBUS_SESSION_BUS_ADDRESS"] = bus_address
        # Created and owned by this harness — the path is never taken from
        # any inherited environment, and the cleanup below only ever removes
        # exactly this self-created directory. It must stay in the system
        # temporary root: QTest::keyClicks is ASCII-only and the project tree
        # is Cyrillic, so the typed save targets live outside it.
        ascii_dir = tempfile.mkdtemp(prefix="nppfocus-")
        assert all(ord(c) < 128 for c in ascii_dir), ascii_dir
        env["NPP_FOCUS_DIR"] = ascii_dir
        binary = work / "kuspad-plus-plus"
        command = [str(binary), "-nosession", "plain.txt"]
        timed_out = False
        previous = os.getcwd()
        os.chdir(mode_root)
        with (mode_root / "probe.log").open("w+b") as log:
            try:
                try:
                    completed = subprocess.run(command, cwd=mode_root, env=probe_env(env, mode_root), timeout=240,
                                               stdout=log, stderr=subprocess.STDOUT)
                    returncode = completed.returncode
                except subprocess.TimeoutExpired:
                    timed_out = True
            finally:
                os.chdir(previous)
        output = (mode_root / "probe.log").read_bytes().decode(errors="replace")
        (work / f"save-asis-focus-{mode}-{language}.log").write_text(output, encoding="utf-8")
        assert not timed_out, f"probe timed out in {mode}/{language}: {output[-1500:]}"
        assert returncode == 0, f"probe exited rc={returncode} in {mode}/{language}: {output[-1500:]}"
        for line in output.splitlines():
            if line.startswith("shell=") and mode == "kde":
                assert "QFileDialog" not in line or "KDEPlatformFileDialog" in line, f"not a native KDE dialog: {line}"
            if line.startswith("RESULT "):
                fields = dict(item.split("=", 1) for item in line.split()[1:])
                results.append({key: int(value) for key, value in fields.items() if value.lstrip("-").isdigit()}
                               | {"iter": fields["iter"]})
    finally:
        # Only exactly what this run created: the self-made ASCII target dir,
        # the private bus, its socket dir and the X server. No fusermount is
        # needed or justified here: the private bus has no service directories
        # (the document portal can never activate on it) and QT_USE_PORTAL /
        # GTK_USE_PORTAL are scrubbed from the client environment, so no fuse
        # mount ever appears under the private runtime dir.
        if ascii_dir is not None:
            shutil.rmtree(ascii_dir, ignore_errors=True)
        if bus is not None:
            private_desktop.stop(bus)
        if sockdir is not None:
            private_desktop.release(sockdir)
        private_desktop.stop(server)
    assert "ALL-DONE" in output, f"probe did not finish in {mode}/{language}: {output[-1500:]}"
    return results


def check_results(mode, language, results):
    enters = [r for r in results if r["iter"] not in ("tab", "mouse")]
    tabs = [r for r in results if r["iter"] == "tab"]
    mice = [r for r in results if r["iter"] == "mouse"]
    assert len(enters) == ITERATIONS, (mode, language, results)
    assert len(tabs) == 1 and len(mice) == 1, (mode, language, results)
    for trial in results:
        assert trial.get("instances") == 1, f"{mode}/{language}: warning not a single instance: {trial}"
        assert trial.get("acti") == 1, f"{mode}/{language}: warning not a single instance at act time: {trial}"
    for trial in enters:
        assert trial["saw"] == 1 and trial["acted"] == 1, (mode, language, trial)
        assert trial["focus-cancel"] == 1, f"{mode}/{language}: initial focus not on cancel: {trial}"
        assert trial["focus-write"] == 0, f"{mode}/{language}: initial focus on write: {trial}"
        assert trial["cancel-default"] == 1, f"{mode}/{language}: cancel not default: {trial}"
        assert trial["write-default"] == 0, f"{mode}/{language}: write wrongly default: {trial}"
        assert trial["wrote"] == 0, f"{mode}/{language}: bare Enter wrote the file: {trial}"
        assert trial["dirty"] == 1 and trial["intact"] == 1, (mode, language, trial)
        assert trial["extra"] == 0, f"{mode}/{language}: save flow re-entered: {trial}"
    tab = tabs[0]
    assert tab["focus-cancel"] == 1, f"{mode}/{language}: tab trial initial focus wrong: {tab}"
    assert tab["tab-write"] == 1, f"{mode}/{language}: Tab did not reach the write button: {tab}"
    assert tab["armed"] == 1, f"{mode}/{language}: conscious navigation did not arm write: {tab}"
    assert tab["wrote"] == 1 and tab["exact"] == 1 and tab["clean"] == 1, (mode, language, tab)
    mouse = mice[0]
    assert mouse["wrote"] == 1 and mouse["exact"] == 1 and mouse["clean"] == 1, (mode, language, mouse)
    assert mouse["extra"] == 0, f"{mode}/{language}: save flow re-entered in mouse trial: {mouse}"


def exercise():
    subprocess.run([preview / "run.sh", "--build-only"], check=True)
    with tempfile.TemporaryDirectory(prefix="save-asis-focus-", dir=work, ignore_cleanup_errors=True) as temp:
        root = Path(temp)
        # One prepared harness environment before the first Xvfb exists:
        # scrubbed session pointers, private HOME/XDG/runtime, one real
        # private bus. The X server, the compositor-facing KDE theme and the
        # probes all descend from it — nothing inherits the user session.
        env, runtime, harness_bus = private_desktop.prepare(root)
        probe = compile_probe(root, env)
        try:
            only_mode = os.environ.get("NPP_FOCUS_ONLY_MODE")
            only_lang = os.environ.get("NPP_FOCUS_ONLY_LANG")
            for mode in ("kde", "qt"):
                if mode == "kde" and not kde_theme_available():
                    print("SKIP kde: KDEPlasmaPlatformTheme plugin is not installed", flush=True)
                    continue
                if only_mode and mode != only_mode:
                    continue
                for language in ("english", "russian"):
                    if only_lang and language != only_lang:
                        continue
                    results = run_mode(mode, language, probe, root, env)
                    check_results(mode, language, results)
                    print(f"PASS {mode}/{language}: single warning instance — {ITERATIONS} bare-Enter trials never wrote, "
                          "initial focus and default on cancel — deliberate Tab arms write and Enter writes the exact "
                          "bytes, as does an explicit mouse click",
                          flush=True)
        finally:
            private_desktop.stop(harness_bus)
            shutil.rmtree(runtime, ignore_errors=True)


if __name__ == "__main__":
    exercise()
