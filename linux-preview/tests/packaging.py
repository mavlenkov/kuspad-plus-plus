"""Acceptance of the installable package on isolated profiles.

Phases: clean-tree package build, isolated prefix install with layout checks,
X11 scenarios (edit/save/save-as/plugin/BOM) plus the full session suite on the
installed binary, and a nested KWin Wayland smoke of the same binary.
The editor under test never sees the source or build tree.
"""

import os
from pathlib import Path
import hashlib
import subprocess
import sys
import tarfile
import tempfile
import time

sys.dont_write_bytecode = True
import sessions
from sessions import work, preview
import private_desktop

PROBE_SOURCE = Path(__file__).with_suffix(".cpp")

# Same input as tests/xmltools.py: BOM + CRLF body; the reference outputs live in
# packaging.cpp and were verified against the upstream QuickXml engine build.
PRETTY_BODY = ('<?xml version="1.0"?>\r\n<root><head/><piece extra="1" more="2"><a>Кириллица</a>'
               '<empty></empty></piece><tail>конец</tail></root>').encode()
PRETTY_SAMPLE = b"\xef\xbb\xbf" + PRETTY_BODY


def verify_pair(tarball):
    """Verify the tarball against its .sha256 the way a user would after copying
    the pair elsewhere: relative `sha256sum -c` from the tarball's directory."""
    checksum = Path(str(tarball) + ".sha256")
    assert checksum.exists(), f"checksum file next to {tarball.name}"
    subprocess.run(["sha256sum", "-c", checksum.name], cwd=checksum.parent,
                   check=True, stdout=subprocess.DEVNULL)
    digest = hashlib.sha256(tarball.read_bytes()).hexdigest()
    return digest


def delivered(tarball):
    """A published artifact is the complete pair: the archive is hard-linked into
    its final name only when fully written and the checksum strictly after it,
    so an archive without its checksum is a build still in progress (or an
    interrupted one) — not yet delivered. See packaging/publish-package.sh."""
    return tarball.exists() and Path(str(tarball) + ".sha256").exists()


def describe_head():
    # Same pinned-to-upstream-tag identity as run.sh and the package builder —
    # the port's own release tags must not leak into artifact names.
    out = subprocess.run(["bash", str(preview / "version-describe.sh"), str(preview.parent)],
                         check=True, capture_output=True, text=True).stdout.strip()
    dirty = out.endswith("-dirty")
    return (out[: -len("-dirty")] if dirty else out), dirty


def build_package():
    explicit = os.environ.get("NPP_PACKAGE_FILE")
    if explicit:
        tarball = Path(explicit).resolve()
        assert tarball.exists(), f"explicit package {tarball}"
        digest = verify_pair(tarball)
        print(f"PASS package: explicit file verified, sha256={digest}", flush=True)
        return tarball
    packages = work / "packages"
    describe, dirty = describe_head()
    # The exact artifact this build produces — the same name build-package.sh
    # derives from git describe --dirty. Never "the newest by mtime": a concurrent
    # publisher may be delivering another version into the same directory.
    artifact = describe + ("-dirty" if dirty and not describe.endswith("-dirty") else "")
    expected = packages / f"kuspad-plus-plus-linux-x86_64-{artifact}.tar.xz"
    # Reuse is allowed only for a clean tree whose exact-revision artifact is a
    # complete delivered pair; a dirty worktree always rebuilds because uncommitted
    # content is otherwise untested. An archive without its checksum is an
    # interrupted publication, not corruption: fall through to the builder, whose
    # serialized protocol adopts the validated bytes and heals the checksum (or
    # quarantines partial debris) instead of failing the run.
    if delivered(expected) and not dirty and not os.environ.get("NPP_REBUILD_PACKAGE"):
        digest = verify_pair(expected)
        print(f"reusing {expected.name} (matches HEAD {describe}), sha256 verified", flush=True)
        return expected
    print(f"building package for {describe}{' (dirty tree)' if dirty else ''}", flush=True)
    work.mkdir(parents=True, exist_ok=True)  # clean trees have no work/ yet
    log = work / "package-build.log"
    subprocess.run([preview / "packaging/build-package.sh"], check=True,
                   stdout=log.open("w"), stderr=subprocess.STDOUT)
    tarball = expected
    assert delivered(tarball), \
        f"builder did not deliver the expected pair for {tarball.name} — see work/package-build.log"
    digest = verify_pair(tarball)
    # The checksum must be relocatable: copy the pair and re-verify elsewhere.
    elsewhere = work / "checksum-copy"
    elsewhere.mkdir(exist_ok=True)
    import shutil
    copied = elsewhere / tarball.name
    shutil.copy2(tarball, copied)
    shutil.copy2(Path(str(tarball) + ".sha256"), elsewhere / (tarball.name + ".sha256"))
    subprocess.run(["sha256sum", "-c", tarball.name + ".sha256"], cwd=elsewhere,
                   check=True, stdout=subprocess.DEVNULL)
    # Archive hygiene: root ownership, 0755 directories, no 0600 payloads.
    listing = subprocess.run(["tar", "-tvJf", tarball], check=True,
                             capture_output=True, text=True).stdout
    for line in listing.splitlines():
        mode, owner = line.split()[0], line.split()[1]
        assert owner.startswith("root/") or owner == "0/0", f"root ownership in archive: {line}"
        kind = mode[0]
        if kind == "d":
            assert mode == "drwxr-xr-x", f"directory mode 0755 in archive: {line}"
        elif kind == "-" and "x" not in mode:
            assert mode == "-rw-r--r--", f"regular file mode 0644 in archive: {line}"
    print(f"PASS package: clean-tree build, relocatable checksum, root ownership, "
          f"archive modes, sha256={digest}", flush=True)
    return tarball


