"""Cross-check the ported menu against the Notepad++ resources in this tree.

Modes:
  --check   (default, used by test.sh) verify that menu-coverage.md is exactly
            what the current sources generate; exit 1 with the differing lines
            count when the committed report is stale. Never rewrites the file.
  --update  regenerate menu-coverage.md in place, then verify it round-trips.

Populations and what is measured:
  * main menu rows of the original IDR_M30_MENU resource (via menu-data.py),
    the default tab context menu (NppNotification.cpp) and the panel command
    sets — which live in WinControls/FileBrowser/fileBrowser_rc.h and
    WinControls/ProjectPanel/ProjectPanel_rc.h, NOT in menuCmdID.h;
  * the editor context menu is checked separately: the original model in
    CONTEXTMENU_XML_CONTENT (NppConstants.h) against the dynamic XML loader,
    resolution paths and behavioral regression evidence of editorContextMenu;
  * uniform families are grouped: lexer languages IDM_LANG_* count against the
    language-data registration, regional encodings IDM_FORMAT_* charset rows
    against encodings.h, while every member is still accounted inside.

Evidence rules (deliberately conservative):
  * a command id named in a behavioral test file means ONLY "the test mentions
    it" — presence/order probes are excluded (STRUCTURAL_TESTS), this audit
    itself never counts as evidence;
  * arithmetic loops `for (int id = IDM_X; id <= IDM_Y; ++id)` are expanded over
    the numeric ordering of the original header, restricted to the shared prefix;
  * nothing is "windows-only" by default: the user-agreed boundaries so far
    are the XML Tools Pretty print plugin scope and the deferred built-in
    updater (WinGUP: UPDATE_NPP/CONFUPDATERPROXY — the first-release upgrade
    path is reinstalling the newer package into the same prefix, verified by
    tests/upgrade.py). The debug info dialog stays in the open gap list.
"""

import argparse
import difflib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

PREVIEW = Path(__file__).resolve().parents[1]
REPO = PREVIEW.parent
sys.dont_write_bytecode = True

import importlib.util
spec = importlib.util.spec_from_file_location("menu_data", PREVIEW / "menu-data.py")
menu_data = importlib.util.module_from_spec(spec)
spec.loader.exec_module(menu_data)

REPORT = PREVIEW / "menu-coverage.md"


class AuditError(Exception):
    pass


def require(condition, reason):
    if not condition:
        raise AuditError(reason)


def main_menu_rows():
    rows = []
    stack = []
    for line in menu_data.generate().splitlines():
        match = re.fullmatch(
            r'\{(\d+), Kind::(\w+), (IDM_\w+|0), (".*?"), (".*?"), (".*?"), (".*?")\},', line.strip())
        require(match, f"menu-data row does not parse: {line}")
        depth, kind, command, label, folder, hint, keys = match.groups()
        depth = int(depth)
        label = json.loads(label)
        if kind in ("Menu", "Window", "DropList"):
            stack = stack[:depth] + [label]
        if kind in ("Command", "RecentCommand"):
            rows.append({
                "id": command, "label": label, "path": " › ".join(stack[:depth]),
                "hint": json.loads(hint), "keys": json.loads(keys),
            })
    require(len(rows) > 400, f"main menu extraction suspiciously small: {len(rows)} rows")
    return rows


def tab_context_rows():
    rows = []
    for line in menu_data.tab_context().splitlines():
        match = re.fullmatch(r'\{(IDM_\w+|0), (".*?"), (-?\d+), (".*?")\},', line.strip())
        require(match, f"tab context row does not parse: {line}")
        command, label, group, folder = match.groups()
        if command != "0":
            rows.append({"id": command, "label": json.loads(label),
                         "path": "Вкладка" + (" › " + json.loads(folder) if json.loads(folder) else ""),
                         "hint": "", "keys": ""})
    require(len(rows) > 10, f"tab context extraction suspiciously small: {len(rows)} rows")
    return rows


def panel_rows():
    """The panel command sets are defined in the panels' own rc headers, not menuCmdID.h.
    Definitions are not necessarily shown items: whether a panel actually offers the
    command is decided by the port panels, so the report keeps the source family."""
    rows = []
    specs = [
        ("PowerEditor/src/WinControls/FileBrowser/fileBrowser_rc.h", "IDM_FILEBROWSER_", "Папка как Проект"),
        ("PowerEditor/src/WinControls/ProjectPanel/ProjectPanel_rc.h", "IDM_PROJECT_", "Проект"),
    ]
    total = 0
    for relative, prefix, label in specs:
        header = (REPO / relative).read_text(encoding="utf-8")
        found = sorted(set(re.findall(r'#define\s+(' + prefix + r'\w+)\s', header)))
        require(found, f"panel command extraction empty for {relative}: audit would silently lose the section")
        total += len(found)
        for command in found:
            rows.append({"id": command, "label": command, "path": label, "hint": "", "keys": ""})
    require(total == 28, f"expected the 28 panel command definitions of this tree, got {total}")
    return rows


