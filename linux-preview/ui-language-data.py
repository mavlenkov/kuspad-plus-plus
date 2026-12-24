"""Package Notepad++ nativeLang XML by its original command, control and message IDs."""
import fcntl
import json
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

preview = Path(__file__).resolve().parent
upstream = preview.parent / "PowerEditor"


def language_codes():
    source = (upstream / "src/Parameters.cpp").read_text(encoding="utf-8-sig")
    body = source.split("NppParameters::getLocPathFromStr(", 1)[1].split("\n}", 1)[0]
    codes = {}
    for condition, filename in re.findall(r'if\s*\(([^)]+)\)\s*return L"([^"]+)\.xml";', body):
        for code in re.findall(r'localizationCode\s*==\s*L"([^"]+)"', condition):
            codes[code.lower()] = filename
    if codes.get("en") != "english" or codes.get("ru") != "russian":
        raise ValueError("Cannot extract the Notepad++ language codes")
    return codes


def native_language(path):
    # NppXml::loadFileNativeLang keeps line breaks and tabs inside attributes.
    # ElementTree normalizes literal whitespace, but preserves character references.
    def preserve_whitespace(match):
        if match[1] is None:
            return match[0]  # XML comment
        value = match[3].replace(b"\r\n", b"\n").replace(b"\r", b"\n")
        return match[1] + match[2] + value.replace(b"\n", b"&#10;").replace(b"\t", b"&#9;") + match[2]

    xml = re.sub(rb"""<!--.*?-->|(=\s*)(["'])(.*?)\2""", preserve_whitespace, path.read_bytes(), flags=re.S)
    return ET.fromstring(xml).find("Native-Langue")


def catalog(root, empties=None):
    data = {}

    def put(key, value):
        if value:
            data[key] = value
        elif value is not None and empties is not None:
            # The attribute exists in the XML but carries no text: upstream
            # translators sometimes leave a shell behind. The runtime treats it
            # exactly like an absent key (English fallback), yet the audit
            # distinguishes the two causes — an empty shell is a started but
            # unfinished translation, not a never-written one.
            empties.add(key)

    # IDR_SYSTRAYPOPUP_MENU of Notepad_plus.rc: the tray popup items live in
    # Menu/TrayIcon of nativeLang — changeLangTrayIconContexMenu of the
    # original localizes them by the same command ids as the main menu.
    for item in root.findall("Menu/TrayIcon/Item"):
        if item.get("id"):
            put(f"menu/TrayIcon/{item.get('id')}", item.get("name"))

    for section, attr in (("Entries", "menuId"), ("SubEntries", "subMenuId"), ("Commands", "id"), ("TabBar", "CMDID")):
        path = "Menu/TabBar" if section == "TabBar" else "Menu/Main/" + section
        for item in root.findall(path + "/Item"):
            if not item.get(attr):
                continue
            key = f"menu/{section}/{item.get(attr)}"
            put(key, item.get("name"))
            put(key + "/alternativeName", item.get("alternativeName"))

    def read_dialog(node, section):
        for key, value in node.attrib.items():
            put(f"dialog/{section}/@{key}", value)
        for child in node:
            if child.tag == "Item" and child.get("id"):
                put(f"dialog/{section}/{child.get('id')}", child.get("name"))
            elif child.tag == "Menu":
                for item in child.iter("Item"):
                    put(f"dialog/{section}/{item.get('id')}", item.get("name"))
            elif child.tag == "ComboBox" and child.get("id"):
                for index, element in enumerate(child.findall("Element")):
                    put(f"dialog/{section}/{child.get('id')}/{index}", element.get("name"))
            else:
                read_dialog(child, section + "/" + child.tag)

    for node in root.findall("Dialog/*"):
        read_dialog(node, node.tag)
    for section in ("ClipboardHistory", "DocList", "WindowsDlg", "FolderAsWorkspace", "ProjectManager", "DocumentMap", "FunctionList", "AsciiInsertion"):
        for node in root.findall(section + "/*"):
            put(f"panel/{section}/{node.tag}", node.get("name"))
            if node.tag == "Menu":
                read_dialog(node, section + "/Menu")
        if section == "ProjectManager":
            entries = root.find("ProjectManager/Menus/Entries")
            if entries is not None:
                for item in entries.findall("Item"):
                    put(f"panel/ProjectManager/Entries/{item.get('id')}", item.get("name"))
            for menu in root.findall("ProjectManager/Menus/*"):
                if menu.tag == "Entries":
                    continue
                for item in menu.findall("Item"):
                    put(f"panel/ProjectManager/{menu.tag}/{item.get('id')}", item.get("name"))
    for node in root.findall("MiscStrings/*"):
        put("misc/" + node.tag, node.get("value"))
    for node in root.findall("MessageBox/*"):
        for key, value in node.attrib.items():
            put(f"message/{node.tag}/{key}", value)
    return data