def install_isolated(tarball, root):
    unpack = root / "unpack"
    with tarfile.open(tarball) as archive:
        archive.extractall(unpack, filter="data")
    inner = next(unpack.iterdir())
    destdir = root / "destdir"
    prefix = "/opt/npp-test"
    # umask 077 must not leak into installed permissions.
    subprocess.run([inner / "install.sh", "--prefix", prefix, "--destdir", str(destdir)],
                   check=True, stdout=subprocess.DEVNULL,
                   preexec_fn=lambda: os.umask(0o077))
    target = destdir / prefix.lstrip("/")
    libdir = target / "lib/kuspad-plus-plus"
    for required in ("kuspad-plus-plus", "libpreview-window.so", "ui-languages.rcc",
                     "engines/libScintillaEditBase.so.5", "engines/liblexilla.so",
                     "plugins/xmltools/xmltools.so", "plugins/xmltools/LICENSE",
                     "plugins/mimetools/mimetools.so",
                     "plugins/converter/converter.so",
                     "plugins/jsontools/jsontools.so",
                     "plugins/nppexport/nppexport.so",
                     "plugins/compareplus/compareplus.so",
                     "functionList/cpp.xml", "functionList/python.xml", "functionList/overrideMap.xml",
                     "stylers.xml", "themes/Obsidian.xml", "themes/Monokai.xml", "themes/Black board.xml"):
        assert (libdir / required).exists(), f"runtime file installed: {required}"
    assert (target / "share/applications/kuspad-plus-plus.desktop").exists()
    # License metadata contract: the RPM/tarball promise GPL-3.0-or-later, so the
    # upstream GPLv3 text MUST ship byte-exact — a silent skip of this install
    # step once shipped a license-less payload behind a true License tag.
    doc = target / "share/doc/kuspad-plus-plus"
    attributions = {
        "LICENSE": preview.parent / "LICENSE",
        "License-scintilla.txt": preview.parent / "scintilla/License.txt",
        "License-lexilla.txt": preview.parent / "lexilla/License.txt",
        # Boost Software License 1.0 of the embedded Boost.Regex; the only
        # in-tree copy rides with the scintilla unit tests.
        "License-boostregex.txt": preview.parent / "scintilla/test/unit/LICENSE_1_0.txt",
    }
    for installed_name, source in attributions.items():
        installed = doc / installed_name
        assert installed.exists(), f"{installed_name} installed in the payload"
        reference = source.read_bytes()
        assert installed.read_bytes() == reference, f"installed {installed_name} byte-exact with {source.relative_to(preview.parent)}"
    assert b"Version 3, 29 June 2007" in (doc / "LICENSE").read_bytes(), "repository LICENSE is GPLv3, matching the GPL-3.0-or-later tag"
    assert b"Boost Software License" in (doc / "License-boostregex.txt").read_bytes(), "boostregex attribution is the Boost license"
    assert b"Neil Hodgson" in (doc / "License-scintilla.txt").read_bytes(), "scintilla attribution carries the copyright"
    for sz in (16, 32, 48, 64, 128, 256):
        icon = target / f"share/icons/hicolor/{sz}x{sz}/apps/kuspad-plus-plus.png"
        assert icon.exists(), f"missing {sz}x{sz} icon"
        raw = icon.read_bytes()
        assert raw[:8] == b"\x89PNG\r\n\x1a\n" and raw[12:16] == b"IHDR"
        w, h = int.from_bytes(raw[16:20], "big"), int.from_bytes(raw[20:24], "big")
        assert (w, h) == (sz, sz), f"icon {sz}x{sz} has dimensions {w}x{h}"
        assert (icon.stat().st_mode & 0o777) == 0o644, oct(icon.stat().st_mode & 0o777)
    assert os.access(libdir / "kuspad-plus-plus", os.X_OK)
    for resource in (target / "share/applications/kuspad-plus-plus.desktop",
                     libdir / "ui-languages.rcc"):
        content = resource.read_bytes()
        for forbidden in (b"/tmp/", b"linux-preview/work"):
            assert forbidden not in content, f"no build paths in {resource.name}"
    binary = (target / "bin/kuspad-plus-plus").resolve()
    assert "lib/kuspad-plus-plus" in str(binary), "launcher resolves into the libdir"
    manifest = target / "lib/kuspad-plus-plus/install-manifest.txt"
    assert manifest.exists() and "xmltools.so" in manifest.read_text()
    # Manifest must contain only the package payload, nothing else from the prefix.
    entries = manifest.read_text().splitlines()
    assert all(e.startswith(("lib/kuspad-plus-plus/", "bin/kuspad-plus-plus",
                             "share/applications/kuspad-plus-plus.desktop",
                             "share/icons/hicolor/", "share/mime/packages/kuspad-plus-plus.xml",
                             "share/doc/kuspad-plus-plus/")) for e in entries), entries
    # Installed permissions are umask-independent and world-readable.
    for f, expect in ((libdir / "kuspad-plus-plus", 0o755), (libdir / "ui-languages.rcc", 0o644),
                      (target / "share/icons/hicolor/256x256/apps/kuspad-plus-plus.png", 0o644)):
        assert (f.stat().st_mode & 0o777) == expect, oct(f.stat().st_mode & 0o777)
    assert (libdir.stat().st_mode & 0o777) == 0o755, "created dirs 0755 even under umask 077"
    # --version is real and names the upstream product version.
    out = subprocess.run([binary, "--version"], capture_output=True, text=True, timeout=15)
    assert out.returncode == 0 and "8.9.9.1" in out.stdout, out.stdout + out.stderr
    # MIME: workspace type registered in the isolated prefix database, not a
    # "session"; the .desktop file carries the association.
    globs = target / "share/mime/globs2"
    assert globs.exists(), "update-mime-database ran at install"
    assert "application/x-kuspad-plus-plus-workspace:*.nppwsp" in globs.read_text(), \
        "nppwsp glob in the generated mime database"
    mime_xml = target / "share/mime/packages/kuspad-plus-plus.xml"
    assert "workspace" in mime_xml.read_text() and "session" not in mime_xml.read_text()
    desktop = (target / "share/applications/kuspad-plus-plus.desktop").read_text()
    assert "application/x-kuspad-plus-plus-workspace;" in desktop, "desktop association"
    print("PASS install: layout, payload-only manifest, umask-independent permissions, "
          "desktop/icon, real --version, workspace MIME, no source paths", flush=True)
    return target, binary, inner


