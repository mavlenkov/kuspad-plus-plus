"""Real Wayland verification of the Document Peeker: the same self-driving
LD_PRELOAD probe as the offscreen run, but the editor runs with
QT_QPA_PLATFORM=wayland against a private nested kwin_wayland compositor —
own socket in a private runtime, rendering into its own private outer Xvfb,
activation-free private bus. The probe synthesizes only in-process Qt events;
the compositor is what makes the ToolTip popup window real: non-activating
presentation, geometry clamping and focus behaviour are exercised by the
actual platform shell rather than the offscreen stub.

Stages are selected exactly like the shell driver: behavior, map, both,
views, lifecycle, geometry in both languages — the platform-sensitive set.
Every child is reaped by handle in finally, the private runtime is removed
by the private_desktop helper, and no residual process is tolerated.
"""

import os
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import private_desktop

preview = Path(__file__).resolve().parents[1]
work = preview / "work"

STAGES = ["behavior", "map", "both", "views", "lifecycle", "geometry", "immediate", "drag", "ctrltab", "mapreload", "writeprotect"]


def main():
    root = Path(tempfile.mkdtemp(prefix="peeker-wayland.", dir=work / "tmp" if (work / "tmp").is_dir() else None))
    procs = []
    runtime = None
    bus = None
    passes = []
    failures = []
    try:
        signal.pthread_sigmask(signal.SIG_UNBLOCK, {signal.SIGTERM, signal.SIGINT})
        env, runtime, bus = private_desktop.prepare(root)
        env.update(KWIN_COMPOSE="Q", QT_QUICK_BACKEND="software", LIBGL_ALWAYS_SOFTWARE="1",
                   GALLIUM_DRIVER="llvmpipe", XDG_SESSION_TYPE="wayland", GVFS_DISABLE_FUSE="1",
                   NO_AT_BRIDGE="1", XDG_CURRENT_DESKTOP="KDE")

        # Outer private Xvfb: the nested compositor's only output, nonzero.
        outer_display = None
        display = None
        with private_desktop.deferred_signals():
            for _attempt in range(4):
                candidate = str(private_desktop.free_display_base())
                proc = private_desktop.spawn(
                    ["Xvfb", ":" + candidate, "-displayfd", "1", "-screen", "0", "1400x900x24",
                     "-nolisten", "tcp", "-noreset"],
                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
                try:
                    ready = select.select([proc.stdout], [], [], 10)[0]
                    number = private_desktop.valid_display_number(proc.stdout.readline()) if ready else None
                    if number is None:
                        raise RuntimeError("no usable nonzero outer display on displayfd")
                    outer_display = ":" + number
                    if outer_display in (":0", ":0.0"):
                        raise RuntimeError("refusing zero X display target " + outer_display)
                    display = proc
                    break
                except BaseException:
                    private_desktop.stop(proc)
                    raise
            procs.append(display)

        socket_name = private_desktop.unique_socket_name("npp-peek-wl")
        kwin_env = dict(env, DISPLAY=outer_display, WAYLAND_DISPLAY=socket_name)
        with private_desktop.deferred_signals():
            with (root / "kwin.log").open("w+b") as kwinlog:
                kwin = private_desktop.spawn(
                    ["kwin_wayland", "--x11-display", outer_display, "--width", "1280", "--height", "800",
                     "--no-lockscreen", "--no-global-shortcuts", "--no-kactivities", "--socket", socket_name],
                    env=kwin_env, stdout=kwinlog, stderr=subprocess.STDOUT)
            procs.append(kwin)
        deadline = time.monotonic() + 15
        while not (runtime / socket_name).is_socket():
            if kwin.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError("private nested kwin_wayland did not create its socket")
            time.sleep(.04)

        # The probe shared object is the one the offscreen driver compiles:
        # rebuild it here with the identical command so this harness is
        # self-contained.
        probe_so = root / "test.so"
        flags = subprocess.run(["pkg-config", "--cflags", "--libs", "Qt6Test"],
                               capture_output=True, text=True, check=True,
                               env=dict(os.environ, PKG_CONFIG_PATH=os.environ.get("PKG_CONFIG_PATH", ""))).stdout.split()
        widgets_flags = (work / "qt-widgets.flags").read_text().split()
        repo = preview.parent
        subprocess.run(["c++", "-std=c++17", "-fPIC", "-shared", "-O1", "-DSCINTILLA_QT=1",
                        "-I" + str(repo / "scintilla/qt/ScintillaEditBase"), "-I" + str(repo / "scintilla/include"),
                        "-I" + str(repo / "scintilla/src"), "-I" + str(repo / "lexilla/include"),
                        "-I" + str(repo / "lexilla/lexlib"), "-I" + str(repo / "PowerEditor/src"),
                        "-I" + str(preview), "-I" + str(work),
                        str(preview / "tests/document-peeker.cpp"), *widgets_flags, *flags,
                        "-o", str(probe_so)], check=True)

        fixture = root / "fixture"
        fixture.mkdir()
        (fixture / "unicode.txt").write_bytes(b"\xff\xfe/\x04<\xd8\x0d\xdf\x0d\x00\x0a\x00")
        (fixture / "second.txt").write_bytes(b"second\n")
        (fixture / "wordtest.cpp").write_bytes(b"int alpha_beta(int x) { return x + 1; }\n")
        # The char-classes regression stages need a lexed C++ document among
        # the tabs — mirroring the shell driver fixture exactly.
        stage_files = {
            "mapreload": ["second.txt", "unicode.txt", "wordtest.cpp"],
            "writeprotect": ["second.txt", "wordtest.cpp"],
        }

        for language in ("english", "russian"):
            for stage in STAGES:
                profile = root / ("profile-%s-%s" % (language, stage))
                (profile / "kuspad-plus-plus").mkdir(parents=True)
                client_env = dict(env)
                client_env.update(
                    WAYLAND_DISPLAY=socket_name,
                    DISPLAY=outer_display,
                    QT_QPA_PLATFORM="wayland",
                    QT_QPA_PLATFORMTHEME="generic",
                    XDG_CONFIG_HOME=str(profile),
                    XDG_DATA_HOME=str(profile / "data"),
                    TMPDIR=str(root),
                    LD_PRELOAD=str(probe_so),
                    PREVIEW_PEEKER_STAGE=stage,
                    NPP_UI_LANGUAGE=language,
                    HOME=str(profile),
                )
                with (root / ("client-%s-%s.log" % (language, stage))).open("w+b") as clientlog:
                    files = stage_files.get(stage, ["second.txt", "unicode.txt"])
                    client = private_desktop.spawn(
                        [str(work / "kuspad-plus-plus"), "-multiInst", "-nosession",
                         *[str(fixture / name) for name in files]],
                        env=client_env, cwd=fixture, stdout=clientlog, stderr=subprocess.STDOUT)
                    procs.append(client)
                    try:
                        rc = client.wait(timeout=60)
                    except subprocess.TimeoutExpired:
                        private_desktop.stop(client)
                        rc = "timeout"
                    procs.remove(client)
                log_text = (root / ("client-%s-%s.log" % (language, stage))).read_text(errors="replace")
                if rc == 0 and "PASS" in log_text:
                    passes.append("%s %s" % (language, stage))
                    for line in log_text.splitlines():
                        if line.startswith("PASS"):
                            print(line)
                else:
                    failures.append("%s %s rc=%s" % (language, stage, rc))
                    print("FAIL %s %s rc=%s — %s" % (language, stage, rc, log_text[-300:]), file=sys.stderr)

        if failures:
            print("WAYLAND PEEKER FAILURES: " + ", ".join(failures), file=sys.stderr)
            return 1
        print("WAYLAND PEEKER PASS %d/%d stages" % (len(passes), len(STAGES) * 2))
        return 0
    finally:
        private_desktop.stop_all(procs)
        if bus is not None:
            private_desktop.stop(bus)
        private_desktop.release(runtime)
        shutil.rmtree(root, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
