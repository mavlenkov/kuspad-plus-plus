"""Reproducible audit of all 96 interface language catalogs.

Runs inside linux-preview/test.sh after the build, cheap and offline: the inputs
are the upstream nativeLang XMLs of this tree, the port supplements in
linux-preview/translations/ and the generated runtime artifacts in work/ui-languages/.

What is verified (FAIL = a port-side defect, the test exits non-zero):
  * every upstream XML parses and yields a Native-Langue catalog;
  * the English generated catalog carries every upstream English key and every
    port/ key — the fallback chain can never end in an empty string for a key
    the application actually resolves through the catalogs;
  * the supplements exist exactly for english and russian, their port/ key sets
    are identical (185 keys), no value is empty, and the $TOKENS$/%1 parameters
    of every russian value match the english original of the same key;
  * every port/ key statically referenced from the linux-preview sources exists
    in both supplements — a missing one would surface as a visibly empty caption;
  * the placeholder filter invariant holds in the final generated artifacts of
    every language: surviving entries carry exactly the English token set;
  * the generated artifacts are reproducible — a fresh generate() in a temporary
    directory is byte-identical with work/ui-languages/*.json, so the shipped
    catalogs really are what this tree produces;
  * russian specifically: the message/ overrides of the supplement fill keys the
    upstream russian.xml does not translate, never shadow upstream text.

What is only REPORTED (upstream incompleteness, never a test failure):
  * keys a language XML does not carry at all (absent) or carries with an empty
    value (empty shell) — both fall back to English at runtime, so they are
    untranslated English text in that language's UI, never broken gaps;
  * keys dropped by the placeholder filter (the upstream translation broke the
    $TOKENS$/%1 parameters — dropping is the designed defence);
  * keys present in a language but unknown to English (upstream extras/outdated
    rows — harmless, they are simply never looked up).

Text identical to English is NOT evidence of an unfinished translation (many
languages share product names, acronyms and numerals) and is never counted.

--update regenerates l10n-audit.md, --check verifies the committed report is in
sync with the sources. The committed report is a compact per-language table with
the methodology, not a data dump.
"""

from pathlib import Path
import importlib.util
import json
import re
import sys
import tempfile

sys.dont_write_bytecode = True

PREVIEW = Path(__file__).resolve().parent.parent
UPSTREAM = PREVIEW.parent / "PowerEditor"

spec = importlib.util.spec_from_file_location("uild", PREVIEW / "ui-language-data.py")
uild = importlib.util.module_from_spec(spec)
spec.loader.exec_module(uild)

PLACEHOLDERS = re.compile(r"\$[A-Z][A-Z0-9_]*\$|%[1-9][0-9]?")


def fail(message):
    print("FAIL l10n-audit:", message)
    sys.exit(1)


def tokens(value):
    return sorted(PLACEHOLDERS.findall(value))


def load_catalogs():
    """Extract every upstream XML once: values, empty shells, generated overlay."""
    directory = UPSTREAM / "installer/nativeLang"
    paths = sorted(directory.glob("*.xml"))
    if len(paths) != 96:
        fail(f"expected 96 upstream nativeLang XMLs, found {len(paths)}")
    result = {}
    for path in paths:
        try:
            root = uild.native_language(path)
        except Exception as error:
            fail(f"{path.name} does not parse: {error}")
        if root is None:
            fail(f"{path.name} has no Native-Langue node")
        empties = set()
        data = uild.catalog(root, empties)
        result[path.stem] = {"xml": data, "empties": empties, "name": root.attrib.get("name", "")}
    return result


def load_generated():
    """The runtime artifacts exactly as generate() writes them — fresh, in memory."""
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        uild.generate(out)
        return {path.stem: json.loads(path.read_text(encoding="utf-8")) for path in out.glob("*.json") if path.stem != "languages"}