def write_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")


# Rebranded captions of the "?" menu link entries. The numeric commands keep
# upstream parity (positions, ids and count are untouched), but the product
# they point to is Кусьпад++: the destinations live in about-tools.h and lead
# to the port repository, its documentation, the bug report form and — because
# Discussions are disabled — the Issues section. Every catalog language may
# carry its own caption row here; languages without one fall back to English —
# the port documentation exists in English and Russian only, and the link
# still leads to one of those two pages.
BRAND_MENU_CAPTIONS = {
    "47000": {"en": "About Кусьпад++", "russian": "О программе...",
              "german": "Über Кусьпад++", "french": "À propos de Кусьпад++", "ukrainian": "Про Кусьпад++",
              "spanish": "Acerca de Кусьпад++", "spanish_ar": "Acerca de Кусьпад++",
              "portuguese": "Acerca do Кусьпад++", "brazilian_portuguese": "Sobre o Кусьпад++", "italian": "Informazioni su Кусьпад++",
              "polish": "O programie Кусьпад++", "czech": "O programu Кусьпад++", "slovak": "O programe Кусьпад++",
              "belarusian": "Пра Кусьпад++", "bulgarian": "Относно Кусьпад++",
              "slovenian": "O programu Кусьпад++", "croatian": "O programu Кусьпад++", "bosnian": "O programu Кусьпад++",
              "serbian": "O programu Кусьпад++", "serbianCyrillic": "О програму Кусьпад++", "macedonian": "За Кусьпад++",
              "chineseSimplified": "关于 Кусьпад++", "taiwaneseMandarin": "關於 Кусьпад++", "hongKongCantonese": "關於 Кусьпад++",
              "japanese": "Кусьпад++ について", "korean": "Кусьпад++ 정보",
              "danish": "Om Кусьпад++", "swedish": "Om Кусьпад++", "norwegian": "Om Кусьпад++", "nynorsk": "Om Кусьпад++",
              "finnish": "Tietoja — Кусьпад++", "dutch": "Over Кусьпад++", "afrikaans": "Oor Кусьпад++", "luxembourgish": "Iwwer Кусьпад++",
              "estonian": "Teave Кусьпад++ kohta", "latvian": "Par Кусьпад++", "lithuanian": "Apie Кусьпад++", "samogitian": "Aple Кусьпад++",
              "hungarian": "Кусьпад++ névjegye", "romanian": "Despre Кусьпад++", "greek": "Σχετικά με το Кусьпад++", "albanian": "Rreth Кусьпад++",
              "arabic": "حول Кусьпад++", "hebrew": "אודות Кусьпад++", "farsi": "درباره‌ی Кусьпад++", "urdu": "Кусьпад++ کے بارے میں",
              "kurdish": "دەربارەی Кусьпад++", "uyghur": "Кусьпад++ ھەققىدە",
              "turkish": "Кусьпад++ Hakkında", "azerbaijani": "Кусьпад++ haqqında", "uzbek": "Кусьпад++ haqida", "uzbekCyrillic": "Кусьпад++ ҳақида",
              "kazakh": "Кусьпад++ туралы", "kyrgyz": "Кусьпад++ жөнүндө", "tatar": "Кусьпад++ турында", "tajikCyrillic": "Дар бораи Кусьпад++",
              "hindi": "Кусьпад++ के बारे में", "marathi": "Кусьпад++ बद्दल", "nepali": "Кусьпад++ बारे",
              "bengali": "Кусьпад++ সম্পর্কে", "gujarati": "Кусьпад++ વિશે", "punjabi": "Кусьпад++ ਬਾਰੇ", "tamil": "Кусьпад++ பற்றி", "telugu": "Кусьпад++ గురించి", "kannada": "Кусьпад++ ಬಗ್ಗೆ", "malayalam": "Кусьпад++-നെക്കുറിച്ച്", "sinhala": "Кусьпад++ ගැන", "indonesian": "Tentang Кусьпад++", "malay": "Perihal Кусьпад++", "tagalog": "Tungkol sa Кусьпад++", "vietnamese": "Giới thiệu Кусьпад++", "thai": "เกี่ยวกับ Кусьпад++", "lao": "ກ່ຽວກັບ Кусьпад++", "georgian": "Кусьпад++-ის შესახებ", "abkhazian": "Кусьпад++ иазкны", "mongolian": "Кусьпад++-ийн тухай", "zulu": "Mayelana ne-Кусьпад++", "kabyle": "Ɣef Кусьпад++", "basque": "Кусьпад++-ri buruz", "breton": "Diwar-benn Кусьпад++", "irish": "Maidir le Кусьпад++", "welsh": "Ynghylch Кусьпад++", "aragonese": "Sobre o Кусьпад++", "aranese": "A prepaus de Кусьпад++", "catalan": "Quant al Кусьпад++", "extremaduran": "Sobri el Кусьпад++", "galician": "Sobre o Кусьпад++", "occitan": "A prepaus de Кусьпад++", "corsican": "Inquantu à Кусьпад++", "friulian": "A rivuart di Кусьпад++", "ligurian": "Informaçioin in sce Кусьпад++", "sardinian": "In subra de Кусьпад++", "venetian": "Xunto de Кусьпад++", "english_customizable": "About Кусьпад++", "esperanto": "Pri Кусьпад++", "piglatin": "Aboutyay Кусьпад++"},
    "47001": {"en": "Кусьпад++ Home", "russian": "Страница Кусьпад++",
              "german": "Кусьпад++-Startseite", "french": "Accueil de Кусьпад++", "ukrainian": "Домашня сторінка Кусьпад++",
              "spanish": "Inicio de Кусьпад++", "spanish_ar": "Inicio de Кусьпад++",
              "portuguese": "Página inicial do Кусьпад++", "brazilian_portuguese": "Página inicial do Кусьпад++",
              "italian": "Pagina iniziale di Кусьпад++", "polish": "Strona główna Кусьпад++",
              "czech": "Domovská stránka Кусьпад++", "slovak": "Domovská stránka Кусьпад++",
              "belarusian": "Хатняя старонка Кусьпад++", "bulgarian": "Начална страница на Кусьпад++",
              "slovenian": "Domača stran Кусьпад++", "croatian": "Početna stranica Кусьпад++", "bosnian": "Početna stranica Кусьпад++",
              "serbian": "Početna stranica Кусьпад++", "serbianCyrillic": "Почетна страница Кусьпад++", "macedonian": "Домашна страница на Кусьпад++",
              "chineseSimplified": "Кусьпад++ 主页", "taiwaneseMandarin": "Кусьпад++ 首頁", "hongKongCantonese": "Кусьпад++ 主頁",
              "japanese": "Кусьпад++ ホーム", "korean": "Кусьпад++ 홈",
              "danish": "Кусьпад++-startside", "swedish": "Кусьпад++-hemsida", "norwegian": "Кусьпад++-hjemmeside", "nynorsk": "Кусьпад++-heimeside",
              "finnish": "Кусьпад++-kotisivu", "dutch": "Кусьпад++-startpagina", "afrikaans": "Кусьпад++-tuisblad", "luxembourgish": "Кусьпад++-Heemechtsäit",
              "estonian": "Кусьпад++ koduleht", "latvian": "Кусьпад++ mājaslapa", "lithuanian": "Кусьпад++ pagrindinis puslapis", "samogitian": "Кусьпад++ pradėnis poslapis",
              "hungarian": "Кусьпад++ honlapja", "romanian": "Pagina principală Кусьпад++", "greek": "Αρχική σελίδα του Кусьпад++", "albanian": "Faqja kryesore e Кусьпад++",
              "arabic": "صفحة Кусьпад++ الرئيسية", "hebrew": "דף הבית של Кусьпад++", "farsi": "صفحه‌ی اصلی Кусьпад++", "urdu": "Кусьпад++ ہوم پیج",
              "kurdish": "ماڵپەڕی Кусьпад++", "uyghur": "Кусьпад++ باش بېتى",
              "turkish": "Кусьпад++ Ana Sayfası", "azerbaijani": "Кусьпад++ ana səhifəsi", "uzbek": "Кусьпад++ bosh sahifasi", "uzbekCyrillic": "Кусьпад++ бош саҳифаси",
              "kazakh": "Кусьпад++ басты беті", "kyrgyz": "Кусьпад++ башкы бети", "tatar": "Кусьпад++ баш бите", "tajikCyrillic": "Саҳифаи асосии Кусьпад++",
              "hindi": "Кусьпад++ मुखपृष्ठ", "marathi": "Кусьпад++ मुख्यपृष्ठ", "nepali": "Кусьпад++ गृहपृष्ठ",
              "bengali": "Кусьпад++ মূলপৃষ্ঠা", "gujarati": "Кусьпад++ મુખ્યપૃષ્ઠ", "punjabi": "Кусьпад++ ਮੁੱਖ ਪੰਨਾ", "tamil": "Кусьпад++ முகப்பு", "telugu": "Кусьпад++ ముఖపుటం", "kannada": "Кусьпад++ ಮುಖಪುಟ", "malayalam": "Кусьпад++ ഹോംപേജ്", "sinhala": "Кусьпад++ මුල් පිටුව", "indonesian": "Beranda Кусьпад++", "malay": "Laman Utama Кусьпад++", "tagalog": "Pahina ng Кусьпад++", "vietnamese": "Trang chủ Кусьпад++", "thai": "หน้าแรก Кусьпад++", "lao": "ໜ້າຫຼັກ Кусьпад++", "georgian": "Кусьпад++-ის მთავარი გვერდი", "abkhazian": "Кусьпад++ иахадаҩс астраница", "mongolian": "Кусьпад++ нүүр хуудас", "zulu": "Ikhasi eliyisiqalo le-Кусьпад++", "kabyle": "Asebter agejdan n Кусьпад++", "basque": "Кусьпад++-ren hasiera orria", "breton": "Pajenn degemer Кусьпад++", "irish": "Leathanach baile Кусьпад++", "welsh": "Hafan Кусьпад++", "aragonese": "Pachina prencipal de Кусьпад++", "aranese": "Pagina principala de Кусьпад++", "catalan": "Pàgina principal del Кусьпад++", "extremaduran": "Página prencipal el Кусьпад++", "galician": "Páxina principal do Кусьпад++", "occitan": "Pagina principala de Кусьпад++", "corsican": "Pagina principale di Кусьпад++", "friulian": "Pagjine principâl di Кусьпад++", "ligurian": "Pagina prinçipâ de Кусьпад++", "sardinian": "Pàgina printzipale de Кусьпад++", "venetian": "Pajina prinsipaƚe del Кусьпад++", "english_customizable": "Кусьпад++ Home", "esperanto": "Ĉefpaĝo de Кусьпад++", "piglatin": "Кусьпад++ Omehay"},
    "47002": {"en": "Documentation", "russian": "Документация",
              "german": "Dokumentation", "french": "Documentation", "ukrainian": "Документація",
              "spanish": "Documentación", "spanish_ar": "Documentación",
              "portuguese": "Documentação", "brazilian_portuguese": "Documentação", "italian": "Documentazione",
              "polish": "Dokumentacja", "czech": "Dokumentace", "slovak": "Dokumentácia",
              "belarusian": "Дакументацыя", "bulgarian": "Документация",
              "slovenian": "Dokumentacija", "croatian": "Dokumentacija", "bosnian": "Dokumentacija",
              "serbian": "Dokumentacija", "serbianCyrillic": "Документација", "macedonian": "Документација",
              "chineseSimplified": "文档", "taiwaneseMandarin": "文件", "hongKongCantonese": "文件",
              "japanese": "ドキュメント", "korean": "문서",
              "danish": "Dokumentation", "swedish": "Dokumentation", "norwegian": "Dokumentasjon", "nynorsk": "Dokumentasjon",
              "finnish": "Dokumentaatio", "dutch": "Documentatie", "afrikaans": "Dokumentasie", "luxembourgish": "Dokumentatioun",
              "estonian": "Dokumentatsioon", "latvian": "Dokumentācija", "lithuanian": "Dokumentacija", "samogitian": "Dokumentacėjė",
              "hungarian": "Dokumentáció", "romanian": "Documentație", "greek": "Τεκμηρίωση", "albanian": "Dokumentacioni",
              "arabic": "التوثيق", "hebrew": "תיעוד", "farsi": "مستندات", "urdu": "دستاویزات", "kurdish": "بەڵگەنامەکان", "uyghur": "ھۆججەتلەر",
              "turkish": "Belgeler", "azerbaijani": "Sənədlər", "uzbek": "Hujjatlar", "uzbekCyrillic": "Ҳужжатлар",
              "kazakh": "Құжаттар", "kyrgyz": "Документтер", "tatar": "Документлар", "tajikCyrillic": "Ҳуҷҷатҳо",
              "hindi": "प्रलेखन", "marathi": "दस्तऐवजीकरण", "nepali": "कागजात",
              "bengali": "ডকুমেন্টেশন", "gujarati": "દસ્તાવેજીકરણ", "punjabi": "ਦਸਤਾਵੇਜ਼ਾਤੀਕਰਨ", "tamil": "ஆவணமாக்கம்", "telugu": "డాక్యుమెంటేషన్", "kannada": "ದಾಖಲೀಕರಣ", "malayalam": "ഡോക്യുമെന്റേഷൻ", "sinhala": "ලේඛනගතකිරීම", "indonesian": "Dokumentasi", "malay": "Dokumentasi", "tagalog": "Dokumentasyon", "vietnamese": "Tài liệu", "thai": "เอกสาร", "lao": "ເອກະສານ", "georgian": "დოკუმენტაცია", "abkhazian": "Адокументациа", "mongolian": "Баримт бичиг", "zulu": "Amadokhumenti", "kabyle": "Isemliyen", "basque": "Dokumentazioa", "breton": "Teuliadoù", "irish": "Doiciméadú", "welsh": "Dogfennaeth", "aragonese": "Documentación", "aranese": "Documentacion", "catalan": "Documentació", "extremaduran": "Documentazión", "galician": "Documentación", "occitan": "Documentacion", "corsican": "Documentazione", "friulian": "Documentazion", "ligurian": "Documentaçion", "sardinian": "Documentatzione", "venetian": "Documentasion", "english_customizable": "Documentation", "esperanto": "Dokumentaro", "piglatin": "Ocumentationday"},
    "47003": {"en": "Report a Bug", "russian": "Сообщить об ошибке",
              "german": "Fehler melden", "french": "Signaler un bogue", "ukrainian": "Повідомити про ваду",
              "spanish": "Informar de un error", "spanish_ar": "Informar un error",
              "portuguese": "Comunicar um erro", "brazilian_portuguese": "Relatar um erro", "italian": "Segnala un errore",
              "polish": "Zgłoś błąd", "czech": "Nahlásit chybu", "slovak": "Nahlásiť chybu",
              "belarusian": "Паведаміць пра памылку", "bulgarian": "Докладване на грешка",
              "slovenian": "Prijavi napako", "croatian": "Prijavi grešku", "bosnian": "Prijavi grešku",
              "serbian": "Prijavi grešku", "serbianCyrillic": "Пријави грешку", "macedonian": "Пријави грешка",
              "chineseSimplified": "报告缺陷", "taiwaneseMandarin": "回報錯誤", "hongKongCantonese": "報告 bug",
              "japanese": "バグを報告", "korean": "버그 신고",
              "danish": "Meld en fejl", "swedish": "Rapportera ett fel", "norwegian": "Rapporter en feil", "nynorsk": "Meld frå om ein feil",
              "finnish": "Ilmoita virheestä", "dutch": "Een bug melden", "afrikaans": "Rapporteer 'n fout", "luxembourgish": "E Feeler mellen",
              "estonian": "Teata veast", "latvian": "Ziņot par kļūdu", "lithuanian": "Pranešti apie klaidą", "samogitian": "Praneštė aple klaida",
              "hungarian": "Hiba bejelentése", "romanian": "Raportează o eroare", "greek": "Αναφορά σφάλματος", "albanian": "Raporto një gabim",
              "arabic": "الإبلاغ عن خطأ", "hebrew": "דיווח על באג", "farsi": "گزارش خطا", "urdu": "بگ کی اطلاع دیں", "kurdish": "هەڵەیەک ڕاپۆرت بکە", "uyghur": "خاتالىق مەلۇم قىلىش",
              "turkish": "Hata Bildir", "azerbaijani": "Xəta Bildir", "uzbek": "Xato haqida xabar berish", "uzbekCyrillic": "Хато ҳақида хабар бериш",
              "kazakh": "Қате туралы хабарлау", "kyrgyz": "Ката жөнүндө кабарлоо", "tatar": "Хата турында хәбәр итү", "tajikCyrillic": "Гузориши хато",
              "hindi": "दोष की सूचना दें", "marathi": "दोष नोंदवा", "nepali": "बग रिपोर्ट गर्नुहोस्",
              "bengali": "বাগ রিপোর্ট করুন", "gujarati": "બગની જાણ કરો", "punjabi": "ਬੱਗ ਦੀ ਰਿਪੋਰਟ ਕਰੋ", "tamil": "வழுவைப் புகாரளி", "telugu": "బగ్ నివేదించండి", "kannada": "ದೋಷವನ್ನು ವರದಿ ಮಾಡಿ", "malayalam": "ബഗ് റിപ്പോർട്ട് ചെയ്യുക", "sinhala": "දෝෂයක් වාර්තා කරන්න", "indonesian": "Laporkan Bug", "malay": "Laporkan Pepijat", "tagalog": "Iulat ang Bug", "vietnamese": "Báo lỗi", "thai": "รายงานข้อบกพร่อง", "lao": "ລາຍງານບັກ", "georgian": "შეცდომის შეტყობინება", "abkhazian": "Агәаҭара изҭагалатәуп", "mongolian": "Алдаа мэдээлэх", "zulu": "Bika iphutha", "kabyle": "Mmel aɣelluy", "basque": "Errore bat jakinarazi", "breton": "Kemennañ ur fazi", "irish": "Tuairiscigh fabht", "welsh": "Hysbysu gwall", "aragonese": "Reportar una errada", "aranese": "Senhalar un error", "catalan": "Informa d’un error", "extremaduran": "Informal dun erroru", "galician": "Informar dun erro", "occitan": "Senhalar un bug", "corsican": "Signalà un sbagliu", "friulian": "Segnale un erôr", "ligurian": "Segnalla un erô", "sardinian": "Sinnala un’errore", "venetian": "Segnaƚa un eror", "english_customizable": "Report a Bug", "esperanto": "Raporti cimon", "piglatin": "Eportray ayay Ugbay"},
    "47004": {"en": "Discussions (Issues)", "russian": "Обсуждения (Issues)",
              "german": "Diskussionen (Issues)", "french": "Discussions (Issues)", "ukrainian": "Обговорення (Issues)",
              "spanish": "Discusiones (Issues)", "spanish_ar": "Discusiones (Issues)",
              "portuguese": "Debates (Issues)", "brazilian_portuguese": "Discussões (Issues)", "italian": "Discussioni (Issues)",
              "polish": "Dyskusje (Issues)", "czech": "Diskuse (Issues)", "slovak": "Diskusie (Issues)",
              "belarusian": "Абмеркаваньні (Issues)", "bulgarian": "Дискусии (Issues)",
              "slovenian": "Razprave (Issues)", "croatian": "Rasprave (Issues)", "bosnian": "Rasprave (Issues)",
              "serbian": "Diskusije (Issues)", "serbianCyrillic": "Дискусије (Issues)", "macedonian": "Дискусии (Issues)",
              "chineseSimplified": "讨论 (Issues)", "taiwaneseMandarin": "討論 (Issues)", "hongKongCantonese": "討論 (Issues)",
              "japanese": "ディスカッション (Issues)", "korean": "토론 (Issues)",
              "danish": "Diskussioner (Issues)", "swedish": "Diskussioner (Issues)", "norwegian": "Diskusjoner (Issues)", "nynorsk": "Diskusjonar (Issues)",
              "finnish": "Keskustelut (Issues)", "dutch": "Discussies (Issues)", "afrikaans": "Besprekings (Issues)", "luxembourgish": "Diskussiounen (Issues)",
              "estonian": "Arutelud (Issues)", "latvian": "Diskusijas (Issues)", "lithuanian": "Diskusijos (Issues)", "samogitian": "Aptarėmā (Issues)",
              "hungarian": "Megbeszélések (Issues)", "romanian": "Discuții (Issues)", "greek": "Συζητήσεις (Issues)", "albanian": "Diskutime (Issues)",
              "arabic": "المناقشات (Issues)", "hebrew": "דיונים (Issues)", "farsi": "بحث‌ها (Issues)", "urdu": "مباحث (Issues)", "kurdish": "گفتوگۆکان (Issues)", "uyghur": "مۇزاكىرىلەر (Issues)",
              "turkish": "Tartışmalar (Issues)", "azerbaijani": "Müzakirələr (Issues)", "uzbek": "Muhokamalar (Issues)", "uzbekCyrillic": "Муҳокамалар (Issues)",
              "kazakh": "Талқылаулар (Issues)", "kyrgyz": "Талкуулар (Issues)", "tatar": "Бәхәсләр (Issues)", "tajikCyrillic": "Муҳокимаҳо (Issues)",
              "hindi": "चर्चाएँ (Issues)", "marathi": "चर्चा (Issues)", "nepali": "छलफलहरू (Issues)",
              "bengali": "আলোচনা (Issues)", "gujarati": "ચর্চાઓ (Issues)", "punjabi": "ਚਰਚਾਵਾਂ (Issues)", "tamil": "விவாதங்கள் (Issues)", "telugu": "చర్చలు (Issues)", "kannada": "ಚರ್ಚೆಗಳು (Issues)", "malayalam": "ചർച്ചകൾ (Issues)", "sinhala": "සාකච්ඡා (Issues)", "indonesian": "Diskusi (Issues)", "malay": "Perbincangan (Issues)", "tagalog": "Mga Talakayan (Issues)", "vietnamese": "Thảo luận (Issues)", "thai": "การอภิปราย (Issues)", "lao": "ການອະພິປາຍ (Issues)", "georgian": "განხილვები (Issues)", "abkhazian": "Аҳәарақәа (Issues)", "mongolian": "Хэлэлцүүлгүүд (Issues)", "zulu": "Izingxoxo (Issues)", "kabyle": "Ilmiyen (Issues)", "basque": "Eztabaidak (Issues)", "breton": "Kaozeadennoù (Issues)", "irish": "Pléanna (Issues)", "welsh": "Trafodaethau (Issues)", "aragonese": "Discusions (Issues)", "aranese": "Discussions (Issues)", "catalan": "Discussions (Issues)", "extremaduran": "Discusionis (Issues)", "galician": "Discusións (Issues)", "occitan": "Discussions (Issues)", "corsican": "Discussiò (Issues)", "friulian": "Discussions (Issues)", "ligurian": "Discuscioin (Issues)", "sardinian": "Discussione (Issues)", "venetian": "Discussion (Issues)", "english_customizable": "Discussions (Issues)", "esperanto": "Diskutoj (Issues)", "piglatin": "Icussionsday (Issuesyay)"},
}