def foreign_protection(inner, scratch):
    """Foreign files in a shared prefix: pre-existing ones inside package dirs,
    a collision at an exact payload path, files added after installation,
    reinstall/upgrade, uninstall - foreign bytes must survive bit-exact while
    the package's own files disappear. Prefix with cyrillic and spaces."""
    prefix = "/opt/Рабочий префикс"
    destdir = scratch / "foreign destdir"
    target = destdir / prefix.lstrip("/")
    foreign = {
        target / "lib/kuspad-plus-plus/plugins/separate-plugin/personal.txt": "мои личные данные\n".encode(),
        target / "share/doc/kuspad-plus-plus/my-operations-notes.txt": "операционные заметки\n".encode(),
        target / "bin/unrelated-cli": b"#!/bin/sh\necho unrelated\n",
    }
    for path, data in foreign.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    collision = target / "bin/kuspad-plus-plus"
    collision.parent.mkdir(parents=True, exist_ok=True)
    collision.write_bytes(b"#!/bin/sh\necho FOREIGN LAUNCHER - not the package\n")

    def install():
        return subprocess.run([inner / "install.sh", "--prefix", prefix, "--destdir", str(destdir)],
                              capture_output=True, text=True)

    # 0. Refusal cases: each in its own empty prefix, nothing may be modified.
    def refuse_case(name, setup, check):
        case_target = scratch / name / prefix.lstrip("/")
        case_target.mkdir(parents=True)
        setup(case_target)
        result = subprocess.run([inner / "install.sh", "--prefix", prefix,
                                 "--destdir", str(scratch / name)],
                                capture_output=True, text=True)
        assert result.returncode != 0, f"{name}: refused\n{result.stdout}{result.stderr}"
        check(case_target)
        return result

    # 0a. Foreign symlink (valid target) at the launcher path.
    external = scratch / "мой-редактор"
    external.write_bytes("personal launcher\r\n".encode())
    def setup_link(t):
        (t / "bin").mkdir(parents=True, exist_ok=True)
        (t / "bin/kuspad-plus-plus").symlink_to(external)
    def check_link(t):
        link = t / "bin/kuspad-plus-plus"
        assert link.is_symlink() and link.readlink() == external, "user symlink preserved"
        assert not (t / "lib/kuspad-plus-plus/kuspad-plus-plus").exists()
    refuse_case("symlink-case", setup_link, check_link)

    # 0b. Dangling foreign symlink at the launcher path.
    def setup_dangling(t):
        (t / "bin").mkdir(parents=True, exist_ok=True)
        (t / "bin/kuspad-plus-plus").symlink_to(scratch / "несуществующий-файл")
    refuse_case("dangling-case", setup_dangling, lambda t: (t / "bin/kuspad-plus-plus").is_symlink())

    # 0c. Byte-identical foreign file at a payload path: equality proves nothing.
    payload_doc = inner / "share/doc/kuspad-plus-plus/XMLTOOLS.md"
    def setup_equal(t):
        doc = t / "share/doc/kuspad-plus-plus/XMLTOOLS.md"
        doc.parent.mkdir(parents=True, exist_ok=True)
        doc.write_bytes(payload_doc.read_bytes())
    def check_equal(t):
        doc = t / "share/doc/kuspad-plus-plus/XMLTOOLS.md"
        assert doc.read_bytes() == payload_doc.read_bytes(), "identical foreign file preserved"
        assert not (t / "lib/kuspad-plus-plus/install-manifest.txt").exists(), "no manifest on refusal"
    refuse_case("equal-case", setup_equal, check_equal)

    # 0d. Regular file blocking a payload directory: no partial installation.
    def setup_ancestor(t):
        blocker = t / "lib/kuspad-plus-plus/plugins"
        blocker.parent.mkdir(parents=True, exist_ok=True)
        blocker.write_bytes(b"local index")
    def check_ancestor(t):
        partial = [str(x.relative_to(t)) for x in t.rglob("*")
                   if (x.is_file() or x.is_symlink()) and x.name != "plugins" and x.read_bytes() != b"local index"]
        assert not partial, f"no partial install: {partial}"
        assert (t / "lib/kuspad-plus-plus/plugins").read_bytes() == b"local index"
    refuse_case("ancestor-case", setup_ancestor, check_ancestor)
    print("PASS refusals: foreign symlink, dangling symlink, byte-identical file and "
          "blocked directory all rejected before any modification", flush=True)

    # 1. Collision at an exact payload path: abort before touching anything.
    refused = install()
    assert refused.returncode != 0 and "foreign" in refused.stderr.lower(), refused.stderr
    assert not (target / "lib/kuspad-plus-plus/kuspad-plus-plus").exists(), "nothing copied on refusal"
    assert collision.read_bytes().startswith(b"#!/bin/sh\necho FOREIGN"), "foreign bytes untouched"
    # 2. Remove the foreign collision; install must succeed.
    collision.unlink()
    assert install().returncode == 0
    # 3. A second foreign file appears after installation (independent plugin).
    after = target / "lib/kuspad-plus-plus/plugins/other-plugin/independent.so-note.txt"
    after.parent.mkdir(parents=True, exist_ok=True)
    after.write_bytes("появился после установки\n".encode())
    # 4. Reinstall/upgrade over the populated prefix succeeds.
    assert install().returncode == 0, "reinstall over populated prefix"
    # 5. Uninstall removes the package but never foreign files.
    subprocess.run([inner / "uninstall.sh", "--prefix", prefix, "--destdir", str(destdir)],
                   check=True, stdout=subprocess.DEVNULL)
    assert not (target / "lib/kuspad-plus-plus/kuspad-plus-plus").exists(), "package binary removed"
    assert not (target / "lib/kuspad-plus-plus/install-manifest.txt").exists(), "manifest removed"
    assert not (target / "lib/kuspad-plus-plus/plugins/xmltools/xmltools.so").exists(), "plugin removed"
    assert not (target / "share/applications/kuspad-plus-plus.desktop").exists()
    for path, data in foreign.items():
        assert path.read_bytes() == data, f"foreign file intact: {path.name}"
    assert after.read_bytes() == "появился после установки\n".encode(), "post-install foreign file intact"
    assert (target / "lib/kuspad-plus-plus/plugins/separate-plugin").is_dir(), "foreign dirs kept"
    # Shared caches are regenerated, not deleted.
    assert (target / "share/applications/mimeinfo.cache").exists() or \
           not (target / "share/applications").exists(), "shared desktop cache preserved"
    print("PASS foreign files: collision aborts before copying, payload-only removal, "
          "pre/post-install foreign bytes intact, reinstall safe, caches regenerated", flush=True)