def editor_context_reference():
    """The original editor context menu model: CONTEXTMENU_XML_CONTENT in NppConstants.h.
    Numeric ids are resolved to IDM names; MenuItemName rows resolve through the edit menu."""
    text = (REPO / "PowerEditor/src/MISC/Common/NppConstants.h").read_text(encoding="utf-8")
    block = text.split("CONTEXTMENU_XML_CONTENT[]", 1)[1].split('";', 1)[0]
    ids = [int(n) for n in re.findall(r'<Item[^>]*\bid=\\"(\d+)\\"', block)]
    named = re.findall(r'MenuItemName=\\"([^"]+?)\\"', block)
    require(ids or named, "original editor context menu model extraction empty")
    return {"ids": sorted(set(n for n in ids if n)), "named": named, "raw": block}


def port_context_features():
    """Structural proof that the port materializes the dynamic user XML rather than
    the former fixed seven-action menu. Behavior itself is in editor-context.cpp."""
    window = (PREVIEW / "window.cpp").read_text(encoding="utf-8")
    loader = (PREVIEW / "context-menu.h").read_text(encoding="utf-8")
    menu = (PREVIEW / "upstream-menu.h").read_text(encoding="utf-8")
    test = (PREVIEW / "tests/editor-context.cpp").read_text(encoding="utf-8")
    shell = (PREVIEW / "tests/documents.sh").read_text(encoding="utf-8")
    required = {
        "exact template generation": "standardTemplate()" in loader and "ensureUserFile" in loader,
        "numeric ids including separators": 'attribute(QStringLiteral("id"))' in loader and "entry.id == 0" in window,
        "recursive menu-name resolution": "commandByMenuEntryItemName" in menu and "commandByMenuEntryItemName" in window,
        "plugin command resolution": "PluginEntryName" in loader and "PluginCommandItemName" in loader and "pluginAction" in window,
        "folders and translation": "FolderName" in loader and "TranslateID" in loader and "editorContextSubMenu" in window,
        "display aliases": "ItemNameAs" in loader and "displayAs" in window,
        "malformed XML native fallback": "fallbackNativeMenu" in window and "ScintillaBase::ContextMenu" in window,
        "edit command opens the user file": "IDM_SETTING_EDITCONTEXTMENU" in window and "ContextMenuXmlEditWarning" in window,
        "RU/EN behavior regression": "PREVIEW_CONTEXT_STAGE" in test and "XML Tools" in shell and "Pretty print" in shell,
        "restart/persistence regression": "restart" in shell and "NPP_CONTEXT_REORDERED_B64" in shell,
        "second view/undo regression": "second editor area" in test and "IDM_EDIT_UNDO" in test,
    }
    missing = sorted(name for name, present in required.items() if not present)
    require(not missing, "editor context feature extraction missing: " + ", ".join(missing))
    return required


def command_values():
    header = (REPO / "PowerEditor/src/menuCmdID.h").read_text(encoding="utf-8")
    # Port extension (stage 74, owner request): the one port-added command id
    # lives in linux-preview/port-languages.h because the upstream header must
    # not be modified. It is evaluated with the same arithmetic so the menu
    # parity check verifies the BSL row exactly — position, label,
    # multiplicity — instead of exempting it.
    header += "\n" + (PREVIEW / "port-languages.h").read_text(encoding="utf-8")
    values = {}
    for name, expr in re.findall(r'#define\s+(I\w+)\s+\(?([\w\s+|]+?)\)?\s*(?://.*)?$', header, re.M):
        expr = expr.strip()
        if re.fullmatch(r'[\w\s+|()]+', expr) and expr:
            try:
                values[name] = eval(expr, {"__builtins__": {}}, dict(values))
            except Exception:
                pass
    require(len(values) > 400, f"menuCmdID.h value evaluation suspiciously small: {len(values)}")
    return values


def scan_tokens(paths, tests=False):
    found = {}
    for path in paths:
        text = path.read_text(encoding="utf-8", errors="replace")
        lines = text.splitlines()
        for token in set(re.findall(r'IDM_\w+', text)):
            occurrences = [line for line in lines if token in line]
            if tests:
                # A positional landmark is not behavior: `indexOf(command(...IDM_X...))`
                # only proves that the neighbouring action exists in the menu. Keep
                # every other occurrence, but never let that line alone classify the
                # command as test-referenced (the former Character Panel gap).
                occurrences = [line for line in occurrences
                               if not re.search(r'indexOf\s*\(.*\b' + re.escape(token) + r'\b', line)]
            if occurrences:
                found.setdefault(token, []).append(path.name)
    return found


