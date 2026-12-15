"""Export the built-in toolbar order, separators and default light/dark images."""

import os
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def write_if_changed(path, data):
    if path.exists() and path.read_bytes() == data:
        return
    pending = path.with_name(path.name + ".new")
    pending.write_bytes(data)
    pending.replace(path)


def generate(data_path, qrc_path):
    src = Path(__file__).resolve().parent.parent / "PowerEditor" / "src"
    cpp = (src / "Notepad_plus.cpp").read_text(encoding="utf-8-sig")
    table = re.search(r"ToolBarButtonUnit\s+toolBarIcons\[\]\s*\{(.*?)\n\s*\};", cpp, re.S)
    if not table:
        raise ValueError("toolBarIcons[] not found")
    # Strip comments before splitting the flat rows of ToolBarButtonUnit.
    body = re.sub(r"//[^\n]*", "", table[1])
    rc = (src / "Notepad_plus.rc").read_text(encoding="utf-8-sig")
    images = dict(re.findall(r'^\s*(\w+)\s+(?:ICON|BITMAP)\s+"([^"]+)"', rc, re.M))
    root = ET.Element("RCC")
    resource = ET.SubElement(root, "qresource", prefix="/toolbar")
    aliases = {}

    def icon(key):
        path = src / images[key]
        if not path.is_file():
            raise FileNotFoundError(path)
        alias = path.relative_to(src / "icons").as_posix()
        if alias not in aliases:
            ET.SubElement(resource, "file", alias=alias).text = os.path.relpath(path, qrc_path.parent)
            aliases[alias] = f'":/toolbar/{alias}"'
        return aliases[alias]

    # ToolBarButtonUnit columns: 0 cmd, 1 fluent light, 2 its disabled, 3
    # filled light, 4 its disabled, 5 fluent dark, 6 its disabled, 7 filled
    # dark, 8 its disabled, 9 the classic standard bitmap.
    rows = []
    for line in body.splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r"\s*\{([^{}]+)\},?\s*", line)
        if not match:
            raise ValueError(f"Unexpected toolbar row: {line}")
        columns = [value.strip() for value in match[1].split(",")]
        if len(columns) != 10:
            raise ValueError(f"Expected ten fields in toolbar row: {line}")
        command = columns[0]
        if command == "0":
            rows.append("{0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},")
        else:
            def keyed(index):
                key = columns[index]
                base = columns[index - 1]
                return "nullptr" if key == base and index in (2, 4, 6, 8) else icon(key)
            fluent, fluent_dis = icon(columns[1]), keyed(2)
            filled, filled_dis = icon(columns[3]), keyed(4)
            dark, dark_dis = icon(columns[5]), keyed(6)
            dark2, dark2_dis = icon(columns[7]), keyed(8)
            rows.append(f"{{{command}, {icon(columns[9])}, {fluent}, {fluent_dis}, {filled}, {filled_dis}, {dark}, {dark_dis}, {dark2}, {dark2_dis}}},")
    if not rows:
        raise ValueError("Empty toolbar")
    ET.indent(root, space="    ")
    write_if_changed(data_path, ("\n".join(rows) + "\n").encode())
    write_if_changed(qrc_path, ET.tostring(root, encoding="utf-8") + b"\n")


if __name__ == "__main__":
    generate(Path(sys.argv[1]), Path(sys.argv[2]))
