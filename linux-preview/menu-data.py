"""Generate the Qt menu table from the Notepad++ resources in this checkout."""

import argparse
from collections import defaultdict
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
import sys


SRC = Path(__file__).resolve().parents[1] / "PowerEditor" / "src"


@dataclass
class Entry:
    kind: str
    label: str = ""
    command: str = ""
    children: list = field(default_factory=list)


def read_menu(lines):
    if next(lines) != "BEGIN":
        raise ValueError("Missing BEGIN in the Notepad++ menu resource")
    entries = []
    for line in lines:
        if line == "END":
            return entries
        if line == "MENUITEM SEPARATOR":
            entries.append(Entry("Separator"))
            continue
        item = re.fullmatch(r'POPUP "((?:[^"]|"")*)"', line)
        if item:
            entries.append(Entry("Menu", item[1].replace('""', '"'), children=read_menu(lines)))
            continue
        item = re.fullmatch(r'MENUITEM\s+"((?:[^"]|"")*)"\s*,\s*(\w+)(?:,\s*\w+)*', line)
        if not item:
            raise ValueError(f"Unexpected Notepad++ menu resource line: {line}")
        entries.append(Entry("Command", item[1].replace('""', '"'), item[2]))
    raise ValueError("Missing END in the Notepad++ menu resource")


def read_positions():
    source = (SRC / "localization.cpp").read_text(encoding="utf-8")
    table = source.split("g_menuFolderPositions[]{", 1)[1].split("};", 1)[0]
    positions = {}
    for x, y, z, key in re.findall(r'{\s*(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*"([^"]+)"\s*}', table):
        positions[key] = tuple(n for n in map(int, (x, y, z)) if n >= 0)
    return positions


def read_keys():
    source = (SRC / "Parameters.cpp").read_text(encoding="utf-8")
    names_source = (SRC / "WinControls/shortcut/shortcut.cpp").read_text(encoding="utf-8")
    # Upstream b8038606a widened the literals: the entries are now L"Name"
    # wide strings, still paired with the same VK_ constants.
    names = dict((key, name) for name, key in re.findall(r'^\s*{\s*L?"([^"]+)",\s*(VK_\w+)\s*}', names_source, re.M))
    aliases = {
        "BACK": "Backspace", "TAB": "Tab", "RETURN": "Return", "SPACE": "Space",
        "PRIOR": "PgUp", "NEXT": "PgDown", "INSERT": "Ins", "DELETE": "Del",
        "ADD": "Num++", "SUBTRACT": "Num+-", "DIVIDE": "Num+/",
        "UP": "Up", "DOWN": "Down", "LEFT": "Left", "RIGHT": "Right",
    }

    def key_pair(vkey, ctrl, alt, shift):
        prefix = "".join(name + "+" for name, enabled in zip(("Ctrl", "Alt", "Shift"), (ctrl, alt, shift))
                         if enabled == "true")
        code = vkey.removeprefix("VK_")
        if code.startswith("NUMPAD"):
            portable = "Num+" + code.removeprefix("NUMPAD")
        else:
            portable = aliases.get(code, names[vkey])
        return prefix + portable, prefix + names[vkey]

    # Win32 menu text shows the last assignment for a command. Earlier assignments
    # (e.g. Ctrl+Insert for Copy) still work as alternate shortcuts.
    keys = defaultdict(list)
    display = {}
    win = source.split("WinMenuKeyDefinition winKeyDefs[]", 1)[1].split("};", 1)[0]
    for match in re.finditer(r"^\s*{\s*(VK_\w+),\s*(IDM_\w+),\s*(\w+),\s*(\w+),\s*(\w+),", win, re.M):
        vkey, command, *modifiers = match.groups()
        if vkey != "VK_NULL":
            portable, display[command] = key_pair(vkey, *modifiers)
            keys[command].insert(0, portable)

    # Scintilla forwards some of its commands to the menu. Subsequent definitions
    # with the same SCI id supply aliases even when their menu id field is zero.
    sci = source.split("ScintillaKeyDefinition scintKeyDefs[]", 1)[1].split("};", 1)[0]
    redirected = {}
    shortcuts = defaultdict(list)
    pattern = r'^\s*{L"[^"]*",\s*(SCI_\w+),\s*(\w+),\s*(\w+),\s*(\w+),\s*(\w+),\s*(\w+)\s*}'
    for sci_id, ctrl, alt, shift, vkey, command in re.findall(pattern, sci, re.M):
        if command != "0":
            redirected[sci_id] = command
        if vkey != "0":
            shortcuts[sci_id].append((vkey, ctrl, alt, shift))
    for sci_id, command in redirected.items():
        pairs = [key_pair(*shortcut) for shortcut in shortcuts[sci_id]]
        if pairs:
            keys[command] = [portable for portable, _ in pairs]
            display[command] = " / ".join(label for _, label in pairs)
    return keys, display