def referenced_keys():
    """Statically resolvable catalog lookups of the port sources.

    Under-approximation by construction (documented in the report): dynamic key
    assembly is invisible to a regex scan. Every menu/* upstream key counts as
    referenced because the port mirrors the upstream menu tree wholesale and the
    menu-parity probe proves the rows exist.
    """
    values = {}
    headers = [UPSTREAM / "src/menuCmdID.h"]
    headers += list((UPSTREAM / "src/WinControls").rglob("*.h"))
    for header in headers:
        try:
            text = header.read_text(encoding="utf-8-sig", errors="replace")
        except OSError:
            continue
        for name, expr in re.findall(r'#define\s+(I\w+)\s+\(?([\w\s+|]+?)\)?\s*(?://.*)?$', text, re.M):
            expr = expr.strip()
            if re.fullmatch(r'[\w\s+|()]+', expr) and expr:
                try:
                    values[name] = eval(expr, {"__builtins__": {}}, dict(values))
                except Exception:
                    pass

    keys = {"port": set(), "misc": set(), "message": set(), "dialog": set(), "panel": set(), "menu_commands": set()}
    unresolved_dialog = 0
    sources = [p for p in PREVIEW.glob("*.cpp")] + [p for p in PREVIEW.glob("*.h")]
    literal = r'"((?:[^"\\]|\\.)*)"'

    def unescape(text):
        return text.replace('\\"', '"').replace("\\n", "\n").replace("\\\\", "\\")

    for path in sources:
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r'(?:NppUiLanguage::)?\bport\(' + literal, text):
            keys["port"].add(unescape(match[1]))
        for match in re.finditer(r'(?:NppUiLanguage::)?\bmisc\(' + literal, text):
            keys["misc"].add("misc/" + unescape(match[1]))
        for match in re.finditer(r'(?:NppUiLanguage::)?\bmessage\(' + literal + r'\s*,\s*' + literal, text):
            keys["message"].add("message/" + unescape(match[1]) + "/" + unescape(match[2]))
        for match in re.finditer(r'(?:NppUiLanguage::)?\bpanel\(' + literal + r'\s*,\s*' + literal, text):
            keys["panel"].add("panel/" + unescape(match[1]) + "/" + unescape(match[2]))
        for match in re.finditer(r'(?:NppUiLanguage::)?\b(?:dialog|combo)\(' + literal + r'\s*,\s*(\w+)', text):
            section, control = unescape(match[1]), match[2]
            number = values.get(control)
            if number is None and control.isdigit():
                number = int(control)
            if number is None:
                unresolved_dialog += 1
            else:
                keys["dialog"].add(f"dialog/{section}/{number}")
        for match in re.finditer(r'(?:NppUiLanguage::)?\battribute\(' + literal + r'\s*,\s*' + literal, text):
            keys["dialog"].add("dialog/" + unescape(match[1]) + "/@" + unescape(match[2]))
        for match in re.finditer(r'\bcommandCaption\((\w+)\)', text):
            number = values.get(match[1])
            if number is None and match[1].isdigit():
                number = int(match[1])
            if number is not None:
                keys["menu_commands"].add(f"menu/Commands/{number}")
    # Generic caption factories (the editing page's checkbox/caption lambdas and
    # their siblings) pass the control id into a section-fixed dialog() lookup
    # deep inside the factory — invisible to the literal scan above. The numeric
    # control ids of upstream are unique per control in practice, so resolving
    # every captioned IDC_/numeric argument and matching the dialog keys by their
    # trailing number recovers those references section-independently.
    control_numbers = set()
    for path in sources:
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r'\b(?:caption|checkbox|radio|pushbutton|groupbox)\((\w+)', text):
            number = values.get(match[1])
            if number is None and match[1].isdigit():
                number = int(match[1])
            # Custom control ids of upstream are four digits and up; the small ones
            # are generic dialog artifacts (IDOK/IDCANCEL/static) shared across every
            # dialog, so matching keys by them would collide across sections.
            if number is not None and number >= 1000:
                control_numbers.add(number)
    keys["control_numbers"] = control_numbers
    return keys, unresolved_dialog


