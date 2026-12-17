# Independence acceptance of the machine rename: the pre-rename package
# (technical name notepad-plus-plus) and the renamed product (kuspad-plus-plus)
# install into the SAME shared prefix without any file overlap, both run, and
# the new product never reads, writes or migrates the old profile — the old
# installation, its profile, drafts and documents stay bit-exact untouched.
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))

import sessions
import packaging
import upgrade
from sessions import work, preview

OLD_NAME = "notepad-plus-plus"
NEW_NAME = "kuspad-plus-plus"
PREFIX = "/opt/independence test"  # a space in the prefix is part of the test


def git(*args):
    return subprocess.run(["git", "-C", str(preview.parent), *args],
                          check=True, capture_output=True, text=True).stdout.strip()


def rename_commit():
    """The commit that introduced packaging/kuspad-plus-plus.spec — its parent
    is the last revision of the pre-rename product line."""
    commit = git("log", "--diff-filter=A", "--format=%H", "-1", "--",
                 "linux-preview/packaging/kuspad-plus-plus.spec")
    assert commit, "rename commit not found in the local git history"
    return commit


def build_prerename_package():
    """The honest pre-rename package: the real parent revision of the rename
    commit, built once from a local clone by the same packaging script and
    cached in work/packages. No network, no version substitution."""
    parent = git("rev-parse", rename_commit() + "^")
    describe = subprocess.run(["bash", str(preview / "version-describe.sh"), str(preview.parent), parent],
                              check=True, capture_output=True, text=True).stdout.strip()
    artifact = work / "packages" / f"{OLD_NAME}-linux-x86_64-{describe}.tar.xz"
    if artifact.exists() and upgrade.delivered(artifact):
        print(f"reusing pre-rename package {artifact.name}", flush=True)
        return artifact
    print(f"building the pre-rename revision {describe} from the local git history "
          f"(one-time, cached afterwards)", flush=True)
    with tempfile.TemporaryDirectory(prefix="independence-parent-", dir=str(work)) as temp:
        clone = Path(temp) / "clone"
        subprocess.run(["git", "clone", "-q", "--no-hardlinks", str(preview.parent), str(clone)],
                       check=True)
        subprocess.run(["git", "-C", str(clone), "checkout", "-q", parent], check=True)
        work.mkdir(parents=True, exist_ok=True)
        log = (work / "independence-parent-build.log").open("w")
        try:
            subprocess.run([preview / "packaging/build-package.sh", str(clone)],
                           check=True, stdout=log, stderr=subprocess.STDOUT)
        finally:
            log.close()
    assert artifact.exists(), \
        f"pre-rename build did not produce {artifact.name} — see work/independence-parent-build.log"
    return artifact


def tree_hashes(root):
    result = {}
    for item in sorted(root.rglob("*")):
        if item.is_file() or item.is_symlink():
            rel = str(item.relative_to(root))
            if item.is_symlink():
                result[rel] = "symlink:" + os.readlink(item)
            else:
                result[rel] = hashlib.sha256(item.read_bytes()).hexdigest()
    return result


def install(inner, destdir):
    result = subprocess.run([inner / "install.sh", "--prefix", PREFIX, "--destdir", str(destdir)],
                            capture_output=True, text=True)
    assert result.returncode == 0, f"install failed:\n{result.stdout}{result.stderr}"


