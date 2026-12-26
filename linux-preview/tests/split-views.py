"""Exercise two-pane editing and sessions through the real Linux editor on a private Xvfb."""

from pathlib import Path
import sys
from xml.etree import ElementTree

sys.dont_write_bytecode = True
import sessions
from x11_keys import native_keycode


keeper = "keeper.txt"
shared = "общий.txt"
manual = "две области.xml"
draft_bytes = "draft 0123456789 — между панелями".encode()
named_edit = b" + unsaved session edit"
original = b"".join(f"shared line {line:03d}\n".encode() for line in range(450))


def profile_at(root, env, name):
    profile = sessions.Profile(root / name, env)
    (profile.directory / keeper).write_bytes(b"needle left\n")
    (profile.directory / shared).write_bytes(original)
    return profile


def entries(path):
    session = ElementTree.parse(path).find("Session")
    assert session is not None and session.get("activeView") == "1", path
    panes = [session.find(tag) for tag in ("mainView", "subView")]
    return session, [(int(pane.get("activeIndex")), pane.findall("File")) for pane in panes]


def selection(entry):
    return int(entry.get("startPos")), int(entry.get("endPos"))


def check_xml(profile):
    document, [(left_active, left), (right_active, right)] = entries(profile.session / "session.xml")
    assert document.get("linuxSnapshotVersion") == "2"
    assert [Path(row.get("filename")).name for row in left[:2]] == [keeper, shared]
    assert len(left) == 3 and len(right) == 2 and (left_active, right_active) == (1, 1)
    assert [selection(row) for row in (left[1], right[0], left[2], right[1])] == [(26, 4), (7, 24), (3, 9), (11, 2)]
    assert [int(row.get("firstVisibleLine")) for row in (left[1], right[0])] == [43, 96]
    for a, b, data in ((left[1], right[0], original + named_edit), (left[2], right[1], draft_bytes)):
        assert a.get("filename") == b.get("filename")
        assert a.get("linuxId") and a.get("linuxId") == b.get("linuxId")
        backup = a.get("backupFilePath")
        assert backup and backup == b.get("backupFilePath") and Path(backup).name == backup
        assert (profile.session / backup).read_bytes() == data
    assert left[1].get("backupFilePath") != left[2].get("backupFilePath")

    _, [(left_active, left), (right_active, right)] = entries(profile.directory / manual)
    assert [Path(row.get("filename")).name for row in left] == [keeper, shared]
    assert [Path(row.get("filename")).name for row in right] == [shared]
    assert (left_active, right_active) == (1, 0)
    assert [selection(row) for row in (left[1], right[0])] == [(26, 4), (7, 24)]
    assert [int(row.get("firstVisibleLine")) for row in (left[1], right[0])] == [43, 96]
    assert all(not row.get("backupFilePath") for row in left + right)


