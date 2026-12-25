"""Window-to-window tab transfer over REAL X11 drag-and-drop: two independent
live editor processes on a private Xvfb, the drag gesture performed by xdotool
XTest input at the server — nothing is injected into either client. The drop
must land in the receiving window itself; spawning a third process is failure.
"""

import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import private_desktop

preview = Path(__file__).resolve().parents[1]
work = preview / "work"


def parse_report(path):
    if not path.exists():
        return {}
    result = {"tabs": []}
    try:
        for line in path.read_text().splitlines():
            if line.startswith("tab="):
                result["tabs"].append(line[4:])
            elif "=" in line:
                key, _, value = line.partition("=")
                result[key] = value
    except OSError:
        pass
    return result


def wait_report(path, predicate, what, timeout=15):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        report = parse_report(path)
        if report and predicate(report):
            return report
        time.sleep(0.15)
    raise AssertionError("timed out waiting for " + what + ": " + repr(parse_report(path)))


def xdotool(display, *args):
    subprocess.run(["xdotool", *args], env=dict(os.environ, DISPLAY=display), check=True)


def drag(display, x1, y1, x2, y2, steps=14, ctrl=False, esc=False, esc_quick=False):
    xdotool(display, "mousemove", str(x1), str(y1))
    time.sleep(0.15)
    xdotool(display, "mousedown", "1")
    time.sleep(0.15)
    for step in range(1, steps + 1):
        x = round(x1 + (x2 - x1) * step / steps)
        y = round(y1 + (y2 - y1) * step / steps)
        xdotool(display, "mousemove", str(x), str(y))
        time.sleep(0.06)
        # The cancellation key must land inside the real drag: the handoff to
        # QDrag only happens once the cursor crosses the source window frame,
        # which this gesture geometry reaches well past the midpoint. Firing
        # earlier would test nothing — there is no transfer to cancel yet.
        if esc and step == steps - 3:
            xdotool(display, "key", "Escape")
            time.sleep(0.1)
    if esc_quick:
        # The hostile race: cancel at the very end of the gesture and let the
        # finger off the button almost immediately — the physical release
        # lands inside the source's post-drag settle window, exactly the case
        # that must never be misread as a free-space drop.
        xdotool(display, "key", "Escape")
        time.sleep(0.03)
        xdotool(display, "mouseup", "1")
        time.sleep(0.4)
        return
    if ctrl:
        xdotool(display, "keydown", "ctrl")
        time.sleep(0.1)
    time.sleep(0.2)
    xdotool(display, "mouseup", "1")
    if ctrl:
        xdotool(display, "keyup", "ctrl")
    time.sleep(0.4)


def drag_path(display, points, steps_per_leg=8):
    """Drag through a list of absolute waypoints — the out-and-back gesture
    needs a genuine frame crossing followed by a return inside, which a
    straight line cannot express."""
    x1, y1 = points[0]
    xdotool(display, "mousemove", str(x1), str(y1))
    time.sleep(0.15)
    xdotool(display, "mousedown", "1")
    time.sleep(0.15)
    for a, b in zip(points, points[1:]):
        for step in range(1, steps_per_leg + 1):
            x = round(a[0] + (b[0] - a[0]) * step / steps_per_leg)
            y = round(a[1] + (b[1] - a[1]) * step / steps_per_leg)
            xdotool(display, "mousemove", str(x), str(y))
            time.sleep(0.06)
    time.sleep(0.2)
    xdotool(display, "mouseup", "1")
    time.sleep(0.4)