def tab_context():
    source = (SRC / "NppNotification.cpp").read_text(encoding="utf-8")
    block = source.split("else // default tab context menu", 1)[1].split("_tabPopupMenu.create", 1)[0]
    groups = {}
    rows = []
    calls = re.findall(r'itemUnitArray\.push_back\(MenuItemUnit\((.*?)\)\);', block)
    if not calls:
        raise ValueError("Missing default tab context menu")
    for call in calls:
        command, default, folder = re.fullmatch(r'(\w+), (?:L"([^"]+)"|NULL)(?:, L"([^"]+)")?', call).groups()
        # TabBar/CMDID 0 onward identifies submenu titles in their original order.
        group = groups.setdefault(folder, len(groups)) if folder else -1
        rows.append(f"{{{command}, {json.dumps(default or '')}, {group}, {json.dumps(folder or '')}}},")
    return "\n".join(rows) + "\n"


def generate():
    resource = (SRC / "Notepad_plus.rc").read_text(encoding="utf-8-sig")
    rows = resource.split("IDR_M30_MENU MENU", 1)[1].splitlines()
    menu = read_menu(iter(line.strip() for line in rows if line.strip() and not line.lstrip().startswith("//")))
    positions = read_positions()
    folder_ids = {path: key for key, path in positions.items()}
    keys, display = read_keys()

    # The Win32 resource contains both layouts. init() removes one before
    # localization so MenuPosition indices refer to the 13 remaining main menus.
    language_index = positions["language"][0]
    defaults = (SRC / "Parameters.h").read_text(encoding="utf-8")
    compact = re.search(r"\b_isLangMenuCompact\s*=\s*(true|false)\b", defaults)[1] == "true"
    if menu[language_index].label != menu[language_index + 1].label:
        raise ValueError("Expected the normal and compact language menus side by side")
    del menu[language_index if compact else language_index + 1]

    # Port extension (stage 74, owner request): the port-added 1C:Enterprise
    # (BSL) language has no upstream resource entry. The action must exist in
    # the command table, so exactly one loose entry is appended after the last
    # language item of the surviving layout — the startup restructure replays
    # the final positions from language-menu-order.inc anyway. NARROW DEVIATION
    # BY DESIGN, declared as such in the menu-parity regression.
    lang_popup = menu[language_index]
    boundary = {"IDM_LANG_TEXT", "IDM_LANG_USER_DLG", "IDM_LANG_OPENUDLDIR",
                "IDM_LANG_UDLCOLLECTION_PROJECT_SITE", "IDM_LANG_USER"}

    def holds_language(item):
        if item.kind == "Command":
            return item.command.startswith("IDM_LANG_") and item.command not in boundary
        return item.kind == "Menu" and any(holds_language(child) for child in item.children)

    last = max(i for i, item in enumerate(lang_popup.children) if holds_language(item))
    lang_popup.children.insert(last + 1, Entry("Command", "1С (BSL)", "IDM_LANG_BSL"))
    hide_right = re.search(r"\b_hideMenuRightShortcuts\s*=\s*(true|false)\b", defaults)[1] == "true"

    # LastRecentFileList inserts these commands at runtime before Exit.
    file_items = menu[positions["file"][0]].children
    exit_index = next(i for i, item in enumerate(file_items) if item.command == "IDM_FILE_EXIT")
    recent = (("IDM_FILE_RESTORELASTCLOSEDFILE", "Restore Recent Closed File"),
              ("IDM_OPEN_ALL_RECENT_FILE", "Open All Recent Files"),
              ("IDM_CLEAN_RECENT_FILE_LIST", "Empty Recent Files List"))
    file_items[exit_index:exit_index] = [Entry("RecentCommand", label, command) for command, label in recent]

    def entries(items, parent=()):
        for index, item in enumerate(items):
            path = parent + (index,)
            label = item.label
            kind = item.kind
            folder_id = ""
            hint = ""
            bindings = ""
            if item.command in ("IDM_WINDOW_MRU_FIRST", "IDM_DROPLIST_LIST"):
                continue  # The two lists are populated with the user's open tabs.
            if path == positions["Window"]:
                kind = "Window"
            if not parent and label in ("＋", "▼", "✕"):
                if hide_right:
                    continue
                kind = "DropList" if item.kind == "Menu" else "QuickCommand"
            elif item.kind in ("Command", "RecentCommand"):
                hint = display.get(item.command, "")
                bindings = "; ".join(keys[item.command])
            elif item.kind == "Menu":
                folder_id = folder_ids.get(path, "")
            strings = ", ".join(json.dumps(s, ensure_ascii=False) for s in (label, folder_id, hint, bindings))
            yield f"{{{len(parent)}, Kind::{kind}, {item.command or '0'}, {strings}}},"
            yield from entries(item.children, path)

    return "\n".join(entries(menu)) + "\n"