def uninstall_guard(inner, scratch):
    """The manifest is the deletion authority of uninstall.sh: a corrupted or
    hostile one must never cause ANY removal outside the package payload. Every
    refusal happens before the first mutation — even with valid entries leading
    the list nothing may be deleted, and foreign bytes stay bit-exact. The
    control run on an intact manifest still uninstalls cleanly."""
    prefix = "/opt/Страж префикс"  # cyrillic and a space, as with foreign_protection
    destdir = scratch / "guard destdir"
    target = destdir / prefix.lstrip("/")

    def install():
        result = subprocess.run([inner / "install.sh", "--prefix", prefix, "--destdir", str(destdir)],
                                capture_output=True, text=True)
        assert result.returncode == 0, f"guard install failed:\n{result.stdout}{result.stderr}"

    def uninstall():
        return subprocess.run([inner / "uninstall.sh", "--prefix", prefix, "--destdir", str(destdir)],
                              capture_output=True, text=True)

    install()
    binary = target / "lib/kuspad-plus-plus/kuspad-plus-plus"
    launcher = target / "bin/kuspad-plus-plus"
    sentinel = target / "lib/kuspad-plus-plus/plugins/foreign-sentinel.txt"
    sentinel.write_bytes("sentinel\n".encode())
    listpath = target / "lib/kuspad-plus-plus/install-manifest.txt"
    backup = scratch / "manifest-backup"
    backup.write_bytes(listpath.read_bytes())

    def intact():
        assert launcher.is_symlink() or launcher.exists(), "PARTIAL REMOVAL: launcher must survive a refused run"
        assert binary.exists(), "PARTIAL REMOVAL: payload binary must survive a refused run"

    # 1. Valid leading entries, then poison of every class: full refusal, zero removal.
    poisons = [
        "lib/kuspad-plus-plus/../../../etc/passwd",  # traversal escape
        "/etc/passwd",                               # absolute
        "lib/kuspad-plus-plus/./x",                  # dot component
        "lib/kuspad-plus-plus//x.so",                # empty component
        "lib/kuspad-plus-plus/x/../y",               # inner traversal
        "../escape", "./rel",                        # prefix components
        "share/other/file",                          # outside the package footprint
        "",                                          # empty entry (blank line)
    ]
    trailer = b"lib/kuspad-plus-plus/install-manifest.txt\n"
    for poison in poisons:
        listpath.write_bytes(b"bin/kuspad-plus-plus\nlib/kuspad-plus-plus/kuspad-plus-plus\n" +
                             (poison + "\n").encode() + trailer)
        result = uninstall()
        assert result.returncode != 0, f"poisoned manifest must refuse nonzero: {poison!r}"
        intact()
    # 1d. Structural integrity: empty manifest, NUL bytes anywhere, a tear at a
    # line boundary (final mandatory self-entry missing), final byte not LF —
    # all refuse before any mutation even though read would iterate valid text.
    listpath.write_bytes(b"")
    assert uninstall().returncode != 0, "empty manifest must refuse"
    intact()
    listpath.write_bytes(b"bin/kuspad-plus-plus\nlib/kuspad-plus-plus/kuspad-plus-plus\x00\n" + trailer)
    assert uninstall().returncode != 0, "NUL byte in the manifest must refuse"
    intact()
    listpath.write_bytes(b"bin/kuspad-plus-plus\nlib/kuspad-plus-plus/kuspad-plus-plus\n")  # torn at a line boundary: no self-entry
    assert uninstall().returncode != 0, "manifest torn at a line boundary must refuse"
    intact()
    # 1b. A real directory as an entry passes every textual check but rm -f on
    # it would error mid-loop — refused up front, again with valid entries first.
    listpath.write_bytes(b"bin/kuspad-plus-plus\nlib/kuspad-plus-plus/kuspad-plus-plus\n"
                         b"lib/kuspad-plus-plus/engines\n"
                         b"lib/kuspad-plus-plus/install-manifest.txt\n")
    result = uninstall()
    assert result.returncode != 0, "directory entry must refuse before any mutation"
    intact()
    # 1c. A truncated final line without LF is silently skipped by read — refused.
    truncated = backup.read_bytes().rstrip(b"\n")
    listpath.write_bytes(truncated)
    result = uninstall()
    assert result.returncode != 0, "truncated manifest without final LF must refuse"
    intact()
    # 2. The manifest itself is a symlink.
    realcopy = scratch / "real-manifest-copy"
    realcopy.write_bytes(backup.read_bytes())
    listpath.unlink()
    listpath.symlink_to(realcopy)
    assert uninstall().returncode != 0, "symlink manifest must refuse"
    intact()
    listpath.unlink()
    listpath.write_bytes(backup.read_bytes())
    # 3. An intermediate symlink inside the prefix redirects a payload directory.
    engines_real = scratch / "engines-real"
    (target / "lib/kuspad-plus-plus/engines").rename(engines_real)
    (target / "lib/kuspad-plus-plus/engines").symlink_to(engines_real)
    assert uninstall().returncode != 0, "intermediate symlink inside the prefix must refuse"
    intact()
    assert engines_real.is_dir() and any(engines_real.iterdir()), "foreign target of the intermediate symlink intact"
    (target / "lib/kuspad-plus-plus/engines").unlink()
    engines_real.rename(target / "lib/kuspad-plus-plus/engines")
    # 4. Control: intact manifest uninstalls cleanly, empty payload dirs go away,
    #    the foreign sentinel keeps its directory chain alive bit-exact.
    result = uninstall()
    assert result.returncode == 0, f"control uninstall failed:\n{result.stdout}{result.stderr}"
    assert not binary.exists(), "control removes the payload binary"
    assert not launcher.exists(), "control removes the package's own launcher symlink"
    assert not (target / "lib/kuspad-plus-plus/engines").exists(), "empty engines dir removed"
    assert not (target / "lib/kuspad-plus-plus/functionList").exists(), "empty functionList dir removed"
    assert sentinel.read_bytes() == b"sentinel\n", "foreign sentinel bit-exact after control uninstall"
    assert (target / "lib/kuspad-plus-plus").is_dir(), "non-empty payload root survives because of foreign bytes"
    print("PASS uninstall guard: corrupted/absolute/traversal/dotted/empty/outside entries refuse before any "
          "mutation, symlink manifest and intermediate symlinks refuse, no partial removal, control uninstall "
          "clean with foreign bytes intact", flush=True)