def audit():
    catalogs = load_catalogs()
    generated = load_generated()
    english_xml = catalogs["english"]["xml"]
    baseline = set(english_xml)
    if len(baseline) < 1500:
        fail(f"english baseline suspiciously small: {len(baseline)}")

    supplements = {}
    for path in sorted((PREVIEW / "translations").glob("*.json")):
        supplements[path.stem] = json.loads(path.read_text(encoding="utf-8"))
    if set(supplements) != {"english", "russian"}:
        fail(f"unexpected supplement files: {sorted(supplements)}")
    en_port = {k if k.startswith("message/") else "port/" + k: v for k, v in supplements["english"].items()}
    ru_port = {k if k.startswith("message/") else "port/" + k: v for k, v in supplements["russian"].items()}
    en_port_only = {k: v for k, v in en_port.items() if k.startswith("port/")}
    ru_port_only = {k: v for k, v in ru_port.items() if k.startswith("port/")}
    if set(en_port_only) != set(ru_port_only):
        diff = sorted(set(en_port_only) ^ set(ru_port_only))
        fail(f"english/russian port key sets differ: {diff[:5]}")
    if len(en_port_only) != 185:
        fail(f"expected 185 port keys in english, found {len(en_port_only)}")
    for language, table in (("english", en_port_only), ("russian", ru_port_only)):
        for key, value in table.items():
            if not value.strip():
                fail(f"empty port value {key} in {language}")
    for key in en_port_only:
        if tokens(en_port_only[key]) != tokens(ru_port_only[key]):
            fail(f"placeholder mismatch between english and russian port values of {key}: "
                 f"{tokens(en_port_only[key])} vs {tokens(ru_port_only[key])}")

    refs, unresolved_dialog = referenced_keys()
    missing_port_refs = sorted(k for k in refs["port"] if "port/" + k not in en_port_only)
    if missing_port_refs:
        fail(f"port/ keys referenced from the sources but missing in translations: {missing_port_refs[:6]}")
    # Nothing may be lost in the porting itself: every statically resolvable
    # upstream-catalog reference of the sources must exist in upstream english.xml —
    # otherwise the lookup would degrade to the compiled-in fallback everywhere.
    lost = sorted(k for k in (refs["misc"] | refs["message"] | refs["panel"]) if k not in baseline)
    if lost:
        fail(f"referenced keys unknown to upstream english.xml — lost in porting: {lost[:6]}")

    # The English catalog is the fallback end of every lookup: it must carry each
    # upstream key plus every port key, and the placeholder filter must not touch it.
    en_gen = generated.get("english")
    if not en_gen:
        fail("generated english catalog missing")
    for key in baseline:
        if key not in en_gen:
            fail(f"english generated catalog lost upstream key {key}")
    for key in en_port_only:
        if key not in en_gen:
            fail(f"english generated catalog lost port key {key}")

    en_tokens = {key: tokens(english_xml[key]) for key in baseline if tokens(english_xml[key])}

    rows = []
    russian_detail = []
    totals = {"absent": 0, "empty": 0, "drops": 0, "extra": 0}
    for name in sorted(catalogs):
        xml = catalogs[name]["xml"]
        empties = catalogs[name]["empties"]
        keys = set(xml)
        absent = sorted(k for k in baseline - keys if k not in empties)
        empty = sorted(empties & baseline)
        extra = sorted(keys - baseline)
        drops = sorted(k for k in en_tokens if k in xml and xml[k] and tokens(xml[k]) != en_tokens[k])
        gen = generated.get(name)
        if gen is None:
            fail(f"generated catalog for {name} missing")
        # Final-artifact invariant: no surviving entry may break the parameters,
        # no value may be empty, and the filter must have removed exactly the
        # mismatching entries — neither more (lost translations) nor fewer.
        for key, value in gen.items():
            if not value:
                fail(f"empty value {key} in generated {name}")
            if key in en_tokens and tokens(value) != en_tokens[key]:
                fail(f"placeholder-broken entry survived the filter: {name}:{key}")
        for key in drops:
            if key in gen:
                fail(f"placeholder filter failed to drop {name}:{key}")
        kept = [k for k in en_tokens if k in xml and k not in drops]
        for key in kept:
            if key not in gen and key not in en_port_only:
                fail(f"valid translation dropped by mistake: {name}:{key}")
        # Referenced-but-unserved keys: statically known lookups the application
        # performs, which this language's final catalog cannot serve — the user
        # sees English fallback text there. Measured against the GENERATED catalog
        # so the supplement fills (UnPin2Sort in russian) count as served.
        referenced = (refs["misc"] | refs["message"] | refs["dialog"] | refs["panel"] | refs["menu_commands"])
        # Every upstream menu key counts as referenced: the port mirrors the menu
        # tree wholesale and menu-parity proves the rows exist, so each one is a
        # caption the application really shows.
        referenced |= {k for k in baseline if k.startswith("menu/")}
        referenced |= {k for k in baseline
                       if k.startswith("dialog/") and not k.endswith(("/@title",))
                       and k.rsplit("/", 1)[-1].isdigit() and int(k.rsplit("/", 1)[-1]) in refs["control_numbers"]}
        ref_missing = sorted(k for k in referenced & baseline if k not in gen)
        rows.append({
            "name": name, "title": catalogs[name]["name"], "keys": len(gen),
            "absent": len(absent), "empty": len(empty), "drops": len(drops),
            "extra": len(extra), "port": len([k for k in gen if k.startswith("port/")]) if name in supplements else 0,
            "refmissing": len(ref_missing),
        })
        totals["absent"] += len(absent)
        totals["empty"] += len(empty)
        totals["drops"] += len(drops)
        totals["extra"] += len(extra)
        if name == "russian":
            russian_detail = {
                "absent": absent, "empty": empty, "drops": drops,
                "refmissing": ref_missing,
            }

    # The merge order prefers nativeLang (port_strings | catalog — the catalog wins):
    # a supplement message/ entry can never shadow upstream text, it either fills an
    # upstream gap or rests dormant. Both are legitimate; the only defect class is an
    # override unknown to upstream english.xml altogether — it could never display.
    ru_xml = catalogs["russian"]["xml"]
    fills, dormant = [], []
    for key in sorted(k for k in ru_port if k.startswith("message/")):
        if key not in baseline:
            fail(f"russian supplement override {key} is unknown to upstream english.xml")
        (dormant if key in ru_xml else fills).append(key)
    russian_detail["overrides"] = fills
    russian_detail["dormant"] = dormant

    return {
        "rows": rows, "totals": totals, "baseline": len(baseline),
        "russian": russian_detail, "unresolved_dialog": unresolved_dialog,
        "referenced": len((refs["misc"] | refs["message"] | refs["dialog"] | refs["panel"] | refs["menu_commands"])
                          | {k for k in baseline if k.startswith("menu/")}
                          | {k for k in baseline if k.startswith("dialog/") and k.rsplit("/", 1)[-1].isdigit()
                             and int(k.rsplit("/", 1)[-1]) in refs["control_numbers"]}),
        "port_keys": len(en_port_only),
    }