def lang_order():
    """Emit both static language-menu layouts of the Win32 resource.

    The flat and compact arrangements are independent hand-ordered lists (they
    differ in more than grouping), so runtime restructuring must replay the
    exact upstream order instead of re-sorting. In the compact layout XML/YAML
    sit loose after the letter groups — letter 0 marks such ungrouped entries.
    """
    resource = (SRC / "Notepad_plus.rc").read_text(encoding="utf-8-sig")
    rows = resource.split("IDR_M30_MENU MENU", 1)[1].splitlines()
    menu = read_menu(iter(line.strip() for line in rows if line.strip() and not line.lstrip().startswith("//")))
    positions = read_positions()
    language_index = positions["language"][0]
    flat_popup, compact_popup = menu[language_index], menu[language_index + 1]
    if not flat_popup.children or not compact_popup.children:
        raise ValueError("Expected both language menu layouts in the resource")
    boundary = {"IDM_LANG_TEXT", "IDM_LANG_USER_DLG", "IDM_LANG_OPENUDLDIR",
                "IDM_LANG_UDLCOLLECTION_PROJECT_SITE", "IDM_LANG_USER"}

    def is_language(item):
        return item.kind == "Command" and item.command.startswith("IDM_LANG_") and item.command not in boundary

    # The first popup is the flat list (no letter submenus), the second the
    # compact one — assert the shape instead of trusting the order blindly.
    if any(item.kind == "Menu" for item in flat_popup.children):
        raise ValueError("The first language menu is expected to be the flat layout")
    if not any(item.kind == "Menu" for item in compact_popup.children):
        raise ValueError("The second language menu is expected to be the compact layout")

    flat = [item.command for item in flat_popup.children if is_language(item)]
    compact = []
    loose = 0
    for item in compact_popup.children:
        if item.kind == "Menu" and len(item.label) == 1 and item.label.isalpha():
            letter = item.label.upper()
            for child in item.children:
                if is_language(child):
                    compact.append((child.command, letter))
        elif is_language(item):
            loose += 1
            compact.append((item.command, "0"))
    if len(flat) != len(compact):
        raise ValueError("Flat and compact language layouts differ in membership")
    if {*flat} != {command for command, _ in compact}:
        raise ValueError("Flat and compact language layouts differ in command membership")

    # Port extension (stage 74, owner request): the port-added 1C:Enterprise
    # (BSL) language has no upstream resource entry, so it is appended after
    # the replayed upstream order — a NARROW DEVIATION BY DESIGN that moves
    # not one existing entry. In the compact layout it sits loose after the
    # letter groups exactly like the upstream XML/YAML pair (letter 0).
    flat.append("IDM_LANG_BSL")
    compact.append(("IDM_LANG_BSL", "0"))

    lines = ["// Generated by menu-data.py --lang-order: the exact upstream order of the",
             "// two static language-menu layouts. Do not edit by hand.",
             "static constexpr int languageMenuFlatOrder[] = {"]
    lines += ["	" + command + "," for command in flat]
    lines.append("};")
    lines.append("struct LanguageMenuCompactEntry { int command; char letter; };")
    lines.append("static constexpr LanguageMenuCompactEntry languageMenuCompactOrder[] = {")
    lines += ["	{" + command + ", " + ("'" + letter + "'" if letter != "0" else "0") + "}," for command, letter in compact]
    lines.append("};")
    return "\n".join(lines) + "\n"


def key_order():
    """Emit the upstream winKeyDefs order: the priority order of the original
    accelerator table for the main command layer. TranslateAccelerator scans
    the table linearly, so a key shared by several commands fires the FIRST
    entry — this array is what decides which one that is."""
    source = (SRC / "Parameters.cpp").read_text(encoding="utf-8-sig")
    win = source.split("WinMenuKeyDefinition winKeyDefs[]", 1)[1].split("};", 1)[0]
    ids = []
    for match in re.finditer(r"^\s*{\s*VK_\w+,\s*(ID[CM]_\w+),", win, re.M):
        if match.group(1) not in ids:
            ids.append(match.group(1))
    lines = ["// Generated by menu-data.py --key-order: the upstream winKeyDefs order of the",
             "// main accelerator table — the conflict resolution priority of the original.",
             "// Do not edit by hand.",
             "static constexpr int shortcutOrderWinKeyDefs[] = {"]
    lines += ["\t" + command + "," for command in ids]
    lines.append("};")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", nargs="?", type=Path, help="Write to this file (default: stdout)")
    parser.add_argument("--tab-context", action="store_true", help="Emit the default tab context menu")
    parser.add_argument("--lang-order", action="store_true", help="Emit both upstream language-menu layouts")
    parser.add_argument("--key-order", action="store_true", help="Emit the upstream winKeyDefs accelerator priority order")
    args = parser.parse_args()
    output = args.output
    table = tab_context() if args.tab_context else lang_order() if args.lang_order else key_order() if args.key_order else generate()
    if output:
        output.write_text(table, encoding="utf-8")
    else:
        sys.stdout.write(table)