def apply_brand(language, data):
    """The branded menu layer of one language catalog, shared verbatim with
    tests/menu-parity.py so the comparator verifies the very captions the
    runtime ships. Two ingredients: explicit captions of the link entries
    (their destinations changed, not only the product name), and a substitution
    of the application self-name in the remaining menu rows — inside the
    running port every menu mention of the old name means this application,
    except the User Defined Languages collection entry, which genuinely leads
    to the upstream community catalogue and keeps the factual attribution."""
    result = dict(data)
    for command, captions in BRAND_MENU_CAPTIONS.items():
        # Any catalog language may carry its own caption; the rest fall back to
        # English because the port documentation exists in English and Russian
        # only, and the link still leads to one of those two pages.
        result[f"menu/Commands/{command}"] = captions.get(language, captions["en"])
    # Keys whose text genuinely speaks about the upstream project rather than
    # this application: the User Defined Languages collection entry leads to
    # the upstream community catalogue, and the XP updater lines describe the
    # Windows-only upstream updater and its download page (unreachable in the
    # port, kept verbatim for reference). Everything else in the user-facing
    # catalog groups — menus, preference dialog captions, message boxes, tool
    # tips — addresses the user about THIS application, so the self-name is
    # substituted at generation time; the upstream nativeLang XML stays
    # byte-exact on disk.
    factual_upstream = {
        "menu/Commands/46301",
        "message/XpUpdaterProblem/title",
        "message/XpUpdaterProblem/message",
    }
    branded_groups = ("menu/", "dialog/", "message/", "misc/", "panel/")
    for identifier, value in result.items():
        if identifier.startswith(branded_groups) and identifier not in factual_upstream and "Notepad++" in value:
            result[identifier] = value.replace("Notepad++", "Кусьпад++")
    return result