def check_reproducibility():
    work = PREVIEW / "work/ui-languages"
    if not work.is_dir():
        fail("work/ui-languages missing — build first (run.sh --build-only)")
    with tempfile.TemporaryDirectory() as tmp:
        uild.generate(Path(tmp))
        fresh = sorted(p.name for p in Path(tmp).glob("*.json"))
        shipped = sorted(p.name for p in work.glob("*.json"))
        if fresh != shipped:
            fail(f"generated file list differs from shipped: {sorted(set(fresh) ^ set(shipped))[:5]}")
        for name in fresh:
            if (Path(tmp) / name).read_bytes() != (work / name).read_bytes():
                fail(f"shipped {name} is not what this tree generates — stale or corrupted artifact")


def report(data):
    out = []
    out.append("# Аудит языковых каталогов интерфейса (96 каталогов)\n")
    out.append("Генерируется `python3 -B tests/l10n-audit.py --update`, проверяется `--check` в штатном test.sh. "
               "Исходные данные — upstream `PowerEditor/installer/nativeLang/*.xml` этого дерева, дополнения порта "
               "`translations/english.json` и `translations/russian.json` (185 ключей `port/` в каждом) и генерируемые "
               "артефакты `work/ui-languages/*.json`.\n")
    out.append("## Методика\n")
    out.append("* Порядок разрешения в рантайме: выбранный язык → английский каталог → компилированный fallback. "
               "Поэтому пропущенный или пустой ключ никогда не даёт видимой пустоты — пользователь видит английский текст. "
               "Колонки таблицы — это мера полноты ПЕРЕВОДА upstream, а не дефекты переноса.\n"
               "* **Нет в XML** — ключ есть в upstream english.xml, но в XML языка отсутствует вовсе (перевод никогда не писался).\n"
               "* **Пустые** — атрибут есть в XML языка, но без текста (начатый, не законченный перевод); рантайм трактует как отсутствующий.\n"
               "* **Фильтр** — ключ отброшен штатным фильтром параметров: перевод ломает `$TOKENS$`/`%1`, поэтому вместо него подставляется "
               "корректно форматируемый английский. Отброшенный ключ не считается утраченным переводом — он был бы нерабочим.\n"
               "* **Лишние** — ключи, которых нет в english.xml (устаревшие/добавленные строки upstream); безвредны, не используются.\n"
               "* **port/** — ключи специфики Linux-переноса из supplements; остальные языки получают их английской подстановкой "
               "(EN/RU имеют по 185, это подтверждено инвариантом теста).\n"
               "* Текст, совпадающий с английским, НЕ считается непереведённым: имена, аббревиатуры и числа совпадают законно.\n"
               "* Колонка **Ключей** — размер финального сгенерированного каталога после всех слоёв (XML + supplements + бренд + фильтр).\n"
               "* **Англ. в видимых ключах** — нижняя граница: сколько статически разрешимых обращений приложения (литеральные lookup'ы, "
               "commandCaption, контрольные id caption-фабрик — динамическая сборка ключей недоступна regex-скану) этот язык обслужить не может "
               "и пользователь увидит английскую подстановку. Ноль не доказывает полноту, но каждый посчитанный ключ — реально достижимое место UI.\n")
    out.append("## Сводная таблица\n")
    out.append("| Язык | Ключей | Нет в XML | Пустые | Фильтр | Лишние | port/ | Англ. в видимых ключах |")
    out.append("| --- | --- | --- | --- | --- | --- | --- | --- |")
    for row in data["rows"]:
        out.append(f"| {row['name']} | {row['keys']} | {row['absent']} | {row['empty']} | {row['drops']} | {row['extra']} | {row['port']} | {row['refmissing']} |")
    out.append("")
    totals = data["totals"]
    out.append(f"Итого по 96 каталогам: базовых ключей english.xml **{data['baseline']}**, отсутствующих в XML суммарно {totals['absent']}, "
               f"пустых {totals['empty']}, отброшенных фильтром параметров {totals['drops']}, лишних {totals['extra']}. "
               f"Полнота разбросана от samogitian (минимум ключей) до french/taiwaneseMandarin/japanese (почти полные) — это состояние "
               f"upstream-переводов, одинаковое для Windows-оригинала и порта.\n")
    ru = data["russian"]
    out.append("## Русский каталог — детализация\n")
    out.append(f"Отсутствуют в upstream russian.xml ({len(ru['absent'])}):\n")
    for key in ru["absent"]:
        out.append(f"* `{key}`")
    out.append(f"\nПустые значения: {len(ru['empty'])}; отброшено фильтром параметров: {len(ru['drops'])}.\n")
    out.append("Заполнение supplement'ом `translations/russian.json` (upstream-пробелы, не тени поверх существующего перевода):\n")
    for key in ru["overrides"]:
        out.append(f"* `{key}`")
    out.append("")
    out.append("Из статически разрешимых обращений порта к каталогу "
               f"({data['referenced']} ключей; динамическая сборка ключей regex-скану недоступна — нижняя граница) "
               f"в русском без английской подстановки не обслуживаются: "
               + (", ".join(f"`{k}`" for k in ru["refmissing"]) if ru["refmissing"] else "ни одного") + ".\n")
    out.append("## Причины расхождений\n")
    out.append("1. **Неполнота upstream** — подавляющее большинство расхождений: XML языка просто не содержит части строк "
               "(или содержит пустые оболочки). Перенос здесь ничего не теряет и не обязан переводить — Windows-оригинал показывает "
               "теми же языками ту же английскую подстановку.\n"
               "2. **Фильтр неверных плейсхолдеров** — штатная защита генератора: сломанные `$TOKENS$`/`%1` в переводе отбрасываются, "
               "иначе форматирование счётчиков и подстановок выдало бы мусор.\n"
               "3. **Собственные строки Linux** — ключи `port/` (185 в EN и RU). Остальные языки получают их английскими — осознанное "
               "решение этапа, а не дефект: перевод специфики порта на 94 языка отдельная задача.\n"
               "4. Дефектов переноса в данных каталогов аудит не выявил: инварианты `--check` выполняются — паритет ключей и параметров "
               "EN/RU supplements, присутствие каждого referenced `port/`-ключа, ни один литеральный lookup misc/message/panel не потерян "
               "при переносе (все разрешимы в upstream english.xml), целостность фильтра плейсхолдеров, отсутствие пустых значений в финальных "
               "каталогах, байтовая воспроизводимость артефактов. Supplement-записи message/, которые upstream XML уже переводит, дремлют "
               "по спроектированному приоритету nativeLang — это не тени и не потери.\n")
    return "\n".join(out) + "\n"


def main():
    check_reproducibility()
    data = audit()
    target = PREVIEW / "l10n-audit.md"
    if "--update" in sys.argv:
        target.write_text(report(data), encoding="utf-8")
        print("PASS l10n-audit: l10n-audit.md regenerated")
        return
    if "--check" in sys.argv:
        if not target.is_file():
            fail("l10n-audit.md missing — regenerate with --update")
        if target.read_text(encoding="utf-8") != report(data):
            fail("l10n-audit.md is stale — regenerate with --update")
        rows = data["rows"]
        print(f"PASS l10n-audit: 96 catalogs verified ({data['baseline']} baseline keys, "
              f"port={data['port_keys']} EN/RU parity, artifacts reproducible, "
              f"least complete: {min(rows, key=lambda r: r['keys'])['name']}, "
              f"most complete: {max(rows, key=lambda r: r['keys'])['name']})")
        return
    fail("usage: l10n-audit.py --update|--check")


if __name__ == "__main__":
    main()