def exercise(root, env):
    # xdotool synthesizes Alt+F8 by name on some XKB maps. Send the unmodified physical key.
    env = dict(env, NPP_SPLIT_TEST_DISPLAY=env["DISPLAY"], NPP_SPLIT_F8=str(native_keycode(env["DISPLAY"], 0xFFC5)))
    args = sys.argv[1:]
    if args not in ([], ["--ui"], ["--sessions"]):
        raise SystemExit("use --ui or --sessions")
    if args != ["--sessions"]:
        transfers = profile_at(root, env, "transfers")
        transfers.run("transfer", "-nosession", keeper)
        print("PASS transfer and clone, repeated commands, F8, independent selection and scrolling, shared Undo/Redo and close", flush=True)
        io = profile_at(root, env, "file-io")
        io.run("file-io", "-nosession", keeper, shared)
        assert (io.directory / shared).read_bytes() == original
        assert (io.directory / "новое имя.txt").read_bytes() == b"externally replaced text\n"
        print("PASS read-only, independent and synchronized zoom, shared path, language, dirty captions, Save As, Ctrl+S, reload and original disk bytes", flush=True)
        copyopen = profile_at(root, env, "copy-open")
        copyopen.run("copy-open", "-nosession", keeper, shared)
        assert (copyopen.directory / "copy1.txt").read_bytes().startswith(original[:20])
        assert (copyopen.directory / "copy2.txt").read_bytes().endswith(b" edit2")
        print("PASS Save a Copy As: plain copy never redirects, Shift at confirm opens and activates the copy, cancel/collision/overwrite/write-failure guards", flush=True)
        race = profile_at(root, env, "overwrite-race")
        race.run("overwrite-race", "-nosession", keeper, shared)
        assert (race.directory / "copyrace.txt").read_bytes() == b"CHANGED-RACE\n"
        assert (race.directory / "sarace.txt").read_bytes() == b"CHANGED-RACE\n"
        assert (race.directory / "newrace.txt").read_bytes() == b"CHANGED-RACE\n"
        print("PASS overwrite race: substitution during the overwrite question refuses without data loss for copy, Save As and new document, shift latch and final cancel", flush=True)
        selfsave = profile_at(root, env, "saveas-self")
        (selfsave.directory / "original.txt").write_bytes(b"SELF-ORIG\n")
        ini = Path(selfsave.env["XDG_CONFIG_HOME"]) / "kuspad-plus-plus" / "kuspad-plus-plus.ini"
        ini.parent.mkdir(parents=True, exist_ok=True)
        ini.write_text("[Backup]\nOnSave=2\n")
        selfsave.run("saveas-self", "-nosession", "original.txt")
        backups = [p for d in ("nppBackup", "nppBackup-saved") for p in ((selfsave.directory / d).glob("original.txt.*.bak") if (selfsave.directory / d).exists() else [])]
        assert any(path.read_bytes() == b"SELF-ORIG\n" for path in backups), [str(p) for p in backups]
        assert (selfsave.directory / "original.txt").read_bytes() == b"SELF-FOREIGN\n"
        print("PASS same-path Save As: exactly one overwrite question, confirm writes with the usual backup, decline keeps bytes/dirty/undo, substitution refused, external change surfaces the warning, backup-failure substitution refused atomically", flush=True)
        filters = profile_at(root, env, "save-filters")
        filters.run("save-filters", "-nosession")
        for written in ("barename.txt", "manual.xyz", "noext", "reext.txt", "prog.cpp",
                "файл.tar.gz", "файлбез.txt", "copyext.txt"):
            assert (filters.directory / written).exists(), written
        assert not (filters.directory / "noext.txt").exists()
        assert not (filters.directory / "manual.xyz.txt").exists()
        assert not (filters.directory / "prog.txt").exists()
        assert (filters.directory / "exists.txt").read_bytes() == b"SEED\n"
        assert (filters.directory / "racext.txt").read_bytes() == b"RACE-FOREIGN\n"
        print("PASS save filters: real type list, append extension checkbox persisted, manual/dotted/unicode names, filter-switch replacement, exactly one overwrite, decline/race guards, shift copy", flush=True)
        draft = profile_at(root, env, "copy-draft")
        draft.run("copy-draft", "-nosession")
        print("PASS empty source draft with redo history survives the shift-opened copy", flush=True)
        batch = profile_at(root, env, "batch")
        (batch.directory / shared).write_bytes(b"needle shared\n")
        batch.run("batch", "-nosession", keeper, shared)
        assert (batch.directory / keeper).read_bytes() == b"needle! left\n"
        assert (batch.directory / shared).read_bytes() == b"needle! shared\n"
        assert (batch.directory / "одна запись.txt").read_bytes() == b"one save for both views"
        print("PASS Find/Replace/Save All across two files and three tabs, one undo per file, surviving untitled search result, Cancel/Yes and one Save As for a clone", flush=True)
    if args != ["--ui"]:
        profile = profile_at(root, env, "sessions")
        profile.run("session-prepare", keeper, shared)
        assert (profile.directory / shared).read_bytes() == original
        check_xml(profile)
        profile.run("session-restore")
        fresh = profile_at(root, dict(env, NPP_MANUAL_SESSION=str(profile.directory / manual)), "import")
        fresh.run("session-import", "-nosession")
        assert (profile.directory / shared).read_bytes() == original
        print("PASS automatic recovery of cloned named and untitled edits, independent selections and scroll positions, two-pane manual XML import and export", flush=True)


if __name__ == "__main__":
    sessions.main(exercise=exercise, probe_source=Path(__file__).with_suffix(".cpp"))