def main():
    root = Path(tempfile.mkdtemp(prefix="tab-transfer-x11-", dir=work))
    env, runtime, bus = private_desktop.prepare(root)
    procs = []
    failure = None
    try:
        # Private nonzero Xvfb display, owned by this test alone.
        display = None
        import select
        for _attempt in range(4):
            candidate = str(private_desktop.free_display_base())
            xvfb = private_desktop.spawn(
                ["Xvfb", ":" + candidate, "-displayfd", "1", "-screen", "0", "1500x1000x24",
                 "-nolisten", "tcp", "-noreset"],
                stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
            try:
                ready = select.select([xvfb.stdout], [], [], 10)[0]
                number = private_desktop.valid_display_number(xvfb.stdout.readline()) if ready else None
                if number is None:
                    raise RuntimeError("no usable nonzero display")
                display = ":" + number
                if display in (":0", ":0.0"):
                    raise RuntimeError("refusing display zero")
                procs.append(xvfb)
                break
            except Exception:
                xvfb.kill()
                xvfb.wait()
        if display is None:
            raise RuntimeError("private Xvfb did not start")

        # Probe library: the real Qt flags of the bridge build.
        compile_env = dict(os.environ)
        for var in ("PKG_CONFIG_PATH", "NPP_QT_CORE5COMPAT_INCLUDE"):
            if os.environ.get(var):
                compile_env[var] = os.environ[var]
        cxx = shutil.which("g++") or shutil.which("c++")
        flags = (work / "qt-widgets.flags").read_text().split()
        probe = root / "tab-transfer-probe.so"
        subprocess.run([cxx, "-std=c++20", "-O1", "-fPIC", "-shared", "-DSCINTILLA_QT=1", "-o", str(probe),
                        str(preview / "tests" / "tab-transfer.cpp"), *flags,
                        "-I" + str(preview.parent / "scintilla" / "include"),
                        "-I" + str(preview.parent / "scintilla" / "src"),
                        "-I" + str(preview.parent / "scintilla" / "qt" / "ScintillaEditBase"),
                        "-I/usr/include/qt6/QtTest", "-lQt6Test"], check=True, env=compile_env,
                       cwd=root, stdout=subprocess.DEVNULL)

        binary = work / "kuspad-plus-plus"
        victim = root / "victim.txt"
        victim.write_bytes(b"line one\nline two\nline three\n")
        keep = root / "keep.txt"
        keep.write_bytes(b"keep\n")

        ui_language = os.environ.get("TT_LANG", "english")

        def launch(tag, args, extra=None, dirty=False):
            profile = root / ("profile-" + tag)
            profile.mkdir(exist_ok=True)
            report = root / ("report-" + tag + ".txt")
            client = dict(env, DISPLAY=display,
                          XDG_CONFIG_HOME=str(profile / ".config"), XDG_DATA_HOME=str(profile / ".local/share"),
                          HOME=str(profile), QT_QPA_PLATFORMTHEME="generic", QT_QPA_PLATFORM="xcb",
                          NPP_UI_LANGUAGE=ui_language,
                          LD_PRELOAD=str(probe), NPP_TT_REPORT=str(report), NPP_TT_TRACE="1")
            if dirty:
                client["NPP_TT_DIRTY"] = "1"
            if extra:
                client.update(extra)
            log = (root / (tag + ".log")).open("w+b")
            proc = private_desktop.spawn([str(binary), "-multiInst", "-nosession", *args],
                                         env=client, cwd=profile, stdout=log, stderr=subprocess.STDOUT)
            procs.append(proc)
            return proc, report

        def frame(report):
            x, y, w, h = (int(v) for v in report["frame"].split(","))
            return x, y, w, h

        def tab_center(report):
            fx, fy, fw, fh = frame(report)
            ix, iy = (int(v) for v in report.get("inner", "0,0").split(","))
            tx, ty, tw, th = (int(v) for v in report["tabrect"].split(","))
            return fx + ix + tx + tw // 2, fy + iy + ty + th // 2

        def window_center(report):
            fx, fy, fw, fh = frame(report)
            return fx + fw // 2, fy + fh // 2

        def no_third_process(baseline):
            # procs also carries the Xvfb server — editors are everything else.
            live = sum(1 for p in procs if p is not xvfb and p.poll() is None)
            if live != baseline:
                raise AssertionError("a third process appeared or a participant died: "
                                     + repr([p.poll() for p in procs]))

        # ---- scenario 1: move onto the receiving window ----
        src, src_report = launch("src1", ["-x100", "-y100", str(victim)], extra={"NPP_TT_CARETSEEK": "1"})
        dst, dst_report = launch("dst1", ["-x850", "-y450", str(keep)])
        rs = wait_report(src_report, lambda r: "victim.txt" in r["tabs"] and "tabrect" in r, "source victim tab")
        rd = wait_report(dst_report, lambda r: "keep.txt" in r["tabs"] and "frame" in r, "receiver keep tab")
        x1, y1 = tab_center(rs)
        x2, y2 = window_center(rd)
        drag(display, x1, y1, x2, y2)
        wait_report(dst_report, lambda r: "victim.txt" in r["tabs"] and r.get("active") == "victim.txt",
                    "receiver shows victim active after real drop")
        # The caret handoff travels with the document: line one ends at byte 9,
        # so SCI_GOTOLINE 1 in the source must surface as caret 9 here.
        wait_report(dst_report, lambda r: r.get("caret") == "9", "receiver caret rides the transfer")
        assert victim.read_bytes() == b"line one\nline two\nline three\n", "disk bytes intact"
        # Victim was the source's only document: the confirmed move retires
        # the empty window exactly like upstream — the process itself exits.
        # (The probe report file outlives the writer, so process death — not
        # the file — is the evidence here.)
        end = time.monotonic() + 12
        while time.monotonic() < end and src.poll() is None:
            time.sleep(0.2)
        if src.poll() is None:
            raise AssertionError("last-document move must close the source window and exit its process")
        live = sum(1 for p in procs if p is not src and p.poll() is None)
        if live != 2:  # the Xvfb and the receiver — nothing else may exist
            raise AssertionError("a third editor process appeared during the window-to-window move")
        print("PASS x11 move: real drop into the receiving window transfers the tab, source exits, no third process", flush=True)
        private_desktop.stop(src)
        private_desktop.stop(dst)
        procs.remove(src)
        procs.remove(dst)

        # ---- scenario 2: Ctrl means copy — the source keeps its tab ----
        src, src_report = launch("src2", ["-x100", "-y100", str(victim)])
        dst, dst_report = launch("dst2", ["-x850", "-y450", str(keep)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source2 tab")
        rd = wait_report(dst_report, lambda r: "frame" in r, "receiver2 frame")
        drag(display, *tab_center(rs), *window_center(rd), ctrl=True)
        wait_report(dst_report, lambda r: "victim.txt" in r["tabs"], "copy appears in receiver")
        time.sleep(1.2)
        rcopy = parse_report(src_report)
        if "victim.txt" not in rcopy["tabs"]:
            raise AssertionError("Ctrl copy must keep the source tab: " + repr(rcopy))
        no_third_process(2)
        print("PASS x11 ctrl copy: receiver gains the document, source keeps it", flush=True)
        private_desktop.stop(src)
        private_desktop.stop(dst)
        procs.remove(src)
        procs.remove(dst)

        # ---- scenario 2b: receiver already shows the SAME clean file — accept by activation ----
        src, src_report = launch("src2b", ["-x100", "-y100", str(victim)])
        dst, dst_report = launch("dst2b", ["-x850", "-y450", str(victim), str(keep)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source2b tab")
        rd = wait_report(dst_report, lambda r: "victim.txt" in r["tabs"] and "frame" in r, "receiver2b clean victim")
        drag(display, *tab_center(rs), *window_center(rd))
        time.sleep(1.2)
        # The transfer is absorbed by activation: still exactly one victim tab
        # in the receiver, and the source retires its own copy.
        after_dst = parse_report(dst_report)
        if after_dst["tabs"].count("victim.txt") != 1:
            raise AssertionError("clean duplicate must be absorbed, not duplicated: " + repr(after_dst))
        end = time.monotonic() + 12
        while time.monotonic() < end and src.poll() is None:
            time.sleep(0.2)
        if src.poll() is None:
            raise AssertionError("absorbed last-document move must exit the source process")
        print("PASS x11 clean duplicate: receiver activates its own copy, source retires", flush=True)
        private_desktop.stop(dst)
        procs.remove(dst)

        # ---- scenario 3: receiver already has the SAME file dirty — refusal ----
        src, src_report = launch("src3", ["-x100", "-y100", str(victim)])
        dst, dst_report = launch("dst3", ["-x850", "-y450", str(victim)], dirty=True)
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source3 tab")
        rd = wait_report(dst_report, lambda r: r.get("dirtyactive") == "1", "receiver3 dirty victim")
        baseline_tabs = list(parse_report(dst_report)["tabs"])
        drag(display, *tab_center(rs), *window_center(rd))
        time.sleep(2.5)
        after_dst = parse_report(dst_report)
        after_src = parse_report(src_report)
        if after_dst["tabs"] != baseline_tabs or len(after_dst["tabs"]) != 1:
            raise AssertionError("conflicted receiver must not gain or replace anything: " + repr(after_dst))
        if "victim.txt" not in after_src["tabs"]:
            raise AssertionError("refused transfer must leave the source tab in place: " + repr(after_src))
        if after_dst.get("dirtyactive") != "1":
            raise AssertionError("the dirty receiver document must survive untouched")
        print("PASS x11 conflict: dirty duplicate in receiver refuses without replacement, source keeps tab", flush=True)
        private_desktop.stop(src)
        private_desktop.stop(dst)
        procs.remove(src)
        procs.remove(dst)

        # ---- scenario 3b: both copies clean but disk already moved on ----
        # The absorb path must re-read the live disk revision: both windows
        # hold the same old stamp, yet the file underneath is already
        # different — the transfer premise is void and everything stays put.
        victim.write_bytes(b"line one\nline two\nline three\n")
        src, src_report = launch("src3s", ["-x100", "-y100", str(victim)])
        dst, dst_report = launch("dst3s", ["-x850", "-y450", str(victim)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source3s tab")
        rd = wait_report(dst_report, lambda r: "frame" in r, "receiver3s frame")
        baseline_dst = list(parse_report(dst_report)["tabs"])
        victim.write_bytes(b"completely different revision on disk\n")
        drag(display, *tab_center(rs), *window_center(rd))
        time.sleep(2.5)
        after_src = parse_report(src_report)
        after_dst = parse_report(dst_report)
        if "victim.txt" not in after_src["tabs"]:
            raise AssertionError("stale-disk transfer must leave the source tab in place: " + repr(after_src))
        if src.poll() is not None:
            raise AssertionError("stale-disk transfer must not close the source")
        if list(after_dst["tabs"]) != baseline_dst:
            raise AssertionError("stale-disk transfer must not alter the receiver: " + repr(after_dst))
        print("PASS x11 stale disk: disk moved under both copies, transfer refused, both sides preserved", flush=True)
        private_desktop.stop(src)
        private_desktop.stop(dst)
        procs.remove(src)
        procs.remove(dst)
        victim.write_bytes(b"line one\nline two\nline three\n")

        # ---- scenario 4: Escape cancels — nothing moves anywhere ----
        src, src_report = launch("src4", ["-x100", "-y100", str(victim)])
        dst, dst_report = launch("dst4", ["-x850", "-y450", str(keep)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source4 tab")
        rd = wait_report(dst_report, lambda r: "frame" in r, "receiver4 frame")
        # No window manager exists on this server, so nothing focuses the
        # source on click the way a real desktop would — keyboard input must
        # be aimed explicitly for the Escape cancellation to reach the drag.
        wid = subprocess.run(["xdotool", "search", "--name", "victim.txt"],
                             env=dict(os.environ, DISPLAY=display),
                             capture_output=True, text=True, check=True).stdout.split()
        xdotool(display, "windowfocus", wid[0])
        time.sleep(0.3)
        drag(display, *tab_center(rs), *window_center(rd), esc=True)
        time.sleep(2.0)
        if "victim.txt" not in parse_report(src_report)["tabs"]:
            raise AssertionError("Escape-cancelled drag must keep the source tab")
        if "victim.txt" in parse_report(dst_report)["tabs"]:
            raise AssertionError("Escape-cancelled drag must not reach the receiver")
        no_third_process(2)
        print("PASS x11 escape: cancelled gesture transfers nothing", flush=True)
        private_desktop.stop(src)
        private_desktop.stop(dst)
        procs.remove(src)
        procs.remove(dst)

        # ---- scenario 4b: quick Escape — release inside the settle window ----
        src, src_report = launch("src4q", ["-x100", "-y100", str(victim)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source4q tab")
        wid = subprocess.run(["xdotool", "search", "--name", "victim.txt"],
                             env=dict(os.environ, DISPLAY=display),
                             capture_output=True, text=True, check=True).stdout.split()
        xdotool(display, "windowfocus", wid[0])
        time.sleep(0.3)
        before = sum(1 for p in procs if p.poll() is None)
        drag(display, *tab_center(rs), 1430, 940, esc_quick=True)
        time.sleep(2.2)
        report = parse_report(src_report)
        if not any(t.rstrip("*") == "victim.txt" for t in report.get("tabs", [])):
            raise AssertionError("quick-Escape drag must keep the source tab: " + repr(report))
        if src.poll() is not None:
            raise AssertionError("quick-Escape drag must not close the source process")
        if sum(1 for p in procs if p.poll() is None) != before:
            raise AssertionError("quick-Escape must never open a new instance")
        print("PASS x11 quick escape: cancel with immediate release never becomes a free-space drop", flush=True)
        private_desktop.stop(src)
        procs.remove(src)

        # ---- scenario 5: release over empty root space — a NEW instance ----
        src, src_report = launch("src5", ["-x100", "-y100", str(victim)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "source5 tab")
        # The bottom-right corner of the server is bare root window — no client
        # of any kind accepts the drop there. The child inherits LD_PRELOAD and
        # the report path: once the source exits, the file belongs to the new
        # instance alone and its victim report is the proof of the handoff.
        before_children = sum(1 for p in procs if p.poll() is None)
        drag(display, *tab_center(rs), 1430, 940)
        end = time.monotonic() + 25
        landed = False
        while time.monotonic() < end:
            if src.poll() is not None:
                report = parse_report(src_report)
                if report.get("active") == "victim.txt":
                    landed = True
                    break
            time.sleep(0.3)
        if not landed:
            raise AssertionError("free-space release must open victim in a new instance: "
                                 + repr(parse_report(src_report)))
        print("PASS x11 free space: release over bare root opens the document in a new instance", flush=True)

        # ---- scenario 6: a DIRTY tab dragged out — refused, preserved ----
        # The walls of the original: a modified document never travels. The
        # crossing refuses the handoff so the internal machine stays armed,
        # the release outside answers with the upstream CannotMoveDoc warning
        # and the dirty tab must survive in its own window — no transfer, no
        # new instance, no lost byte.
        src, src_report = launch("src6", ["-x100", "-y100", str(victim)], dirty=True)
        rs = wait_report(src_report, lambda r: r.get("dirtyactive") == "1", "source6 dirty victim")
        before = sum(1 for p in procs if p.poll() is None)
        drag(display, *tab_center(rs), 1430, 940)
        time.sleep(2.2)
        report = parse_report(src_report)
        if not any(t.rstrip("*") == "victim.txt" for t in report.get("tabs", [])) or report.get("dirtyactive") != "1":
            raise AssertionError("a dirty tab dragged outside must survive dirty in its window: " + repr(report))
        if src.poll() is not None:
            raise AssertionError("the dirty drag-out must not close the source process")
        # The upstream warning is modal — it must be showing and it must be
        # the upstream text, then Return dismisses it so the process exits
        # cleanly at teardown.
        # The upstream title is localized — search the text of the active
        # UI language exactly as nativeLang carries it.
        title_needle = "Переход к новому" if ui_language == "russian" else "Move to new"
        titles = subprocess.run(["xdotool", "search", "--name", title_needle],
                                capture_output=True, text=True, env={**os.environ, "DISPLAY": display}).stdout.strip()
        if not titles:
            raise AssertionError("the dirty drag-out must show the upstream CannotMoveDoc warning")
        xdotool(display, "key", "Return")
        time.sleep(0.5)
        after = sum(1 for p in procs if p.poll() is None)
        if after != before:
            raise AssertionError("no new instance may appear from a dirty drag-out")
        print("PASS x11 dirty drag-out: CannotMoveDoc shown, modified tab preserved, nothing travels", flush=True)

        # ---- scenario 7: DIRTY drag out and back inside — reorder must still work ----
        # The regression this pins: the beyond-frame latch used to gate the
        # handoff branch, so after ANY crossing every further motion — even
        # back inside the window — was swallowed by the external-drag branch
        # (predicate refusal for the dirty tab) and internal reordering never
        # ran again within that press. Physically: press the dirty tab, cross
        # the frame, come back onto the other tab, release — the order must
        # swap exactly like an ordinary in-window reorder.
        buddy = root / "buddy.txt"
        buddy.write_bytes(b"buddy\n")
        src, src_report = launch("src7", ["-x100", "-y100", str(victim), str(buddy)], dirty=True)
        rs = wait_report(src_report, lambda r: r.get("dirtyactive") == "1" and "tabrect1" in r,
                         "source7 two tabs, active dirty")
        tabs_before = list(parse_report(src_report)["tabs"])
        if len(tabs_before) != 2:
            raise AssertionError("source7 must open exactly two tabs: " + repr(tabs_before))
        cur = int(rs.get("current", "0"))
        other = 1 - cur
        fx, fy, fw, fh = frame(rs)
        ix, iy = (int(v) for v in rs.get("inner", "0,0").split(","))

        def tab_xy(report, index):
            tx, ty, tw, th = (int(v) for v in report["tabrect" + str(index)].split(","))
            return fx + ix + tx + tw // 2, fy + iy + ty + th // 2

        start = tab_xy(rs, cur)
        target = tab_xy(rs, other)
        # The outside waypoint must be genuinely beyond the frame on every
        # side it passes — straight down below the window bottom.
        outside = (start[0], fy + fh + 90)
        before = sum(1 for p in procs if p.poll() is None)
        drag_path(display, [start, outside, target])
        time.sleep(1.8)
        report = parse_report(src_report)
        if report.get("dirtyactive") != "1":
            raise AssertionError("the dirty tab must survive the out-and-back drag dirty: " + repr(report))
        tabs_after = list(report.get("tabs", []))
        if sorted(t.strip("*") for t in tabs_after) != sorted(t.strip("*") for t in tabs_before):
            raise AssertionError("no tab may be lost in the out-and-back drag: " + repr(tabs_after))
        if tabs_after == tabs_before:
            raise AssertionError("reorder after returning inside must swap the tab order: "
                                 + repr(tabs_before) + " -> " + repr(tabs_after))
        if src.poll() is not None:
            raise AssertionError("the out-and-back drag must not close the source process")
        if sum(1 for p in procs if p.poll() is None) != before:
            raise AssertionError("no new instance may appear from an inside release")
        # The release landed inside — the CannotMoveDoc warning belongs to a
        # release OUTSIDE only, nothing modal may be up here.
        title_needle = "Переход к новому" if ui_language == "russian" else "Move to new"
        titles = subprocess.run(["xdotool", "search", "--name", title_needle],
                                capture_output=True, text=True, env={**os.environ, "DISPLAY": display}).stdout.strip()
        if titles:
            raise AssertionError("an inside release must not raise the CannotMoveDoc warning")
        print("PASS x11 dirty out-and-back: frame crossing does not strand internal reordering", flush=True)
        private_desktop.stop(src)
        procs.remove(src)

        print("PASS tab transfer X11 physical drag scenarios", flush=True)
    except (RuntimeError, AssertionError) as exc:
        failure = exc
    finally:
        for proc in reversed(procs):
            private_desktop.stop(proc)
        private_desktop.stop(bus)
        private_desktop.release(runtime)
        if failure is None:
            shutil.rmtree(root, ignore_errors=True)
        else:
            keep_at = work / ("tt-x11-keep-" + root.name.split("-")[-1])
            shutil.rmtree(keep_at, ignore_errors=True)
            try:
                root.rename(keep_at)
                print("failure artifacts preserved at", keep_at)
            except OSError:
                pass
        leftover = private_desktop.await_no_leftovers(env)
        if leftover:
            print("warning: test processes survived teardown:", leftover[:6], file=sys.stderr)
    if failure is not None:
        print("tab transfer x11:", failure)
        raise SystemExit(1)


if __name__ == "__main__":
    main()