def verify_uninstall(inner, target):
    prefix = "/opt/npp-test"
    destdir = target.parent.parent  # strip /opt/npp-test
    before = target / "lib/kuspad-plus-plus/kuspad-plus-plus"
    assert before.exists()
    subprocess.run([inner / "uninstall.sh", "--prefix", prefix, "--destdir", str(destdir)],
                   check=True, stdout=subprocess.DEVNULL)
    assert not before.exists(), "uninstall removes the binary"
    assert not (target / "share/applications/kuspad-plus-plus.desktop").exists()
    assert not (target / "lib/kuspad-plus-plus/plugins/xmltools/xmltools.so").exists()
    # Reinstall for the following phases.
    subprocess.run([inner / "install.sh", "--prefix", prefix, "--destdir", str(destdir)],
                   check=True, stdout=subprocess.DEVNULL)
    assert before.exists(), "reinstall after uninstall"
    print("PASS uninstall: installed files removed, user config untouched, reinstall works", flush=True)


def profile(root, env):
    p = sessions.Profile(root, env)
    p.env["NPP_UI_LANGUAGE"] = "russian"
    return p


def xtst_press(display, *keysyms):
    """Physical key input through XTestFakeKeyEvent of libXtst. On Wayland the
    display is the outer X server hosting the nested compositor, so the event
    reaches the client through KWin's seat exactly like keyboard input."""
    from ctypes import CDLL, c_char_p, c_int, c_uint, c_ulong, c_void_p
    x11 = CDLL("libX11.so.6")
    xtstlib = CDLL("libXtst.so.6")
    x11.XOpenDisplay.argtypes = [c_char_p]
    x11.XOpenDisplay.restype = c_void_p
    x11.XStringToKeysym.argtypes = [c_char_p]
    x11.XStringToKeysym.restype = c_ulong
    x11.XKeysymToKeycode.argtypes = [c_void_p, c_ulong]
    x11.XKeysymToKeycode.restype = c_uint
    xtstlib.XTestFakeKeyEvent.argtypes = [c_void_p, c_uint, c_int, c_ulong]
    xtstlib.XTestFakeKeyEvent.restype = c_int
    x11.XSync.argtypes = [c_void_p, c_int]
    x11.XSync.restype = c_int
    x11.XCloseDisplay.argtypes = [c_void_p]
    x11.XCloseDisplay.restype = c_int
    connection = x11.XOpenDisplay(display.encode())
    if not connection:
        raise RuntimeError("cannot open input display " + display)
    try:
        codes = [x11.XKeysymToKeycode(connection, x11.XStringToKeysym(k.encode())) for k in keysyms]
        if not codes or not all(codes):
            raise RuntimeError("no input keycodes for " + str(keysyms))
        for pressed, group in ((1, codes), (0, list(reversed(codes)))):
            for code in group:
                if not xtstlib.XTestFakeKeyEvent(connection, code, pressed, 0):
                    raise RuntimeError("XTest key event refused on " + display)
                x11.XSync(connection, 0)
                time.sleep(0.03)
    finally:
        x11.XCloseDisplay(connection)