def port_strings(language):
    extra = preview / "translations" / (language + ".json")
    if not extra.is_file():
        return {}
    result = {}
    for identifier, value in json.loads(extra.read_text(encoding="utf-8")).items():
        if not isinstance(value, str) or not value:
            raise ValueError(f"Invalid translation {identifier} in {extra}")
        # Identifiers containing "/" are full catalog paths passed through verbatim
        # (gap fills of upstream-missing keys); bare words stay port-specific.
        key = identifier if "/" in identifier else "port/" + identifier
        result[key] = value
    return result


def generate(output):
    source = (upstream / "src/localizationString.h").read_text(encoding="utf-8-sig")
    names = {filename: name for name, filename in re.findall(r'\{\s*L"([^"]+)",\s*L"([^"]+)\.xml"\s*\}', source)}
    resource = ET.Element("RCC")
    entries = ET.SubElement(resource, "qresource", prefix="/npp/languages")
    languages = {}
    codes = language_codes()
    output.mkdir(exist_ok=True, parents=True)
    directory = upstream / "installer/nativeLang"
    english = port_strings("english") | catalog(native_language(directory / "english.xml"))
    placeholders = re.compile(r"\$[A-Z][A-Z0-9_]*\$|%[1-9][0-9]?")
    expected_tokens = {key: set(placeholders.findall(value)) for key, value in english.items() if placeholders.search(value)}
    for path in sorted(directory.glob("*.xml")):
        root = native_language(path)
        if root is None:
            raise ValueError(f"Missing Native-Langue in {path}")
        key = path.stem
        languages[key] = {"name": names.get(key, root.attrib["name"]), "rtl": root.get("RTL") == "yes",
                          "locale": next((tag for tag, value in codes.items() if value == key), "")}
        # The project's supplements fill missing messages. Prefer nativeLang when it supplies one.
        # The rebrand layer comes last on purpose: the upstream catalog still
        # names the original product in the link entries whose destinations
        # this port points at its own repository.
        data = apply_brand(key, port_strings(key) | catalog(root))
        # Some upstream translations break the tokens used for counts and user input.
        # Omitting just this entry lets the normal English fallback format it correctly.
        for identifier, expected in expected_tokens.items():
            if identifier in data and set(placeholders.findall(data[identifier])) != expected:
                del data[identifier]
        write_json(output / (key + ".json"), data)
        ET.SubElement(entries, "file").text = key + ".json"
    write_json(output / "languages.json", {"languages": languages, "codes": codes})
    ET.SubElement(entries, "file").text = "languages.json"
    ET.ElementTree(resource).write(output / "ui-languages.qrc", encoding="utf-8")


def build():
    work = preview / "work"
    work.mkdir(exist_ok=True)
    directory = upstream / "installer/nativeLang"
    translations = preview / "translations"
    inputs = [Path(__file__), upstream / "src/Parameters.cpp", upstream / "src/localizationString.h",
              directory, *directory.glob("*.xml"), translations, *translations.glob("*.json")]
    pack = work / "ui-languages.rcc"
    with (work / "ui-languages.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        if pack.is_file() and pack.stat().st_size and all(path.stat().st_mtime_ns <= pack.stat().st_mtime_ns for path in inputs):
            return
        output = work / "ui-languages"
        generate(output)
        libexec = subprocess.check_output(["pkg-config", "--variable=libexecdir", "Qt6Core"], text=True).strip()
        pending = pack.with_suffix(".rcc.new")
        subprocess.run([Path(libexec) / "rcc", "--binary", output / "ui-languages.qrc", "-o", pending], check=True)
        pending.replace(pack)


if __name__ == "__main__":
    build()
