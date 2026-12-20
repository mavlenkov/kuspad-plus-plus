#!/usr/bin/env python3
"""Real-compositor verification of the Style Configurator transparency
(stage 81) on private KWin instances — X11 (Xvfb + kwin_x11) and nested
Wayland (kwin_wayland rendering into its own outer Xvfb, exactly like the
document-peeker harness). The editor runs the self-driving
transparency-desktop probe stage; the harness — a process the editor knows
nothing about — captures the real composited pixels of the X server root
window at each synchronised phase and compares them offline:

  * transparent vs opaque must differ over a large region — the compositor
    really blended the dialog with what is behind it (on Wayland a bare
    setWindowOpacity would leave the two captures pixel-identical, which is
    exactly the trap this test exists to catch);
  * transparent vs transparent-again must be nearly identical — the effect
    is controlled and reproducible, not capture noise or flicker;
  * the fade level follows the slider byte at 20, 100 AND 200 with both
    percentile tails narrow — the acceptance failure (the style list
    viewport escaping the fade) was a LOW-tail phenomenon invisible to
    p95-only checks, and the viewport region is measured separately from
    probe-reported live geometry.

Everything private: own Xvfb, own socket, activation-free private bus, own
profiles. Every child is reaped by handle in finally.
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

sys.path.insert(0, str(Path(__file__).resolve().parent))
import private_desktop

preview = Path(__file__).resolve().parent.parent
work = preview / "work"

failures = []


def check(label, ok, detail=""):
    print(("PASS" if ok else "FAIL"), label, detail, flush=True)
    if not ok:
        failures.append(label)


def compile_tools(root):
    probe_so = root / "test.so"
    repo = preview.parent
    widgets_flags = (work / "qt-widgets.flags").read_text().split()
    pkg = subprocess.run(["pkg-config", "--cflags", "--libs", "Qt6Test"],
                         capture_output=True, text=True, check=True,
                         env=dict(os.environ, PKG_CONFIG_PATH=os.environ.get("PKG_CONFIG_PATH", ""))).stdout.split()
    subprocess.run(["c++", "-std=c++17", "-fPIC", "-shared", "-O1", "-DSCINTILLA_QT=1",
                    "-I" + str(repo / "scintilla/qt/ScintillaEditBase"), "-I" + str(repo / "scintilla/include"),
                    "-I" + str(repo / "scintilla/src"), "-I" + str(repo / "lexilla/include"),
                    "-I" + str(repo / "lexilla/lexlib"), "-I" + str(repo / "PowerEditor/src"),
                    "-I" + str(preview), "-I" + str(work),
                    str(preview / "tests/style-configurator.cpp"), *widgets_flags, *pkg,
                    "-o", str(probe_so)], check=True)
    grabber = root / "x11-screen-grab"
    subprocess.run(["c++", "-std=c++17", "-O1", "-fPIC",
                    str(preview / "tests/x11-screen-grab.cpp"), *widgets_flags,
                    "-o", str(grabber)], check=True)
    return probe_so, grabber


def start_xvfb(env, procs, root, tag):
    """Real retry on transient startup failure: every failed candidate is
    reaped by its own handle before the next attempt, the isolation violation
    of a zero display is never retried (it is a refusal, not a transient
    error), and the final failure carries the actual cause instead of hiding
    it behind the attempt loop."""
    last_error = None
    for attempt in range(4):
        candidate = str(private_desktop.free_display_base())
        with (root / ("xvfb-%s-%d.log" % (tag, attempt))).open("w+b") as log:
            proc = private_desktop.spawn(
                ["Xvfb", ":" + candidate, "-displayfd", "1", "-screen", "0", "1280x800x24",
                 "-nolisten", "tcp", "-noreset"],
                stdout=subprocess.PIPE, stderr=log, env=env)
        try:
            ready = select.select([proc.stdout], [], [], 10)[0]
            number = private_desktop.valid_display_number(proc.stdout.readline()) if ready else None
            if number is None:
                raise RuntimeError("no usable nonzero display on displayfd")
            display = ":" + number
            if display in (":0", ":0.0"):
                private_desktop.stop(proc)
                raise RuntimeError("refusing zero X display target " + display)
            procs.append(proc)
            return display
        except RuntimeError as exc:
            private_desktop.stop(proc)
            if "refusing zero" in str(exc):
                raise
            last_error = exc
            continue
    raise RuntimeError("private Xvfb failed on every attempt, last: %s" % last_error)


def grab(env, grabber, display, out):
    subprocess.run([str(grabber), str(out)], check=True, timeout=20,
                   env=dict(env, DISPLAY=display, QT_QPA_PLATFORM="xcb"),
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def image_diff(path_a, path_b):
    from PIL import Image, ImageChops
    ia = Image.open(path_a).convert("RGB")
    ib = Image.open(path_b).convert("RGB")
    if ia.size != ib.size:
        return 1.0
    diff = ImageChops.difference(ia, ib)
    histogram = diff.convert("L").point(lambda v: 255 if v > 12 else 0).histogram()
    total = ia.size[0] * ia.size[1]
    return histogram[255] / total if total else 1.0


def run_client(env, procs, root, tag, probe_so, sync):
    profile = root / ("profile-%s" % tag)
    (profile / "kuspad-plus-plus").mkdir(parents=True)
    fixture = root / ("fixture-%s" % tag)
    fixture.mkdir()
    (fixture / "sample.cpp").write_text("int answer = 42;\n")
    client_env = dict(env)
    client_env.update(
        XDG_CONFIG_HOME=str(profile),
        XDG_DATA_HOME=str(profile / "data"),
        TMPDIR=str(root),
        LD_PRELOAD=str(probe_so),
        PREVIEW_STYLE_STAGE="transparency-desktop",
        NPP_TRANS_SYNC=str(sync),
        NPP_UI_LANGUAGE="english",
        QT_QPA_PLATFORMTHEME="generic",
        HOME=str(profile),
    )
    log = (root / ("client-%s.log" % tag)).open("w+b")
    binary = os.environ.get("NPP_TRANS_BINARY") or str(work / "kuspad-plus-plus")
    client = private_desktop.spawn(
        [binary, "-nosession", str(fixture / "sample.cpp")],
        env=client_env, cwd=fixture, stdout=log, stderr=subprocess.STDOUT)
    procs.append(client)
    return client, log


def drive_and_capture(env, grabber, display, sync, root, tag, client, log):
    """Synchronised phase dance with the probe: wait for each ready file,
    let the compositor settle, capture real pixels, ack."""
    captures = {}
    deadline = time.monotonic() + 90
    for phase, ready, ack in (("transparent", "transparent-ready", "captured-transparent"),
                              ("weak", "weak-ready", "captured-weak"),
                              ("opaque", "opaque-ready", "captured-opaque"),
                              ("again", "again-ready", "captured-again"),
                              ("strong", "strong-ready", "captured-strong")):
        while not (sync / ready).exists():
            if client.poll() is not None or time.monotonic() > deadline:
                raise RuntimeError("client never reached phase %s (%s)" % (phase, tag))
            time.sleep(0.05)
        time.sleep(1.6)  # compositor settle: the alpha must be presented, not just submitted
        out = root / ("%s-%s.png" % (tag, phase))
        grab(env, grabber, display, out)
        captures[phase] = out
        (sync / ack).write_text("1")
    return captures


def scenario(root, tag, probe_so, grabber):
    print("== transparency compositor scenario: %s ==" % tag, flush=True)
    procs = []
    bus = None
    runtime = None
    try:
        env, runtime, bus = private_desktop.prepare(root / ("env-%s" % tag))
        env.update(QT_QUICK_BACKEND="software", LIBGL_ALWAYS_SOFTWARE="1",
                   GALLIUM_DRIVER="llvmpipe", GVFS_DISABLE_FUSE="1", NO_AT_BRIDGE="1",
                   XDG_CURRENT_DESKTOP="KDE")
        display = start_xvfb(env, procs, root, tag)
        env["DISPLAY"] = display

        if tag == "x11":
            kwin_log = (root / "kwin-x11.log").open("w+b")
            kwin = private_desktop.spawn(["kwin_x11", "--no-kactivities"], env=env,
                                         stdout=kwin_log, stderr=subprocess.STDOUT)
            procs.append(kwin)
            time.sleep(6)
            if kwin.poll() is not None:
                raise RuntimeError("kwin_x11 died at startup")
            client_env = dict(env, QT_QPA_PLATFORM="xcb")
        else:
            socket_name = private_desktop.unique_socket_name("npp-trans-wl")
            # Qpainter compositing of the nested instance — the wayland harness
            # recipe; kwin_x11 must NOT see this variable (it hard-fails on it).
            kwin_env = dict(env, DISPLAY=display, WAYLAND_DISPLAY=socket_name, KWIN_COMPOSE="Q")
            kwin_log = (root / "kwin-wayland.log").open("w+b")
            kwin = private_desktop.spawn(
                ["kwin_wayland", "--x11-display", display, "--width", "1280", "--height", "800",
                 "--no-lockscreen", "--no-global-shortcuts", "--no-kactivities", "--socket", socket_name],
                env=kwin_env, stdout=kwin_log, stderr=subprocess.STDOUT)
            procs.append(kwin)
            deadline = time.monotonic() + 15
            while not (runtime / socket_name).is_socket():
                if kwin.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("nested kwin_wayland did not create its socket")
                time.sleep(0.04)
            client_env = dict(env, QT_QPA_PLATFORM="wayland", WAYLAND_DISPLAY=socket_name,
                              XDG_SESSION_TYPE="wayland")

        sync = root / ("sync-%s" % tag)
        sync.mkdir()
        client, log = run_client(client_env, procs, root, tag, probe_so, sync)
        try:
            captures = drive_and_capture(env, grabber, display, sync, root, tag, client, log)
            rc = client.wait(timeout=30)
        except subprocess.TimeoutExpired:
            private_desktop.stop(client)
            rc = "timeout"
        procs.remove(client)
        log.close()
        log_text = (root / ("client-%s.log" % tag)).read_text(errors="replace")
        check("%s client probe completed" % tag, rc == 0 and "PASS transparency desktop sync sequence" in log_text,
              "rc=%s tail=%s" % (rc, log_text[-160:].replace("\n", " | ")))
        if rc != 0:
            return

        change = image_diff(captures["transparent"], captures["opaque"])
        noise = image_diff(captures["transparent"], captures["again"])

        def percentiles(ratios):
            ratios.sort()
            if not ratios:
                return 0.0, 0.0, 0.0
            n = len(ratios)
            return ratios[int(n * 0.05)], ratios[n // 2], ratios[int(n * 0.95)]

        def surface_transmittance(strong_path, base_path, clip=None):
            """Per-pixel transmittance of the bright dialog surfaces toward
            the black backing: ratio 1 - lum(strong)/lum(base) over the
            pixels that are bright surfaces in the opaque capture, inside the
            inner 60% of the state-diff bounding box (the dialog body, never
            the frame). No pixel is ever discarded for being UNCHANGED —
            a region that escapes the fade entirely (the acceptance failure:
            the style list viewport stayed fully opaque) contributes ratios
            near zero, and they must surface in the low percentile. Returns
            (p05, median, p95)."""
            from PIL import Image, ImageChops
            it = Image.open(strong_path).convert("L")
            io = Image.open(base_path).convert("L")
            if clip is not None:
                x0, y0, x1, y1 = clip
            else:
                diff = ImageChops.difference(
                    Image.open(strong_path).convert("RGB"),
                    Image.open(base_path).convert("RGB")).convert("L").point(lambda v: 255 if v > 12 else 0)
                bbox = diff.getbbox()
                if not bbox:
                    return 0.0, 0.0, 0.0
                x0, y0, x1, y1 = bbox
                mx, my = int((x1 - x0) * 0.2), int((y1 - y0) * 0.2)
                x0, y0, x1, y1 = x0 + mx, y0 + my, x1 - mx, y1 - my
            pt, po = it.load(), io.load()
            ratios = []
            for y in range(y0, y1, 2):
                for x in range(x0, x1, 2):
                    base = po[x, y]
                    if base > 200:  # bright surfaces only — text/lines excluded
                        trans = pt[x, y]
                        ratios.append(1.0 - trans / max(base, 1))
            return percentiles(ratios)

        def trans_summary(vals):
            return "p05 %.2f p50 %.2f p95 %.2f" % vals

        p05, med, p95 = surface_transmittance(captures["transparent"], captures["opaque"])
        # At slider 100 the alpha byte is 100/255: the surface transmittance
        # toward the black backing must center on 1 - 100/255 = 0.61 — and be
        # UNIFORM IN BOTH TAILS: the acceptance failure was invisible in
        # p95-p50 because the escaped viewport sat in the LOW tail — p05 is
        # checked exactly as strictly as p95 now.
        expected_100 = 1.0 - 100.0 / 255.0
        check("%s fade level correct: surface transmittance median %.2f at slider 100 (expected %.2f)"
              % (tag, med, expected_100), abs(med - expected_100) < 0.12,
              trans_summary((p05, med, p95)))
        check("%s fade uniform in both tails: spread p95-p05 %.2f narrow" % (tag, p95 - p05),
              (p95 - p05) < 0.22 and abs(p05 - expected_100) < 0.2 and abs(p95 - expected_100) < 0.2,
              trans_summary((p05, med, p95)))
        w05, wmed, w95 = surface_transmittance(captures["weak"], captures["opaque"])
        expected_20 = 1.0 - 20.0 / 255.0
        check("%s fade level correct at slider 20: transmittance median %.2f (expected %.2f), uniform in both tails"
              % (tag, wmed, expected_20),
              abs(wmed - expected_20) < 0.12 and (w95 - w05) < 0.22 and abs(w05 - expected_20) < 0.2
              and abs(w95 - expected_20) < 0.2 and wmed > med + 0.15,
              trans_summary((w05, wmed, w95)))
        s05, smed, s95 = surface_transmittance(captures["strong"], captures["opaque"])
        expected_200 = 1.0 - 200.0 / 255.0
        check("%s fade level correct at slider 200: transmittance median %.2f (expected %.2f), uniform in both tails"
              % (tag, smed, expected_200),
              abs(smed - expected_200) < 0.12 and (s95 - s05) < 0.22 and abs(s05 - expected_200) < 0.2
              and abs(s95 - expected_200) < 0.2 and smed < med - 0.15,
              trans_summary((s05, smed, s95)))

        # Dedicated measurement of the style list viewport. The exact
        # defect of the acceptance: this region stayed opaque while the
        # rest of the dialog faded. The anchor is platform-specific:
        #  * xcb — the probe's real GLOBAL viewport coordinates, because
        #    an X11 client knows its position and the capture is the very
        #    X server it lives on. The diff-bbox anchor is WRONG here:
        #    the whole window including frame and titlebar fades under
        #    _NET_WM_WINDOW_OPACITY, so the bbox is wider than the client
        #    area by exactly the decoration — a systematic offset.
        #  * wayland — global coordinates are meaningless to the client
        #    (measured: mapToGlobal returned garbage and the rect landed
        #    on the server-side titlebar), so the probe reports the rect
        #    RELATIVE to the dialog client origin and the client area is
        #    located in the capture by the state-diff bbox, which there
        #    is exactly the client area: the server-side decoration never
        #    changes on wayland.
        listrect_file = sync / "listrect"
        check("%s style list geometry reported" % tag, listrect_file.exists(), "")
        if listrect_file.exists():
            from PIL import Image, ImageChops
            if tag == "x11":
                global_file = sync / "listrect-global"
                check("x11 style list global geometry reported", global_file.exists(), "")
                if not global_file.exists():
                    return
                gx, gy, lw, lh = (int(v) for v in global_file.read_text().split())
                lx, ly = gx, gy
            else:
                rx, ry, lw, lh = (int(v) for v in listrect_file.read_text().split())
                dbbox = ImageChops.difference(
                    Image.open(captures["transparent"]).convert("RGB"),
                    Image.open(captures["opaque"]).convert("RGB")).convert("L").point(lambda v: 255 if v > 12 else 0).getbbox()
                check("%s dialog client area located in capture" % tag, dbbox is not None, "")
                if dbbox is None:
                    return
                lx, ly = dbbox[0] + rx, dbbox[1] + ry
            # inner 60% of the viewport: no frame edge, pure list surface
            mx, my = int(lw * 0.2), int(lh * 0.2)
            clip = (lx + mx, ly + my, lx + lw - mx, ly + lh - my)
            base_img = Image.open(captures["opaque"]).convert("L")
            cw, ch = base_img.size
            check("%s style list rect inside the capture bounds" % tag,
                  0 <= clip[0] < clip[2] <= cw and 0 <= clip[1] < clip[3] <= ch,
                  "clip %s capture %dx%d" % (clip, cw, ch))
            bp = base_img.load()
            bright = [bp[x, y] for y in range(clip[1], clip[3], 2) for x in range(clip[0], clip[2], 2)]
            check("%s style list region actually bright in opaque capture (sanity of the rect)"
                  % tag, sum(1 for v in bright if v > 200) > len(bright) * 0.3,
                  "rect %dx%d at %d,%d bright share %.2f" % (lw, lh, lx, ly, sum(1 for v in bright if v > 200) / max(len(bright), 1)))
            for phase_name, expected, label in (("transparent", expected_100, "100"),
                                                ("weak", expected_20, "20"),
                                                ("strong", expected_200, "200")):
                l05, lmed, l95 = surface_transmittance(captures[phase_name], captures["opaque"], clip)
                # BOTH tails of the viewport distribution, at every level,
                # and the spread between them — an escaped subregion sits
                # in the low tail exactly like the acceptance defect did,
                # and no pixel is ever discarded for being unchanged.
                check("%s style list viewport fades like the rest at slider %s: median %.2f (expected %.2f), both tails and spread"
                      % (tag, label, lmed, expected),
                      abs(lmed - expected) < 0.12 and abs(l05 - expected) < 0.2
                      and abs(l95 - expected) < 0.2 and (l95 - l05) < 0.22,
                      trans_summary((l05, lmed, l95)))
        # Directional proof, not just a difference: the probe painted the
        # editor behind the dialog near-black, so real compositing must pull
        # the dialog region's luminance DOWN in the transparent capture. A
        # no-op Wayland setWindowOpacity would leave both means identical.
        def luminance(path):
            from PIL import Image
            im = Image.open(path).convert("L")
            return sum(im.histogram()[i] * i for i in range(256)) / (im.size[0] * im.size[1])
        lum_transparent = luminance(captures["transparent"])
        lum_opaque = luminance(captures["opaque"])
        check("%s transparency really composited: transparent capture differs from opaque over %.1f%% of pixels"
              % (tag, change * 100), change > 0.10,
              "diff %.3f captures %s" % (change, str(root)))
        check("%s blending direction correct: transparency darkens the dialog toward the black behind (%.1f < %.1f)"
              % (tag, lum_transparent, lum_opaque), lum_transparent < lum_opaque - 2.0,
              "luminance transparent %.1f opaque %.1f" % (lum_transparent, lum_opaque))
        check("%s effect controlled and reversible: repeated transparent capture matches within %.1f%% noise"
              % (tag, noise * 100), noise < 0.03,
              "noise %.3f (states reproducible, difference above is blending)" % noise)
    finally:
        for proc in reversed(procs):
            private_desktop.stop(proc)
        if bus is not None:
            private_desktop.stop(bus)
        private_desktop.release(runtime)


def main():
    signal.pthread_sigmask(signal.SIG_UNBLOCK, {signal.SIGTERM, signal.SIGINT})
    root = Path(tempfile.mkdtemp(prefix="style-transparency.", dir=work / "tmp" if (work / "tmp").is_dir() else None))
    keep = os.environ.get("NPP_TRANS_KEEP")
    try:
        probe_so, grabber = compile_tools(root)
        for tag in ("x11", "wayland"):
            scenario(root, tag, probe_so, grabber)
        if failures:
            print("TRANSPARENCY COMPOSITOR FAILURES: " + ", ".join(failures), file=sys.stderr)
            return 1
        print("TRANSPARENCY COMPOSITOR PASS both platforms", flush=True)
        return 0
    finally:
        if keep:
            print("kept evidence at", root, flush=True)
        else:
            shutil.rmtree(root, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