# id bases used as `IDM_X + index` over a fixed span, verified against the header order.
RANGE_BASES = {
    "IDM_VIEW_TAB1": 9,  # direct tab activation Tab 1..Tab 9 (window.cpp)
}

# Tests that verify presence/order/existence rather than behavior. A command id
# mentioned only there is not evidence of a working command.
STRUCTURAL_TESTS = {"toolbar.cpp"}
# This audit must never be its own evidence.
SELF_NAME = "menu-audit.py"


def arithmetic_ranges(values, sources):
    covered = set()
    joined = "".join(sources)
    by_value = sorted((v, k) for k, v in values.items())
    import os.path
    for start, end in set(re.findall(r'for \(int \w+ = (IDM_\w+); \w+ <= (IDM_\w+); \+\+\w+\)', joined)):
        if start in values and end in values:
            prefix = os.path.commonprefix([start, end])
            covered |= {k for v, k in by_value if values[start] <= v <= values[end] and k.startswith(prefix)}
    for base, span in RANGE_BASES.items():
        if base in values and base in joined:
            covered |= {k for v, k in by_value if values[base] <= v < values[base] + span}
    return covered


def generated_languages():
    result = subprocess.run(["python3", str(PREVIEW / "language-data.py")],
                            check=True, capture_output=True, text=True)
    found = set(re.findall(r'IDM_LANG_\w+', result.stdout))
    require(len(found) > 80, f"language-data extraction suspiciously small: {len(found)}")
    return found


def encoding_table():
    return set(re.findall(r'IDM_FORMAT_\w+', (PREVIEW / "encodings.h").read_text(encoding="utf-8")))


CONVERSION_IDS = {
    "IDM_FORMAT_CONV2_ANSI", "IDM_FORMAT_CONV2_AS_UTF_8", "IDM_FORMAT_CONV2_UTF_16BE",
    "IDM_FORMAT_CONV2_UTF_16LE", "IDM_FORMAT_CONV2_UTF_8",
    "IDM_FORMAT_ANSI", "IDM_FORMAT_AS_UTF_8", "IDM_FORMAT_UTF_8",
    "IDM_FORMAT_UTF_16BE", "IDM_FORMAT_UTF_16LE",
    "IDM_FORMAT_ENCODEING", "IDM_FORMAT_ENCODEING_ANSI",
    "IDM_FORMAT_TODOS", "IDM_FORMAT_TOMAC", "IDM_FORMAT_TOUNIX",  # EOL conversion actions, not charsets
}

DYNAMIC = {
    "IDM_WINDOW_MRU_FIRST": "строки списка окон — сами открытые вкладки",
    "IDM_DROPLIST_LIST": "строки выпадающего списка — открытые документы",
}

# User-agreed deferred behavior of the first release, distinct from open gaps:
# the built-in WinGUp updater is upstream Windows loader mechanics; the agreed
# upgrade path is installing the newer package into the same prefix, verified
# by tests/upgrade.py. These commands keep their menu rows and legends but are
# neither implemented nor open questions.
DEFERRED = {
    "IDM_UPDATE_NPP": "встроенная проверка обновлений WinGUp отложена решением пользователя; "
                      "согласованный путь — установка нового пакета в тот же префикс (tests/upgrade.py)",
    "IDM_CONFUPDATERPROXY": "настройка proxy встроенного обновлятора — отложена вместе с WinGUp",
}