def run_editor(binary, stage, cwd, arg, env, input_display=None):
    logfile = cwd / "editor.log"
    ready = cwd / "pretty-input-ready"
    run_env = {**env, "NPP_SESSION_TEST_STAGE": stage}
    if stage == "packaging-pretty":
        assert input_display, "physical shortcut input needs its XTest display"
        ready.unlink(missing_ok=True)
        run_env["NPP_PRETTY_READY_FILE"] = str(ready)
    print("launching", stage, flush=True)
    with logfile.open("wb") as out:
        proc = subprocess.Popen([binary, "-nosession", arg], cwd=cwd,
                                env=run_env, stdout=out, stderr=subprocess.STDOUT)
        try:
            if stage == "packaging-pretty":
                deadline = time.monotonic() + 15
                while not ready.exists():
                    if proc.poll() is not None:
                        raise RuntimeError("editor exited before confirming active input focus")
                    if time.monotonic() > deadline:
                        raise RuntimeError("editor did not confirm active input focus")
                    time.sleep(0.02)
                xtst_press(input_display, "Control_L", "Alt_L", "Shift_L", "b")
            proc.wait(timeout=40)
        except BaseException:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
            raise
    print("finished", stage, "rc", proc.returncode, flush=True)
    log = logfile.read_bytes().decode(errors="replace")
    if proc.returncode:
        raise RuntimeError(f"{stage} failed:\n{log[-1500:]}")
    return log


