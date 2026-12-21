"""Exercise XML project panels and project searches in real editor processes."""

from pathlib import Path
import sys

sys.dont_write_bytecode = True
from sessions import Profile, main, work

MARKER = "МЕТКА"
REPLACEMENT = "ЗАМЕНА"


def workspace(path, project, entries):
    def node(item, indent):
        if isinstance(item, tuple):
            children = "".join(node(child, indent + "    ") for child in item[1])
            return f'{indent}<Folder name="{item[0]}">\n{children}{indent}</Folder>\n'
        return f'{indent}<File name="{item}" />\n'
    body = "".join(node(item, "        ") for item in entries)
    path.write_text(f'<NotepadPlus>\n    <Project name="{project}">\n{body}    </Project>\n</NotepadPlus>\n', encoding="utf-8")


def use_workspace_extension(profile, value="nppwsp"):
    ini = Path(profile.env["XDG_CONFIG_HOME"]) / "kuspad-plus-plus" / "kuspad-plus-plus.ini"
    ini.parent.mkdir(exist_ok=True)
    ini.write_text(f"[GUI]\nworkspaceExt={value}\n", encoding="utf-8")


def exercise(root, env):
    for language in ("english", "russian"):
        cli = Profile(root / (language + "-cli"), env)
        cli.env["NPP_UI_LANGUAGE"] = language
        use_workspace_extension(cli)
        workspace(cli.directory / "запуск.NPPWSP", "Проект запуска", ["файл.rs"])
        cli.run("project-open-workspace", "запуск.NPPWSP")
        workspace(cli.directory / "внутри.NPPWSP", "Вложенный проект", ["файл.rs"])
        workspace(cli.directory / "снаружи.NPPWSP", "Внешний проект", ["внутри.NPPWSP", "файл.rs"])
        (cli.directory / "файл.rs").write_text("вложенный файл\n", encoding="utf-8")
        cli.run("project-open-nested", "-nosession", "снаружи.NPPWSP")

        profile = Profile(root / language, env)
        use_workspace_extension(profile)
        profile.env["NPP_UI_LANGUAGE"] = language
        folder = profile.directory / "каталог"
        folder.mkdir()
        (folder / "один.rs").write_text(f"{MARKER} первый\n", encoding="utf-8")
        (folder / "один.txt").write_text(f"{MARKER} текст\n", encoding="utf-8")
        (profile.directory / "корень.rs").write_text("без метки\n", encoding="utf-8")
        (profile.directory / "два.rs").write_text(f"{MARKER} второй\n", encoding="utf-8")
        workspace(profile.directory / "панель-1.xml", "Проект один", [
            ("каталог", ["каталог\\один.rs", "каталог\\один.txt"]), "корень.rs", "отсутствует.rs"])
        workspace(profile.directory / "панель-2.xml", "Проект два", ["два.rs"])
        (profile.directory / "повреждено.xml").write_text("<NotepadPlus><Project name=\"broken\">", encoding="utf-8")
        profile.run("project-panels")
        profile.run("project-restart")
        profile.run("project-nosession", "-nosession")
        assert MARKER not in (folder / "один.rs").read_text(encoding="utf-8")
        assert REPLACEMENT in (profile.directory / "два.rs").read_text(encoding="utf-8")
        print(f"PASS {language}: XML project trees, editing commands, selected-panel search/replace and restart", flush=True)

    # The workspace extension follows the one shared safety rule: a value with
    # a path separator or wildcard is no extension at all and disables the
    # feature in the ini read, the filter, the suffix and the matching alike —
    # the KFileWidget acceptance wrote "wrong" through x/../wrong before this.
    # Stage 95: the tree commands end to end in both languages — and the
    # recursive addition must not follow the one ancestor link around in
    # circles. The small controlled fixture lives entirely inside the
    # isolated profile; the link points at its own parent directory.
    for language in ("english", "russian"):
        tree = Profile(root / ("wstree-" + language), env)
        use_workspace_extension(tree)
        tree.env["NPP_UI_LANGUAGE"] = language
        source = tree.directory / "источник"
        kit = source / "набор"
        hidden = kit / ".скрытый"
        sub = kit / "подкаталог"
        for directory in (kit, hidden, sub):
            directory.mkdir(parents=True, exist_ok=True)
        bodies = {
            source / "верх.rs": "верхний файл\n",
            kit / "вложен.rs": "вложенный файл\n",
            hidden / "призрак.rs": "скрытый файл\n",
            sub / "внутри.rs": "файл подкаталога\n",
        }
        for path, body in bodies.items():
            path.write_text(body, encoding="utf-8")
        import os
        # обратно: self-loop of the kit itself. наверх: a RELATIVE link from
        # inside the subdirectory up to the ancestor — the nested cycle of
        # the stage. алиас-подкаталога: an independent alias of the very same
        # subdirectory — not a cycle, its content must appear again. файл-ссылка
        # — an explicit symlink to a regular file, added as a file. The FIFO,
        # the broken link and the hidden directory must never become nodes.
        os.symlink(str(kit), str(kit / "обратно"))
        os.symlink("..", str(sub / "наверх"))  # resolves to the kit itself — an ancestor of the recursion branch
        os.symlink(str(sub), str(kit / "алиас-подкаталога"))
        os.symlink(str(source / "верх.rs"), str(kit / "файл-ссылка"))
        os.symlink(str(kit / "несуществует"), str(kit / "битая-ссылка"))
        os.mkfifo(str(kit / "канал"))
        # Stage 95b/95c: a second small directory for the deterministic
        # identity-change/disappearance proof. Both trap links start valid —
        # the test itself retargets подмена-смена at the sibling directory
        # запас and unlinks подмена-исчез exactly when dataChanged names the
        # node of THAT link (rowsInserted cannot serve — the text is empty
        # while it fires), so the first stat of the neighbour always sees the
        # original target whatever the readdir order; the fixture asserts the
        # FINAL state afterwards. пустой is the empty directory of the dirty
        # refusal proof: the picker probe deletes it at the acceptance of the
        # dialog, before the path returns to the caller — the inaccessible
        # root adds nothing and never sets dirty. No mounts, no real
        # profiles — everything inside the isolated tree.
        second = source / "второй"
        genuine = source / "подлинная"
        spare = source / "запас"
        empty = source / "пустой"
        for directory in (second, genuine, spare, empty):
            directory.mkdir(parents=True, exist_ok=True)
        (second / "plain.rs").write_text("простой файл второго каталога\n", encoding="utf-8")
        (genuine / "один.rs").write_text("файл подлинного каталога\n", encoding="utf-8")
        os.symlink(str(genuine), str(second / "подмена-смена"))
        os.symlink(str(genuine), str(second / "подмена-исчез"))
        tree.run("wstree", "-nosession")
        for path, body in bodies.items():
            assert path.read_text(encoding="utf-8") == body, f"fixture file untouched: {path.name}"
        assert (kit / "обратно").is_symlink(), "the fixture link itself is never touched"
        assert (second / "plain.rs").read_text(encoding="utf-8") == "простой файл второго каталога\n", "plain file untouched"
        assert os.readlink(str(second / "подмена-смена")) == str(spare), "the retargeted link carries exactly the test swap"
        assert not (second / "подмена-исчез").exists() and not (second / "подмена-исчез").is_symlink(), "the disappearing link was unlinked by the test"
        assert not (source / "пустой").exists(), "the empty root directory was deleted by the picker probe"
        xml_bytes = (tree.directory / "дерево.xml").read_bytes()
        assert "вложен.rs".encode() in xml_bytes and "обратно".encode() not in xml_bytes, "saved tree exact"
        print(f"PASS {language}: project tree commands end to end, hidden/cycle-safe recursive addition", flush=True)

    # Stage 94: the file-path relocalizer dialog in both languages — real
    # QAction of the file menu, modal dialog, cancel/accept with Enter/Esc,
    # cyrillic path round-trip through save and reload; the source file's
    # bytes must survive untouched.
    for language in ("english", "russian"):
        relocalize = Profile(root / ("wsrelocalize-" + language), env)
        use_workspace_extension(relocalize)
        relocalize.env["NPP_UI_LANGUAGE"] = language
        (relocalize.directory / "переезд.rs").write_text("исходный файл не трогать\n", encoding="utf-8")
        workspace(relocalize.directory / "relocalize.xml", "Проект путей", ["переезд.rs"])
        relocalize.run("wsrelocalize", "-nosession")
        xml_bytes = (relocalize.directory / "relocalize.xml").read_bytes()
        assert "перенесённый.rs".encode() in xml_bytes, "cyrillic path in the saved XML"
        assert (relocalize.directory / "переезд.rs").read_text(encoding="utf-8") == "исходный файл не трогать\n", "source file untouched"
        print(f"PASS {language}: file-path relocalizer dialog localization, cancel/accept and cyrillic round-trip", flush=True)

    save = Profile(root / "wsave-invalid", env)
    use_workspace_extension(save, "x/../wrong")
    workspace(save.directory / "панель-1.xml", "Проект сохранения", ["файл.rs"])
    (save.directory / "existing.x").mkdir()
    save.run("wsave-invalid", "-nosession")
    assert b"<Project" in (save.directory / "existing").read_bytes(), "invalid extension: saved under the typed name"
    assert not (save.directory / "wrong").exists(), "invalid extension: nothing redirected"
    # A valid extension: bare name under the All-files filter writes the
    # suffixed final path, exactly one overwrite confirmation, cancel keeps
    # the bytes, accept updates, copy-as never switches the workspace.
    valid = Profile(root / "wsave-valid", env)
    use_workspace_extension(valid)
    workspace(valid.directory / "панель-1.xml", "Проект сохранения", ["файл.rs"])
    valid.run("wsave-overwrite", "-nosession")
    assert b"<Project" in (valid.directory / "existing.nppwsp").read_bytes()
    # Overwrite protection of the workspace file itself: an external in-place
    # rewrite of the same length and mtime, atomic replacement, deletion,
    # symlink retargeting or a change during the overwrite confirmation is a
    # localized refusal that never touches the target, while reload and
    # successful saves advance the base.
    for language in ("english", "russian"):
        ext = Profile(root / ("wsext-" + language), env)
        use_workspace_extension(ext)
        ext.env["NPP_UI_LANGUAGE"] = language
        workspace(ext.directory / "панель-1.xml", "Проект один", [
            ("каталог", ["каталог\\один.rs", "каталог\\один.txt"]), "корень.rs", "отсутствует.rs"])
        workspace(ext.directory / "панель-2.xml", "Проект два", ["два.rs"])
        ext.run("wsave-external", "-nosession")
        print(f"PASS {language}: workspace overwrite protection — external rewrite/deletion/retarget refused, reload and copy-as semantics", flush=True)

    # The overwrite base is the revision of exactly the parsed or written
    # bytes: replacement inside the rowsInserted publication, copy-as onto the
    # own file advancing the base, no advance through a retargeted symlink,
    # save-as switching, dangling symlinks and the Yes-at-close refusal.
    race = Profile(root / "wsrace", env)
    use_workspace_extension(race)
    race.env["NPP_UI_LANGUAGE"] = "english"
    workspace(race.directory / "панель-1.xml", "Проект один", [
        ("каталог", ["каталог\\один.rs"]), "корень.rs"])
    workspace(race.directory / "панель-2.xml", "Проект два", ["два.rs"])
    workspace(race.directory / "собственная.nppwsp", "Собственный проект", ["файл.rs"])
    workspace(race.directory / "закрытие.xml", "Проект закрытия", ["файл.rs"])
    workspace(race.directory / "тождество.xml", "Проект тождества", ["тождество.rs"])
    workspace(race.directory / "жесткая.xml", "Проект ссылки", ["ссылка.rs"])
    race.run("wsave-race", "-nosession")
    print("PASS workspace base exactness: rowsInserted replacement refused, own-file copy advances, retargeted link does not, save-as switch, dangling link, Yes-at-close, same-bytes inode identity, chmod, hardlink-alias copy, visited-folder memory on refusal", flush=True)

    # A lone dot must never capture extensionless names; correct hidden and
    # Unicode values keep working for recognition and saving.
    dot = Profile(root / "wsdot", env)
    use_workspace_extension(dot, ".")
    workspace(dot.directory / "README", "Проект без расширения", ["файл.rs"])
    dot.run("wsdot-open", "-nosession", "README")
    hidden = Profile(root / "wshidden", env)
    use_workspace_extension(hidden)
    workspace(hidden.directory / ".nppwsp", "Скрытый проект", ["файл.rs"])
    hidden.run("wshidden-open", "-nosession", ".nppwsp")
    uni = Profile(root / "wsunicode", env)
    use_workspace_extension(uni, "область")
    workspace(uni.directory / "запуск.область", "Юникодный проект", ["файл.rs"])
    workspace(uni.directory / "панель-1.xml", "Проект сохранения", ["файл.rs"])
    uni.run("wsunicode-open", "-nosession", "запуск.область")
    uni.run("wsave-unicode", "-nosession")
    assert "<Project" in (uni.directory / "копия.область").read_text(encoding="utf-8")
    print("PASS workspace extension: invalid values disabled (no path redirection or mask), lone dot safe, hidden/unicode correct, one overwrite confirm, copy-as never switches", flush=True)


if __name__ == "__main__":
    main(exercise, Path(__file__).with_suffix(".cpp"), work / "project-panel-check")
