"""Reproducible audit of all 96 interface language catalogs.

Runs inside linux-preview/test.sh after the build, cheap and offline: the inputs
are the upstream nativeLang XMLs of this tree, the port supplements in
linux-preview/translations/ and the generated runtime artifacts in work/ui-languages/.

What is verified (FAIL = a port-side defect, the test exits non-zero):
  * every upstream XML parses and yields a Native-Langue catalog;
  * the English generated catalog carries every upstream English key and every
    port/ key — the fallback chain can never end in an empty string for a key
    the application actually resolves through the catalogs;
  * the supplements of translations/*.json exist at least for english, every
    supplement language is one of the 96 upstream catalog stems, no file carries
    a duplicated JSON key, their port/ key sets are identical to the english one,
    no value is empty, the $TOKENS$/%1 parameters of every port/ value of every
    language match the english one of the same key as multisets, and every
    passthrough entry (message/, dialog/, misc/... full catalog paths) of every
    supplement is known to upstream english.xml and keeps the parameter multiset
    of its original — including the entries currently dormant behind nativeLang
    text;
  * no port/ value of a translated supplement is byte-identical to the english
    reference outside the exact declared exception set of
    translations/english-equivalents.json — an unlisted identity is a suspected
    untranslated leftover, a listed non-identity is a stale exception, and both
    fail the audit. Natural lexical coincidences and technical values (brand,
    anchors, fixture filenames) belong in that file, never forced rewording;
  * the generated catalog of every supplement language serves every port/ key
    with the supplement's own value — proof the runtime artifact carries the
    translation rather than a silent english fallback;
  * every port/ key statically referenced from the linux-preview sources exists
    in both supplements — a missing one would surface as a visibly empty caption;
  * the placeholder filter invariant holds in the final generated artifacts of
    every language: surviving entries carry exactly the English token set;
  * the generated artifacts are reproducible — a fresh generate() in a temporary
    directory is byte-identical with work/ui-languages/*.json, so the shipped
    catalogs really are what this tree produces;
  * russian specifically: the passthrough overrides of the supplement fill keys
    the upstream russian.xml does not translate, never shadow upstream text.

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
    # Multiset form, strictly stronger than the generator's own comparison.
    # Used only for the EN/RU port-string parity check, where a duplicated
    # parameter in one language would be a real defect even if the set matches.
    return sorted(PLACEHOLDERS.findall(value))


def token_set(value):
    # The comparison of the generator itself (ui-language-data.py): a translation
    # is broken when its SET of parameters differs from English — a duplicated
    # token is harmless there because formatting substitutes every occurrence.
    return set(PLACEHOLDERS.findall(value))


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

    One ingredient of the candidate estimate (documented with its false-positive
    and false-negative limitations in the report): exact where the first argument
    is a literal, blind to dynamically assembled keys by construction.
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

    keys = {"port": set(), "misc": set(), "message": set(), "dialog": set(), "panel": set(), "menu_commands": set(),
            "combo_prefixes": set()}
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
        for match in re.finditer(r'(?:NppUiLanguage::)?\bdialog\(' + literal + r'\s*,\s*(\w+)', text):
            section, control = unescape(match[1]), match[2]
            number = values.get(control)
            if number is None and control.isdigit():
                number = int(control)
            if number is None:
                unresolved_dialog += 1
            else:
                keys["dialog"].add(f"dialog/{section}/{number}")
        # combo(section, id, index) resolves dialog/section/id/INDEX at runtime
        # (ui-language.h): extracting it as a bare dialog key would invent a
        # phantom. A literal index gives the exact key; a computed index is
        # expanded over the element variants of the english baseline — a HEURISTIC:
        # the loop creating the entries is bounded in the SOURCE (window.cpp
        # iterates position < 4 unconditionally), it never reads the XML, so the
        # agreement of the expansion with the real lookups is today's coincidence
        # of two independent numbers, not a guaranteed invariant.
        for match in re.finditer(r'(?:NppUiLanguage::)?\bcombo\(' + literal + r'\s*,\s*(\w+)\s*,\s*([^),\s]+)', text):
            section, control, index = unescape(match[1]), match[2], match[3]
            number = values.get(control)
            if number is None and control.isdigit():
                number = int(control)
            if number is None:
                unresolved_dialog += 1
            elif index.isdigit():
                keys["dialog"].add(f"dialog/{section}/{number}/{int(index)}")
            else:
                keys["combo_prefixes"].add(f"dialog/{section}/{number}/")
        # A dialog/combo whose SECTION is computed (not a literal — for example
        # file-status-preferences.h passes the shared section variable) is invisible
        # to the literal scan entirely: count it as unresolved rather than guessing.
        # The qualifier is mandatory here: a bare dialog( first-token pattern is
        # indistinguishable from local variable construction (QFileDialog dialog(this…)),
        # while every computed-section lookup in the sources is written qualified.
        # A computed first argument is not always a bare variable: hash-tools.h
        # passes section.constData() — the optional member-call suffix is part of
        # the recognized shape. The count is a count of RECOGNIZED PATTERN MATCHES,
        # not a guarantee of covering every dynamic call form.
        for match in re.finditer(r'NppUiLanguage::(?:dialog|combo)\(\s*(?!")(\w+(?:\.\w+\(\))?)\s*,', text):
            unresolved_dialog += 1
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

    def no_duplicates(pairs):
        result = {}
        for key, value in pairs:
            if key in result:
                raise ValueError(f"duplicated key {key}")
            result[key] = value
        return result

    supplements = {}
    for path in sorted((PREVIEW / "translations").glob("*.json")):
        if path.stem == "english-equivalents":
            continue
        try:
            supplements[path.stem] = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=no_duplicates)
        except ValueError as error:
            fail(f"{path.name}: {error}")
    if "english" not in supplements:
        fail("translations/english.json missing — it is the fallback end of every lookup")
    # Coverage is a hard contract, not a report: every upstream nativeLang stem
    # must carry its own supplement catalog and every rebranded link caption its
    # own row. A missing file or caption would not crash — it would silently
    # fall back to English, which is exactly the hidden gap this stage closed;
    # the audit therefore refuses to pass at 95/96 or with a single caption
    # inherited from English.
    missing_catalogs = sorted(set(catalogs) - set(supplements))
    if missing_catalogs:
        fail(f"supplement catalog missing for upstream language(s) {missing_catalogs} — "
             "coverage must be 96/96 with no silent english fallback")
    for command, captions in sorted(uild.BRAND_MENU_CAPTIONS.items()):
        # The english catalog is served by the shared "en" row of every caption.
        missing_captions = sorted(stem for stem in catalogs if stem != "english" and stem not in captions)
        if missing_captions:
            fail(f"brand caption {command} missing explicit rows for {missing_captions} — "
                 "an english-inherited caption is a hidden fallback, not a translation")
    for language in supplements:
        if language not in catalogs:
            fail(f"supplement language {language} is not one of the 96 upstream catalog stems")
    # The mapping mirrors ui-language-data.py exactly: identifiers containing "/"
    # are full catalog paths (gap fills), bare words become port/ keys.
    tables = {language: {k if "/" in k else "port/" + k: v for k, v in table.items()}
              for language, table in supplements.items()}
    port_only = {language: {k: v for k, v in table.items() if k.startswith("port/")}
                 for language, table in tables.items()}
    en_port = tables["english"]
    en_port_only = port_only["english"]
    if len(en_port_only) != 197:
        fail(f"expected 197 port keys in english, found {len(en_port_only)}")
    for language in sorted(tables):
        table = tables[language]
        diff = sorted(set(en_port_only) ^ set(port_only[language]))
        if diff:
            fail(f"english/{language} port key sets differ: {diff[:5]}")
        for key, value in table.items():
            if not isinstance(value, str) or not value.strip():
                fail(f"empty or whitespace-only value {key} in {language} supplement")
            if not key.startswith("port/") and key not in baseline:
                fail(f"{language} supplement passthrough entry {key} is unknown to upstream english.xml — it could never display")
    for language in sorted(tables):
        if language == "english":
            continue
        for key in en_port_only:
            if tokens(en_port_only[key]) != tokens(port_only[language][key]):
                fail(f"placeholder mismatch between english and {language} port values of {key}: "
                     f"{tokens(en_port_only[key])} vs {tokens(port_only[language][key])}")
    # The passthrough entries of the supplements — active gap fills AND dormant
    # mirrors alike — must keep the exact parameter multiset of the upstream
    # english.xml original of the same key: these strings carry counts and user
    # input, and a broken or missing token would corrupt the formatting in either
    # language regardless of whether the entry currently wins the merge.
    for language in sorted(tables):
        for key, value in tables[language].items():
            # Unknown keys never reach this line silently: the emptiness/unknown-key
            # validation above already failed the audit for them.
            if key.startswith("port/"):
                continue
            if tokens(value) != tokens(english_xml[key]):
                fail(f"placeholder multiset mismatch in {language} supplement {key}: "
                     f"{tokens(value)} vs english.xml {tokens(english_xml[key])}")

    # Byte-identity with the english reference is the fingerprint of an
    # untranslated leftover — but natural lexical coincidences and technical
    # values (brand, anchors, fixture filenames) coincide legitimately. The
    # exception set is exact in both directions: an unlisted identity fails as
    # a suspected leftover, a listed non-identity fails as a stale exception.
    equivalents_path = PREVIEW / "translations/english-equivalents.json"
    if not equivalents_path.is_file():
        fail("translations/english-equivalents.json missing — declare the coincidence exceptions")
    try:
        equivalents = json.loads(equivalents_path.read_text(encoding="utf-8"), object_pairs_hook=no_duplicates)
    except ValueError as error:
        fail(f"english-equivalents.json: {error}")
    if set(equivalents) != set(supplements) - {"english"}:
        fail(f"english-equivalents.json languages {sorted(equivalents)} do not match the non-english supplements "
             f"{sorted(set(supplements) - {'english'})}")
    for language in sorted(equivalents):
        declared = equivalents[language]
        if not isinstance(declared, list) or len(declared) != len(set(declared)):
            fail(f"english-equivalents.json {language}: not a duplicate-free list")
        unknown = sorted(k for k in declared if "port/" + k not in en_port_only)
        if unknown:
            fail(f"english-equivalents.json {language} lists keys unknown to the english supplement: {unknown[:4]}")
        actual = sorted(k[len("port/"):] for k in en_port_only
                        if port_only[language].get(k) == en_port_only[k])
        if actual != sorted(declared):
            fail(f"english-identity mismatch in {language}: actual {actual} vs declared {sorted(declared)} — "
                 "a silent english fallback or a stale exception")

    # Technical designations are a contract with the user, not prose: the
    # digit/letter ranges of the column-editor hints (the parser accepts ASCII
    # digits and ASCII A-F only, column-dialog.h), the RRGGBB colour placeholder
    # and the (*.so) glob of the native-plugin picker. They must survive every
    # translation — and every transliteration — in ASCII; a natural dash style
    # of the language (hyphen/en/em dash) is formatting, not a violation.
    range_ascii = re.compile(r"(?<![\w.])([0-9][-–—][0-9]+|[A-F][-–—][A-F])(?![A-Za-z0-9])")
    # Exact technical literals — command names, ABI symbols, XML tag/entity names,
    # file and licence names the user must type or match byte-exactly. There is no
    # legitimate translation of "gio" or "nppPluginEntry": a translated command
    # would not run, a translated symbol would not link. Word boundaries keep the
    # check honest (no false hit inside longer words or transliterations).
    tech_literals = ("RRGGBB", "*.so", "nppPluginEntry", "NotepadPlus", "gio",
                     "README", "GNU GPL", "shortcuts.xml", "session.xml")
    for language in sorted(tables):
        if language == "english":
            continue
        for key in en_port_only:
            en_value = en_port_only[key]
            value = port_only[language][key]
            for match in range_ascii.finditer(en_value):
                # The contract is the whole contiguous range the parser really
                # accepts — toInt takes lowercase hex digits too, so a-f is as
                # good as A-F, and spacing/dash style is the language's own.
                # Scattered stray letters are NOT a range: a cyrillized А-Ф
                # fails even when unrelated ASCII A and F happen to be around.
                first, last = match.group(0)[0], match.group(0)[-1]
                whole = re.compile(r"(?<![A-Za-z0-9])" + re.escape(first) + r"\s*[-–—]\s*" + re.escape(last) + r"(?![A-Za-z0-9])",
                                   re.IGNORECASE if first.isalpha() else 0)
                if whole.search(value):
                    continue
                # Digit ranges have no homoglyph alphabet to be corrupted
                # into — digits are ASCII in every script — so any spelling of
                # the endpoints is fine ("0-9", "digits 0 and 1", "от 0 до 9").
                # Letter ranges are the transliteration risk and must stay
                # contiguous ASCII tokens.
                if first.isdigit() \
                        and re.search(r"(?<![A-Za-z0-9])" + first + r"(?![A-Za-z0-9])", value) \
                        and re.search(r"(?<![A-Za-z0-9])" + last + r"(?![A-Za-z0-9])", value):
                    continue
                fail(f"technical range {first}-{last} of {key} missing as a whole ASCII range in {language}: "
                     f"{value[:80]!r} — the hint must name the characters the parser really accepts")
            for literal in tech_literals:
                # The contract is the contiguous exact name. The left boundary
                # forbids merging into a longer latin token ("mysession.xml",
                # "regione" must not satisfy "gio"); the right side stays open on
                # purpose: agglutinative scripts legitimately attach case endings
                # and particles to the intact name ("shortcuts.xmlni", "README와",
                # "README-ის") — the user can still read and type it byte-exactly,
                # while transliteration or rewording destroys the substring.
                boundary = re.compile(r"(?<![A-Za-z0-9_.])" + re.escape(literal))
                if boundary.search(en_value) and not boundary.search(value):
                    fail(f"technical literal {literal} of {key} missing in {language}: {value[:80]!r} — "
                         "command/symbol/file names are not translatable")

    # Localized references to live menu commands inside port strings: the
    # mnemonic-stripped caption the user actually sees in this language — or
    # the real English command when the upstream XML of the language skips it,
    # which is exactly what the runtime fallback would display. A paraphrased
    # or foreign caption sends the user hunting for a menu entry that does not
    # exist, so the reference must contain the caption verbatim.
    command_references = {
        "io.unrepresentable": ["45010"],
        "run.validate-dirty": ["49001", "41014"],
        "run.save-unvalidated": ["49001"],
        "run.validate-bad": ["49001"],
    }

    def plain_caption(text):
        # Exactly ui-language.h plainCaption + commandCaption: strip the CJK
        # "(&X)" suffix and the "&X" mnemonics, keep one literal '&' of "&&",
        # trim, then drop the trailing ellipsis a menu caption may carry.
        text = re.sub(r"\(&.\)|&(&?)", r"\1", text).strip()
        if text.endswith("..."):
            text = text[:-3]
        elif text.endswith("…"):
            text = text[:-1]
        return text.strip()

    # The menu-section names in the same path strings (Encoding → …, File → …,
    # the "Run" menu): equally user-visible navigation, equally prone to drift —
    # upstream menus are renamed in some languages (Кодировки, Codificación,
    # Formato, Ficheiro), so a string naming the English or a paraphrased menu
    # sends the user hunting for an entry that does not exist.
    menu_references = {
        "io.unrepresentable": ["encoding"],
        "run.validate-dirty": ["file"],
        "run.save-unvalidated": ["run"],
    }
    for language in sorted(port_only):
        gen = generated.get(language)
        en_gen_local = generated.get("english")
        for key, commands in sorted(command_references.items()):
            bare = "port/" + key
            if bare not in port_only[language]:
                fail(f"{language} supplement lost {bare} — key parity should have caught this")
            for command in commands:
                caption = gen.get(f"menu/Commands/{command}") or en_gen_local.get(f"menu/Commands/{command}")
                if not caption:
                    fail(f"menu/Commands/{command} missing even in english — the reference target does not exist")
                caption = plain_caption(caption)
                if caption not in port_only[language][bare]:
                    fail(f"{language} {key} does not name the actual caption of command {command} "
                         f"({caption!r}) — a localized reference drifted from the menu")
        for key, sections in sorted(menu_references.items()):
            bare = "port/" + key
            for section in sections:
                caption = gen.get(f"menu/Entries/{section}") or en_gen_local.get(f"menu/Entries/{section}")
                if not caption:
                    fail(f"menu/Entries/{section} missing even in english — the reference target does not exist")
                caption = plain_caption(caption)
                if caption not in port_only[language][bare]:
                    fail(f"{language} {key} does not name the actual «{section}» menu caption "
                         f"({caption!r}) — a localized reference drifted from the menu bar")

    # The workspace-panel «Save As» of the ProjectManager WorkspaceMenu (3126,
    # IDM_PROJECT_SAVEASWS) is NOT the file-menu Save As of the menu bar — the
    # two diverge in real translations (hongKongCantonese «Save 做新...» here
    # against «另存為» of the file menu), and several languages skip the panel
    # entry upstream entirely, so the runtime resolves the english caption
    # (bosnian, macedonian). Both project.save-refused strings send the user to
    # exactly this workspace-menu entry; the caption is stripped of mnemonics
    # and the trailing ellipsis the same way the runtime renders it.
    workspace_references = {
        "project.save-refused-changed": ["3126"],
        "project.save-refused-missing": ["3126"],
    }
    for language in sorted(port_only):
        gen = generated.get(language)
        en_gen_ws = generated.get("english")
        for key, items in sorted(workspace_references.items()):
            bare = "port/" + key
            for item in items:
                caption = gen.get(f"panel/ProjectManager/WorkspaceMenu/{item}") or en_gen_ws.get(f"panel/ProjectManager/WorkspaceMenu/{item}")
                if not caption:
                    fail(f"panel/ProjectManager/WorkspaceMenu/{item} missing even in english — the reference target does not exist")
                caption = plain_caption(caption)
                if caption not in port_only[language][bare]:
                    fail(f"{language} {key} does not name the actual workspace-menu caption of {item} "
                         f"({caption!r}) — the file-menu lookalike or a paraphrase sends the user to the wrong entry")

    refs, unresolved_dialog = referenced_keys()
    missing_port_refs = sorted(k for k in refs["port"] if "port/" + k not in en_port_only)
    if missing_port_refs:
        fail(f"port/ keys referenced from the sources but missing in translations: {missing_port_refs[:6]}")
    # Literal references of the sources outside the english baseline are REPORTED,
    # not failed on: the lookup of a missing key degrades to the caller-supplied
    # compiled-in fallback by design, and the static scan cannot judge whether that
    # fallback is the intended behaviour of the call site. A non-zero count is a
    # review cue, not a proven defect.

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
    # The artifact the runtime actually resolves: every supplement language must
    # serve every port/ key with the supplement's own value — anything else is a
    # silent english fallback inside the shipped catalog.
    for language in sorted(port_only):
        gen = generated.get(language)
        if gen is None:
            fail(f"generated catalog for supplement language {language} missing")
        for key, value in port_only[language].items():
            if gen.get(key) != value:
                fail(f"generated {language} does not serve the supplement value of {key} — silent fallback in the artifact")

    en_tokens = {key: token_set(english_xml[key]) for key in baseline if token_set(english_xml[key])}

    # The candidate set of keys the application plausibly looks up, computed ONCE
    # and intersected with the english baseline — every per-language count and the
    # summary derive from this single set. Three channels of increasing uncertainty:
    # exact literal lookups, wholesale menu keys and cross-section numeric id matching.
    # Dynamic-index combo lookups expand over the element variants of the english
    # baseline. Heuristic, documented in the report: the creating loop is bounded
    # in the source and never reads the XML, so the expansion can both miss real
    # lookups (source count above the XML count) and overcount (the reverse).
    combo_expanded = {k for k in baseline
                      if any(k.startswith(prefix) for prefix in refs["combo_prefixes"])}
    literal_candidates = (refs["misc"] | refs["message"] | refs["dialog"] | refs["panel"] | refs["menu_commands"]
                          | combo_expanded) & baseline
    menu_candidates = {k for k in baseline if k.startswith("menu/")}
    id_candidates = {k for k in baseline
                     if k.startswith("dialog/") and not k.endswith(("/@title",))
                     and k.rsplit("/", 1)[-1].isdigit() and int(k.rsplit("/", 1)[-1]) in refs["control_numbers"]}
    candidates = literal_candidates | menu_candidates | id_candidates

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
        drops = sorted(k for k in en_tokens if k in xml and xml[k] and token_set(xml[k]) != en_tokens[k])
        gen = generated.get(name)
        if gen is None:
            fail(f"generated catalog for {name} missing")
        # Final-artifact invariant: no surviving entry may break the parameters,
        # no value may be empty, and the filter must have removed exactly the
        # mismatching entries — neither more (lost translations) nor fewer.
        for key, value in gen.items():
            if not value:
                fail(f"empty value {key} in generated {name}")
            if key in en_tokens and token_set(value) != en_tokens[key]:
                fail(f"placeholder-broken entry survived the filter: {name}:{key}")
        for key in drops:
            if key in gen:
                fail(f"placeholder filter failed to drop {name}:{key}")
        # Presence covers EVERY non-empty upstream key surviving the placeholder
        # filter — not only the token-bearing ones: a key without parameters is
        # user-visible text exactly the same way, and its loss is as silent.
        # (Empty shells never enter the xml catalog, so non-empty is implicit.)
        kept = [k for k in xml if k not in drops]
        for key in kept:
            if key not in gen and key not in en_port_only:
                fail(f"valid translation dropped by mistake: {name}:{key}")
        # Values, not only presence: every upstream key surviving in the final
        # artifact must carry exactly the XML-derived text of this language as
        # the branding layer rewrites it — a foreign or stale value behind a
        # present key is the same class of defect as a missing key.
        branded = uild.apply_brand(name, xml)
        for key, value in xml.items():
            if key in drops or not value:
                continue
            if key in gen and gen[key] != branded.get(key):
                fail(f"generated {name}:{key} carries a foreign value: {gen[key][:60]!r} "
                     f"instead of the XML-derived {str(branded.get(key))[:60]!r}")
        # Candidate estimate of keys this language's final catalog cannot serve:
        # the intersection of the precomputed candidate set with the keys absent
        # from the generated catalog. See the report for the channels and their
        # false-positive/false-negative limitations — this is an estimate, not a
        # lower or upper bound. Measured against the GENERATED catalog so the
        # supplement fills (UnPin2Sort in russian) count as served.
        ref_missing = sorted(candidates - set(gen))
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
    # a supplement passthrough entry can never shadow upstream text, it either fills an
    # upstream gap or rests dormant. Both are legitimate; the only defect class is an
    # override unknown to upstream english.xml altogether — it could never display.
    passthrough_detail = {}
    for language in sorted(tables):
        xml = catalogs[language]["xml"]
        fills, dormant = [], []
        for key in sorted(k for k in tables[language] if not k.startswith("port/")):
            (dormant if key in xml else fills).append(key)
        passthrough_detail[language] = {"fills": fills, "dormant": dormant}
    russian_detail["overrides"] = passthrough_detail.get("russian", {}).get("fills", [])
    russian_detail["dormant"] = passthrough_detail.get("russian", {}).get("dormant", [])

    return {
        "rows": rows, "totals": totals, "baseline": len(baseline),
        "russian": russian_detail, "unresolved_dialog": unresolved_dialog,
        "supplements": sorted(supplements), "passthrough": passthrough_detail,
        "candidates": len(candidates),
        "candidate_channels": (len(literal_candidates), len(menu_candidates), len(id_candidates)),
        "outside_baseline": sorted((refs["misc"] | refs["message"] | refs["panel"]
                                    | refs["dialog"] | refs["menu_commands"]) - baseline),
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
    out.append(f"Генерируется `python3 -B tests/l10n-audit.py --update`, проверяется `--check` в штатном test.sh. "
               "Исходные данные — upstream `PowerEditor/installer/nativeLang/*.xml` этого дерева, дополнения порта "
               f"`translations/*.json` ({', '.join(data['supplements'])}; {data['port_keys']} ключей `port/` в каждом). Аудит сравнивает "
               "перегенерированные JSON-каталоги с файлами `work/ui-languages/*.json` — промежуточными данными сборки; "
               "сам поставляемый бинарный `ui-languages.rcc` напрямую не инспектируется (он упаковывает те же JSON штатным rcc).\n")
    out.append("## Методика\n")
    out.append("* Порядок разрешения в рантайме: выбранный язык → английский каталог → компилированный fallback вызывающего кода. "
               "Поэтому пропущенный или пустой ключ не даёт гарантированно пустого места в UI — чаще всего пользователь видит английский текст. "
               "Колонки таблицы — мера покрытия каталога upstream-переводом, а не доказанные дефекты переноса.\n"
               "* **Нет в XML** — ключ есть в upstream english.xml, но в XML языка отсутствует вовсе; был ли перевод когда-либо написан "
               "и затем удалён upstream или не писался никогда — аудит по текущему дереву не определяет.\n"
               "* **Пустые** — атрибут присутствует в XML языка, но без текста; рантайм трактует как отсутствующий. Незавершённый это "
               "перевод или сознательная очистка upstream — аудит не различает.\n"
               "* **Фильтр** — ключ отброшен штатным фильтром параметров генератора: множество `$TOKENS$`/`%1` перевода отличается от "
               "английского, поэтому вместо него подставляется корректно форматируемый английский (то же правило ui-language-data.py, "
               "сравнение множеств, а не кратностей). Судьба такого ключа в Windows-сборке оригинала аудитом не проверялась.\n"
               "* **Лишние** — ключи, которых нет в english.xml. Их достижимость из приложения аудит не анализирует: часть может быть "
               "устаревшими строками upstream, часть — использоваться ветками, не перенесёнными в порт.\n"
               "* **port/** — ключи специфики Linux-переноса из supplements; все 96 upstream-языков имеют собственный supplement "
               f"({', '.join(data['supplements'])} имеют по {data['port_keys']} — паритет подтверждён инвариантом теста), отсутствие каталога или брендовой подписи — FAIL аудита, а не тихая английская подстановка.\n"
               "* Текст, совпадающий с английским, НЕ считается непереведённым: имена, аббревиатуры и числа совпадают законно.\n"
               "* Колонка **Ключей** — размер финального сгенерированного каталога после всех слоёв (XML + supplements + бренд + фильтр); "
               "включает лишние и port/ ключи, поэтому само по себе не мера качества перевода.\n"
               "* **Кандидаты англ. подстановки** — ОЦЕНКА, а не граница: пересечение единого кандидатского множества с ключами, "
               "отсутствующими в финальном каталоге языка. Множество собрано один раз из трёх каналов с заведомыми ограничениями: "
               "(1) литеральные lookup'ы misc/message/dialog/panel, commandCaption и combo() из исходников — точные, но не видят "
               "динамически собираемые ключи; combo() с литеральным индексом даёт точный ключ dialog/Section/id/index, с вычисляемым "
               "индексом — ЭВРИСТИЧЕСКИ разворачивается по вариантам Element english.xml: создающий цикл ограничен константой в исходнике "
               "(window.cpp перебирает position < 4 безусловно) и не читает XML, поэтому совпадение разворота с реальными lookup'ами — "
               "сегодняшнее совпадение двух независимых чисел, а не гарантия; фиктивные ключи при этом не создаются никогда; "
               "(2) ВСЕ ключи menu/ базовой линии — допущение полного зеркалирования меню завышает оценку там, "
               "где строки обслуживаются динамически или ветка не перенесена; (3) контрольные id caption-фабрик, сопоставленные по "
               "числу вне секции, — возможны как ложные срабатывания (совпадение числа в чужой секции), так и пропуски (динамические "
               "lookup'ы вне охвата regex-скана). Ноль в колонке не доказывает полноту, ненулевое число не доказывает дефект.\n")
    out.append("## Сводная таблица\n")
    out.append("| Язык | Ключей | Нет в XML | Пустые | Фильтр | Лишние | port/ | Кандидаты англ. подстановки |")
    out.append("| --- | --- | --- | --- | --- | --- | --- | --- |")
    for row in data["rows"]:
        out.append(f"| {row['name']} | {row['keys']} | {row['absent']} | {row['empty']} | {row['drops']} | {row['extra']} | {row['port']} | {row['refmissing']} |")
    out.append("")
    totals = data["totals"]
    lit, menu, ids = data["candidate_channels"]
    out.append(f"Итого: базовых ключей english.xml **{data['baseline']}**, отсутствующих в XML суммарно {totals['absent']}, "
               f"пустых {totals['empty']}, отброшенных фильтром параметров {totals['drops']}, лишних {totals['extra']}. "
               f"Кандидатское множество — {data['candidates']} ключей (литеральные {lit}, menu/ {menu}, id-совпадения {ids}; "
               f"каналы пересекаются). Разброс полноты между каталогами — свойство upstream-переводов этого дерева; "
               f"сравнительных рейтингов аудит не строит, потому что размер каталога включает лишние и port/ ключи.\n")
    ru = data["russian"]
    out.append("## Каталоги с supplement'ами — детализация\n")
    for name in sorted(data["supplements"]):
        row = next(r for r in data["rows"] if r["name"] == name)
        pt = data["passthrough"].get(name, {"fills": [], "dormant": []})
        out.append(f"### {name}\n")
        out.append(f"Ключей в финальном каталоге {row['keys']}, из них port/ {row['port']}; нет в upstream XML {row['absent']}, "
                   f"пустых {row['empty']}, отброшено фильтром {row['drops']}, лишних {row['extra']}, "
                   f"кандидаты англ. подстановки {row['refmissing']}.\n")
        if pt["fills"]:
            out.append("Заполнение supplement'ом upstream-пробелов (не тени поверх существующего перевода): "
                       + ", ".join(f"`{k}`" for k in pt["fills"]) + ".\n")
        if pt["dormant"]:
            out.append("Дремлющие зеркала passthrough (upstream XML уже несёт ключ — запись ждёт своего пробела): "
                       + ", ".join(f"`{k}`" for k in pt["dormant"]) + ".\n")
        if not pt["fills"] and not pt["dormant"]:
            out.append("Passthrough-заполнений нет — проверяемые passthrough-ключи upstream XML несёт сам. Это НЕ утверждение о полноте XML: отсутствующие в нём ключи разрешаются английской подстановкой в рантайме (см. оценку кандидатов выше).\n")
    out.append("")
    fill_facts = []
    for name in sorted(data["supplements"]):
        pt = data["passthrough"].get(name, {"fills": []})
        for key in pt["fills"]:
            fill_facts.append(f"{name}: `{key}`")
    out.append("Замечания по русскому каталогу: `dialog/Preference/Scintillas/6280` — реально используемая строка порта: чекбокс "
               "`wordWrapByDefault` страницы Editing настроек читает её через `dialog(\"Preference/Scintillas\", id)` с вычисляемым id; "
               "с upstream b8038606a русское значение приходит из самого nativeLang russian.xml, а заполнение supplement'а снято как "
               "ставшее тенью. Фактические заполнения supplement'ов этого дерева ("
               + ("; ".join(fill_facts) if fill_facts else "ни одного")
               + ") — запасные строки неперенесённых upstream-веток: живых читателей в порте у них сегодня нет. "
               "Прочие кандидаты требуют поведенческой проверки, оценка сама по себе не доказательство.\n")
    out.append("## Причины расхождений\n")
    out.append("1. **Неполнота upstream-переводов** — подавляющее большинство расхождений: XML языка не содержит части строк "
               "(или содержит пустые оболочки). Перенос эти строки не добавляет и не удаляет.\n"
               "2. **Фильтр неверных плейсхолдеров** — штатная защита генератора: отличающееся множество `$TOKENS$`/`%1` в переводе "
               "отбрасывается, иначе форматирование счётчиков и подстановок выдало бы мусор.\n"
               f"3. **Собственные строки Linux** — ключи `port/` ({data['port_keys']} на язык в {len(data['supplements'])} supplement'ах: "
               f"{', '.join(data['supplements'])}). Остальные {96 - len(data['supplements'])} языков получают их английскими — "
               "осознанное решение владельца с обязательным покрытием всех 96 каталогов до стабильного выпуска.\n"
               "4. **Пределы аудита**: проверяемые инварианты `--check` (паритет ключей и параметров всех supplements с английским, "
               "отсутствие дублирующихся JSON-ключей в каждом файле, присутствие "
               "каждого referenced `port/`-ключа, отсутствие пустых и whitespace-only значений во ВСЕХ записях всех supplements, "
               "известность каждой passthrough-записи upstream english.xml и кратность её параметров оригиналу, точное двустороннее "
               "равенство фактических совпадений с английским объявленным исключениям english-equivalents.json, обслуживание каждого "
               "port/ ключа собственным значением supplement'а в сгенерированном каталоге, целостность фильтра "
               "плейсхолдеров по правилу множеств, отсутствие пустых значений в финальных каталогах, байтовая воспроизводимость JSON "
               "с work/ui-languages) в текущем дереве выполняются — в пределах "
               "этого охвата дефектов не выявлено. Это НЕ доказательство отсутствия дефектов переноса вообще: статический охват частичен — "
               f"{data['unresolved_dialog']} обращений dialog()/combo() с неразрешённой СЕКЦИЕЙ или id контроля (вычисляемая переменная "
               "или нестандартный аргумент — напр. file-status-preferences.h передаёт общую section) regex-скан не разрешает числом, их ключи "
               "вне кандидатского множества. Это количество СОВПАДЕНИЙ РАСПОЗНАННЫХ ШАБЛОНОВ (квалифицированные NppUiLanguage::-обращения "
               "с вычисляемым первым аргументом — включая форму section.constData() из hash-tools.h — плюс литеральные вызовы с "
               "неразрешимой константой контроля), а не гарантия охвата всех динамических вызовов: прочие формы обхода сканера возможны, "
               "весь C++ не анализируется, динамическая сборка ключей не разрешается, поведенческая проверка UI — за пределами аудита данных.\n")
    outside = data["outside_baseline"]
    out.append(f"\nЛитеральные и разрешённые обращения исходников ВНЕ базовой линии english.xml: **{len(outside)}** "
               + ("(нет — все разрешимы в upstream english.xml)" if not outside else
                  "— " + ", ".join(f"`{k}`" for k in outside[:12]) + (" …" if len(outside) > 12 else ""))
               + ". Попадание в этот список — сигнал к обзору, а не доказанный дефект: lookup отсутствующего ключа по дизайну "
               "деградирует к compiled-in fallback вызывающего кода, и статический скан не судит уместность этого fallback.\n")
    return "\n".join(out).rstrip("\n") + "\n"


def main():
    # Validation before reproducibility: a mutated or broken supplement must
    # fail with its own precise reason, not be masked by the artifact mismatch
    # it inevitably causes downstream.
    data = audit()
    check_reproducibility()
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
        print(f"PASS l10n-audit: 96 catalogs verified ({data['baseline']} baseline keys, "
              f"port={data['port_keys']} x{len(data['supplements'])} supplements parity, regenerated JSON byte-identical "
              f"with work/ui-languages/*.json, report in sync)")
        return
    fail("usage: l10n-audit.py --update|--check")


if __name__ == "__main__":
    main()