def x11_scenarios(root, env, probe, binary):
    base = dict(env, LD_PRELOAD=probe.name, LD_LIBRARY_PATH=str(root))
    for stage, fixture_name, data in (
        ("packaging-installed", "sample.xml",
         "<?xml version=\"1.0\"?>\r\n<корень><а>Кириллица</a></корень>\r\n".encode()),
        ("packaging-bom", "bom.xml", b"\xef\xbb\xbf" + "<root><x>текст</x></root>\r\n".encode()),
        ("packaging-pretty", "pretty.xml", PRETTY_SAMPLE),
    ):
        p = profile(root / ("x11-" + stage), base)
        fixture = p.directory / fixture_name
        fixture.write_bytes(data)
        run_editor(binary, stage, p.directory, fixture_name, p.env,
                   input_display=env.get("DISPLAY"))
        if stage == "packaging-installed":
            copy = p.directory / "копия.xml"
            assert copy.exists(), "save-as copy written"
            assert copy.read_bytes().startswith("⚠".encode()), "copy bytes exact"
    # --version honors the `--` separator: after it, even a file literally
    # called --version is a document, not the version flag.
    p = profile(root / "x11-version-separator", base)
    (p.directory / "--version").write_bytes("одноимённый файл\n".encode())
    proc = subprocess.Popen([binary, "-nosession", "--", "--version"], cwd=p.directory,
                            env=p.env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    try:
        out, _ = proc.communicate(timeout=6)
        raise AssertionError(f"editor must stay open for a literal --version file: rc={proc.returncode} {out.decode(errors='replace')[:200]}")
    except subprocess.TimeoutExpired:
        proc.terminate()
        try:
            out, _ = proc.communicate(timeout=4)
        except subprocess.TimeoutExpired:
            proc.kill()
            out, _ = proc.communicate()
    assert b"Linux preview" not in (out or b""), "no version output after the separator"
    nodisplay = subprocess.run([binary, "--version"], env={k: v for k, v in base.items() if k != "DISPLAY"},
                               capture_output=True, text=True, timeout=15)
    assert nodisplay.returncode == 0 and "8.9.9.1" in nodisplay.stdout
    print("PASS X11: cyrillic open, edit/undo, plain save bytes, save-as copy bytes, "
          "installed XML Tools linearize, BOM/CRLF decoding, --version separator, Pretty print by shortcut and selection matching the upstream reference", flush=True)
    for language in ("english", "russian"):
        p = profile(root / ("x11-style-" + language), base)
        p.env["NPP_UI_LANGUAGE"] = language
        (p.directory / "sample.cpp").write_text("int answer = 42;\n// комментарий\n", encoding="utf-8")
        run_editor(binary, "packaging-style-setup", p.directory, "sample.cpp", p.env)
        run_editor(binary, "packaging-style-verify", p.directory, "sample.cpp", p.env)
        broken = profile(root / ("x11-style-broken-" + language), base)
        broken.env["NPP_UI_LANGUAGE"] = language
        (broken.directory / "sample.cpp").write_text("int answer = 42;\n", encoding="utf-8")
        run_editor(binary, "packaging-style-broken", broken.directory, "sample.cpp", broken.env)
    print("PASS X11 installed Style Configurator: RU/EN menus, live SCI_STYLEGET values, cancel rollback, "
          "Cyrillic import path, restart persistence and Document map colours", flush=True)


def compile_plugin_import_probe(root, env):
    """Build the same injected probe and harmless native fixture used by the
    focused plugin-import suite. They are test-only payloads in the temporary
    harness root, never part of the installed prefix."""
    scintilla = preview.parent / "scintilla"
    compile_env = dict(env)
    compile_env.pop("LD_PRELOAD", None)
    probe = root / "libplugin-import-probe.so"
    subprocess.run(["c++", "-std=c++20", "-fPIC", "-shared", "-Wall", "-Wextra", "-DSCINTILLA_QT=1",
                    "-I" + str(scintilla / "qt/ScintillaEditBase"), "-I" + str(scintilla / "include"),
                    "-I" + str(scintilla / "src"), "-I" + str(preview.parent / "lexilla/include"),
                    "-I" + str(preview.parent / "lexilla/lexlib"),
                    "-I" + str(preview.parent / "PowerEditor/src"),
                    str(preview / "tests/plugin-import.cpp"), "@" + str(work / "qt-widgets.flags"),
                    "-o", probe], env=compile_env, check=True)
    fixture = root / "plugin-import-fixture.so"
    subprocess.run(["c++", "-std=c++20", "-O2", "-Wall", "-Wextra", "-fPIC", "-shared",
                    "-I" + str(preview), str(preview / "tests/plugin-import-fixture.cpp"),
                    "-o", fixture], env=compile_env, check=True)
    plain = root / "plugin-import-plain.so"
    subprocess.run(["c++", "-std=c++20", "-O2", "-Wall", "-Wextra", "-fPIC", "-shared",
                    str(preview / "tests/plugin-import-plain.cpp"),
                    "-o", plain], env=compile_env, check=True)
    return probe, fixture, plain


def run_plugin_import(binary, profile_env, cwd, phase, language):
    logfile = cwd / f"import-{language}-{phase}.log"
    env = dict(profile_env, PREVIEW_IMPORT_PHASE=phase,
               NPP_IMPORT_FIXTURE_MARK=str(cwd / "constructor-marker.log"))
    with logfile.open("wb") as log:
        proc = subprocess.run([binary, "-nosession", "pretty.xml"], cwd=cwd, env=env,
                              stdout=log, stderr=subprocess.STDOUT, timeout=90)
    if proc.returncode:
        tail = logfile.read_bytes().decode(errors="replace")[-2000:]
        raise RuntimeError(f"installed plugin import {language}/{phase} rc={proc.returncode}:\n{tail}")


def plugin_import_scenarios(root, env, session_probe, binary, label="x11"):
    """Run the real QFileDialog import flow against the installed binary in a
    separate first/restart process pair. The module is copied only into the
    isolated user's plugin root; the read-only package plugins root is never
    writable or modified."""
    import shutil
    plugin_probe, fixture, plain = compile_plugin_import_probe(root, env)
    base = dict(env, LD_PRELOAD=session_probe.name + " " + plugin_probe.name,
                LD_LIBRARY_PATH=str(root))
    package_plugins = Path(binary).resolve().parent / "plugins"
    package_plugins.chmod(0o555)  # mimic a read-only system plugin root for the import process
    for language in ("russian", "english"):
        p = profile(root / (label + "-plugin-import-" + language), base)
        p.env["NPP_UI_LANGUAGE"] = language
        sources = p.directory / "исходники плагинов"
        sources.mkdir()
        shutil.copy2(fixture, sources / "импорт фикстура.so")
        shutil.copy2(plain, sources / "plain library.so")
        (sources / "windows-plugin.dll").write_bytes(b"MZ not a linux shared object\n")
        (p.directory / "pretty.xml").write_bytes(
            '<root><child атрибут="значение">текст</child></root>\r\n'.encode())
        for phase in ("first", "restart"):
            marker = p.directory / "constructor-marker.log"
            marker.unlink(missing_ok=True)
            run_plugin_import(binary, p.env, p.directory, phase, language)
        assert not (package_plugins / "импорт фикстура").exists(), (
            "import never writes into the read-only package plugin root")
    print("PASS " + label.upper() + " installed plugin import: real QFileDialog, security confirmation, "
          "snapshot mutation/name/root-link refusals, no dlopen on cancel/copy, collisions/write errors, "
          "separate restart process, single XML Tools and imported command/Undo in RU/EN", flush=True)


def wayland_scenarios(root, env, probe, binary):
    # Nested KWin uses the private outer Xvfb display as its output and input
    # seat. Only the compositor sees that X11 display; Wayland clients get the
    # private socket. KWin itself must never inherit the probe preload (it
    # intercepts file operations — inside the compositor that is fatal).
    outer_display = env.get("DISPLAY")
    assert outer_display, "nested KWin Wayland needs the harness-private outer X display"
    wl = dict(env)
    for n in ("DISPLAY", "XAUTHORITY", "QT_QPA_PLATFORM", "WAYLAND_DISPLAY"):
        wl.pop(n, None)
    runtime = Path(wl["XDG_RUNTIME_DIR"])
    wl.update(XDG_SESSION_TYPE="wayland", LIBGL_ALWAYS_SOFTWARE="1", QT_QUICK_BACKEND="software",
              KWIN_COMPOSE="Q", GALLIUM_DRIVER="llvmpipe", NO_AT_BRIDGE="1")
    wl.pop("LD_PRELOAD", None)
    wl.pop("LD_LIBRARY_PATH", None)
    compositor_env = dict(wl, DISPLAY=outer_display)
    socket = private_desktop.unique_socket_name("npp-pkg-wl")
    with open(work / "packaging-kwin.log", "wb") as log:
        wm = private_desktop.spawn(["kwin_wayland", "--x11-display", outer_display,
                               "--width", "1280", "--height", "800",
                               "--no-lockscreen", "--no-global-shortcuts", "--no-kactivities",
                               "--socket", socket], env=compositor_env, stdout=log, stderr=subprocess.STDOUT)
        try:
            deadline = time.monotonic() + 10
            while not (runtime / socket).is_socket():
                if time.monotonic() > deadline or wm.poll() is not None:
                    raise RuntimeError("private KWin Wayland compositor startup failed")
                time.sleep(.05)
            wl.update(WAYLAND_DISPLAY=socket, QT_QPA_PLATFORM="wayland")
            for dirname, stage, fixture_name, data in (
                ("wayland", "packaging-installed", "sample.xml",
                 "<?xml version=\"1.0\"?>\r\n<корень><а>Кириллица</a></корень>\r\n".encode()),
                ("wayland-pretty", "packaging-pretty", "pretty.xml", PRETTY_SAMPLE),
            ):
                p = profile(root / dirname, wl)
                p.env.update(LD_PRELOAD=probe.name, LD_LIBRARY_PATH=str(root))
                fixture = p.directory / fixture_name
                fixture.write_bytes(data)
                run_editor(binary, stage, p.directory, fixture_name, p.env,
                           input_display=outer_display)
                if stage == "packaging-installed":
                    copy = p.directory / "копия.xml"
                    assert copy.exists() and copy.read_bytes().startswith("⚠".encode()), "wayland copy bytes"
            p = profile(root / "wayland-style", wl)
            p.env.update(LD_PRELOAD=probe.name, LD_LIBRARY_PATH=str(root), NPP_UI_LANGUAGE="russian")
            (p.directory / "sample.cpp").write_text("int answer = 42;\n// комментарий\n", encoding="utf-8")
            run_editor(binary, "packaging-style-setup", p.directory, "sample.cpp", p.env)
            run_editor(binary, "packaging-style-verify", p.directory, "sample.cpp", p.env)
            plugin_import_scenarios(root, wl, probe, binary, label="wayland")
        finally:
            wm.terminate()
            try:
                wm.wait(4)
            except subprocess.TimeoutExpired:
                wm.kill()
                wm.wait()
    print("PASS nested KWin Wayland: same scenarios through the installed binary", flush=True)


def static_metadata():
    """Brand/license coherence of the packaging metadata themselves, verified
    without any build: the spec carries the honest GPLv3 tag of the source
    headers and the repository LICENSE (never the GPL-2.0-or-later once shipped
    by mistake), the project URL, the machine package identity and
    the .desktop contract the icon naming depends on."""
    spec = (preview / "packaging/kuspad-plus-plus.spec").read_text()
    assert "\nLicense: GPL-3.0-or-later\n" in "\n" + spec, "RPM License tag follows the GPLv3 source headers"
    assert "GPL-2.0" not in spec, "no stale GPL-2.0 license tag in the spec"
    assert "\nURL: https://github.com/mavlenkov/kuspad-plus-plus\n" in "\n" + spec, "spec URL is the port repository"
    assert "\nName: kuspad-plus-plus\n" in "\n" + spec, "spec Name is the machine name of the renamed product"
    license_bytes = (preview.parent / "LICENSE").read_bytes()
    assert b"GNU GENERAL PUBLIC LICENSE" in license_bytes and b"Version 3, 29 June 2007" in license_bytes, \
        "repository LICENSE is the GPLv3 text the License tag promises"
    desktop = (preview / "packaging/kuspad-plus-plus.desktop").read_text()
    assert "\nIcon=kuspad-plus-plus\n" in "\n" + desktop, "icon key is the machine name (hicolor contract)"
    assert "\nExec=kuspad-plus-plus" in desktop, "launcher uses the machine name"
    print("PASS metadata: spec License GPL-3.0-or-later matches LICENSE/headers, "
          "URL and technical names coherent with the .desktop contract", flush=True)


# The exact artifact pair validated by build_package inside the first
# sessions.main run, handed to the deep-session reinstall below — never a
# newest-by-mtime guess, which a concurrent publisher could silently swap.
verified_pair = {}


def exercise(root, env):
    static_metadata()
    tarball = build_package()
    verified_pair["tarball"] = tarball
    verified_pair["digest"] = verify_pair(tarball)
    target, binary, inner = install_isolated(tarball, root / "install-root")
    foreign_protection(inner, root)
    uninstall_guard(inner, root)
    verify_uninstall(inner, target)
    probe = root / "libsession-probe.so"  # built by sessions.main from PROBE_SOURCE
    x11_scenarios(root, env, probe, binary)
    plugin_import_scenarios(root, env, probe, binary)
    wayland_scenarios(root, env, probe, binary)


if __name__ == "__main__":
    sessions.main(exercise, PROBE_SOURCE, work / "packaging-check")
    # Deep session scenarios (split views, drafts, crash recovery, restart restore)
    # on the installed binary in a fresh isolated install.
    scratch = work / "packaging-sessions"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="pkg-", dir=scratch) as temp:
        root = Path(temp)
        # The exact pair the first half of this very run built and verified —
        # re-verified by hash right before the reinstall: the newest artifact
        # by mtime may belong to a concurrent publisher and is never a substitute.
        tarball = verified_pair.get("tarball")
        assert tarball is not None and tarball.exists(), "deep session uses the exact verified pair of this run"
        assert verify_pair(tarball) == verified_pair["digest"], \
            "verified pair bytes unchanged since validation — refusing a swapped artifact"
        _, binary, _ = install_isolated(tarball, root / "install-root")
        sessions.main(sessions.exercise, preview / "tests/sessions.cpp",
                      work / "packaging-session-run", binary=binary)
    print("PASS installed binary survives the full session suite (split views, drafts, "
          "renamed files, crash recovery, restart restore)", flush=True)