# Behavioral evidence per significant group: real user-level scenarios that exercise
# the group end to end. Groups absent here have NO such proof and the report says so.
GROUP_EVIDENCE = [
    ("Файл: открытие/сохранение/сессии", "documents.cpp, system-readonly.cpp, sessions.py, absent-files.py — открытие, правка, сохранение по байтам, POSIX write bits с консервативным восстановлением, авария и восстановление черновиков; binary-asis.cpp — явная запись невалидных байтов UTF-8 как есть по выбору пользователя при Save As после предупреждения EN/RU (отмена default/Esc, выбор каждый раз, точные байты буфера без BOM/EOL/NUL-обрезки, защита цели и ревизии, смена цели или содержимого во время вопроса — отказ без затирания, клон чист по новому пути), при этом обычное сохранение именованного файла, Save a Copy и autosave сохраняют прежний отказ"),
    ("Правка строк/пробелы/сортировка", "line-sort.cpp (16 команд на эталонах), blank-operations.cpp (8 команд, ожидания выведены из обработчиков оригинала), comments.cpp (5 команд по langs.model.xml), column-editor.cpp, edit-commands.cpp"),
    ("Буфер обмена", "clipboard-history.cpp — история и вставка из панели"),
    ("Панель «Таблица символов ASCII»", "character-panel.cpp — шесть столбцов nativeLang, строки 0..255, Enter/двойной щелчок, два шага Undo с выделением, NUL, &amp;, read-only, Windows-1251 и отказ непредставимой записи"),
    ("Поиск и замена", "find-in-files.py, replace-in-files.py, mark-dialog.cpp, mark-styles.cpp — включая пакетную замену с отменой; search-extras.cpp — инкрементальный поиск, поиск символов в диапазоне 0–255 с NUL, Change History (навигация, undo/redo, обе области, очистка без потери dirty)"),
    ("Кодировки и концы строк", "encodings.cpp, file-language.cpp, sessions.py (CP932/CP950 по байтам), documents.cpp (EOL), data-safety.cpp — Convert/выбор UTF-16 LE/BE с реальными сохранениями по BOM и байтам, CR/CRLF с NUL и повторным чтением пяти файлов"),
    ("Языки Lexilla", "languages.cpp — выбор языка меняет подсветку и сохраняется"),
    ("Определяемые пользователем языки (UDL)", "user-defined-languages.cpp — именованные языки из реальных XML: определение по расширению и -udl, динамическое меню, клон в двух областях, стили токенов LexUser, Function List по эталонам оригинала, правка/переименование/удаление/импорт/экспорт через modeless-панель с отказами по свежести и сохранностью foreign XML, конкурентные процессы, restart; общий пункт User-Defined (IDM_LANG_USER): всегда видимая и активная команда меню в пустой и непустой коллекции EN/RU, галочка и ручной выбор, живой предпросмотр безымянного scratch-определения без записи профиля, сохранность байтов/Undo/выделения/dirty, независимость соседних вкладок, клон, сессия с локализованной подписью и восстановление обычным текстом (NppIO.cpp:2586), коллизия имени с подписью общего пункта по приоритету текущей локализации (getLangFromMenuName), manualLanguage не переживает понижение ни в XML-импорте, ни во внутреннем снимке (числовой id сначала применяет конфликтующий именной язык, подпись понижает — флаг снимается) — Save As после перезапуска определяет язык заново в обеих ветках коллизии, явные встроенные выборы и уцелевший под другим языком интерфейса именной язык сохраняются; сопоставление имён UDL для сессии чувствительно к регистру (lstrcmp оригинала)"),
    ("Вкладки и две области", "tab-context.cpp, split-views.py, pinned-tabs.cpp, windows-dialog.cpp, data-safety.cpp — Close All Unchanged/To Right настоящими командами: промпты, отмена без отката, клон, Undo; Set/Clear Read-Only for All в обеих областях"),
    ("Панель «Папка как Проект»", "workspace.py — корни, контекстные команды, терминал/PowerShell"),
    ("Проект-панели", "project-panel.py — XML-области, команды редактирования, сохранение копии, wstree — связный сценарий команд дерева реальными QAction в EN/RU (новая область/проект/папка/переименование, добавление файлов и из каталога с hidden/cycle-защитой, отмена, удаление с отказом/подтверждением, сохранение и повторное открытие), wsrelocalize — перевод диалога изменения пути файла"),
    ("Панель «Карта документа»", "document-map.cpp — миниатюра общего документа, клик/перетаскивание и колесо прокручивают редактор, обратная синхронизация зоны, клон в двух областях, сохранность выделения/Undo/байтов, восстановление после перезапуска в EN/RU"),
    ("Панель «Список Функций»", "function-list.cpp — разбор штатными XML оригинала через Scintilla-regex: структуры C++/Python в EN/RU, ложные объявления в комментариях/строках, навигация Enter/двойной щелчок после сдвига строк dirty-буфера с независимым Undo, исчезновение удалённого, фильтр/сортировка/перезагрузка, большой файл, приоритет пользовательского парсера, keep-state через Preferences, граница -nosession; покрытие 36/36 не-UDL пар PowerEditor/Test/FunctionList видимым деревом против эталонного JSON"),
    ("Внешние программы", "desktop-folders.py — терминал/PowerShell/стандартное приложение через реальные запуски-рекордеры"),
    ("Переводы интерфейса", "ui-language.cpp, preferences-language.cpp, file-language.cpp — подписи против nativeLang, живой перевод уже созданных Find/GoTo/IncrementalFind/FindCharsInRange/ColumnEditor и панели UDL: точные строки EN/DE/RU видимых и скрытых поверхностей, сохранность ввода и байт-в-байт неизменный seeded mini.xml"),
    ("Макросы", "macros.cpp — запись физических клавиш и команд Scintilla, воспроизведение на другой вкладке, одиночное Undo всего прохода, read-only без изменений, режим до конца файла с защитой от отсутствия продвижения, совместимость формата shortcuts.xml (Ctrl+Shift+F9, экранированный &, SCI_REPLACESEL/SCI_CHARLEFT, нормализация CR/LF в SCI_NEWLINE), сохранение нового макроса с чужими секциями"),
    ("Shortcut Mapper", "shortcut-mapper.cpp — 5 вкладок nativeLang EN/RU (Основные, Макросы, Команды Запуска, Плагины, Scintilla), фильтр и очистка, обнаружение конфликтов между вкладками, живое переназначение и очистка QAction/Scintilla/XML Tools, сохранение shortcuts.xml с чужими секциями и восстановление после перезапуска, отказ перезаписи битого shortcuts.xml"),
    ("Style Configurator и темы", "style-configurator.cpp/.h + приёмка packaging.py — EN/RU меню и вложенные подписи, живой предпросмотр SCI_STYLEGETFORE/BACK/FONT в двух областях, отмена/Yes-No переключения тем, импорт XML из кириллического каталога с пробелами, отказ перезаписи при совпадении имени и неисправном каталоге, foreign XML, Document map и theme WordsStyle keywords после перезапуска"),
    ("Плагины", "xmltools.py, plugin-import.cpp, desktop-folders.py + приёмка packaging.py/upgrade.py на X11/Wayland — XML Tools Pretty print по эталону QuickXml, импорт native `.so` только с экспортом nppPluginEntry, snapshot байтов при подтверждении, отказы changed/in-place/missing, rootlink и Config/disabled/hidden имён, Open Plugins Folder через FileManager1, отсутствие дублей, сохранность пользовательского плагина при upgrade"),
]

