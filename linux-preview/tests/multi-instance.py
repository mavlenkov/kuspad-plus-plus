"""Real-process multi-instance handoff tests: primary/repeat launch, explicit
keys, separate profiles, startup race, dirty-document preservation, recovery,
and the preference modes — all on isolated profiles inside the private desktop."""

import os
from pathlib import Path
import resource
import shutil
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
import private_desktop

preview = Path(__file__).resolve().parents[1]
work = preview / "work"


class Report:
    def __init__(self, path):
        self.fields = {}
        self.docs = []
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.startswith("doc="):
                digest, dirty, tooltip = line[4:].split(":", 2)
                self.docs.append({"digest": digest, "dirty": dirty == "1", "tooltip": tooltip})
            elif "=" in line:
                key, value = line.split("=", 1)
                self.fields[key] = value

    def paths(self):
        return [d["tooltip"] for d in self.docs if d["tooltip"].startswith("/")]

    def digest_of(self, path):
        for d in self.docs:
            if d["tooltip"] == path:
                return d["digest"]
        return None

    def dirty_docs(self):
        return [d for d in self.docs if d["dirty"]]

    def minimized(self):
        return self.fields.get("minimized") == "1"


class Profile:
    def __init__(self, directory, base_env):
        self.directory = directory
        self.env = dict(base_env)
        directory.mkdir(parents=True)
        for var in ("XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "TMPDIR", "HOME"):
            path = directory / var.lower()
            path.mkdir(mode=0o700, exist_ok=True)
            self.env[var] = str(path)
        # XDG_RUNTIME_DIR stays the harness-private shared one (mode 0700).
        self.ini = Path(self.env["XDG_CONFIG_HOME"]) / "kuspad-plus-plus" / "kuspad-plus-plus.ini"
        self.session = Path(self.env["XDG_CONFIG_HOME"]) / "kuspad-plus-plus" / "session"

    def write_ini(self, text):
        self.ini.parent.mkdir(parents=True, exist_ok=True)
        self.ini.write_text(text, encoding="utf-8")


class Instance:
    def __init__(self, case, proc):
        self.proc = proc
        self.pid = proc.pid
        self.report_path = case / f"{self.pid}.report"

    def report(self):
        try:
            return Report(self.report_path)
        except (FileNotFoundError, PermissionError):
            return None

    def alive(self):
        return self.proc.poll() is None


def wait_for(predicate, timeout, description):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.1)
    raise RuntimeError(f"timeout: {description}")


