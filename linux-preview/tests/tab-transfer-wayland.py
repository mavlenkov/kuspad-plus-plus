"""Window-to-window tab transfer over REAL Wayland drag-and-drop: two
independent live editor processes as wayland clients of a private nested
kwin_wayland compositor rendering into its own private outer Xvfb. The drag
gesture is xdotool XTest input on the OUTER X display, which the compositor
forwards into the wayland seat exactly like physical input — including the
pressed-button serial the wayland data-device protocol requires for a drag.
Nothing is injected into either client; window positions come from KWin
itself over the private bus. A third process appearing is failure.
"""

import json
import os
import select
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


def main():
    import dbus
    import dbus.service
    from dbus.mainloop.glib import DBusGMainLoop
    from gi.repository import GLib

    def term_exit(signum, _frame):
        raise SystemExit(128 + signum)

    import signal
    signal.signal(signal.SIGTERM, term_exit)
    signal.signal(signal.SIGINT, term_exit)
    signal.pthread_sigmask(signal.SIG_BLOCK, {signal.SIGTERM, signal.SIGINT})

    root = Path(tempfile.mkdtemp(prefix="tab-transfer-wl-", dir=work))
    env, runtime, bus = private_desktop.prepare(root)
    procs = []
    failure = None
    receiver = None
    bus_name = None
    sys_bus = None
    windows = []
    try:
        signal.pthread_sigmask(signal.SIG_UNBLOCK, {signal.SIGTERM, signal.SIGINT})
        env.update(KWIN_COMPOSE="Q", QT_QUICK_BACKEND="software", LIBGL_ALWAYS_SOFTWARE="1",
                   GALLIUM_DRIVER="llvmpipe", XDG_SESSION_TYPE="wayland", GVFS_DISABLE_FUSE="1",
                   NO_AT_BRIDGE="1", XDG_CURRENT_DESKTOP="KDE")

        # Outer private X server: the nested compositor's only output.
        outer_display = None
        with private_desktop.deferred_signals():
            for _attempt in range(4):
                candidate = str(private_desktop.free_display_base())
                xvfb = private_desktop.spawn(
                    ["Xvfb", ":" + candidate, "-displayfd", "1", "-screen", "0", "1280x800x24",
                     "-nolisten", "tcp", "-noreset"],
                    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
                try:
                    ready = select.select([xvfb.stdout], [], [], 10)[0]
                    number = private_desktop.valid_display_number(xvfb.stdout.readline()) if ready else None
                    if number is None:
                        raise RuntimeError("no usable nonzero outer display")
                    outer_display = ":" + number
                    if outer_display in (":0", ":0.0"):
                        raise RuntimeError("refusing display zero")
                    procs.append(xvfb)
                    break
                except BaseException:
                    private_desktop.stop(xvfb)
        if outer_display is None:
            raise RuntimeError("private outer Xvfb did not start")
        seat_env = dict(env, DISPLAY=outer_display)

        socket_name = "npp-wl-" + os.urandom(3).hex()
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

        os.environ["DBUS_SESSION_BUS_ADDRESS"] = env["DBUS_SESSION_BUS_ADDRESS"]
        DBusGMainLoop(set_as_default=True)
        sys_bus = dbus.SessionBus()
        bus_name = dbus.service.BusName("local.NppTabTransfer.Seat", sys_bus, do_not_queue=True)

        class Receiver(dbus.service.Object):
            @dbus.service.method("local.NppTabTransfer.Seat", in_signature="s", out_signature="")
            def State(self, data):
                windows[:] = json.loads(str(data))

        receiver = Receiver(bus_name, "/watch")
        ctx = GLib.MainContext.default()

        deadline = time.monotonic() + 12
        while not sys_bus.name_has_owner("org.kde.KWin"):
            if time.monotonic() > deadline:
                raise RuntimeError("private nested KWin did not acquire its bus name")
            time.sleep(.04)
        scripting = dbus.Interface(sys_bus.get_object("org.kde.KWin", "/Scripting"),
                                   "org.kde.kwin.Scripting")
        js = root / "seat-objects.js"
        js.write_text("""
function report(){
  const rows=workspace.windowList().filter(w=>w.caption && !w.deleted).map(w=>{
    const f=w.frameGeometry, c=w.clientGeometry || f;
    return {id:String(w.internalId),pid:w.pid,title:w.caption,active:w.active,
      fx:f.x,fy:f.y,fw:f.width,fh:f.height,cx:c.x,cy:c.y,cw:c.width,ch:c.height};
  });
  callDBus('local.NppTabTransfer.Seat','/watch','local.NppTabTransfer.Seat','State',JSON.stringify(rows));
}
function observe(w){w.captionChanged.connect(report);w.frameGeometryChanged.connect(report);w.activeChanged.connect(report);}
workspace.windowAdded.connect(w=>{observe(w);report();});
workspace.windowRemoved.connect(report);
workspace.windowActivated.connect(report);
workspace.windowList().forEach(observe);
report();
""")
        script = scripting.loadScript(str(js), "npp-tt-seat", signature="ss")
        if int(script) < 0:
            raise RuntimeError("KWin refused the observation script")
        dbus.Interface(sys_bus.get_object("org.kde.KWin", "/Scripting/Script" + str(script)),
                       "org.kde.kwin.Script").run()

        def pump():
            while ctx.pending():
                ctx.iteration(False)

        placement_serial = [0]

        def place_windows(pid1, pid2):
            # One-shot KWin script, loaded fresh for the two pids of this
            # scenario: borderless so client and frame coordinates coincide,
            # disjoint fixed slots on the 1280x800 nested screen — no overlap,
            # no decoration offsets anywhere in the drag geometry.
            placement_serial[0] += 1
            one_shot = root / ("place-%d.js" % placement_serial[0])
            one_shot.write_text(
                "var list=workspace.windowList();"
                "for(var i=0;i<list.length;i++){var w=list[i];"
                "if(w.pid!=" + str(pid1) + " && w.pid!=" + str(pid2) + ")continue;"
                "w.noBorder=true;"
                "w.frameGeometry={x:w.pid==" + str(pid1) + "?0:650,y:50,width:610,height:655};}")
            handle = scripting.loadScript(str(one_shot), "npp-tt-place%d" % placement_serial[0], signature="ss")
            if int(handle) < 0:
                raise RuntimeError("KWin refused the placement script")
            dbus.Interface(sys_bus.get_object("org.kde.KWin", "/Scripting/Script" + str(handle)),
                           "org.kde.kwin.Script").run()

        def wait_placed(pid1, pid2, timeout=12):
            end = time.monotonic() + timeout
            while time.monotonic() < end:
                pump()
                first = next((w for w in windows if w["pid"] == pid1), None)
                second = next((w for w in windows if w["pid"] == pid2), None)
                first_ok = (first and abs(first["fx"] - 0) < 4 and abs(first["fy"] - 50) < 4
                            and abs(first["fw"] - 610) < 4)
                second_ok = pid2 < 0 or (second and abs(second["fx"] - 650) < 4 and abs(second["fy"] - 50) < 4
                                         and abs(second["fw"] - 610) < 4)
                if first_ok and second_ok:
                    return first, second
                time.sleep(0.08)
            raise AssertionError("windows never reached their placement slots: "
                                 + repr([(w["pid"], w["fx"], w["fy"], w["fw"], w["fh"]) for w in windows]))

        def scene():
            pump()
            return list(windows)

        def find_window(pid, needle, timeout=15):
            end = time.monotonic() + timeout
            while time.monotonic() < end:
                pump()
                hit = next((w for w in windows if w["pid"] == pid and needle in w["title"]), None)
                if hit:
                    return hit
                time.sleep(0.05)
            raise AssertionError("window not in scene for pid " + str(pid) + ": "
                                 + repr([(w["title"], w["pid"]) for w in windows]))

        def xdotool(*args):
            subprocess.run(["xdotool", *args], env=seat_env, check=True)

        def dump_scene(tag):
            pump()
            (root / ("scene-" + tag + ".json")).write_text(json.dumps(windows))

        def drag(x1, y1, x2, y2, steps=16, ctrl=False, esc=False, esc_quick=False):
            xdotool("mousemove", str(round(x1)), str(round(y1)))
            time.sleep(0.15)
            xdotool("mousedown", "1")
            time.sleep(0.15)
            for step in range(1, steps + 1):
                x = round(x1 + (x2 - x1) * step / steps)
                y = round(y1 + (y2 - y1) * step / steps)
                xdotool("mousemove", str(x), str(y))
                time.sleep(0.07)
                if esc and step == steps - 3:
                    xdotool("key", "Escape")
                    time.sleep(0.1)
            if esc_quick:
                # The hostile race: cancel at the very end and lift the finger
                # almost immediately — must never be misread anywhere.
                xdotool("key", "Escape")
                time.sleep(0.03)
                xdotool("mouseup", "1")
                time.sleep(0.4)
                return
            if ctrl:
                xdotool("keydown", "ctrl")
                time.sleep(0.1)
            time.sleep(0.2)
            xdotool("mouseup", "1")
            if ctrl:
                xdotool("keyup", "ctrl")
            time.sleep(0.4)

        def drag_path(points, steps_per_leg=8):
            # Multi-leg gesture: a genuine frame crossing followed by a
            # return inside — inexpressible as one straight line.
            x1, y1 = points[0]
            xdotool("mousemove", str(round(x1)), str(round(y1)))
            time.sleep(0.15)
            xdotool("mousedown", "1")
            time.sleep(0.15)
            for a, b in zip(points, points[1:]):
                for step in range(1, steps_per_leg + 1):
                    x = round(a[0] + (b[0] - a[0]) * step / steps_per_leg)
                    y = round(a[1] + (b[1] - a[1]) * step / steps_per_leg)
                    xdotool("mousemove", str(x), str(y))
                    time.sleep(0.07)
            time.sleep(0.2)
            xdotool("mouseup", "1")
            time.sleep(0.4)

        # Probe library with the real Qt flags of the bridge build.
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

        def launch(tag, args, dirty=False):
            profile = root / ("profile-" + tag)
            profile.mkdir(exist_ok=True)
            report = root / ("report-" + tag + ".txt")
            client = dict(env, XDG_RUNTIME_DIR=str(runtime), HOME=str(profile),
                          XDG_CONFIG_HOME=str(profile / ".config"), XDG_DATA_HOME=str(profile / ".local/share"),
                          QT_QPA_PLATFORM="wayland", WAYLAND_DISPLAY=socket_name,
                          QT_QPA_PLATFORMTHEME="generic", NPP_UI_LANGUAGE=ui_language,
                          LD_PRELOAD=str(probe), NPP_TT_REPORT=str(report), NPP_TT_TRACE="1")
            client.pop("DISPLAY", None)
            if dirty:
                client["NPP_TT_DIRTY"] = "1"
            log = (root / (tag + ".log")).open("w+b")
            proc = private_desktop.spawn([str(binary), "-multiInst", "-nosession", *args],
                                         env=client, cwd=profile, stdout=log, stderr=subprocess.STDOUT)
            procs.append(proc)
            return proc, report

        def tab_pos(report, window):
            tx, ty, tw, th = (int(v) for v in report["tabrect"].split(","))
            return window["cx"] + tx + tw // 2, window["cy"] + ty + th // 2

        def center(window):
            return window["cx"] + window["cw"] // 2, window["cy"] + window["ch"] // 2

        def exposed_point(window):
            # The compositor owns placement and the cascade it produces
            # overlaps the two editor windows heavily — the receiver's centre
            # is usually covered by the source. The drop hit-tests whatever
            # window genuinely owns the release pixel, so the target must be
            # a receiver pixel no other window of the scene covers.
            x0 = int(window["cx"]) + 6
            y0 = int(window["cy"]) + 6
            x1 = int(window["cx"] + window["cw"]) - 6
            y1 = int(window["cy"] + window["ch"]) - 6
            others = [w for w in scene() if w.get("id") != window.get("id")]
            def covered(px, py):
                for o in others:
                    if o["fx"] <= px < o["fx"] + o["fw"] and o["fy"] <= py < o["fy"] + o["fh"]:
                        return True
                return False
            for yy in range(y0, max(y0 + 1, y1), 24):
                for xx in range(x0, max(x0 + 1, x1), 24):
                    if not covered(xx, yy):
                        return xx, yy
            return center(window)

        def stop_pair(a, b):
            for proc in (a, b):
                if proc.poll() is None:
                    private_desktop.stop(proc)
                if proc in procs:
                    procs.remove(proc)

        # ---- scenario 1: move onto the receiving wayland window ----
        src, src_report = launch("wsrc1", [str(victim)])
        dst, dst_report = launch("wdst1", [str(keep)])
        rs = wait_report(src_report, lambda r: "victim.txt" in r["tabs"] and "tabrect" in r, "wl source victim tab")
        rd = wait_report(dst_report, lambda r: "keep.txt" in r["tabs"], "wl receiver keep tab")
        wsrc = find_window(src.pid, "victim.txt")
        wdst = find_window(dst.pid, "keep.txt")
        place_windows(src.pid, dst.pid)
        wsrc, wdst = wait_placed(src.pid, dst.pid)
        dump_scene("before-drag1")
        x1, y1 = tab_pos(rs, wsrc)
        x2, y2 = exposed_point(wdst)
        drag(x1, y1, x2, y2)
        wait_report(dst_report, lambda r: "victim.txt" in r["tabs"] and r.get("active") == "victim.txt",
                    "wl receiver shows victim active after real drop", timeout=20)
        assert victim.read_bytes() == b"line one\nline two\nline three\n", "disk bytes intact"
        end = time.monotonic() + 12
        while time.monotonic() < end and src.poll() is None:
            time.sleep(0.2)
        if src.poll() is None:
            raise AssertionError("last-document move must close the wayland source window and exit its process")
        if dst.poll() is not None:
            raise AssertionError("receiver process died")
        others = [p for p in procs if p not in (src, dst, xvfb, kwin) and p.poll() is None]
        editors = [p for p in others]
        if editors:
            raise AssertionError("a third process appeared during the wayland window-to-window move")
        print("PASS wayland move: real compositor drop into the receiving window transfers the tab, source exits", flush=True)
        stop_pair(src, dst)

        # ---- scenario 2: Escape cancels over wayland ----
        src, src_report = launch("wsrc2", [str(victim)])
        dst, dst_report = launch("wdst2", [str(keep)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "wl source2 tab")
        wait_report(dst_report, lambda r: "keep.txt" in r["tabs"], "wl receiver2 keep")
        wsrc = find_window(src.pid, "victim.txt")
        wdst = find_window(dst.pid, "keep.txt")
        place_windows(src.pid, dst.pid)
        wsrc, wdst = wait_placed(src.pid, dst.pid)
        drag(*tab_pos(rs, wsrc), *exposed_point(wdst), esc=True)
        time.sleep(2.0)
        if "victim.txt" not in parse_report(src_report)["tabs"]:
            raise AssertionError("wayland Escape-cancelled drag must keep the source tab")
        if "victim.txt" in parse_report(dst_report)["tabs"]:
            raise AssertionError("wayland Escape-cancelled drag must not reach the receiver")
        if src.poll() is not None or dst.poll() is not None:
            raise AssertionError("cancelled wayland drag must not close any process")
        print("PASS wayland escape: cancelled gesture transfers nothing", flush=True)

        # ---- scenario 2b: quick Escape over wayland — the hostile race ----
        src, src_report = launch("wsrc2q", [str(victim)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "wl source2q tab")
        wsrc = find_window(src.pid, "victim.txt")
        place_windows(src.pid, -1)
        wsrc, _none = wait_placed(src.pid, -1)
        drag(*tab_pos(rs, wsrc), 976, 780, esc_quick=True)
        time.sleep(2.2)
        report = parse_report(src_report)
        if "victim.txt" not in report.get("tabs", []):
            raise AssertionError("wayland quick-Escape must keep the source tab: " + repr(report))
        if src.poll() is not None:
            raise AssertionError("wayland quick-Escape must not close the source process")
        print("PASS wayland quick escape: cancel with immediate release never transfers", flush=True)
        private_desktop.stop(src)
        procs.remove(src)
        stop_pair(src, dst)

        # ---- scenario 3: Ctrl copy over wayland ----
        src, src_report = launch("wsrc3", [str(victim)])
        dst, dst_report = launch("wdst3", [str(keep)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "wl source3 tab")
        wait_report(dst_report, lambda r: "keep.txt" in r["tabs"], "wl receiver3 keep")
        wsrc = find_window(src.pid, "victim.txt")
        wdst = find_window(dst.pid, "keep.txt")
        place_windows(src.pid, dst.pid)
        wsrc, wdst = wait_placed(src.pid, dst.pid)
        drag(*tab_pos(rs, wsrc), *exposed_point(wdst), ctrl=True)
        wait_report(dst_report, lambda r: "victim.txt" in r["tabs"], "wl copy appears in receiver", timeout=20)
        time.sleep(1.2)
        if "victim.txt" not in parse_report(src_report)["tabs"]:
            raise AssertionError("wayland Ctrl copy must keep the source tab")
        print("PASS wayland ctrl copy: receiver gains the document, source keeps it", flush=True)
        stop_pair(src, dst)

        # ---- scenario 4: release over free background — conservative no-op ----
        # The exact regression geometry reported by the owner: 37 steps from
        # the tab centre to (976,780), below every window on the 1280x800
        # screen. Verified platform truth of this compositor: a release over
        # bare wayland background delivers NO button-release event to the
        # source application — the pointer focus is frozen to the drag and
        # the compositor owns the empty space — and Escape-cancelling a drag
        # produces the very same silence, with the platform button snapshot
        # reading garbage in both directions. The two gestures are therefore
        # indistinguishable in principle, and the port resolves every such
        # ambiguity the safe way: the tab stays where it is, nothing opens,
        # nothing closes, no byte is ever traded for a guess. X11 differs
        # physically — the active grab forwards the ending release — so the
        # free-space transfer exists there alone.
        src, src_report = launch("wsrc4", [str(victim)])
        rs = wait_report(src_report, lambda r: "tabrect" in r, "wl source4 tab")
        wsrc = find_window(src.pid, "victim.txt")
        place_windows(src.pid, -1)
        wsrc, _none = wait_placed(src.pid, -1)
        x1, y1 = tab_pos(rs, wsrc)
        drag(x1, y1, 976, 780, steps=37)
        time.sleep(2.4)
        report = parse_report(src_report)
        if "victim.txt" not in report.get("tabs", []):
            raise AssertionError("wayland free-space release must preserve the source tab: " + repr(report))
        if src.poll() is not None:
            raise AssertionError("wayland free-space release must not close the source process")
        print("PASS wayland free space: indistinguishable from cancel, tab conservatively preserved", flush=True)

        # ---- scenario 5: DIRTY drag out and back inside — reorder must still work ----
        # Same regression pin as the x11 twin: once the gesture crosses the
        # frame, motion back inside must reach the internal machine again —
        # the dirty tab can never hand off, so only the internal machine can
        # reorder it, and the release inside must not warn, close, or spawn.
        buddy = root / "buddy.txt"
        buddy.write_bytes(b"buddy\n")
        src, src_report = launch("wsrc5", [str(victim), str(buddy)], dirty=True)
        rs = wait_report(src_report, lambda r: r.get("dirtyactive") == "1" and "tabrect1" in r,
                         "wl source5 two tabs, active dirty")
        wsrc = find_window(src.pid, "buddy.txt")
        place_windows(src.pid, -1)
        wsrc, _none = wait_placed(src.pid, -1)
        rs = wait_report(src_report, lambda r: "tabrect1" in r, "wl source5 tab rects")
        tabs_before = list(parse_report(src_report)["tabs"])
        if len(tabs_before) != 2:
            raise AssertionError("wl source5 must open exactly two tabs: " + repr(tabs_before))
        cur = int(rs.get("current", "0"))
        other = 1 - cur

        def tab_xy(report, window, index):
            tx, ty, tw, th = (int(v) for v in report["tabrect" + str(index)].split(","))
            return window["cx"] + tx + tw // 2, window["cy"] + ty + th // 2

        start = tab_xy(rs, wsrc, cur)
        target = tab_xy(rs, wsrc, other)
        # Below the placed window bottom (50+655=705) but inside the screen.
        outside = (start[0], 770)
        drag_path([start, outside, target])
        time.sleep(1.8)
        report = parse_report(src_report)
        if report.get("dirtyactive") != "1":
            raise AssertionError("wl dirty tab must survive the out-and-back drag dirty: " + repr(report))
        tabs_after = list(report.get("tabs", []))
        if sorted(t.strip("*") for t in tabs_after) != sorted(t.strip("*") for t in tabs_before):
            raise AssertionError("no tab may be lost in the wl out-and-back drag: " + repr(tabs_after))
        if tabs_after == tabs_before:
            raise AssertionError("wl reorder after returning inside must swap the tab order: "
                                 + repr(tabs_before) + " -> " + repr(tabs_after))
        if src.poll() is not None:
            raise AssertionError("the wl out-and-back drag must not close the source process")
        print("PASS wayland dirty out-and-back: frame crossing does not strand internal reordering", flush=True)
        private_desktop.stop(src)
        procs.remove(src)

        print("PASS tab transfer wayland physical drag scenarios", flush=True)
    except (RuntimeError, AssertionError) as exc:
        failure = exc
    finally:
        for proc in reversed(procs):
            private_desktop.stop(proc)
        if receiver is not None:
            try:
                receiver.remove_from_connection()
            except Exception:
                pass
            receiver = None
        if bus_name is not None:
            try:
                del bus_name
            except Exception:
                pass
            bus_name = None
        try:
            if sys_bus is not None:
                sys_bus.close()
        except Exception:
            pass
        private_desktop.stop(bus)
        private_desktop.release(runtime)
        if failure is None:
            shutil.rmtree(root, ignore_errors=True)
        else:
            keep_at = work / ("tt-wl-keep-" + root.name.split("-")[-1])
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
        print("tab transfer wayland:", failure)
        raise SystemExit(1)


if __name__ == "__main__":
    main()