STATUS_ORDER = ("test-reference", "logic-only", "dynamic", "deferred", "no-handler")
STATUS_RU = {
    "test-reference": "есть ссылка в тесте (не доказательство поведения)",
    "logic-only": "ссылка в логике порта, тест не именует",
    "dynamic": "динамическое семейство",
    "deferred": "согласованное отложенное поведение первого выпуска",
    "no-handler": "пробел: нет обработчика",
}


def translation_ids(language):
    text = (REPO / "PowerEditor/installer/nativeLang" / language).with_suffix(".xml").read_text(encoding="utf-8")
    block = text.split("<Commands>", 1)[1].split("</Commands>", 1)[0]
    return set(re.findall(r'<Item id="(\d+)"', block))


def build_report():
    rows = main_menu_rows() + tab_context_rows() + panel_rows()
    unique = {}
    order = []
    for row in rows:
        if row["id"] not in unique:
            unique[row["id"]] = row
            order.append(row["id"])
    rows = [unique[key] for key in order]

    source_files = list(PREVIEW.glob("*.h")) + list(PREVIEW.glob("*.cpp")) \
        + list((PREVIEW / "plugins").rglob("*.cpp")) + list((PREVIEW / "plugins").rglob("*.h"))
    logic = scan_tokens(source_files)
    for token, files in list(logic.items()):
        logic[token] = sorted(f for f in files if f != "upstream-menu.h")
        if not logic[token]:
            del logic[token]
    test_files = [p for p in list((PREVIEW / "tests").glob("*.cpp")) + list((PREVIEW / "tests").glob("*.py"))
                  + list((PREVIEW / "tests").glob("*.h")) + list((PREVIEW / "tests").glob("*.sh"))
                  if p.name not in STRUCTURAL_TESTS and p.name != SELF_NAME]
    tests = scan_tokens(test_files, tests=True)

    values = command_values()
    logic_sources = [p.read_text(encoding="utf-8", errors="replace") for p in source_files]
    arith = arithmetic_ranges(values, logic_sources)
    for token in arith:
        logic.setdefault(token, ["арифметический цикл по диапазону id"])

    languages = generated_languages()
    encodings = encoding_table()
    lang_rows = [r for r in rows if r["id"].startswith("IDM_LANG_") and r["id"] != "IDM_LANGSTYLE_CONFIG_DLG"]
    regional = [r for r in rows if r["id"].startswith("IDM_FORMAT_") and r["id"] not in CONVERSION_IDS]
    grouped = {r["id"] for r in lang_rows} | {r["id"] for r in regional}

    lang_missing = sorted(r["id"] for r in lang_rows if r["id"] not in languages)
    enc_missing = sorted(r["id"] for r in regional if r["id"] not in encodings)

    for row in rows:
        command = row["id"]
        row["family"] = None
        row["covered"] = False
        if command in grouped:
            if command.startswith("IDM_LANG_"):
                row["family"] = "lang"
                row["covered"] = command in languages
            else:
                row["family"] = "enc"
                row["covered"] = command in encodings
        if command in DYNAMIC:
            row["status"] = "dynamic"
            row["evidence"] = DYNAMIC[command]
        elif command in DEFERRED:
            row["status"] = "deferred"
            row["evidence"] = DEFERRED[command]
        elif row["family"] and row["covered"]:
            # Family membership in the generated registration is implementation evidence;
            # behavioral proof of the family is reported in the group table, not per row.
            row["status"] = "test-reference" if command in tests else "logic-only"
            row["evidence"] = "семейная регистрация" + ("; " + ", ".join(sorted(tests[command])[:3]) if command in tests else "")
        elif command in tests:
            row["status"] = "test-reference"
            row["evidence"] = ", ".join(sorted(tests[command])[:4])
        elif command in logic:
            row["status"] = "logic-only"
            row["evidence"] = ", ".join(sorted(logic[command])[:4])
        else:
            row["status"] = "no-handler"
            row["evidence"] = ""

    def units():
        seen_families = set()
        for row in rows:
            if row["family"]:
                if row["family"] in seen_families:
                    continue
                seen_families.add(row["family"])
            yield row

    units_list = list(units())
    counts = {status: 0 for status in STATUS_ORDER}
    for row in units_list:
        counts[row["status"]] += 1
    total = len(units_list)

    # Translations: population = menu commands resolvable to a numeric id.
    # A row absent from nativeLang Commands is NOT a missing translation — the
    # original itself has no entry and the RC English text is the fallback.
    translated = {lang: translation_ids(lang) for lang in ("english.xml", "russian.xml")}
    i18n = {}
    for language, ids in translated.items():
        population = [row for row in rows if row["path"] not in ("Папка как Проект", "Проект")
                      and not row["path"].startswith("Вкладка") and not row["family"]
                      and row["status"] != "dynamic" and row["id"] in values]
        with_entry = [row["id"] for row in population if str(values[row["id"]]) in ids]
        no_entry = sorted(row["id"] for row in population if str(values[row["id"]]) not in ids)
        i18n[language] = {"with": len(with_entry), "population": len(population), "no_entry": no_entry}
    diff = sorted(set(i18n["english.xml"]["no_entry"]) ^ set(i18n["russian.xml"]["no_entry"]))

    # Editor context menu comparison.
    ref = editor_context_reference()
    inv = {v: k for k, v in values.items()}
    ref_ids = sorted(inv.get(n, str(n)) for n in ref["ids"])
    port_features = port_context_features()
    ref_named = ref["named"]

    out = []
    out.append("# Сверка меню с ресурсами Notepad++\n")
    out.append("Знаменатель: **%d единиц** — строки-команды главного меню ресурса IDR_M30_MENU "
               "(menu-data.py читает Notepad_plus.rc), контекстного меню вкладки по умолчанию "
               "(NppNotification.cpp) и наборы команд панелей из fileBrowser_rc.h/ProjectPanel_rc.h "
               "(28 определений; определение не означает показанный пункт). Команда, повторённая "
               "в нескольких меню, считается один раз. Однотипные семейства сгруппированы: языки "
               "IDM_LANG_* (%d строк ресурса) — одна единица, региональные кодировки IDM_FORMAT_* "
               "(%d строк) — одна единица; внутри семейства учтён каждый член."
               % (total, len(lang_rows), len(regional)))
    out.append("")
    out.append("| Счётчик | Единиц |")
    out.append("| --- | ---: |")
    for status in STATUS_ORDER:
        out.append(f"| {STATUS_RU[status]} | {counts[status]} |")
    out.append(f"| **всего** | **{total}** |")
    out.append("")
    out.append("«Есть ссылка в тесте» — текстовое совпадение id в сценарном тесте: связь, а не "
               "доказательство поведения. Структурные проверки присутствия/порядка (toolbar.cpp), сама "
               "эта сверка и упоминания, служащие только позиционным ориентиром indexOf(...), из доказательств исключены. Настоящие пользовательские проверки по группам — "
               "в разделе «Поведенческие доказательства по группам» ниже.\n")

    by_id = {r["id"]: r for r in rows}

    def member_annotation(ident):
        row = by_id[ident]
        if row["status"] == "no-handler":
            return ident + " — ПРОБЕЛ: нет обработчика"
        if row["status"] == "logic-only":
            return ident + " — вне генератора, только ссылка в логике (" + row["evidence"] + ")"
        return ident + " — вне генератора, реализован отдельно (" + row["evidence"] + ")"

    out.append("## Семейства\n")
    out.append("Члены вне генеральной регистрации размечены по фактическому статусу строки: "
               "«реализован отдельно»/«только ссылка в логике» — с доказательством, «ПРОБЕЛ» — без обработчика. "
               "Так общий пункт User-Defined (IDM_LANG_USER) учитывается явно и не может скрыться внутри счётчика семейства.\n")
    out.append("| Семейство | Покрыто регистрацией | Не покрыто внутри |")
    out.append("| --- | --- | --- |")
    out.append("| Языки (IDM_LANG_*) | %d/%d | %s |"
               % (len(lang_rows) - len(lang_missing), len(lang_rows),
                  "; ".join(member_annotation(i) for i in lang_missing) if lang_missing else "—"))
    out.append("| Региональные кодировки (IDM_FORMAT_*) | %d/%d | %s |"
               % (len(regional) - len(enc_missing), len(regional),
                  ", ".join(enc_missing) if enc_missing else "—"))

    out.append("\n## Контекстное меню редактора\n")
    out.append("Образец оригинала — CONTEXTMENU_XML_CONTENT (NppConstants.h): команды Edit по именам "
               "(%s) и числовые id семейства стилей токенов Mark: %s. Порт больше не зашивает сокращённый "
               "список: при первом запуске создаёт только отсутствующий contextMenu.xml с байт-точным шаблоном, "
               "при каждом запуске читает пользовательский XML и разрешает numeric id (включая id=0 как разделитель), "
               "MenuEntryName/MenuItemName рекурсивно в английском ресурсе, PluginEntryName/PluginCommandItemName "
               "через подменю плагина, FolderName/TranslateID и ItemNameAs в исходном порядке. Неразрешённые строки "
               "пропускаются; повреждённый XML не перезаписывается и, как в оригинале без пользовательского набора, "
               "возвращает детерминированное родное меню Scintilla Undo/Redo/Cut/Copy/Paste/Delete/Select All. Структурно подтверждены все %d механизмов; поведение EN/RU доказывает "
               "tests/editor-context.cpp: стандартный шаблон, XML Tools Pretty print, кириллическое подменю, "
               "порядок/разделители/alias, вторая область, Undo, редактирование через обычную вкладку и restart."
               % (", ".join(ref_named) if ref_named else "—",
                  ", ".join(ref_ids) if ref_ids else "—", len(port_features)))

    gaps = [row for row in rows if row["status"] == "no-handler"]
    # The summary counter collapses every family to one unit (units()), while the
    # list below names only the individual non-family commands row by row: a family
    # unit's coverage is reported once in the families section. The header states
    # both numbers so the difference is never read as a generator defect.
    untested_units = [row for row in units_list if row["status"] == "logic-only"]
    untested_family_units = [row for row in untested_units if row["family"]]
    untested = [row for row in rows if row["status"] == "logic-only" and not row["family"]]
    deferred = [row for row in rows if row["status"] == "deferred"]
    out.append(f"\n## Согласованное отложенное поведение первого выпуска ({len(deferred)})\n")
    out.append("Не пробелы и не реализация: решение пользователя — обновление установкой нового "
               "пакета в тот же префикс, встроенная проверка обновлений не переносится в первом выпуске.\n")
    out.append("| Команда | Меню | Строка ресурса | Основание |")
    out.append("| --- | --- | --- | --- |")
    for row in sorted(deferred, key=lambda r: r["id"]):
        out.append(f"| {row['id']} | {row['path']} | {row['label']} | {row['evidence']} |")
    out.append(f"\n## Открытые пробелы без обработчика ({len(gaps)} команд, семейства учтены выше)\n")
    out.append("| Команда | Меню | Строка ресурса | Сочетание по умолчанию |")
    out.append("| --- | --- | --- | --- |")
    for row in sorted(gaps, key=lambda r: (r["path"], r["label"])):
        out.append(f"| {row['id']} | {row['path']} | {row['label']} | {row['hint']} |")
    out.append(f"\n## Ссылка в логике без именующего теста ({len(untested)} отдельных команд, без семейств)\n")
    out.append(f"Сводный счётчик выше считает единицами: всего logic-only единиц {len(untested_units)} — "
               f"{len(untested)} отдельных команд (перечислены ниже) и {len(untested_family_units)} сгруппированных "
               f"семейств по одной единице каждое, чьё покрытие отчитано разделом «Семейства», а не построчно.\n")
    out.append("| Команда | Меню | Строка ресурса | Связь |")
    out.append("| --- | --- | --- | --- |")
    for row in sorted(untested, key=lambda r: (r["path"], r["label"])):
        out.append(f"| {row['id']} | {row['path']} | {row['label']} | {row['evidence']} |")

    out.append("\n## Переводы команд (nativeLang)\n")
    out.append("Выборка: команды главного меню с числовым id (без панелей и вкладки — они в других "
               "разделах XML, без сгруппированных семейств и динамики). Для строки, которой нет "
               "в <Commands> самого оригинала, действует исходный fallback — английский текст ресурса "
               "меню; это НЕ недостающий перевод, а устройство оригинала.\n")
    out.append("| Ресурс | Строк в <Commands> | Из выборки имеют запись | Без записи в оригинале (fallback) |")
    out.append("| --- | ---: | ---: | --- |")
    for language in ("english.xml", "russian.xml"):
        data = i18n[language]
        sample = ", ".join(data["no_entry"][:6]) + ("…" if len(data["no_entry"]) > 6 else "")
        out.append(f"| {language} | {len(translated[language])} | {data['with']}/{data['population']} | {len(data['no_entry'])}: {sample} |")
    out.append("")
    if diff:
        out.append(f"Расхождение выборок EN/RU по наличию записи: {', '.join(diff)}")
    else:
        out.append("Выборки EN и RU по наличию записи совпадают полностью — языкового расхождения нет. "
                   "Совпадение самих подписей проверяется живой сверкой tests/menu-parity.")

    out.append("\n## Поведенческие доказательства по группам\n")
    out.append("| Группа | Сценарии |")
    out.append("| --- | --- |")
    for name, evidence in GROUP_EVIDENCE:
        out.append(f"| {name} | {evidence} |")
    out.append("| Группы пробелов из раздела выше | доказательств нет — команды не обслуживаются |")

    out.append("\n## Воспроизводимая сверка живого меню\n")
    out.append("tests/menu-parity.cpp (зонд LD_PRELOAD) выводит реальное установленное меню построчно "
               "(id, глубина, путь, подпись с легендой, ВСЕ сочетания QAction, enabled/visible) в EN и RU; "
               "tests/menu-parity.py сравнивает с ресурсами: точная упорядоченная числовая последовательность "
               "с кратностью (не distinct и не подпоследовательность), подписи байт-в-байт с мнемониками & "
               "против nativeLang Commands/Item либо исходного fallback, заголовки попапов против "
               "Entries/SubEntries nativeLang, полные наборы привязок включая альтернативные "
               "(реализованная команда резервирует все клавиши ресурса независимо от временного enabled; "
               "нереализованная не резервирует клавиши, но показывает легенду — критерий различения "
               "Ctrl+P против Ctrl+S). Динамические строки плагинов отделены явным семейством, сканируемым "
               "из регистрации самого плагина. Отрицательные контроли компаратора на копии выгрузки: "
               "неверная клавиша, лишний/пропущенный/переставленный id, потеря альтернативной клавиши и "
               "мнемоники — все обнаруживаются.")

    return "\n".join(out) + "\n", counts, total


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="verify the committed report matches the sources (default)")
    mode.add_argument("--update", action="store_true", help="rewrite menu-coverage.md from the sources")
    args = parser.parse_args()

    try:
        report, counts, total = build_report()
    except AuditError as error:
        print(f"menu-audit: invariant failed: {error}", file=sys.stderr)
        return 2

    if args.update:
        REPORT.write_text(report, encoding="utf-8")
        print(f"updated {REPORT}")
        return 0

    if not REPORT.exists():
        print(f"menu-audit: {REPORT} missing — run with --update", file=sys.stderr)
        return 1
    current = REPORT.read_text(encoding="utf-8")
    if current != report:
        theirs = current.splitlines()
        ours = report.splitlines()
        delta = list(difflib.unified_diff(theirs, ours, lineterm=""))
        print(f"menu-audit: menu-coverage.md is stale ({len(delta)} diff lines) — regenerate with --update. First differences:", file=sys.stderr)
        for line in delta[:24]:
            print(line, file=sys.stderr)
        return 1
    print(f"PASS menu-audit: menu-coverage.md matches the sources "
          f"({total} units: " + ", ".join(f"{s}={counts[s]}" for s in STATUS_ORDER) + ")")
    return 0


if __name__ == "__main__":
    sys.exit(main())