def start(case, profile, *args, cwd=None):
    env = dict(profile.env, NPP_MI_DIR=str(case))
    proc = subprocess.Popen([work / "kuspad-plus-plus", *[str(a) for a in args]], env=env,
                            cwd=cwd or profile.directory,
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return Instance(case, proc)


def wait_report(instance, timeout=20):
    wait_for(lambda: instance.report() is not None, timeout, f"report of pid {instance.pid}")


def cleanup(case, instances):
    for inst in instances:
        if inst.alive():
            try:
                (case / f"quit-{inst.pid}").write_text("q")
            except OSError:
                pass
    deadline = time.monotonic() + 15
    for inst in instances:
        remaining = max(0.1, deadline - time.monotonic())
        try:
            inst.proc.wait(timeout=remaining)
        except subprocess.TimeoutExpired:
            inst.proc.kill()
            inst.proc.wait()


def exercise(root, env):
    failures = []

    def check(ok, message):
        if ok:
            print(f"PASS {message}")
        else:
            print(f"FAIL {message}", file=sys.stderr)
            failures.append(message)

    # ---- scenario mono: forwarding, cwd-relative unicode path, repeat, activation, dirty, recovery ----
    case = root / "mono"
    case.mkdir()
    profile = Profile(case / "profileA", env)
    subdir = profile.directory / "папка с пробелами"
    subdir.mkdir()
    file_a = profile.directory / "первый файл.txt"
    file_a.write_bytes(b"alpha\nbeta\n")
    file_b = subdir / "документ с пробелами #1.txt"
    file_b.write_bytes("текст с юникодом\n".encode())
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        check(str(file_a) in primary.report().paths(), "mono: primary opens its own file")

        forwarder = start(case, profile, "документ с пробелами #1.txt", cwd=subdir)
        rc = forwarder.proc.wait(timeout=25)
        check(rc == 0, "mono: second launch exits rc=0 after the handoff")
        wait_for(lambda: primary.report() is not None and str(file_b) in primary.report().paths(),
                 15, "forwarded unicode path in primary")
        check(True, "mono: cwd-relative unicode path with spaces resolved against the caller cwd")

        again = start(case, profile, file_b)
        again.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and primary.report().paths().count(str(file_b)) >= 1, 10, "re-forward visible")
        time.sleep(0.6)
        check(primary.report().paths().count(str(file_b)) == 1, "mono: repeated opening does not duplicate the document")

        (case / f"minimize-{primary.pid}").write_text("m")
        wait_for(lambda: primary.report() is not None and primary.report().minimized(), 10, "primary minimized")
        activator = start(case, profile)
        activator.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and not primary.report().minimized(),
                 10, "primary restored by the activation")
        check(True, "mono: file-less launch reactivates the running window and exits")

        (case / f"edit-{primary.pid}").write_text("e")
        wait_for(lambda: primary.report() is not None and len(primary.report().dirty_docs()) == 1,
                 10, "primary dirty after the edit trigger")
        dirty_before = primary.report().dirty_docs()[0]
        extra = start(case, profile, file_b)
        extra.proc.wait(timeout=25)
        time.sleep(0.8)
        after = primary.report()
        dirty_after = [d for d in after.dirty_docs() if d["tooltip"] == dirty_before["tooltip"]]
        check(dirty_after and dirty_after[0]["digest"] == dirty_before["digest"],
              "mono: the handoff preserves the dirty document byte state")

        # the periodic snapshot is crash protection, not a live mirror: kill
        # only after the edit actually reached the backup store
        def backup_captured():
            # the snapshot writes the buffer BEFORE the manifest references it:
            # only a session.xml entry pointing at a backup that already holds
            # the edit proves the kill-safe generation is complete
            try:
                import xml.etree.ElementTree as ET
                for entry in ET.parse(profile.session / "session.xml").findall("./Session/mainView/File"):
                    name = entry.get("backupFilePath")
                    if entry.get("filename") == dirty_before["tooltip"] and name and Path(name).name == name:
                        return b"mi-insert" in (profile.session / name).read_bytes()
            except (OSError, ET.ParseError):
                pass
            return False
        wait_for(backup_captured, 30, "edit captured in the session backup store")
        killed_digest = primary.report().digest_of(dirty_before["tooltip"])
        primary.proc.kill()
        primary.proc.wait()
        instances.remove(primary)
        recovered = start(case, profile)
        instances.append(recovered)
        try:
            wait_for(lambda: recovered.report() is not None
                     and recovered.report().digest_of(dirty_before["tooltip"]) == killed_digest,
                     25, "recovery restores the exact dirty bytes after SIGKILL")
        except RuntimeError:
            rep = recovered.report()
            print(f"DIAG recovery: alive={recovered.alive()} wanted={killed_digest} path={dirty_before['tooltip']}", file=sys.stderr)
            print(f"DIAG recovery docs: {rep.docs if rep else None}", file=sys.stderr)
            print(f"DIAG session files: {sorted(p.name for p in profile.session.rglob('*') if p.is_file())}", file=sys.stderr)
            raise
        check(True, "mono: crash recovery of the dirty document is intact after the handoff era")
    finally:
        cleanup(case, instances)

    # ---- scenario sext-handoff: a custom-extension session file handed to the
    # running window is recognized there exactly like a local open ----
    case = root / "sext-handoff"
    case.mkdir()
    profile = Profile(case / "profileS", env)
    profile.write_ini("[GUI]\nsessionExt=mysession\n")
    doc = profile.directory / "документ.txt"
    doc.write_bytes("тело документа\n".encode())
    session_file = profile.directory / "x.mysession"
    session_file.write_text(
        '<?xml version="1.0"?>\n<NotepadPlus><Session activeView="0">'
        f'<mainView activeIndex="0"><File filename="{doc}"/></mainView>'
        '<subView activeIndex="0"/></Session></NotepadPlus>\n', encoding="utf-8")
    instances = []
    try:
        primary = start(case, profile)
        instances.append(primary)
        wait_report(primary)
        forwarder = start(case, profile, session_file)
        rc = forwarder.proc.wait(timeout=25)
        check(rc == 0, "sext-handoff: second launch exits after the handoff")
        wait_for(lambda: primary.report() is not None and str(doc) in primary.report().paths(),
                 15, "session document visible in the running window")
        check(str(session_file) not in primary.report().paths(),
              "sext-handoff: the session xml itself never opens as a document")
    finally:
        cleanup(case, instances)

    # ---- scenario explicit: -multiInst stays independent, -nosession forwards ----
    case = root / "explicit"
    case.mkdir()
    profile = Profile(case / "profileB", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    file_c = profile.directory / "c.txt"
    file_c.write_bytes(b"c\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        independent = start(case, profile, "-multiInst", file_b)
        instances.append(independent)
        time.sleep(4)
        check(independent.alive(), "explicit -multiInst: process stays an independent instance")
        wait_for(lambda: independent.report() is not None and str(file_b) in independent.report().paths(),
                 10, "independent instance report")
        time.sleep(1.0)
        check(str(file_b) not in primary.report().paths(), "explicit -multiInst: the primary never receives the file")

        nosession = start(case, profile, "-nosession", file_c)
        rc = nosession.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(file_c) in primary.report().paths(),
                 15, "-nosession forwarded into the running window")
        check(rc == 0, "explicit -nosession: forwarded into the running instance, winmain semantics")
    finally:
        cleanup(case, instances)

    # ---- scenario profiles: separate profiles never meet ----
    case = root / "profiles"
    case.mkdir()
    profile_a = Profile(case / "one", env)
    profile_b = Profile(case / "two", env)
    file_a = profile_a.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile_b.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    instances = []
    try:
        first = start(case, profile_a, file_a)
        instances.append(first)
        wait_report(first)
        second = start(case, profile_b, file_b)
        instances.append(second)
        time.sleep(4)
        check(second.alive(), "separate profiles: the second process is its own instance")
        time.sleep(1.5)
        check(str(file_b) not in first.report().paths(), "separate profiles: no cross-profile forwarding")
    finally:
        cleanup(case, instances)

    # ---- scenario race: simultaneous first launches ----
    case = root / "race"
    case.mkdir()
    profile = Profile(case / "profileR", env)
    file_1 = profile.directory / "r1.txt"
    file_1.write_bytes(b"r1\n")
    file_2 = profile.directory / "r2.txt"
    file_2.write_bytes(b"r2\n")
    instances = []
    try:
        one = start(case, profile, file_1)
        two = start(case, profile, file_2)
        instances.extend([one, two])
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            time.sleep(0.5)
            states = [(i, i.proc.poll()) for i in (one, two)]
            survivors = [i for i, poll in states if poll is None]
            exited = [i for i, poll in states if poll is not None]
            if len(survivors) == 1:
                rep = survivors[0].report()
                if rep is not None and str(file_1) in rep.paths() and str(file_2) in rep.paths():
                    break
            if not survivors:
                break
        survivors = [i for i in (one, two) if i.alive()]
        exited = [i for i in (one, two) if not i.alive()]
        outcome = (len(survivors) == 1 and len(exited) == 1 and exited[0].proc.returncode == 0
                   and survivors[0].report() is not None
                   and str(file_1) in survivors[0].report().paths() and str(file_2) in survivors[0].report().paths())
        check(outcome, "race: exactly one instance survives with both files, the forwarder exits rc=0")
    finally:
        cleanup(case, instances)

    # ---- scenario death: server death never loses the request ----
    case = root / "death"
    case.mkdir()
    profile = Profile(case / "profileD", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        wait_report(primary)
        primary.proc.kill()
        primary.proc.wait()
        survivor = start(case, profile, file_b)
        instances.append(survivor)
        time.sleep(4)
        check(survivor.alive(), "server death: the next launch continues as a full instance")
        wait_for(lambda: survivor.report() is not None and str(file_b) in survivor.report().paths(),
                 10, "fallback instance opened its file")
        check(True, "server death: the file opens locally instead of vanishing with the dead window")
    finally:
        cleanup(case, instances)

    # ---- scenario multi-preference: Always in multi-instance mode ----
    case = root / "multi"
    case.mkdir()
    profile = Profile(case / "profileM", env)
    profile.write_ini("[MultiInstance]\nMode=2\n")
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    instances = []
    try:
        first = start(case, profile, file_a)
        instances.append(first)
        wait_report(first)
        second = start(case, profile, file_b)
        instances.append(second)
        time.sleep(4)
        check(second.alive(), "multi preference: every launch is an independent instance")
        wait_for(lambda: second.report() is not None and str(file_b) in second.report().paths(),
                 10, "second independent instance report")
        time.sleep(1.0)
        check(str(file_b) not in first.report().paths(), "multi preference: no forwarding happens")
    finally:
        cleanup(case, instances)

    # ---- scenario session-mode: multiInstOnSession forwards files, -openSession loads in place ----
    case = root / "sessionmode"
    case.mkdir()
    profile = Profile(case / "profileS", env)
    profile.write_ini("[MultiInstance]\nMode=1\n")
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    in_session = profile.directory / "in-session.txt"
    in_session.write_bytes(b"inside\n")
    instances = []
    try:
        # produce a REAL session file first: an instance that owns the session,
        # then graceful quit — its session.xml is the fixture.
        seeder = start(case, profile, in_session)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        rc = seeder.proc.wait(timeout=20)
        instances.remove(seeder)
        session_xml = profile.session / "session.xml"
        bundle = profile.directory / "bundle.xml"
        if rc == 0 and session_xml.exists():
            shutil.copy(session_xml, bundle)
        check(bundle.exists(), "session-mode: real session file fixture produced")

        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        forwarder = start(case, profile, file_b)
        rc = forwarder.proc.wait(timeout=25)
        check(rc == 0, "session-in-instance mode: plain files still forward like mono")
        wait_for(lambda: primary.report() is not None and str(file_b) in primary.report().paths(),
                 15, "forwarded file appears")
        sessioned = start(case, profile, "-openSession", bundle)
        rc = sessioned.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(in_session) in primary.report().paths(),
                 15, "forwarded -openSession loads the session into the running window")
        check(rc == 0, "session-in-instance mode: -openSession handoff exits cleanly")
    finally:
        cleanup(case, instances)

    # ---- scenario interactive-spawn: multiInstOnSession passes a session file to a NEW instance ----
    case = root / "spawn"
    case.mkdir()
    profile = Profile(case / "profileI", env)
    profile.write_ini("[MultiInstance]\nMode=1\n")
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    in_session = profile.directory / "in-session.txt"
    in_session.write_bytes(b"inside\n")
    instances = []
    try:
        seeder = start(case, profile, in_session)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        seeder.proc.wait(timeout=20)
        instances.remove(seeder)
        session_xml = profile.session / "session.xml"
        bundle = profile.directory / "bundle.xml"
        shutil.copy(session_xml, bundle)
        # the seeder instance is gone; clean its report so child detection is unambiguous
        for stale in case.glob("*.report"):
            stale.unlink()
        # the seeded session store must NOT restore in-session.txt into the
        # primary through the ordinary session restore — only the spawned
        # child may carry it
        shutil.rmtree(profile.session)

        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        before_pids = {int(p.name.split(".")[0]) for p in case.glob("*.report")}
        (case / f"session-open-{primary.pid}").write_text(str(bundle))
        # a NEW independent process must appear carrying -multiInst -nosession -openSession
        def child_report():
            for path in case.glob("*.report"):
                pid = int(path.name.split(".")[0])
                if pid in before_pids:
                    continue
                try:
                    rep = Report(path)
                except (FileNotFoundError, PermissionError):
                    continue
                args = rep.fields.get("args", "")
                if "-multiInst" in args and "-nosession" in args and "-openSession" in args:
                    return rep, pid
            return None
        wait_for(lambda: child_report() is not None, 30, "interactive session open spawns -multiInst -nosession -openSession child")
        rep, child_pid = child_report()
        child_alive = Path(f"/proc/{child_pid}").exists()
        check(child_alive, "interactive spawn: the session child is an independent running instance")
        wait_for(lambda: child_report() is not None and str(in_session) in (child_report()[0].paths() or []),
                 15, "session child opened the session documents")
        time.sleep(1.0)
        check(str(in_session) not in primary.report().paths(),
              "interactive spawn: the non-empty primary keeps its own documents only")
    finally:
        cleanup(case, instances)
        # the spawned child is not in instances — terminate it by its own trigger if still around
        for path in case.glob("*.report"):
            pid = int(path.name.split(".")[0])
            try:
                (case / f"quit-{pid}").write_text("q")
            except OSError:
                pass
        time.sleep(1.5)

    # ---- scenario radio-persistence: the preference radio writes the setting live ----
    case = root / "radio"
    case.mkdir()
    profile = Profile(case / "profileP", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        (case / f"prefs-{primary.pid}").write_text("p")
        # The ini file itself is NOT the signal: startup writes (the dark-mode
        # slot seed) create it long before the trigger is even processed.
        # The persisted value is — poll for it through the atomic rewrites.
        def mode_written():
            try:
                text = profile.ini.read_text(encoding="utf-8")
            except OSError:
                return False
            return "Mode=2" in text or "Mode = 2" in text.replace("  ", " ")
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline and not mode_written():
            time.sleep(0.3)
        check(mode_written(),
              "radio: Always-multi toggle in the real preferences dialog persists Mode=2")
    finally:
        cleanup(case, instances)

    # ---- scenario writeback: -openSession in an empty session-mode instance, exit saves back safely ----
    case = root / "writeback"
    case.mkdir()
    profile = Profile(case / "profileW", env)
    profile.write_ini("[MultiInstance]\nMode=1\n")
    in_session = profile.directory / "in-session.txt"
    in_session.write_bytes(b"inside\n")
    other = profile.directory / "other.txt"
    other.write_bytes(b"other\n")
    instances = []
    try:
        seeder = start(case, profile, in_session, other)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        seeder.proc.wait(timeout=20)
        instances.remove(seeder)
        bundle = profile.directory / "bundle.xml"
        shutil.copy(profile.session / "session.xml", bundle)
        original_bytes = bundle.read_bytes()
        shutil.rmtree(profile.session)
        for stale in case.glob("*.report"):
            stale.unlink()

        # 1. successful load in an empty instance: the exit writes the session back
        loader = start(case, profile, "-nosession", "-openSession", bundle)
        instances.append(loader)
        wait_report(loader)
        wait_for(lambda: loader.report() is not None and str(in_session) in loader.report().paths(),
                 15, "writeback: -openSession standalone window opened the session documents")
        time.sleep(1.0)
        before_mtime = bundle.stat().st_mtime_ns
        (case / f"quit-{loader.pid}").write_text("q")
        rc = loader.proc.wait(timeout=20)
        instances.remove(loader)
        rewritten = bundle.read_bytes()
        check(rc == 0 and bundle.exists() and b"in-session.txt" in rewritten,
              "writeback: standalone -openSession window saves the named session on exit")
        check(bundle.stat().st_mtime_ns != before_mtime or rewritten != original_bytes,
              "writeback: the file is actually rewritten")

        # 2. externally modified file is never clobbered: the writeback must skip it
        external = b"<!-- external edit -->" + rewritten
        loader2 = start(case, profile, "-nosession", "-openSession", bundle)
        instances.append(loader2)
        wait_report(loader2)
        wait_for(lambda: loader2.report() is not None and str(in_session) in loader2.report().paths(),
                 15, "writeback2: session loaded again")
        bundle.write_bytes(external)
        (case / f"quit-{loader2.pid}").write_text("q")
        loader2.proc.wait(timeout=20)
        instances.remove(loader2)
        check(bundle.read_bytes() == external, "writeback: externally modified session file is left untouched")

        # 3. a failed load never tracks the file: the corrupt file survives the exit byte-exact
        corrupt = profile.directory / "corrupt.xml"
        corrupt.write_bytes(b"<NotepadPlus><Session>\x00\xff interrupted")
        corrupt_bytes = corrupt.read_bytes()
        loader3 = start(case, profile, "-nosession", "-openSession", corrupt)
        instances.append(loader3)
        (case / f"dismiss-{loader3.pid}").write_text("d")
        wait_report(loader3)
        time.sleep(1.5)
        (case / f"quit-{loader3.pid}").write_text("q")
        loader3.proc.wait(timeout=20)
        instances.remove(loader3)
        check(corrupt.read_bytes() == corrupt_bytes, "writeback: a session file that failed to load is never overwritten")
    finally:
        cleanup(case, instances)

    # ---- scenario nosession-protection: forwarded -nosession keeps crash protection ----
    case = root / "nosessionprot"
    case.mkdir()
    profile = Profile(case / "profileN", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_c = profile.directory / "c.txt"
    file_c.write_bytes(b"c\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        nosession = start(case, profile, "-nosession", file_c)
        nosession.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(file_c) in primary.report().paths(),
                 15, "-nosession forwarded")
        (case / f"edit-{primary.pid}").write_text("e")
        wait_for(lambda: primary.report() is not None and len(primary.report().dirty_docs()) >= 1,
                 10, "dirty after edit")
        # continuous snapshot protection must keep running after the forwarded -nosession
        def captured():
            try:
                return any(b"mi-insert" in p.read_bytes() for p in profile.session.rglob("*") if p.is_file())
            except OSError:
                return False
        wait_for(captured, 30, "snapshot still protects edits after forwarded -nosession")
        check(True, "forwarded -nosession: continuous snapshot protection of unsaved edits keeps running")
    finally:
        cleanup(case, instances)

    # ---- scenario fileless-options: a file-less handoff activates only, never repositions ----
    case = root / "fileless"
    case.mkdir()
    profile = Profile(case / "profileF", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"line1\nline2\nline3\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"x\ny\nz\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        wait_for(lambda: primary.report() is not None and primary.report().fields.get("caretline") == "0",
                 10, "caret starts at 0")
        # file-less positioned relaunch: activation only — the caret of the
        # document the user edits must stay exactly where it is
        fileless = start(case, profile, "-n1", "-c3")
        rc = fileless.proc.wait(timeout=25)
        time.sleep(1.0)
        rep = primary.report()
        check(rc == 0 and rep is not None and rep.fields.get("caretline") == "0" and rep.fields.get("caretcol") == "0",
              "file-less -n1 -c3 handoff activates without touching the caret")
        # the positioned handoff WITH a file still applies exactly once
        positioned = start(case, profile, "-n2", file_b)
        rc = positioned.proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(file_b) in primary.report().paths(),
                 10, "positioned handoff opened its file")
        time.sleep(0.5)
        rep = primary.report()
        check(rc == 0 and rep is not None and rep.fields.get("caretline") == "1",
              "positioned -n2 handoff with a file still moves the caret once")
    finally:
        cleanup(case, instances)

    # ---- scenario nosession-reassignment: an ordinary later handoff restores normal saving ----
    case = root / "nosessionreset"
    case.mkdir()
    profile = Profile(case / "profileN", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_c = profile.directory / "c.txt"
    file_c.write_bytes(b"c\n")
    file_d = profile.directory / "d.txt"
    file_d.write_bytes(b"d\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        start(case, profile, "-nosession", file_c).proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(file_c) in primary.report().paths(),
                 10, "nosession file forwarded")
        # the ordinary handoff after it reassigns the mark — the exit must write the session normally again
        start(case, profile, file_d).proc.wait(timeout=25)
        wait_for(lambda: primary.report() is not None and str(file_d) in primary.report().paths(),
                 10, "ordinary file forwarded after nosession")
        time.sleep(1.5)  # let the snapshot service the new tab first
        (case / f"quit-{primary.pid}").write_text("q")
        rc = primary.proc.wait(timeout=25)
        instances.remove(primary)
        xml = profile.session / "session.xml"
        content = xml.read_bytes() if xml.exists() else b""
        check(rc == 0 and b"c.txt" in content and b"d.txt" in content,
              "ordinary handoff after -nosession restores normal session saving on exit")
    finally:
        cleanup(case, instances)

    # ---- scenario opensession-multi: -openSession with several files means ordinary documents ----
    case = root / "opensessionmulti"
    case.mkdir()
    profile = Profile(case / "profileO", env)
    one = profile.directory / "one.txt"
    one.write_bytes(b"one\n")
    two = profile.directory / "two.txt"
    two.write_bytes(b"two\n")
    instances = []
    try:
        # first launch: no XML error dialogs, both files open as documents
        first = start(case, profile, "-nosession", "-openSession", one, two)
        instances.append(first)
        wait_report(first)
        wait_for(lambda: first.report() is not None and str(one) in first.report().paths() and str(two) in first.report().paths(),
                 15, "first launch opened both as ordinary documents")
        check(True, "-openSession with two regular files on first launch opens ordinary documents")
        # forwarded: the sender must not hang on modal dialogs — bounded well below the old 10x30s
        three = profile.directory / "three.txt"
        three.write_bytes(b"three\n")
        began = time.monotonic()
        second = start(case, profile, "-nosession", "-openSession", one, three)
        rc = second.proc.wait(timeout=30)
        elapsed = time.monotonic() - began
        wait_for(lambda: first.report() is not None and str(three) in first.report().paths(),
                 10, "forwarded multi-file -openSession reached the running instance")
        check(rc == 0 and elapsed < 10,
              f"-openSession multi-file forward is bounded ({elapsed:.1f}s), files arrive as documents")
    finally:
        cleanup(case, instances)

    # ---- scenario writeback-incomplete: a partially read session is never rewritten ----
    case = root / "writebackpartial"
    case.mkdir()
    profile = Profile(case / "profileWP", env)
    profile.write_ini("[MultiInstance]\nMode=1\n")
    present = profile.directory / "present.txt"
    present.write_bytes(b"here\n")
    gone = profile.directory / "gone.txt"
    gone.write_bytes(b"gone\n")
    missing = profile.directory / "missing-disk" / "gone.txt"
    instances = []
    try:
        # seed a real two-file session through the editor itself, then retarget
        # one entry at a file on a "disconnected disk" — a guaranteed valid fixture
        seeder = start(case, profile, present, gone)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        seeder.proc.wait(timeout=25)
        instances.remove(seeder)
        bundle = profile.directory / "partial.xml"
        shutil.copy(profile.session / "session.xml", bundle)
        shutil.rmtree(profile.session)
        gone.unlink()
        content = bundle.read_bytes().replace(str(gone).encode(), str(missing).encode())
        assert str(missing).encode() in content
        bundle.write_bytes(content)
        original_bytes = bundle.read_bytes()
        for stale in case.glob("*.report"):
            stale.unlink()
        loader = start(case, profile, "-nosession", "-openSession", bundle)
        instances.append(loader)
        (case / f"dismiss-{loader.pid}").write_text("d")
        wait_report(loader)
        wait_for(lambda: loader.report() is not None and str(present) in loader.report().paths(),
                 15, "partial session loaded what it could")
        time.sleep(1.0)
        (case / f"quit-{loader.pid}").write_text("q")
        loader.proc.wait(timeout=25)
        instances.remove(loader)
        check(bundle.read_bytes() == original_bytes,
              "writeback: a partially read session keeps its original bytes byte-exact")

        # same-size replacement with a restored mtime: content identity, not metadata
        profile2 = Profile(case / "profileWQ", env)
        profile2.write_ini("[MultiInstance]\nMode=1\n")
        in_session = profile2.directory / "in-session.txt"
        in_session.write_bytes(b"inside\n")
        other = profile2.directory / "other.txt"
        other.write_bytes(b"other\n")
        seeder = start(case, profile2, in_session, other)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        seeder.proc.wait(timeout=25)
        instances.remove(seeder)
        bundle2 = profile2.directory / "bundle2.xml"
        shutil.copy(profile2.session / "session.xml", bundle2)
        shutil.rmtree(profile2.session)
        for stale in case.glob("*.report"):
            stale.unlink()
        loader2 = start(case, profile2, "-nosession", "-openSession", bundle2)
        instances.append(loader2)
        wait_report(loader2)
        wait_for(lambda: loader2.report() is not None and str(in_session) in loader2.report().paths(),
                 15, "replacement-control session loaded")
        # replace: different content, padded to the exact same size, original mtime restored
        stat = bundle2.stat()
        original = bundle2.read_bytes()
        forged = original.replace(b"in-session.txt", b"twoxxxxxxxx.txtttttttt")[:len(original)]
        forged = forged[:len(original)].ljust(len(original), b" ")
        if len(forged) != len(original) or forged == original:
            forged = bytes((b ^ 0x01 if i == 10 else b) for i, b in enumerate(original))
        bundle2.write_bytes(forged)
        import os as _os
        _os.utime(bundle2, ns=(stat.st_atime_ns, stat.st_mtime_ns))
        assert len(forged) == len(original)
        (case / f"quit-{loader2.pid}").write_text("q")
        loader2.proc.wait(timeout=25)
        instances.remove(loader2)
        check(bundle2.read_bytes() == forged,
              "writeback: same-size same-mtime replacement is content-detected and left untouched")
    finally:
        cleanup(case, instances)

    # ---- scenario writeback-selfref: Mode=SessionInInstance, a session dropping its own
    # nested reference is an incomplete read — the exit must never rewrite it losing the link;
    # a fully read control session is written back ----
    case = root / "writebackselfref"
    case.mkdir()
    profile = Profile(case / "profileWS", env)
    profile.write_ini("[MultiInstance]\nMode=1\n\n[GUI]\nsessionExt=mysession\n")
    present = profile.directory / "present.txt"
    present.write_bytes(b"here\n")

    def write_bundle(path, names):
        import xml.etree.ElementTree as ET
        root_el = ET.Element("NotepadPlus")
        views = ET.SubElement(root_el, "Session", activeView="0")
        main = ET.SubElement(views, "mainView", activeIndex="0")
        ET.SubElement(views, "subView", activeIndex="0")
        for name in names:
            ET.SubElement(main, "File", filename=str(profile.directory / name))
        ET.ElementTree(root_el).write(path, encoding="utf-8")

    instances = []
    try:
        # control: a fully read session IS written back on exit
        complete = profile.directory / "complete.mysession"
        write_bundle(complete, ["present.txt"])
        loader = start(case, profile, "-nosession", "-openSession", complete)
        instances.append(loader)
        wait_report(loader)
        wait_for(lambda: loader.report() is not None and str(present) in loader.report().paths(),
                 15, "selfref-control: complete session loaded")
        time.sleep(1.0)
        before = (complete.stat().st_mtime_ns, complete.read_bytes())
        (case / f"quit-{loader.pid}").write_text("q")
        loader.proc.wait(timeout=25)
        instances.remove(loader)
        check(complete.stat().st_mtime_ns != before[0] or complete.read_bytes() != before[1],
              "writeback control: a fully read session is rewritten on exit")

        # protection: the self-referencing entry is dropped, the read is incomplete
        selfref = profile.directory / "selfref.mysession"
        write_bundle(selfref, ["present.txt", "selfref.mysession"])
        original_bytes = selfref.read_bytes()
        for stale in case.glob("*.report"):
            stale.unlink()
        loader2 = start(case, profile, "-nosession", "-openSession", selfref)
        instances.append(loader2)
        wait_report(loader2)
        wait_for(lambda: loader2.report() is not None and str(present) in loader2.report().paths(),
                 15, "selfref: ordinary member loaded, the nested reference skipped")
        rep = loader2.report()
        check(rep is not None and str(selfref) not in rep.paths(),
              "selfref: the session never opens itself as a document")
        time.sleep(1.0)
        (case / f"quit-{loader2.pid}").write_text("q")
        loader2.proc.wait(timeout=25)
        instances.remove(loader2)
        check(selfref.read_bytes() == original_bytes,
              "writeback: a session with a dropped self-reference keeps its original bytes byte-exact")
        check(str(selfref).encode() in selfref.read_bytes(),
              "writeback: the nested reference survives the close")
    finally:
        cleanup(case, instances)

    # ---- scenario modal-bounded: a handoff during a modal dialog is fast and exactly-once ----
    case = root / "modalbounded"
    case.mkdir()
    profile = Profile(case / "profileM", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    corrupt = profile.directory / "corrupt.xml"
    corrupt.write_bytes(b"<NotepadPlus><Session>broken")
    forwarded_file = profile.directory / "forwarded.txt"
    forwarded_file.write_bytes(b"f\n")
    instances = []
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        # drive the interactive session load of a corrupt file: the XML error
        # dialog is modal inside the receiver — the exact reported hang setup
        (case / f"session-open-{primary.pid}").write_text(str(corrupt))
        time.sleep(3.0)  # the error dialog is up now
        began = time.monotonic()
        sender = start(case, profile, forwarded_file)
        rc = sender.proc.wait(timeout=30)
        elapsed = time.monotonic() - began
        check(rc == 0 and elapsed < 10,
              f"handoff during a modal error dialog stays bounded ({elapsed:.1f}s)")
        (case / f"dismiss-{primary.pid}").write_text("d")
        wait_for(lambda: primary.report() is not None and str(forwarded_file) in primary.report().paths(),
                 15, "the forwarded file is processed exactly once after the dialog")
        rep = primary.report()
        check(rep is not None and rep.paths().count(str(forwarded_file)) == 1,
              "the request executed exactly once — no duplicate re-execution")
    finally:
        cleanup(case, instances)

    # ---- scenario sigstop: a frozen first instance never produces a second execution ----
    import signal as _signal
    case = root / "sigstop"
    case.mkdir()
    profile = Profile(case / "profileS", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    file_b = profile.directory / "b.txt"
    file_b.write_bytes(b"b\n")
    instances = []
    stopped = None
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        stopped = primary.pid
        _signal = __import__("signal")
        import os as _os2
        _os2.kill(stopped, _signal.SIGSTOP)
        began = time.monotonic()
        second = start(case, profile, file_b)
        instances.append(second)
        # bounded: no acknowledgement can ever come from a frozen peer, so
        # the sender becomes a full running instance after the single
        # ownership timeout — never 10x30s, never a retransmission. The
        # request itself is not lost: it opens locally, exactly once.
        def second_opened():
            return second.report() is not None and str(file_b) in second.report().paths()
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline and not second_opened():
            time.sleep(0.2)
        elapsed = time.monotonic() - began
        # lower bound too: the frozen peer owns its whole acknowledgement
        # window — giving up early would be the premature-abandon defect
        check(second_opened() and 4 < elapsed < 20,
              f"frozen-peer handoff is bounded ({elapsed:.1f}s) and opens locally exactly once")
        _os2.kill(stopped, _signal.SIGCONT)
        stopped = None
        # the revived peer must DROP the queued copy: its acknowledgement
        # send fails against the long-closed channel — exactly-once
        time.sleep(4.0)
        rep = primary.report()
        check(rep is None or str(file_b) not in rep.paths(),
              "revived first instance drops the unacknowledged request — no duplicate execution")
    finally:
        if stopped is not None:
            try:
                import os as _os3, signal as _sig3
                _os3.kill(stopped, _sig3.SIGCONT)
            except OSError:
                pass
        cleanup(case, instances)

    # ---- scenario biglist: a large forwarded command line stays bounded and exactly-once ----
    case = root / "biglist"
    case.mkdir()
    profile = Profile(case / "profileB", env)
    first_file = profile.directory / "seed.txt"
    first_file.write_bytes(b"seed\n")
    many = []
    for i in range(60):
        f = profile.directory / f"file {i:02d} большой.txt"
        f.write_bytes(f"content {i}\n".encode())
        many.append(f)
    instances = []
    try:
        primary = start(case, profile, first_file)
        instances.append(primary)
        wait_report(primary)
        began = time.monotonic()
        sender = start(case, profile, *many)
        rc = sender.proc.wait(timeout=30)
        elapsed = time.monotonic() - began
        check(rc == 0 and elapsed < 10,
              f"60-file handoff stays bounded ({elapsed:.1f}s)")
        def all_opened():
            rep = primary.report()
            return rep is not None and all(str(f) in rep.paths() for f in many)
        wait_for(all_opened, 60, "all 60 forwarded files opened")
        rep = primary.report()
        check(rep is not None and len(rep.paths()) == len(set(rep.paths())),
              "60-file handoff executed exactly once — no duplicated documents")
    finally:
        cleanup(case, instances)

    # ---- scenario bigwrite: a payload larger than the socket buffer against a frozen peer ----
    case = root / "bigwrite"
    case.mkdir()
    profile = Profile(case / "profileW", env)
    file_a = profile.directory / "a.txt"
    file_a.write_bytes(b"a\n")
    deep = profile.directory
    for part in ("глубокий-каталог-" + "я" * 45, "ещё-глубже-" + "ё" * 45):
        deep = deep / part
    deep.mkdir(parents=True)
    big_file = deep / ("файл-с-очень-длинным-именем-" + "ж" * 45 + ".txt")
    big_file.write_bytes(b"big\n")
    # repetitions of one deep path: the wire payload far exceeds the ~233K
    # socket buffer measured on this host, yet dedup keeps exactly one tab
    encoded = sum(len(os.fsencode(str(big_file))) + 4 for _ in range(650))
    copies = max(650, (240000 // (len(os.fsencode(str(big_file))) + 4)) + 20)
    encoded = sum(len(os.fsencode(str(big_file))) + 4 for _ in range(copies))
    instances = []
    stopped = None
    try:
        primary = start(case, profile, file_a)
        instances.append(primary)
        wait_report(primary)
        stopped = primary.pid
        import os as _os2, signal as _signal2
        _os2.kill(stopped, _signal2.SIGSTOP)
        began = time.monotonic()
        second = start(case, profile, *([big_file] * copies))
        instances.append(second)
        # the write stalls against the frozen peer once the buffer fills —
        # the monotonic deadline must still bound the whole exchange
        def second_opened():
            return second.report() is not None and str(big_file) in second.report().paths()
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline and not second_opened():
            time.sleep(0.3)
        elapsed = time.monotonic() - began
        check(second_opened() and 4 < elapsed < 25,
              f"over-buffer payload ({encoded} bytes) against a frozen peer stays bounded ({elapsed:.1f}s)")
        rep = second.report()
        check(rep is not None and rep.paths().count(str(big_file)) == 1,
              "over-buffer payload opens exactly one document locally — dedup inside one command line")
        _os2.kill(stopped, _signal2.SIGCONT)
        stopped = None
        time.sleep(4.0)
        rep = primary.report()
        check(rep is None or str(big_file) not in rep.paths(),
              "over-buffer partial writes never execute at the revived peer — exactly-once holds")
    finally:
        if stopped is not None:
            try:
                import os as _os3, signal as _sig3
                _os3.kill(stopped, _sig3.SIGCONT)
            except OSError:
                pass
        cleanup(case, instances)

    # ---- scenario writeback-placeholder: kept absent entries survive the writeback ----
    case = root / "writebackkeep"
    case.mkdir()
    profile = Profile(case / "profileK", env)
    profile.write_ini("[MultiInstance]\nMode=1\n[Backup]\nKeepSessionAbsentFileEntries=true\n")
    present = profile.directory / "present.txt"
    present.write_bytes(b"here\n")
    gone = profile.directory / "gone.txt"
    gone.write_bytes(b"gone\n")
    # The absent document lives under a mixed-direction path — Latin, Arabic,
    # angle brackets, Hebrew, digits and Cyrillic — so the writeback proves the
    # stored reference keeps its exact original bytes: the directional isolates
    # of the question's display string are display-only and must never leak
    # into the session file on disk.
    missing = profile.directory / "Test ملفات <b> שלום" / "отсутствует-<1>.txt"
    # In the XML bytes the angle brackets of the name are entity-escaped
    # exactly like the format requires; the raw path is the parse result.
    missing_xml = str(missing).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
    instances = []
    try:
        seeder = start(case, profile, present, gone)
        instances.append(seeder)
        wait_report(seeder)
        (case / f"quit-{seeder.pid}").write_text("q")
        seeder.proc.wait(timeout=25)
        instances.remove(seeder)
        bundle = profile.directory / "keep.xml"
        shutil.copy(profile.session / "session.xml", bundle)
        shutil.rmtree(profile.session)
        gone.unlink()
        content = bundle.read_bytes().replace(str(gone).encode(), missing_xml.encode())
        assert missing_xml.encode() in content
        bundle.write_bytes(content)
        for stale in case.glob("*.report"):
            stale.unlink()
        # positive control: Yes kept the absent entry — the writeback must
        # carry BOTH references, the placeholder is not an incomplete read
        loader = start(case, profile, "-nosession", "-openSession", bundle)
        instances.append(loader)
        (case / f"absent-yes-{loader.pid}").write_text("y")
        wait_report(loader)
        wait_for(lambda: loader.report() is not None and str(present) in loader.report().paths(),
                 20, "placeholder session loaded with the question answered Yes")
        wait_for(lambda: loader.report() is not None and str(missing) in loader.report().paths(),
                 15, "both tabs present — the placeholder for the absent file included")
        time.sleep(1.0)
        before = (bundle.stat().st_mtime_ns, bundle.read_bytes())
        (case / f"quit-{loader.pid}").write_text("q")
        loader.proc.wait(timeout=25)
        instances.remove(loader)
        written = bundle.read_bytes()
        check(bundle.stat().st_mtime_ns != before[0] or written != before[1],
              "writeback: the completely read session file is actually rewritten on exit")
        check(str(present).encode() in written and missing_xml.encode() in written,
              "writeback: a kept absent placeholder survives — both references in the XML")
        check(b"\xe2\x81\xa6" not in written and b"\xe2\x81\xa9" not in written,
              "writeback: the mixed-direction reference is byte-exact — no directional isolates leak to disk")
        import xml.etree.ElementTree as ET
        entries = ET.fromstring(written).findall("./Session/mainView/File")
        check(any(entry.get("filename") == str(missing) for entry in entries),
              "writeback: valid XML with the exact absent path as a plain attribute")
        check(present.read_bytes() == b"here\n",
              "writeback: the user files themselves are never touched")

        # defect 3: external bytes written DURING the load question are never clobbered
        profile2 = Profile(case / "profileK2", env)
        profile2.write_ini("[MultiInstance]\nMode=1\n[Backup]\nKeepSessionAbsentFileEntries=true\n")
        bundle2 = profile2.directory / "keep2.xml"
        shutil.copy(bundle, bundle2)
        original2 = bundle2.read_bytes()
        loader2 = start(case, profile2, "-nosession", "-openSession", bundle2)
        instances.append(loader2)
        # wait for the question to appear: the load is inside the modal ask
        trigger = case / f"absent-yes-{loader2.pid}"
        time.sleep(4.0)
        # the user (or another program) edits the XML while the question is open
        external = b"<!-- external during load -->" + original2
        bundle2.write_bytes(external)
        trigger.write_text("y")
        wait_report(loader2)
        wait_for(lambda: loader2.report() is not None and str(present) in loader2.report().paths(),
                 20, "second loader finished the load after Yes")
        time.sleep(1.0)
        (case / f"quit-{loader2.pid}").write_text("q")
        loader2.proc.wait(timeout=25)
        instances.remove(loader2)
        check(bundle2.read_bytes() == external,
              "writeback: external edit written during the load question is never clobbered")
    finally:
        cleanup(case, instances)

    if failures:
        raise RuntimeError(f"{len(failures)} multi-instance checks failed: {failures}")
    print("PASS multi-instance: mono handoff, activation, repeat-open, cwd/unicode resolution, dirty preservation, recovery, explicit keys, separate profiles, race, server death, preference modes")


def main():
    scratch = work
    scratch.mkdir(parents=True, exist_ok=True)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with tempfile.TemporaryDirectory(prefix="multi-instance-", dir=scratch) as temp:
        root = Path(temp)
        env, runtime, bus = private_desktop.prepare(root)
        env.update(QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="generic", XDG_CURRENT_DESKTOP="generic")
        subprocess.run([preview / "run.sh", "--build-only"], env=env, check=True)
        scintilla = preview.parent / "scintilla"
        probe = root / "libmulti-instance-probe.so"
        subprocess.run(["c++", "-std=c++20", "-fPIC", "-shared", "-Wall", "-Wextra", "-DSCINTILLA_QT=1",
                        "-I" + str(scintilla / "qt/ScintillaEditBase"), "-I" + str(scintilla / "include"),
                        "-I" + str(scintilla / "src"), "-I" + str(preview.parent / "lexilla/include"),
                        "-I" + str(preview.parent / "lexilla/lexlib"),
                        "-I" + str(preview.parent / "PowerEditor/src"),
                        str(preview / "tests/multi-instance.cpp"), "@" + str(work / "qt-widgets.flags"),
                        "-o", probe], env=env, check=True)
        env["LD_PRELOAD"] = probe.name
        env["LD_LIBRARY_PATH"] = str(root) + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
        try:
            exercise(root, env)
        finally:
            private_desktop.stop(bus)
            private_desktop.release(runtime)


if __name__ == "__main__":
    main()