def exercise(root, env):
    old_tarball = build_prerename_package()
    new_tarball = packaging.build_package()
    print(f"independence pair: {old_tarball.name} vs {new_tarball.name}", flush=True)

    destdir = root / "shared dest"
    target = destdir / PREFIX.lstrip("/")

    # 1. Both packages install into the SAME shared prefix; file sets disjoint.
    install_root_old = upgrade.unpack(old_tarball, root / "unpack-old")
    install_root_new = upgrade.unpack(new_tarball, root / "unpack-new")
    install(install_root_old, destdir)
    install(install_root_new, destdir)
    manifest_old = (target / f"lib/{OLD_NAME}/install-manifest.txt").read_text().splitlines()
    manifest_new = (target / f"lib/{NEW_NAME}/install-manifest.txt").read_text().splitlines()
    overlap = set(manifest_old) & set(manifest_new)
    assert not overlap, f"the two products must not share a single payload path: {sorted(overlap)[:5]}"
    for entry in manifest_new:
        assert OLD_NAME not in entry, f"new payload must not carry the old machine name: {entry}"
    old_payload = tree_hashes(target / f"lib/{OLD_NAME}")
    old_launcher = (target / f"bin/{OLD_NAME}").resolve()
    new_launcher = (target / f"bin/{NEW_NAME}").resolve()
    assert old_launcher != new_launcher and old_launcher.exists() and new_launcher.exists()
    old_version = upgrade.version_of(old_launcher)
    new_version = upgrade.version_of(new_launcher)
    assert "8.9.9.1" in old_version and "8.9.9.1" in new_version
    print(f"both --version run side by side: {old_version!r} / {new_version!r}", flush=True)

    # 2. A user document predating the rename, plus the OLD build seeding its
    #    own profile through the same probe-driven stage the upgrade test uses.
    document = root / "прежний документ.txt"
    document.write_bytes(upgrade.CONTENT)
    p = upgrade.Profile(root / "profile", env)
    editor_len = len(upgrade.CONTENT) - 3
    p.run(str(old_launcher), "upgrade-seed", 60, str(document),
          extra_env={"NPP_SEED_LEN": str(editor_len)})
    config_root = Path(p.env["XDG_CONFIG_HOME"])
    old_dir = config_root / OLD_NAME
    new_dir = config_root / NEW_NAME
    assert (old_dir / "linux-preview.ini").exists() or any(old_dir.glob("*.ini")), \
        f"old build wrote its own ini profile: {sorted(x.name for x in old_dir.iterdir())}"
    assert not new_dir.exists(), "the old build must not know anything about the new profile name"

    # Canary bytes all over the old world: a unique marker inside the old ini,
    # a free-standing file in the old profile tree, the seeded session store.
    old_ini = next(old_dir.glob("*.ini"))
    old_ini.write_bytes(old_ini.read_bytes() + b"; canary-prerename-7f3d91\n")
    canary = old_dir / "canary-old-installation.txt"
    canary.write_bytes("канарейка старой установки\n".encode())
    before = tree_hashes(old_dir)
    document_before = document.read_bytes()

    # 3. The NEW product starts on the very same HOME/XDG: it must create its
    #    own fresh profile and leave every byte of the old world untouched.
    p.run(str(new_launcher), "upgrade-seed", 60, str(document),
          extra_env={"NPP_SEED_LEN": str(editor_len)})
    assert new_dir.is_dir(), "new product created its own profile root"
    new_ini = new_dir / f"{NEW_NAME}.ini"
    assert new_ini.exists(), f"new ini at the new-machine-name path: {sorted(x.name for x in new_dir.iterdir())}"
    assert b"canary-prerename" not in new_ini.read_bytes(), "no old ini content migrated into the new profile"
    assert not (new_dir / "canary-old-installation.txt").exists(), "no profile files copied over"
    after = tree_hashes(old_dir)
    assert after == before, "the new product must not touch a single byte of the old profile"
    assert document.read_bytes() == document_before, "pre-existing user document untouched"

    # 4. Uninstalling the NEW package leaves the old installation bit-exact.
    result = subprocess.run([install_root_new / "uninstall.sh", "--prefix", PREFIX, "--destdir", str(destdir)],
                            capture_output=True, text=True)
    assert result.returncode == 0, f"uninstall of the new package failed:\n{result.stdout}{result.stderr}"
    assert not (target / f"lib/{NEW_NAME}").exists(), "new payload removed"
    assert not (target / f"bin/{NEW_NAME}").exists(), "new launcher removed"
    assert tree_hashes(target / f"lib/{OLD_NAME}") == old_payload, \
        "old package payload bit-exact after the new package was uninstalled"
    assert upgrade.version_of(old_launcher) == old_version, "old binary still runs afterwards"

    print("PASS independence: both packages coexist in one shared prefix with disjoint payload paths; "
          "the new product never reads/migrates/touches the old profile, drafts or documents; "
          "uninstalling the new package leaves the old installation bit-exact", flush=True)


def main():
    scratch = work / "independence-check"
    scratch.mkdir(parents=True, exist_ok=True)
    sessions.main(exercise, upgrade.PROBE_SOURCE, scratch)


if __name__ == "__main__":
    main()
