#include "menuCmdID.h"
#include "ui-language.h"
#include "navigation.h"
#include "find-chars-in-range.h"
#include "../project-panel.h"
#include "../view-modes.h"
#include "ScintillaEditBase.h"

#include <memory>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDockWidget>
#include <QGroupBox>
#include <QTableWidget>
#include <QMenu>
#include <QMessageBox>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QPersistentModelIndex>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QPushButton>
#include <QRadioButton>
#include <QTabBar>
#include <QTabWidget>
#include <QStatusBar>
#include <QTimer>
#include <QFile>
#include <QDir>
#include <QThread>
#include <cstdio>
#include <functional>

namespace {
struct Labels
{
	// about/syslang are port-layer values: the rebranded About caption of the
	// ? menu and the system-language row of the Preferences selector — native
	// for the supplement languages, english fallback for the rest.
	const char *language, *file, *replace, *projects, *count, *result, *about, *syslang;
};

constexpr Labels cases[] = {
	{"german", "&Datei", "Ersetzen", "In Projekten suchen", "Z&ählen", "Zähler: 2 Treffer", "Über Кусьпад++", "Systemsprache"},
	{"russian", "&Файл", "Замена", "Найти в Проектах", "&Подсчитать", "Подсчёт: 2 совпадений", "О программе...", "Язык системы"},
	{"english", "&File", "Replace", "Find in Projects", "Coun&t", "Count: 2 matches", "About Кусьпад++", "System language"},
	{"french", "&Fichier", "Remplacer", "Rechercher dans les projets", "Compter", "Compter : 2 résultats", "À propos de Кусьпад++", "Langue du système"},
	{"ukrainian", "Файл", "Замінити", "Знайти в проєктах", "Підрахунок", "Підрахунок: 2 збігів", "Про Кусьпад++", "Мова системи"},
	{"spanish", "&Archivo", "Sustituir", "Buscar en proyectos", "Con&tar", "Encontradas 2 coincidencias", "Acerca de Кусьпад++", "Idioma del sistema"},
	{"spanish_ar", "&Archivo", "Reemplazar", "Find in Projects", "Contar", "Count: 2 matches", "Acerca de Кусьпад++", "Idioma del sistema"},
	{"portuguese", "&Ficheiro", "Substituir", "Localizar nos projetos", "Contar", "Total: 2 correspondências", "Acerca do Кусьпад++", "Idioma do sistema"},
	{"brazilian_portuguese", "&Arquivo", "Substituir", "Localizar nos projetos", "Contar", "Total: 2 correspondências.", "Sobre o Кусьпад++", "Idioma do sistema"},
	{"italian", "&File", "Sostituisci", "Cerca nei Progetti", "&Conta corrispondenze", "Conta: 2 corrispondenze trovate", "Informazioni su Кусьпад++", "Lingua del sistema"},
	{"polish", "&Plik", "Zamień", "Szukaj w projektach", "Po&licz wystąpienia", "Liczba trafnych wystąpień: 2", "O programie Кусьпад++", "Język systemu"},
	{"czech", "&Soubor", "Nahradit", "Najít v projektech", "Počet", "Počet: 2 výskytů", "O programu Кусьпад++", "Jazyk systému"},
	{"slovak", "&Súbor", "Nahradiť", "Hľadať v projektoch", "&Spočítať", "Spočítať: 2 výskytov", "O programe Кусьпад++", "Jazyk systému"},
	{"belarusian", "Файл", "Замяніць", "Знайсці ў праектах", "Падлік", "Падлічыць: 2 супадзенняў", "Пра Кусьпад++", "Мова сыстэмы"},
	{"bulgarian", "&Файл", "Замяна", "Търсене в проекти", "&Брой повторения", "Брой повторения: 2", "Относно Кусьпад++", "Език на системата"},
	{"slovenian", "&Datoteka", "Zamenjaj", "Najdi v projektih", "Pr&eštej", "Števec: 2 zadetkov", "O programu Кусьпад++", "Jezik sistema"},
	{"croatian", "&Datoteka", "Zamijeni", "Pronađi u projektima", "Prebroj&i", "Brojanje: 2 podudaranja", "O programu Кусьпад++", "Jezik sustava"},
	{"bosnian", "&Datoteka", "Zamijeni", "Find in Projects", "Prebroj", "Count: 2 matches", "O programu Кусьпад++", "Jezik sistema"},
	{"serbian", "D&atoteka", "Zameni", "Pronađi u projektima", "Prebroj", "Prebroj: 2 poklapanja", "O programu Кусьпад++", "Jezik sistema"},
	{"serbianCyrillic", "Д&атотека", "Замени", "Пронађи у пројектима", "Преброј", "Преброј: 2 поклапања", "О програму Кусьпад++", "Језик система"},
	{"macedonian", "&Фајл", "Замени", "Find in Projects", "Брои", "Count: 2 matches", "За Кусьпад++", "Јазик на системот"},
	{"chineseSimplified", "文件(&F)", "替换", "项目中查找", "计数(&T)", "计数: 2 次匹配", "关于 Кусьпад++", "系统语言"},
	{"taiwaneseMandarin", "檔案(&F)", "取代", "在專案檔案中尋找", "計數", "計數：找到 2 個相符項目。", "關於 Кусьпад++", "系統語言"},
	{"hongKongCantonese", "檔案(&F)", "取代", "喺 Projects 度搵", "數量(&T)", "數量： 2 個符合結果。", "關於 Кусьпад++", "系統語言"},
	{"japanese", "ファイル(&F)", "置換", "プロジェクト内検索", "数える(&T)", "数える：2 件の一致", "Кусьпад++ について", "システムの言語"},
	{"korean", "파일(&F)", "바꾸기", "프로젝트에서 찾기", "일치하는 개수(&t)", "찾아 세기: 2곳이 일치합니다.", "Кусьпад++ 정보", "시스템 언어"},
	{"danish", "&Filer", "Erstat", "Søg i projekter", "Tæl", "2 forekomster", "Om Кусьпад++", "Systemets sprog"},
	{"swedish", "&Arkiv", "Ersätt", "Sök i projekt", "Anta&l sökträffar", "Antal sökträffar: 2 matchningar", "Om Кусьпад++", "Systemets språk"},
	{"norwegian", "&Fil", "Erstatt", "Finn i prosjekter", "Antall", "Antall: 2 treff", "Om Кусьпад++", "Systemets språk"},
	{"nynorsk", "&Fil", "Bytt ut med", "Find in Projects", "Ordtelling", "Count: 2 matches", "Om Кусьпад++", "Språket til systemet"},
	{"finnish", "&Tiedosto", "Korvaa", "Etsi projekteista", "La&ske", "Määrä: 2 osumaa", "Tietoja — Кусьпад++", "Järjestelmän kieli"},
	{"dutch", "&Bestand", "Vervangen", "Zoeken in projecten", "Gevonden woorden &tellen", "Tellen: 2 overeenkomsten", "Over Кусьпад++", "Systeemtaal"},
	{"afrikaans", "&Leêr", "Vervang", "Find in Projects", "Tel", "Count: 2 matches", "Oor Кусьпад++", "Stelseltaal"},
	{"luxembourgish", "&Datei", "Remplacéieren", "Find in Projects", "&Zielen", "Count: 2 matches", "Iwwer Кусьпад++", "Systemsprooch"},
	{"estonian", "&Fail", "Asenda", "Find in Projects", "Loe kokku", "Count: 2 matches", "Teave Кусьпад++ kohta", "Süsteemi keel"},
	{"latvian", "&Fails", "Aizstāt", "Find in Projects", "Skaits", "Count: 2 matches", "Par Кусьпад++", "Sistēmas valoda"},
	{"lithuanian", "&Failas", "Keisti", "Find in Projects", "Skaičiuoti", "Skaičiavimas: 2 atitikmenys(ų)", "Apie Кусьпад++", "Sistemos kalba"},
	{"samogitian", "&Failaa", "Replace", "Find in Projects", "Skaichiuotea", "Count: 2 matches", "Aple Кусьпад++", "Sėstemas ruoda"},
	{"hungarian", "&Fájl", "Csere", "Keresés projektekben", "&Számlálás", "Számlálás: 2 találat", "Кусьпад++ névjegye", "Rendszer nyelve"},
	{"romanian", "&Fișier", "Înlocuire", "Găsire în proiecte", "&Numărare", "Contorizare: 2 (de) potriviri.", "Despre Кусьпад++", "Limba sistemului"},
	{"greek", "&Αρχείο", "Αντικατάσταση", "Find in Projects", "Αρίθμηση", "Count: 2 matches", "Σχετικά με το Кусьпад++", "Γλώσσα συστήματος"},
	{"albanian", "&Filet", "Zëvendëso", "Find in Projects", "Numrin", "Count: 2 matches", "Rreth Кусьпад++", "Gjuha e sistemit"},
	{"georgian", "&ფაილი", "ჩანაცვლება", "Find in Projects", "რაოდენობა", "Count: 2 matches", "Кусьпад++-ის შესახებ", "სისტემის ენა"},
	{"abkhazian", "&Афаил", "Алаԥсахра", "Иԥшаатәуп апроектқәа рҟны", "Иԥхьаӡатәуп", "Аԥхьаӡара: Аиқәшәарақәа 2", "Кусьпад++ иазкны", "Асистема абызшәа"},
	{"mongolian", "&Файл", "Солих", "Find in Projects", "Тоолох", "Count: 2 matches", "Кусьпад++-ийн тухай", "Системийн хэл"},
	{"zulu", "&ifayela", "Faka esikhundleni", "Find in Projects", "Coun&t", "Count: 2 matches", "Mayelana ne-Кусьпад++", "Ulimi lwesistimu"},
	{"kabyle", "Afaylu", "Semselsi", "Find in Projects", "Siḍen", "Count: 2 matches", "Ɣef Кусьпад++", "Tutlayt n unagraw"},
	{"basque", "&Fitxategia", "Ordeztu", "Find in Projects", "Zenbatu", "Zenbatu: 2 aurkitu dira", "Кусьпад++-ri buruz", "Sistemaren hizkuntza"},
	{"breton", "&Restr", "Erlec'hiañ", "Find in Projects", "Kontañ", "Kontañ: 2 a glotadennoù", "Diwar-benn Кусьпад++", "Yezh ar sistem"},
	{"irish", "&Comhad", "Replace", "Find in Projects", "Coun&t", "Count: 2 matches", "Maidir le Кусьпад++", "Teanga an chórais"},
	{"aragonese", "&Fichero", "Substituir", "Find in Projects", "Contar as coincidencias", "Count: 2 matches", "Sobre o Кусьпад++", "Luenga d’o sistema"},
	{"aranese", "&Archiu", "Replace", "Find in Projects", "Condar", "Count: 2 matches", "A prepaus de Кусьпад++", "Lenga deth sistèma"},
	{"catalan", "&Fitxer", "Reemplaça", "Find in Projects", "Compta coincidències", "Compta: 2 coincidències", "Quant al Кусьпад++", "Llengua del sistema"},
	{"extremaduran", "A&rchivu", "Remprazal", "Find in Projects", "Cuental", "Count: 2 matches", "Sobri el Кусьпад++", "Luenga el sistema"},
	{"galician", "&Arquivo", "Substituír", "Buscar en proxectos", "Con&tar", "Encontradas 2 coincidencias", "Sobre o Кусьпад++", "Lingua do sistema"},
	{"occitan", "&Fichièr", "Remplaçar", "Find in Projects", "Comptar", "Comptar : 2 ocurréncias", "A prepaus de Кусьпад++", "Lenga del sistèma"},
	{"corsican", "&Schedariu", "Rimpiazzà", "Circà in prughjetti", "Con&tu", "Cuntà : 2 cuncurdanze", "Inquantu à Кусьпад++", "Lingua di u sistema"},
	{"friulian", "&File", "Sostituìs", "Find in Projects", "Conte", "Count: 2 matches", "A rivuart di Кусьпад++", "Lenghe dal sisteme"},
	{"ligurian", "&File", "Sostitoisci", "Find in Projects", "Conta ocorense", "Count: 2 matches", "Informaçioin in sce Кусьпад++", "Lengua do scistema"},
	{"sardinian", "&File", "Càmbia", "Find in Projects", "Conta ocurrèntzias", "Count: 2 matches", "In subra de Кусьпад++", "Limba de su sistema"},
	{"venetian", "&File", "Sostituisi", "Ruma inte'l progeto", "Conta corispondense", "Conta: 2 corispondense catà", "Xunto de Кусьпад++", "Łengua del sistema"},
	{"english_customizable", "&File", "Replace", "Find in Projects", "Coun&t", "Count: 2 matches", "About Кусьпад++", "System language"},
	{"esperanto", "&Dosiero", "Anstataŭigu", "Find in Projects", "Nombru", "Count: 2 matches", "Pri Кусьпад++", "Lingvo de la sistemo"},
	{"piglatin", "Ile&fay", "Eplaceray", "Find in Projects", "Oun&tcay", "Ountcay: 2 atchesmay", "Aboutyay Кусьпад++", "Emsystay anguagelay"},
	{"welsh", "&Ffeil", "Newid", "Find in Projects", "Cyfrif", "Count: 2 matches", "Ynghylch Кусьпад++", "Iaith y system"},
	{"arabic", "&ملف", "استبدال", "Find in Projects", "مجمو&ع", "المجموع: 2 تطابق.", "حول Кусьпад++", "لغة النظام"},
	{"hebrew", "&קובץ", "Replace", "Find in Projects", "ספירה", "Count: 2 matches", "אודות Кусьпад++", "שפת המערכת"},
	{"farsi", "فایل", "جایگزینی", "Find in Projects", "شمردن", "Count: 2 matches", "درباره‌ی Кусьпад++", "زبان سیستم"},
	{"urdu", "&فائل", "Replace", "Find in Projects", "شمار", "Count: 2 matches", "Кусьпад++ کے بارے میں", "سسٹم کی زبان"},
	{"kurdish", "&پەڕگە", "گۆڕین", "Find in Projects", "ژماردن", "Count: 2 matches", "دەربارەی Кусьпад++", "زمانی سیستەم"},
	{"uyghur", "ھۈججەت", "ئالماشتۇرۇش", "Find in Projects", "ساناش", "Count: 2 matches", "Кусьпад++ ھەققىدە", "سىستېما تىلى"},
	{"turkish", "&Dosya", "Değiştir", "Projelerde Bul", "Sa&y", "Hesapla: 2 eşleşme", "Кусьпад++ Hakkında", "Sistem dili"},
	{"azerbaijani", "Fayl", "Əvəz Et", "Proyektlərdə Axtar", "Say", "Say: 2 uyğunluq", "Кусьпад++ haqqında", "Sistem dili"},
	{"uzbek", "&Fayl", "Almashtirmoq", "Find in Projects", "&Hisoblab chiqmoq", "Hisoblab chiqish: 2 ta oʻxshashlik", "Кусьпад++ haqida", "Tizim tili"},
	{"uzbekCyrillic", "Файл", "Алмаштириш", "Find in Projects", "Санаб чиқиш", "Count: 2 matches", "Кусьпад++ ҳақида", "Тизим тили"},
	{"kazakh", "Файл", "Ауыстыру", "Find in Projects", "Санақ", "Count: 2 matches", "Кусьпад++ туралы", "Жүйе тілі"},
	{"kyrgyz", "&Файл", "Алмаштыруу", "Find in Projects", "Эсепте", "Count: 2 matches", "Кусьпад++ жөнүндө", "Системанын тили"},
	{"tatar", "&Файл", "Алыштырырга", "Find in Projects", "&Санап чыгарырга", "Count: 2 matches", "Кусьпад++ турында", "Система теле"},
	{"tajikCyrillic", "&Файл", "Ҷойгузинӣ", "Find in Projects", "Шумурдан", "Count: 2 matches", "Дар бораи Кусьпад++", "Забони система"},
	{"hindi", "&फाईल", "बदलें (replace)", "Find in Projects", "गिनती", "गणना: 2 मिलान", "Кусьпад++ के बारे में", "सिस्टम भाषा"},
	{"marathi", "&फाईल", "बदला (replace)", "Find in Projects", "मोजणा", "Count: 2 matches", "Кусьпад++ बद्दल", "सिस्टम भाषा"},
	{"nepali", "&फाईल", "बदल्नुहोस्", "Find in Projects", "गणना", "Count: 2 matches", "Кусьпад++ बारे", "प्रणाली भाषा"},
	{"bengali", "&ফাইল", "Replace", "Find in Projects", "ভাঁজ", "Count: 2 matches", "Кусьпад++ সম্পর্কে", "সিস্টেমের ভাষা"},
	{"gujarati", "&ફાઈલ", "Replace", "Find in Projects", "ગણો", "Count: 2 matches", "Кусьпад++ વિશે", "સિસ્ટમ ભાષા"},
	{"punjabi", "&ਫਾਇਲ", "Replace", "Find in Projects", "ਗਿਣਤੀ", "Count: 2 matches", "Кусьпад++ ਬਾਰੇ", "ਸਿਸਟਮ ਭਾਸ਼ਾ"},
	{"tamil", "கோப்பு (&F)", "Replace", "Find in Projects", "எண்க (&W)", "Count: 2 matches", "Кусьпад++ பற்றி", "கணினி மொழி"},
	{"telugu", "ఫైల్ (&F)", "రీప్లేస్", "Find in Projects", "కౌంట్", "Count: 2 matches", "Кусьпад++ గురించి", "సిస్టమ్ భాష"},
	{"kannada", "ಫೈಲ್", "ರೀಪ್ಲೇಸ್", "Find in Projects", "ಕೌಂಟ್", "Count: 2 matches", "Кусьпад++ ಬಗ್ಗೆ", "ಸಿಸ್ಟಮ್ ಭಾಷೆ"},
	{"malayalam", "&ഫയൽ", "മാറ്റിസ്ഥാപിക്കുക", "പ്രോജക്റ്റുകളിൽ കണ്ടെത്തുക", "എണ്ണുക", "എണ്ണുക: 2 പൊരുത്തങ്ങൾ", "Кусьпад++-നെക്കുറിച്ച്", "സിസ്റ്റം ഭാഷ"},
	{"sinhala", "ගොනුව", "Replace", "Find in Projects", "ගනින්න", "Count: 2 matches", "Кусьпад++ ගැන", "පද්ධති භාෂාව"},
	{"indonesian", "&Berkas", "Ganti", "Temukan dalam Proyek", "&Hitung", "Jumlah: 2 kecocokan", "Tentang Кусьпад++", "Bahasa sistem"},
	{"malay", "&Fail", "Ganti", "Find in Projects", "Kira", "Count: 2 matches", "Perihal Кусьпад++", "Bahasa sistem"},
	{"tagalog", "&Pila", "Palitan", "Find in Projects", "Bilang", "Count: 2 matches", "Tungkol sa Кусьпад++", "Wika ng sistema"},
	{"vietnamese", "&Tệp", "Thay thế", "Tìm trong các dự án", "Đếm", "Đếm: có 2 kết quả là khớp", "Giới thiệu Кусьпад++", "Ngôn ngữ hệ thống"},
	{"thai", "ไฟล์ (&F)", "แทนที่", "Find in Projects", "นับ", "Count: 2 matches", "เกี่ยวกับ Кусьпад++", "ภาษาของระบบ"},
	{"lao", "&ແຟ້ມ", "ແທັນທີ່", "ຄົ້ນຫາໃນໂປຣເຈັກ", "&ນັບ", "ນັບ: ພົບ 2 ແຫ່ງ", "ກ່ຽວກັບ Кусьпад++", "ພາສາຂອງລະບົບ"},
};

struct PreferenceLabels
{
	const char *language, *title, *global;
};

// Dialog/Preference title and the Global sub-dialog title of the upstream
// nativeLang files — the live rebuild of the open Preferences dialog must
// reproduce exactly these after a switch.
constexpr PreferenceLabels preferenceCases[] = {
	{"german", "Optionen", "Allgemein"},
	{"russian", "Настройки", "Основные"},
	{"english", "Preferences", "General"},
	{"french", "Préférences", "Général"},
	{"ukrainian", "Налаштування", "Загальні"},
	{"spanish", "Preferencias", "Generales"},
	{"spanish_ar", "Preferencias", "Generales"},
	{"portuguese", "Preferências", "Geral"},
	{"brazilian_portuguese", "Preferências", "Geral"},
	{"italian", "Preferenze", "Generale"},
	{"polish", "Ustawienia", "Ogólne"},
	{"czech", "Volby", "Obecné"},
	{"slovak", "Predvoľby", "Všeobecné"},
	{"belarusian", "Параметры", "Агульныя"},
	{"bulgarian", "Предпочитания", "Основни"},
	{"slovenian", "Nastavitve", "Splošno"},
	{"croatian", "Postavke", "Općenito"},
	{"bosnian", "Postavke", "Općenito"},
	{"serbian", "Preference", "Opšte"},
	{"serbianCyrillic", "Преференце", "Опште"},
	{"macedonian", "Претпоставки", "Главно"},
	{"chineseSimplified", "首选项", "常用"},
	{"taiwaneseMandarin", "偏好設定", "一般"},
	{"hongKongCantonese", "偏好設定", "一般"},
	{"japanese", "環境設定", "全般設定"},
	{"korean", "환경설정", "일반"},
	{"danish", "Programindstillinger", "Generelt"},
	{"swedish", "Inställningar", "Allmänt"},
	{"norwegian", "Innstillinger", "Generelt"},
	{"nynorsk", "Innstillingar", "Allment"},
	{"finnish", "Asetukset", "Yleiset"},
	{"dutch", "Voorkeuren", "Algemeen"},
	{"afrikaans", "Voorkeure", "Globaal"},
	{"luxembourgish", "Astellungen", "Allgemein"},
	{"estonian", "Eelistused", "Üldine"},
	{"latvian", "Iestatījumi", "Galvenie"},
	{"lithuanian", "Nustatymai", "Pagrindiniai"},
	{"samogitian", "Preferences", "General"},
	{"hungarian", "Gépház", "Általános"},
	{"romanian", "Preferințe", "General"},
	{"greek", "Προτιμήσεις", "Γενικά"},
	{"albanian", "Preferencat", "E përgjithshme"},
	{"georgian", "პარამეტრები", "ზოგადი"},
	{"abkhazian", "Архиарақәа", "Ихадақәоу"},
	{"mongolian", "Тохиргоо", "Ерөнхий"},
	{"zulu", "Izintandokazi", "Jikelele"},
	{"kabyle", "Preferences", "Amatu"},
	{"basque", "Hobespenak", "Orokorra"},
	{"breton", "Arventennoù", "Hollek"},
	{"irish", "Sainroghanna", "Coiteann"},
	{"aragonese", "Preferencias", "Cheneral"},
	{"aranese", "Preferències", "Globau"},
	{"catalan", "Preferències", "Global"},
	{"extremaduran", "Ozionis", "Global"},
	{"galician", "Preferencias", "Xerais"},
	{"occitan", "Preferéncia", "Global"},
	{"corsican", "Preferenze", "Generale"},
	{"friulian", "Preferencis", "Globâl"},
	{"ligurian", "Preferense", "Generale"},
	{"sardinian", "Preferèntzias", "Generale"},
	{"venetian", "Prefarense", "Xeneraƚe"},
	{"english_customizable", "Preferences", "General"},
	{"esperanto", "Agordoj", "Ĝeneralaĵoj"},
	{"piglatin", "Eferencesprayy", "Eneralgay"},
	{"welsh", "Dewisiadau", "Cyffredin"},
	{"arabic", "تفضيلات", "عام"},
	{"hebrew", "Preferences", "General"},
	{"farsi", "مزیت ها", "عمومی"},
	{"urdu", "Preferences", "General"},
	{"kurdish", "بژاردەكان", "گشتی"},
	{"uyghur", "تاللاشلار", "ئومونىي"},
	{"turkish", "Tercihler", "Genel"},
	{"azerbaijani", "Nizamlamalar", "Ümumi"},
	{"uzbek", "Tanlovlar", "Asosiy"},
	{"uzbekCyrillic", "Танловлар", "Умумий"},
	{"kazakh", "Теңшеу", "Жалпы"},
	{"kyrgyz", "Тескөө", "Жалпы"},
	{"tatar", "Көйләүләр", "Гомуми"},
	{"tajikCyrillic", "Танзимот", "Умумӣ"},
	{"hindi", "पसंदगी (Preferences)", "समान्य"},
	{"marathi", "प्राधान्ये (Preferences)", "समान्य"},
	{"nepali", "प्राथमिकताहरू", "सामान्य"},
	{"bengali", "Preferences", "General"},
	{"gujarati", "Preferences", "General"},
	{"punjabi", "Preferences", "General"},
	{"tamil", "விருப்பங்கள்", "பொது"},
	{"telugu", "ప్రిఫరెన్సస్", "జనరల్"},
	{"kannada", "ಪ್ರಿಫರೆನ್ಸಸ್", "ಜನರಲ್"},
	{"malayalam", "മുൻഗണനകൾ", "പൊതുവായത്"},
	{"sinhala", "Preferences", "General"},
	{"indonesian", "Preferensi", "Umum"},
	{"malay", "Kehendak", "Sejagat"},
	{"tagalog", "Kanaisan", "Global"},
	{"vietnamese", "Sở thích", "Tổng quát"},
	{"thai", "ตั้งค่ากำหนด", "ทั่วไป"},
	{"lao", "ການຕັ້ງຄ່າ", "ທົ່ວໄປ (General)"},
};

const Labels *labelsFor(const QByteArray &language)
{
	for (const auto &entry : cases)
		if (QByteArray(entry.language) == language)
			return &entry;
	return nullptr;
}

const PreferenceLabels *preferenceFor(const QByteArray &language)
{
	for (const auto &entry : preferenceCases)
		if (QByteArray(entry.language) == language)
			return &entry;
	return nullptr;
}

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Interface language: %s", message);
}

// The indicator coverage of the incremental highlight as a bit string over the
// small fixture: identical bits after the switch prove the retranslation never
// re-ran the search nor touched the highlight.
QString highlightBits(ScintillaEditBase *editor)
{
	QString bits;
	const auto length = editor->send(SCI_GETLENGTH);
	for (sptr_t at = 0; at < length; ++at)
		bits.append(editor->send(SCI_INDICATORVALUEAT, SCE_UNIVERSAL_FOUND_STYLE_INC, at) ? u'1' : u'0');
	return bits;
}

// Stage 93: the live-retranslated side panels. Every row is the exact
// catalog value of the language — german, russian and english are the three
// languages the integrity chain really switches through.
struct PanelExpect
{
	const char *language;
	const char *workspaceTitle, *locate, *collapse, *expand;
	const char *clipboardTitle;
	const char *dlTitle, *dlExt, *dlPath, *dlGroups;
	const char *dlName, *dlClose, *dlCloseOthers, *dlCopyNames, *dlCopyPaths;
	const char *aiVal, *aiHex, *aiChar, *aiHtmlName, *aiHtmlNumber, *aiHtmlHexNb;
	const char *flSort, *flReload, *flPrefs, *flInitial;
	const char *pmWorkspace, *pmEdit, *pmRootStub, *pmNewWs, *pmRename;
};

constexpr PanelExpect panelCases[] = {
	{"german", "Ordner als Arbeitsbereich", "Aktuelle Datei lokalisieren", "Alle Ordner einklappen", "Alle Ordner ausklappen",
		"Zwischenablage", "Dokumentenliste", "Erw.", "Pfad", "Nach Ansicht gruppieren",
		"Name", "Ausgewählte schließen", "Andere schließen", "Ausgewählte Dateinamen kopieren", "Ausgewählte Dateipfade kopieren",
		"Dezimal", "Hexadezimal", "Zeichen", "HTML Name", "HTML Dezimal", "HTML Hexadezimal",
		"Sortieren", "Aktualisieren", "Einstellungen", "Funktionen standardmäßig nach Namen sortieren",
		"Arbeitsbereich", "Bearbeiten", "Arbeitsbereich", "Neuer Arbeitsbereich", "Umbenennen"},
	{"russian", "Папка как Проект", "Выбрать текущий файл", "Свернуть все папки", "Развернуть все папки",
		"История Буфера", "Список Файлов", "Расш.", "Путь", "Сгруппир. по Виду",
		"Имя", "Закрыть Выделенные", "Закрыть Другие", "Копировать Имена выделенных", "Копировать Пути выделенных",
		"Dec", "Hex", "Символ", "HTML Имя", "HTML Десятичная", "HTML Шестнадцат.",
		"Упорядочить", "Обновить", "Настройки", "Сортировать функции по Имени",
		"Проект", "Правка", "Рабочая область", "Новый проект", "Переименовать"},
	{"english", "Folder as Workspace", "Locate current file", "Fold all", "Unfold all",
		"Clipboard History", "Document List", "Ext.", "Path", "Group by View",
		"Name", "Close Selected", "Close Others", "Copy Selected Names", "Copy Selected Pathnames",
		"Value", "Hex", "Character", "HTML Name", "HTML Decimal", "HTML Hexadecimal",
		"Sort", "Reload", "Preferences", "Sort functions (A to Z) by default",
		"Workspace", "Edit", "Workspace", "New Workspace", "Rename"},
};

const PanelExpect *panelExpect(const QByteArray &language)
{
	for (const auto &entry : panelCases)
		if (QByteArray(entry.language) == language)
			return &entry;
	return nullptr;
}

void key(QWidget &target, Qt::Key code)
{
	QKeyEvent down(QEvent::KeyPress, code, Qt::NoModifier);
	QApplication::sendEvent(&target, &down);
	QKeyEvent up(QEvent::KeyRelease, code, Qt::NoModifier);
	QApplication::sendEvent(&target, &up);
	QApplication::processEvents();
}

void renameProjectNode(ProjectPanel &panel, const QString &name)
{
	auto *project = panel.tree()->root()->child(0);
	panel.tree()->setCurrentItem(project);
	panel.tree()->setFocus();
	key(*panel.tree(), Qt::Key_F2);
	for (int i = 0; i < 100 && panel.tree()->findChildren<QLineEdit *>().isEmpty(); ++i)
	{
		QApplication::processEvents();
		QThread::msleep(5);
	}
	auto editors = panel.tree()->findChildren<QLineEdit *>();
	check(!editors.isEmpty(), "F2 opens the inline tree editor");
	editors.first()->setText(name);
	editors.first()->setFocus();
	QApplication::processEvents();
	QFocusEvent focusOut(QEvent::FocusOut, Qt::OtherFocusReason);
	QApplication::sendEvent(editors.first(), &focusOut);
	panel.tree()->setFocus();
	QApplication::processEvents();
	for (int i = 0; i < 100 && !(project->text(0) == name && panel.isDirty()); ++i)
	{
		QApplication::processEvents();
		QThread::msleep(5);
	}
	check(project->text(0) == name && panel.isDirty(), "inline rename marks the workspace dirty");
}

QByteArray fileBytes(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return file.readAll();
}

// Document-list inspection shared by the panel checks and the save
// checkpoint of the chain.
QStringList dlSnapshot(QTreeWidget *dlTree)
{
	QStringList rows;
	std::function<void(QTreeWidgetItem *)> walk = [&](QTreeWidgetItem *item) {
		if (!item)
			return;
		if (item->type() == QTreeWidgetItem::UserType)
			rows << item->text(0) + QLatin1Char('\x1f') + item->text(1) + QLatin1Char('\x1f') + item->text(2);
		for (int child = 0; child < item->childCount(); ++child)
			walk(item->child(child));
	};
	for (int top = 0; top < dlTree->topLevelItemCount(); ++top)
		walk(dlTree->topLevelItem(top));
	return rows;
}

QList<QTreeWidgetItem *> dlGroups(QTreeWidget *dlTree)
{
	QList<QTreeWidgetItem *> list;
	for (int top = 0; top < dlTree->topLevelItemCount(); ++top)
		if (dlTree->topLevelItem(top)->type() != QTreeWidgetItem::UserType)
			list << dlTree->topLevelItem(top);
	return list;
}

QList<bool> dlExpansionShape(QTreeWidget *dlTree)
{
	QList<bool> shape;
	for (auto *group : dlGroups(dlTree))
		shape << group->isExpanded();
	return shape;
}

QTreeWidgetItem *dlSelectedRow(QTreeWidget *dlTree)
{
	for (auto *item : dlTree->selectedItems())
		if (item->type() == QTreeWidgetItem::UserType)
			return item;
	return nullptr;
}

// The observed user state of the document list. Captured once at the baseline
// of the chain, verified at every language switch, and re-captured exactly
// once — at the chain's own save, the single legitimate rebuild point, whose
// effect the save checkpoint pins down before the re-capture.
struct DoclistState
{
	bool captured = false;
	QWidget *selectedPage = nullptr;
	QStringList rows;
	QList<bool> expansion;
	bool ext = false, path = false, groupsChecked = false;
	QTreeWidgetItem *selectedItem = nullptr;
	QList<QTreeWidgetItem *> groupItems;
};
static DoclistState doclistState;

void doclistCapture(QMainWindow &window, QTreeWidget *dlTree)
{
	doclistState.selectedItem = dlSelectedRow(dlTree);
	doclistState.expansion = dlExpansionShape(dlTree);
	doclistState.groupItems = dlGroups(dlTree);
	if (!doclistState.captured)
	{
		doclistState.captured = true;
		doclistState.selectedPage = doclistState.selectedItem ? doclistState.selectedItem->data(0, Qt::UserRole).value<QWidget *>() : nullptr;
		doclistState.rows = dlSnapshot(dlTree);
		for (auto *action : window.findChildren<QAction *>())
		{
			if (action->objectName() == QLatin1String("documentListExtension"))
				doclistState.ext = action->isChecked();
			if (action->objectName() == QLatin1String("documentListPath"))
				doclistState.path = action->isChecked();
			if (action->objectName() == QLatin1String("documentListGroups"))
				doclistState.groupsChecked = action->isChecked();
		}
	}
}

// Every caption of the side-panel chrome in the given language, plus the data
// rules: the root of the loaded workspace is its file name, the renamed node
// keeps the typed text, panels hidden since startup retranslate too.
void panelsCheck(QMainWindow &window, const PanelExpect &expect, const char *when)
{
	const auto fail = [when](const char *what) {
		qFatal("Interface language: panels %s — %s", when, what);
	};
	auto *workspaceDock = window.findChild<QDockWidget *>(QStringLiteral("folderWorkspace"));
	auto *wsToolbar = window.findChild<QToolBar *>(QStringLiteral("workspaceToolbar"));
	auto *wsTree = window.findChild<QTreeWidget *>(QStringLiteral("workspaceTree"));
	if (!workspaceDock || !wsToolbar || !wsTree)
		fail("workspace panel objects");
	if (workspaceDock->windowTitle() != QString::fromUtf8(expect.workspaceTitle) || wsToolbar->accessibleName() != QString::fromUtf8(expect.workspaceTitle)
		|| wsTree->accessibleName() != QString::fromUtf8(expect.workspaceTitle))
		fail("workspace title and accessible names");
	const auto toolCheck = [&](const char *name, const char *text) {
		for (auto *action : wsToolbar->actions())
			if (action->objectName() == QLatin1String(name))
			{
				if (action->text() != QString::fromUtf8(text) || action->toolTip() != QString::fromUtf8(text))
					fail("workspace tool caption/tooltip");
				auto *button = wsToolbar->widgetForAction(action);
				if (!button || button->accessibleName() != QString::fromUtf8(text))
					fail("workspace tool accessible name");
				return;
			}
		fail("workspace tool action missing");
	};
	toolCheck("workspaceLocate", expect.locate);
	toolCheck("workspaceCollapse", expect.collapse);
	toolCheck("workspaceExpand", expect.expand);

	auto *entries = window.findChild<QListWidget *>(QStringLiteral("clipboardEntries"));
	if (!entries || entries->accessibleName() != QString::fromUtf8(expect.clipboardTitle))
		fail("clipboard list accessible name");

	auto *dlTree = window.findChild<QTreeWidget *>(QStringLiteral("documentListView"));
	if (!dlTree || !dlTree->headerItem())
		fail("document list tree");
	if (dlTree->headerItem()->text(1) != QString::fromUtf8(expect.dlExt) || dlTree->headerItem()->text(2) != QString::fromUtf8(expect.dlPath))
		fail("document list column headers");
	const auto optionCheck = [&](const char *name, const char *text) {
		bool found = false;
		for (auto *action : window.findChildren<QAction *>())
			if (action->objectName() == QLatin1String(name))
			{
				found = true;
				if (action->text() != QString::fromUtf8(text))
					fail("document list option caption");
			}
		if (!found)
			fail("document list option missing");
	};
	optionCheck("documentListExtension", expect.dlExt);
	optionCheck("documentListPath", expect.dlPath);
	optionCheck("documentListGroups", expect.dlGroups);
	if (dlTree->accessibleName() != QString::fromUtf8(expect.dlTitle))
		fail("document list accessible name");
	// Stage 93a: the first column header, the four selection-menu commands and
	// the accessible text of every existing group node re-read in place.
	if (dlTree->headerItem()->text(0) != QString::fromUtf8(expect.dlName))
		fail("document list first column header");
	auto *selectionMenu = window.findChild<QMenu *>(QStringLiteral("documentListSelectionMenu"));
	if (!selectionMenu)
		fail("document list selection menu exists");
	const struct { int id; const char *text; } selectionCases[] = {
		{43501, expect.dlClose}, {43502, expect.dlCloseOthers}, {43503, expect.dlCopyNames}, {43504, expect.dlCopyPaths}};
	for (const auto &entry : selectionCases)
	{
		bool found = false;
		for (auto *action : selectionMenu->actions())
			if (action->data().toInt() == entry.id)
			{
				found = true;
				if (action->text() != QString::fromUtf8(entry.text))
					fail("selection menu command caption");
			}
		if (!found)
			fail("selection menu command missing");
	}
	// Group nodes carry the localized accessible text of their creation
	// language — every existing group must re-read it in the new language
	// without a rebuild. At least one group exists: grouping is on and the
	// probe has a named document in the single view.
	// Stage 93b: the suffix is not a free choice between " 1" and " 2" — the
	// group's own rows carry their view in the UserRole+1 column data, and the
	// accessible text must end with exactly that view's number. Both views of
	// the port are present in this probe, and both are verified.
	bool viewSeen[2] = {false, false};
	for (auto *item : dlGroups(dlTree))
	{
		if (item->childCount() == 0)
			fail("every group holds rows in this probe");
		auto *child = item->child(0);
		if (!child || child->type() != QTreeWidgetItem::UserType)
			fail("group children are document rows");
		const int view = child->data(0, Qt::UserRole + 1).toInt();
		if (view != 0 && view != 1)
			fail("the row carries its view");
		viewSeen[view] = true;
		const QString exact = QString::fromUtf8(expect.dlGroups) + QLatin1Char(' ') + QString::number(view + 1);
		if (item->data(0, Qt::AccessibleTextRole).toString() != exact)
			fail("group accessible text matches the exact view suffix");
		for (int row = 1; row < item->childCount(); ++row)
			if (item->child(row)->data(0, Qt::UserRole + 1).toInt() != view)
				fail("one group holds rows of a single view");
	}
	if (!viewSeen[0] || !viewSeen[1])
		fail("both views are present as groups");
	// User state never moves across a switch — the requirement of the stage:
	// selection, the option filters, the grouping and the data survive. The
	// logical comparison (page of the selected row, row texts, option flags)
	// holds across the whole chain, including the chain's own save. The shape
	// of the collapsed groups and the item pointers are compared per interval
	// between two checks — they must not change across ANY language switch.
	// The single exception is not a switch at all: the chain's save rebuilds
	// the list legitimately, the save checkpoint of the chain pins its exact
	// effect and re-captures — so no language switch escapes verification.
	if (!doclistState.captured)
	{
		doclistCapture(window, dlTree);
		if (!doclistState.selectedItem)
			fail("a document row is selected at the baseline");
		if (!doclistState.selectedPage)
			fail("the selected row carries its page");
		if (doclistState.expansion.isEmpty() || !doclistState.expansion.contains(false))
			fail("a collapsed group exists at the baseline");
	}
	else
	{
		auto *row = dlSelectedRow(dlTree);
		if (!row || row->data(0, Qt::UserRole).value<QWidget *>() != doclistState.selectedPage)
			fail("the same document stays selected across the switch");
		if (dlSnapshot(dlTree) != doclistState.rows)
			fail("the rows and their order survive the switch");
		for (auto *action : window.findChildren<QAction *>())
		{
			if (action->objectName() == QLatin1String("documentListExtension") && action->isChecked() != doclistState.ext)
				fail("the extension filter survives");
			if (action->objectName() == QLatin1String("documentListPath") && action->isChecked() != doclistState.path)
				fail("the path filter survives");
			if (action->objectName() == QLatin1String("documentListGroups") && action->isChecked() != doclistState.groupsChecked)
				fail("the grouping option survives");
		}
		// Per-interval strictness: since the previous check (or the save
		// checkpoint's re-capture) neither the expansion shape nor a single
		// item object may have changed — the direct evidence that the language
		// switch itself never rebuilds or rearranges the tree.
		if (dlExpansionShape(dlTree) != doclistState.expansion)
			fail("the expansion shape is unchanged across the interval");
		if (row != doclistState.selectedItem)
			fail("no rebuild across the interval — the selected item is the same object");
		if (dlGroups(dlTree) != doclistState.groupItems)
			fail("no rebuild across the interval — the group items are the same objects");
		doclistCapture(window, dlTree);
	}

	auto *charTable = window.findChild<QTreeWidget *>(QStringLiteral("characterPanelTable"));
	const char *aiColumns[] = {expect.aiVal, expect.aiHex, expect.aiChar, expect.aiHtmlName, expect.aiHtmlNumber, expect.aiHtmlHexNb};
	if (!charTable || !charTable->headerItem())
		fail("character panel table");
	for (int column = 0; column < 6; ++column)
		if (charTable->headerItem()->text(column) != QString::fromUtf8(aiColumns[column]))
			fail("character panel column header");

	const auto actionText = [&](const char *name, const char *text) {
		for (auto *action : window.findChildren<QAction *>())
			if (action->objectName() == QLatin1String(name))
			{
				if (action->text() != QString::fromUtf8(text) || action->toolTip() != QString::fromUtf8(text))
					fail("function list action caption");
				return;
			}
		fail("function list action missing");
	};
	actionText("functionListSort", expect.flSort);
	actionText("functionListReload", expect.flReload);
	auto *flPrefs = window.findChild<QToolButton *>(QStringLiteral("functionListPreferences"));
	if (!flPrefs || flPrefs->text() != QString::fromUtf8(expect.flPrefs))
		fail("function list preferences caption");
	bool initialSort = false;
	for (auto *action : window.findChildren<QAction *>())
		if (action->objectName() == QLatin1String("functionListInitialSort"))
		{
			initialSort = true;
			if (action->text() != QString::fromUtf8(expect.flInitial))
				fail("function list initial sort caption");
		}
	if (!initialSort)
		fail("function list initial sort action exists");

	// All three project panels — created upfront, most of them hidden since
	// launch — retranslate chrome in place. The data never moves.
	for (int index = 1; index <= 3; ++index)
	{
		auto *dock = window.findChild<QDockWidget *>(QStringLiteral("projectPanel%1").arg(index));
		if (!dock)
			fail("project panel exists");
		auto *wsButton = dock->findChild<QToolButton *>(QStringLiteral("projectWorkspaceButton"));
		auto *editButton = dock->findChild<QToolButton *>(QStringLiteral("projectEditButton"));
		if (!wsButton || !editButton)
			fail("project panel buttons");
		if (wsButton->text() != QString::fromUtf8(expect.pmWorkspace) || editButton->text() != QString::fromUtf8(expect.pmEdit))
			fail("project panel button captions");
		auto *wsMenu = dock->findChild<QMenu *>(QStringLiteral("projectWorkspaceMenu"));
		auto *fileMenu = dock->findChild<QMenu *>(QStringLiteral("projectFileMenu"));
		if (!wsMenu || !fileMenu)
			fail("project panel menus");
		bool wsNew = false, rename = false;
		for (auto *action : wsMenu->actions())
			if (action->data().toInt() == 3122 && action->text() == QString::fromUtf8(expect.pmNewWs))
				wsNew = true;
		for (auto *action : fileMenu->actions())
			if (action->data().toInt() == 3111 && action->text() == QString::fromUtf8(expect.pmRename))
				rename = true;
		if (!wsNew || !rename)
			fail("project menu action captions");
		auto *panel = static_cast<ProjectPanel *>(dock);
		auto *root = panel->tree()->root();
		if (!root)
			fail("project tree root");
		if (panel->workspaceFilePath().isEmpty())
		{
			if (root->text(0) != QString::fromUtf8(expect.pmRootStub))
				fail("untitled root stub retranslates");
		}
		else if (root->text(0) != QStringLiteral("panel-ws.nppwsp"))
			fail("loaded root keeps the file name — data, not chrome");
	}
	// The typed node name is user data in every panel language.
	auto *first = static_cast<ProjectPanel *>(window.findChild<QDockWidget *>(QStringLiteral("projectPanel1")));
	if (first && first->tree()->root() && first->tree()->root()->childCount() > 0
		&& first->tree()->root()->child(0)->text(0) != QStringLiteral("Draft-93"))
		fail("typed project node name survives as data");
}

// The six right-to-left languages of the upstream catalogs: the interface
// layout direction follows them exactly — in both directions of a switch,
// including the return to LTR when the chain leaves the group.
constexpr const char *rtlLanguages[] = {"arabic", "hebrew", "farsi", "urdu", "kurdish", "uyghur"};

bool rtlLanguage(const QByteArray &language)
{
	for (const auto *rtl : rtlLanguages)
		if (language == rtl)
			return true;
	return false;
}

struct Stage90
{
	QWidget *bar = nullptr;
	FindCharsInRangeDialog *findChars = nullptr;
	QDialog *column = nullptr;
	QString statusEn;
	QString bitsEn;
	// Stage 91: the User Defined Language panel of changeUserDefineLang.
	QWidget *udl = nullptr;
	QDockWidget *udlDock = nullptr;
};

void command(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id && item->isEnabled())
		{
			item->trigger();
			return;
		}
	qFatal("Missing command %d", id);
}

void verify(QMainWindow &window, const Labels &labels)
{
	check(window.menuBar()->actions().first()->text() == labels.file, "main menu follows selected language");
	check(qApp->isRightToLeft() == rtlLanguage(labels.language), "interface layout direction");
	// The port brand layer in the running editor: the About link caption of the
	// ? menu speaks the supplement language natively, everything else falls
	// back to English — never silently, the audit pins the exact set.
	QString aboutCaption;
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == IDM_ABOUT)
			aboutCaption = action->text();
	if (aboutCaption != QString::fromUtf8(labels.about))
		qFatal("Interface language: brand caption '%s' expected '%s'", qPrintable(aboutCaption), labels.about);
	command(window, IDM_SEARCH_REPLACE);
	auto *dialog = window.findChild<QDialog *>("findDialog");
	check(dialog && dialog->isVisible() && dialog->windowTitle() == labels.replace, "Replace dialog title");
	check(dialog->findChild<QTabBar *>()->tabText(3) == labels.projects, "missing translated tab falls back to English");
	command(window, IDM_SEARCH_FIND);
	auto *field = dialog->findChild<QComboBox *>("findWhat");
	check(field, "language-independent Find field");
	field->setEditText("fn");
	QPushButton *count = nullptr;
	for (auto *button : dialog->findChildren<QPushButton *>())
		if (button->text() == labels.count && button->isVisible())
			count = button;
	check(count, "localized Count button");
	count->click();
	const auto message = dialog->findChild<QLabel *>("findStatus")->text();
	if (!message.startsWith(labels.result))
		qFatal("Expected '%s', received '%s'", labels.result, qPrintable(message));
	dialog->reject();

	if (!qEnvironmentVariableIsSet("PREVIEW_SELECT_LANGUAGE"))
	{
		std::printf("PASS %s menus, Replace tabs, counted search and language preference\n", labels.language);
		qApp->quit();
		return;
	}
	const QString select = qEnvironmentVariable("PREVIEW_SELECT_LANGUAGE");
	const bool integrity = qgetenv("PREVIEW_INTEGRITY") == "1";
	// The driver (tests/documents.sh ui-language) owns the switch chain as its
	// single source and passes the expectation target of this run explicitly —
	// no second copy of the chain lives in the probe. For the final
	// system-language leg the driver passes the language the de_DE locale
	// resolves to, so the check below verifies real menus either way.
	const QByteArray target = qgetenv("PREVIEW_TARGET_LANGUAGE");
	check(!target.isEmpty(), "the driver passes the switch target language");
	const Labels *targetMenu = labelsFor(target);
	const PreferenceLabels *targetPreference = preferenceFor(target);
	check(targetMenu && targetPreference, "expectations exist for the switch target language");

	// The switch happens in the middle of real work: a dirty document in a
	// non-trivial encoding with undo history and a selection, cloned into the
	// second view. Nothing of it may be lost or reset by the retranslation.
	ScintillaEditBase *editor = nullptr;
	QString editedContent, pristineContent;
	// The dialog state captured across the timers: the dialogs themselves are
	// created once and only retranslated in place, so the pointers stay valid
	// for the whole scenario.
	QDialog *findDialog = nullptr;
	NppNavigation *navigation = nullptr;
	QComboBox *findWhat = nullptr;
	QLineEdit *targetInput = nullptr;
	QString countStatusBefore;
	const auto stage90 = std::make_shared<Stage90>();
	if (integrity)
	{
		auto *mainTabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
		check(mainTabs, "main tab widget for the integrity setup");
		editor = qobject_cast<ScintillaEditBase *>(mainTabs->currentWidget());
		check(editor, "editor for the integrity setup");
		editor->setFocus();
		pristineContent = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
		editor->send(SCI_REPLACESEL, 0, sptr_t("XYZ"));
		check(editor->send(SCI_GETMODIFY) && editor->send(SCI_CANUNDO), "dirty document with undo history before the switch");
		command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
		check(window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs")), "cloned into the second view before the switch");
		editor->send(SCI_SETSEL, 0, 3);
		editedContent = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));

		// Stage 119: the per-document text direction is user work as well — the
		// document is switched to RTL before the chain and must keep its
		// direction through every interface retranslation, RTL or LTR.
		command(window, IDM_EDIT_RTL);
		check(NppTextDirection::isRTL(*editor), "document switched to RTL direction before the chain");

		// Baseline in the startup (German) language, before any switch and before
		// the modal Preferences grabs the input: the toolbar's copy of the Save
		// caption and the TranslateID folder of the editor context menu.
		QString saveTip;
		for (auto *action : window.findChildren<QAction *>())
			if (action->data().toInt() == IDM_FILE_SAVE)
				saveTip = action->toolTip();
		check(saveTip == QStringLiteral("Speichern"), "Save tool tip in the startup language");
		QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
		QApplication::sendEvent(editor, &popup);
		qApp->processEvents();
		auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
		check(menu && menu->objectName() == QLatin1String("editorContextMenu"), "editor context menu opens before the switch");
		QString folderTitle;
		for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
			if (folderTitle.isEmpty() && !sub->title().isEmpty())
				folderTitle = sub->title();
		check(folderTitle == QStringLiteral("Alle Treffer hervorheben"), "TranslateID folder in the startup language");
		menu->hide();
		qApp->processEvents();
	}
	if (integrity)
	{
		// The two modeless dialogs of changeFindReplaceDlgLang/changeDlgLang of
		// the original: both open with real user input in the startup (German)
		// language — Find on the Replace tab with needle/replacement/filter/
		// directory/checkbox state, Go To with a typed target and caret.
		command(window, IDM_SEARCH_FIND);
		findDialog = window.findChild<QDialog *>(QStringLiteral("findDialog"));
		check(findDialog && findDialog->isVisible(), "Find dialog open before the switch");
		findWhat = findDialog->findChild<QComboBox *>(QStringLiteral("findWhat"));
		auto *replaceWith = findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"));
		auto *filters = findDialog->findChild<QComboBox *>(QStringLiteral("findFilters"));
		auto *directory = findDialog->findChild<QComboBox *>(QStringLiteral("findDirectory"));
		auto *matchCase = findDialog->findChild<QCheckBox *>(QStringLiteral("matchCase"));
		auto *findTabs = findDialog->findChild<QTabBar *>();
		check(findWhat && replaceWith && filters && directory && matchCase && findTabs, "Find dialog input controls");
		findWhat->setEditText(QStringLiteral("needle"));
		findWhat->lineEdit()->setCursorPosition(3);
		replaceWith->setEditText(QStringLiteral("Ersatz"));
		filters->setEditText(QStringLiteral("*.cpp *.h"));
		directory->setEditText(QStringLiteral("/tmp/stage88"));
		matchCase->setChecked(true);
		findTabs->setCurrentIndex(1);
		check(findDialog->windowTitle() == QStringLiteral("Ersetzen"), "Replace tab caption in the startup language");
		// A count executed before the switch: writes needle into the field
		// history and leaves a German status line that must survive verbatim.
		// After the last tab switch on purpose: setTab of the original clears
		// the status line, so only a count after it tests the switch itself.
		findDialog->findChild<QPushButton *>(QStringLiteral("countAll"))->click();
		countStatusBefore = findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text();
		check(!countStatusBefore.isEmpty(), "counted search status recorded before the switch");
		check(findTabs->tabText(0) == QStringLiteral("Suchen") && findTabs->tabText(1) == QStringLiteral("Ersetzen")
			&& findTabs->tabText(2) == QStringLiteral("In Dateien suchen") && findTabs->tabText(3) == QStringLiteral("In Projekten suchen")
			&& findTabs->tabText(4) == QStringLiteral("Hervorheben"), "all five tab captions in the startup language");
		command(window, IDM_SEARCH_GOTOLINE);
		for (auto *child : window.findChildren<QDialog *>())
			if (auto *nav = dynamic_cast<NppNavigation *>(child))
				navigation = nav; // no Q_OBJECT in the class: dynamic_cast instead of findChild
		check(navigation && navigation->isVisible(), "Go To dialog open before the switch");
		check(navigation->windowTitle() == QStringLiteral("Gehe zu"), "Go To title in the startup language");
		for (auto *field : navigation->findChildren<QLineEdit *>())
			if (!field->isReadOnly())
				targetInput = field;
		check(targetInput, "Go To target input");
		targetInput->setText(QStringLiteral("12"));
		targetInput->setCursorPosition(2);
		// Offset mode armed before the switches: the mode radios are runtime
		// state the retranslation must never reset.
		bool armedOffset = false;
		for (auto *radio : navigation->findChildren<QRadioButton *>())
			if (NppUiLanguage::plainCaption(radio->text()) == QStringLiteral("Zeichen"))
			{
				radio->click();
				armedOffset = radio->isChecked();
			}
		check(armedOffset, "offset mode armed before the switch");

		// Stage 90: the three remaining live-retranslated surfaces. Find
		// Characters in Range and the Column Editor open with real input in the
		// startup language — the visible case through the intermediate switches;
		// the incremental bar stays hidden since startup through the first
		// switch — the hidden-since-launch case.
		command(window, IDM_SEARCH_FINDCHARINRANGE);
		for (auto *child : window.findChildren<QDialog *>())
			if (auto *fc = dynamic_cast<FindCharsInRangeDialog *>(child))
				stage90->findChars = fc;
		check(stage90->findChars && stage90->findChars->isVisible(), "Find Characters in Range open before the switch");
		check(stage90->findChars->windowTitle() == QStringLiteral("Suche nach Zeichencodes"), "FindCharsInRange title in the startup language");
		stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsCustom"))->click();
		stage90->findChars->findChild<QLineEdit *>(QStringLiteral("findCharsStart"))->setText(QStringLiteral("65"));
		stage90->findChars->findChild<QLineEdit *>(QStringLiteral("findCharsEnd"))->setText(QStringLiteral("90"));
		stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsUp"))->click();
		stage90->findChars->findChild<QCheckBox *>(QStringLiteral("findCharsWrap"))->setChecked(true);

		command(window, IDM_EDIT_COLUMNMODE);
		stage90->column = window.findChild<QDialog *>(QStringLiteral("columnEditor"));
		check(stage90->column && stage90->column->isVisible(), "Column Editor open before the switch");
		check(stage90->column->windowTitle() == QStringLiteral("Block-Editor"), "Column Editor title in the startup language");
		stage90->column->findChild<QLineEdit *>(QStringLiteral("columnInitial"))->setText(QStringLiteral("15"));
		stage90->column->findChild<QLineEdit *>(QStringLiteral("columnIncrement"))->setText(QStringLiteral("2"));

		// Stage 91: the UDL panel of changeUserDefineLang — opened with real
		// work in the startup language: the stored mini language selected, a
		// keyword draft typed over its content, the case flag armed, a non-zero
		// tab current. The panel work is never committed by this scenario, so
		// the seeded definition file must stay byte-exact — verified by the
		// probe shell around the whole chain.
		command(window, IDM_LANG_USER_DLG);
		stage90->udlDock = window.findChild<QDockWidget *>(QStringLiteral("userDefineDock"));
		stage90->udl = window.findChild<QWidget *>(QStringLiteral("userDefineDialog"));
		check(stage90->udlDock && stage90->udl && stage90->udlDock->isVisible(), "UDL panel open before the switch");
		check(stage90->udlDock->windowTitle() == QStringLiteral("Benutzerdefinierte Sprache"), "UDL dock title in the startup language");
		auto *udlTabs = stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
		check(udlTabs && udlTabs->count() == 5, "five UDL tabs");
		check(udlTabs->tabText(0) == QStringLiteral("Textblöcke && Voreinstellung") && udlTabs->tabText(1) == QStringLiteral("Schlüsselwörter")
			&& udlTabs->tabText(2) == QStringLiteral("Kommentare && Zahlen") && udlTabs->tabText(3) == QStringLiteral("Operatoren && Trenner")
			&& udlTabs->tabText(4) == QStringLiteral("Stiloptionen für benutzerdefinierte Sprache"), "all five UDL tab captions in the startup language");
		check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlCreate"))->text() == QStringLiteral("Neue erstellen …"), "create button in the startup language");
		check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->text() == QStringLiteral("Groß/klein ignorieren"), "case checkbox in the startup language");
		check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlFoldCompact"))->text() == QStringLiteral("Leerzeilen mit einfalten (kompakte Faltung)"), "fold checkbox in the startup language");
		auto *udlCombo = stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
		check(udlCombo && udlCombo->count() == 2 && udlCombo->itemText(1) == QStringLiteral("mini"), "seeded mini language in the selector");
		// The draft lives in the scratch row of the never-saved generic UDL:
		// hiding the dock shell commits panel state exactly like the upstream
		// dialog close, and only the scratch row commits without touching any
		// file — the seeded mini.xml stays byte-exact by construction of the
		// scenario, while every preservation check still runs on real input.
		auto *udlKeywords = stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
		check(udlKeywords && udlKeywords->toPlainText().isEmpty(), "empty scratch keywords before the draft");
		udlKeywords->setPlainText(QStringLiteral("draftword"));
		auto udlDraftCursor = udlKeywords->textCursor();
		udlDraftCursor.setPosition(5);
		udlKeywords->setTextCursor(udlDraftCursor);
		stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->setChecked(true);
		udlTabs->setCurrentIndex(1);
		// Docking state is runtime chrome: the switchable caption of the dock
		// button already follows the floating state in the startup language.
		auto *dockButton = stage90->udl->findChild<QPushButton *>(QStringLiteral("udlDock"));
		check(dockButton->text() == QStringLiteral("Abdocken"), "docked dock-button caption in the startup language");
		dockButton->click();
		check(stage90->udlDock->isFloating() && dockButton->text() == QStringLiteral("Andocken"), "floating flips the dock-button caption");
		dockButton->click();
		check(!stage90->udlDock->isFloating() && dockButton->text() == QStringLiteral("Abdocken"), "redocked dock-button caption");
		auto *styleTable = stage90->udl->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"));
		check(styleTable && styleTable->horizontalHeaderItem(0)->text() == QStringLiteral("Vordergrundfarbe:"), "style table header in the startup language");
		check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStyler"))->text() == QStringLiteral("Stil …"), "styler button in the startup language");
		check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStylerKeyword1"))->text() == QStringLiteral("Stil …"), "group styler button in the startup language");
	}

	if (integrity)
	{
		// Stage 93 setup, still in the startup language: every side panel opens
		// except the second and third project panels — those stay hidden since
		// launch, the hidden case of the upfront-created panels. The first
		// project panel loads the seeded workspace — its root becomes the file
		// name — and a real inline rename makes it dirty unsaved work.
		command(window, IDM_VIEW_FILEBROWSER);
		command(window, IDM_EDIT_CLIPBOARDHISTORY_PANEL);
		command(window, IDM_VIEW_DOCLIST);
		command(window, IDM_EDIT_CHAR_PANEL);
		command(window, IDM_VIEW_FUNC_LIST);
		command(window, IDM_VIEW_PROJECT_PANEL_1);
		auto *firstDock = window.findChild<QDockWidget *>(QStringLiteral("projectPanel1"));
		check(firstDock && firstDock->isVisible(), "first project panel open before the switch");
		check(window.findChild<QDockWidget *>(QStringLiteral("projectPanel2")) && !window.findChild<QDockWidget *>(QStringLiteral("projectPanel2"))->isVisible(),
			"second project panel hidden since launch");
		auto *first = static_cast<ProjectPanel *>(firstDock);
		check(first->openWorkspace(QDir::current().absoluteFilePath(QStringLiteral("panel-ws.nppwsp")), true), "seeded workspace loads");
		check(first->tree()->root() && first->tree()->root()->text(0) == QStringLiteral("panel-ws.nppwsp"), "loaded root shows the file name");
		renameProjectNode(*first, QStringLiteral("Draft-93"));
		check(fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("Projekt-93"), "the seeded bytes still hold the original node name");
		// Stage 93a user state: one document row selected and its group
		// collapsed before the first switch — both must survive every language
		// switch bit for bit, the proof that retranslating never rebuilds.
		auto *dlTreeSetup = window.findChild<QTreeWidget *>(QStringLiteral("documentListView"));
		check(dlTreeSetup, "document list tree exists at setup");
		QTreeWidgetItem *firstRow = nullptr, *firstGroup = nullptr;
		for (int top = 0; top < dlTreeSetup->topLevelItemCount(); ++top)
		{
			auto *item = dlTreeSetup->topLevelItem(top);
			if (item->type() == QTreeWidgetItem::UserType)
				firstRow = firstRow ? firstRow : item;
			else
			{
				firstGroup = item;
				for (int child = 0; child < item->childCount() && !firstRow; ++child)
					if (item->child(child)->type() == QTreeWidgetItem::UserType)
						firstRow = item->child(child);
			}
		}
		check(firstRow && firstGroup, "a grouped document row exists at setup");
		firstRow->setSelected(true);
		for (int top = 0; top < dlTreeSetup->topLevelItemCount(); ++top)
			if (dlTreeSetup->topLevelItem(top)->type() != QTreeWidgetItem::UserType)
				dlTreeSetup->topLevelItem(top)->setExpanded(false);
		panelsCheck(window, *panelExpect("german"), "startup baseline");
	}

	// Every run — integrity or not: the open document bytes before the switch,
	// captured after all the setup edits. The retranslation is interface
	// chrome; user content never moves, in either interface direction.
	ScintillaEditBase *anyEditor = nullptr;
	QByteArray docBefore;
	if (auto *seedTabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs")))
		if (auto *seedPage = qobject_cast<ScintillaEditBase *>(seedTabs->currentWidget()))
		{
			anyEditor = seedPage;
			docBefore = QByteArray(reinterpret_cast<const char *>(seedPage->send(SCI_GETCHARACTERPOINTER)), int(seedPage->send(SCI_GETLENGTH)));
		}

	// Snapshot of every shortcut before the switch: the retranslation must not
	// gain, lose or alter a single binding.
	QHash<int, QString> shortcutsBefore;
	if (integrity)
		for (auto *action : window.findChildren<QAction *>())
			if (action->data().toInt() > 0)
				shortcutsBefore.insert(action->data().toInt(), action->shortcut().toString());

	QTimer::singleShot(0, [&window, select, target, targetMenu, targetPreference, integrity, editor, editedContent, pristineContent, shortcutsBefore, labels, findDialog, navigation, findWhat, targetInput, countStatusBefore, stage90, anyEditor, docBefore] {
		auto *preferences = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(preferences, "Preferences opens from the translated Settings menu");
		preferences->findChild<QListWidget *>()->setCurrentRow(0);
		auto *list = preferences->findChild<QComboBox *>("uiLanguage");
		check(list && list->isVisible(), "the General page has a language selector");
		if (list->itemText(0) != QString::fromUtf8(labels.syslang))
			qFatal("Interface language: system language row '%s' expected '%s'", qPrintable(list->itemText(0)), labels.syslang);
		const int index = list->findData(select);
		check(index >= 0, "the catalog or system language is selectable");
		if (integrity)
		{
			// Several consecutive switches: an intermediate language first —
			// the final one afterwards. Repeated rebuilds must not multiply
			// slots nor lose anything.
			const int intermediate = list->findData(QStringLiteral("english"));
			check(intermediate >= 0 && intermediate != index, "intermediate language for the repeated switch");
			list->setCurrentIndex(intermediate);
			check(window.menuBar()->actions().first()->text() == QLatin1String("&File"), "intermediate switch retranslates live");
			check(navigation->windowTitle() == QLatin1String("Go to..."), "Go To retranslated at the intermediate EN switch");
			check(findDialog->findChild<QTabBar *>()->tabText(0) == QLatin1String("Find"), "Find tab retranslated at the intermediate EN switch");
			check(findDialog->windowTitle() == QLatin1String("Replace"), "empty EN title attribute: open dialog caption follows the current tab");
			// Stage 90: both open dialogs retranslated at the visible switch, and
			// the bar — hidden since startup through the switch — already speaks
			// English when first opened: the hidden case of Notepad_plus.cpp:7544.
			check(stage90->findChars->windowTitle() == QLatin1String("Find Characters in Range..."), "FindCharsInRange retranslated at the intermediate EN switch");
			check(stage90->column->windowTitle() == QLatin1String("Column Editor"), "Column Editor retranslated at the intermediate EN switch");
			// Stage 91: the open UDL panel retranslated at the visible switch —
			// captions, tabs, groups, table headers and the switchable dock
			// caption in English, user content and runtime state untouched.
			check(stage90->udlDock->windowTitle() == QLatin1String("User-Defined"), "UDL dock title retranslated at the intermediate EN switch");
			auto *udlTabsEn = stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
			check(udlTabsEn->tabText(0) == QLatin1String("Folder && Default") && udlTabsEn->tabText(4) == QLatin1String("Styler Dialog"),
				"UDL tabs retranslated at the intermediate EN switch");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlCreate"))->text() == QLatin1String("Create new..."), "create button retranslated live");
			check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->text() == QLatin1String("Ignore case"), "case checkbox retranslated live");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlDock"))->text() == QLatin1String("Undock"), "docked caption retranslated live");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStyler"))->text() == QLatin1String("Styler"), "styler button retranslated live");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStylerKeyword1"))->text() == QLatin1String("Styler"), "group styler button retranslated live");
			bool firstGroupEn = false;
			for (auto *group : stage90->udl->findChildren<QGroupBox *>())
				firstGroupEn |= group->title() == QLatin1String("1st Group");
			check(firstGroupEn, "keyword group titles retranslated live");
			check(stage90->udl->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"))->horizontalHeaderItem(0)->text() == QLatin1String("Foreground color"),
				"style table header retranslated live");
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QLatin1String("draftword"), "keyword draft survives the visible switch");
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->textCursor().position() == 5, "keyword caret survives the visible switch");
			check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->isChecked(), "case flag survives the visible switch");
			check(udlTabsEn->currentIndex() == 1, "current UDL tab survives the visible switch");
			check(stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"))->currentIndex() == 0, "scratch selection survives the visible switch");
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"))->accessibleName() == QLatin1String("Open"),
				"row caption accessible name in English");
			panelsCheck(window, *panelExpect("english"), "at the intermediate EN switch");
			check(static_cast<ProjectPanel *>(window.findChild<QDockWidget *>(QStringLiteral("projectPanel1")))->isDirty(),
				"project dirty flag survives the intermediate switch");
			check(fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("Projekt-93"), "the workspace file is never written by a switch");
			// Real selection work after the switch: the stored mini language
			// loads its own keywords, and the round trip back to the scratch
			// row restores the uncommitted draft — no write either way.
			auto *udlComboEn = stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"));
			udlComboEn->setCurrentIndex(1);
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QLatin1String("alpha"), "mini keywords load after the switch");
			udlComboEn->setCurrentIndex(0);
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QLatin1String("draftword"), "scratch draft survives the selection round trip");
			editor->send(SCI_GOTOPOS, editor->send(SCI_GETLENGTH));
			command(window, IDM_SEARCH_FINDINCREMENT);
			stage90->bar = window.findChild<QWidget *>(QStringLiteral("incrementalFindBar"));
			check(stage90->bar && stage90->bar->isVisible(), "incremental bar first opened after the hidden switch");
			check(stage90->bar->findChild<QLabel *>(QStringLiteral("incrementalLabel"))->text() == QLatin1String("Find:"), "hidden-since-startup bar already in English");
			stage90->bar->findChild<QCheckBox *>(QStringLiteral("incrementalHighlightAll"))->setChecked(true);
			stage90->bar->findChild<QCheckBox *>(QStringLiteral("incrementalCount"))->setChecked(true);
			stage90->bar->findChild<QLineEdit *>(QStringLiteral("incrementalField"))->setText(QStringLiteral("fn"));
			stage90->statusEn = stage90->bar->findChild<QLabel *>(QStringLiteral("incrementalStatus"))->text();
			check(stage90->statusEn == QLatin1String("1/2 - Reached end of page, continued from top"), "wrapped counted search status in English");
			stage90->bitsEn = highlightBits(editor);
			check(stage90->bitsEn.contains(u'1'), "incremental highlight fills the matches");
			// Second intermediate switch EN->DE on the open dialog: the non-empty
			// dialog/Find/@title of the catalog wins over the tab captions —
			// the changeDlgLang rule of localization.cpp:1253-1257.
			const int germanIndex = list->findData(QStringLiteral("german"));
			check(germanIndex >= 0, "german selectable for the title-attribute switch");
			list->setCurrentIndex(germanIndex);
			check(findDialog->windowTitle() == QStringLiteral("Suchen und ersetzen"), "DE title attribute wins on the open dialog");
			check(stage90->bar->findChild<QLabel *>(QStringLiteral("incrementalLabel"))->text() == QStringLiteral("Suchen:"), "bar label in German on the visible switch");
			check(NppUiLanguage::plainCaption(stage90->bar->findChild<QCheckBox *>(QStringLiteral("incrementalMatchCase"))->text()) == QStringLiteral("Groß-/Kleinschreibung"), "bar checkbox in German");
			check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalNext"))->toolTip() == QStringLiteral("Weitersuchen"), "bar next tooltip exact in German — no mnemonic literal");
			check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalPrevious"))->toolTip() == QStringLiteral("Finde vorherige"), "bar previous tooltip exact in German — no mnemonic literal");
			check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalNext"))->accessibleName() == QStringLiteral("Weitersuchen"), "bar next accessible name exact in German — no mnemonic literal");
			check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalPrevious"))->accessibleName() == QStringLiteral("Finde vorherige"), "bar previous accessible name exact in German — no mnemonic literal");
			// Stage 91: the still open UDL panel back in German at the second
			// visible switch — same captions as at startup, same user draft.
			check(stage90->udlDock->windowTitle() == QStringLiteral("Benutzerdefinierte Sprache"), "UDL dock title back in German on the visible switch");
			check(stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"))->tabText(2) == QStringLiteral("Kommentare && Zahlen"), "comment tab back in German");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlCreate"))->text() == QStringLiteral("Neue erstellen …"), "create button back in German");
			check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlDock"))->text() == QStringLiteral("Abdocken"), "docked caption back in German");
			bool firstGroupDe = false;
			for (auto *group : stage90->udl->findChildren<QGroupBox *>())
				firstGroupDe |= group->title() == QStringLiteral("1. Gruppe");
			check(firstGroupDe, "keyword group titles back in German");
			check(stage90->udl->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"))->horizontalHeaderItem(0)->text() == QStringLiteral("Vordergrundfarbe:"),
				"style table header back in German");
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"))->accessibleName() == QStringLiteral("Kommentaranfang:"),
				"row caption accessible name back in German");
			panelsCheck(window, *panelExpect("german"), "back in German on the visible switch");
			check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QStringLiteral("draftword"), "keyword draft survives the second visible switch");
			check(stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"))->currentIndex() == 0, "scratch selection survives the second visible switch");
			check(stage90->findChars->windowTitle() == QStringLiteral("Suche nach Zeichencodes"), "FindCharsInRange back in German on the visible switch");
			check(stage90->column->windowTitle() == QStringLiteral("Block-Editor"), "Column Editor back in German on the visible switch");
			check(stage90->column->findChild<QLineEdit *>(QStringLiteral("columnInitial"))->text() == QStringLiteral("15"), "column input survives the intermediate switches");
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created after the german switch");
			// The rebuild replaces the selector itself; the stale one is still
			// pending its deferred deletion, so let it die before re-fetching.
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created by the rebuild");

			// Stage 119a: the same unsaved work through an RTL swing — german
			// to arabic and back. The dirty document, its undo history and the
			// per-document direction must survive both flips of the interface
			// direction, and the application direction must flip and return.
			const int arabicIndex = list->findData(QStringLiteral("arabic"));
			check(arabicIndex >= 0, "arabic selectable for the RTL swing");
			list->setCurrentIndex(arabicIndex);
			check(qApp->isRightToLeft(), "interface direction flips to RTL at the arabic swing");
			check(window.menuBar()->actions().first()->text() == QString::fromUtf8("&ملف"), "menu bar in arabic at the RTL swing");
			check(editor->send(SCI_GETMODIFY), "document still dirty through the RTL swing");
			check(editor->send(SCI_CANUNDO), "undo history survives the RTL swing");
			const QString swingContent = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
			check(swingContent == editedContent, "document bytes unchanged through the RTL swing");
			check(NppTextDirection::isRTL(*editor), "per-document RTL direction survives the interface RTL swing");
			// A real undo round trip in RTL chrome: undoing the work edit must
			// really revert it, redoing must restore the exact bytes — the
			// history is user work, not just a CANUNDO flag.
			editor->send(SCI_UNDO);
			const QString undone = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
			check(undone == pristineContent, "undo really reverts the work edit to the exact pre-edit bytes in RTL chrome");
			editor->send(SCI_REDO);
			const QString redone = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
			check(redone == editedContent, "redo restores the exact work edit in RTL chrome");
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created after the arabic swing");
			const int germanBack = list->findData(QStringLiteral("german"));
			check(germanBack >= 0, "german selectable for the return from RTL");
			list->setCurrentIndex(germanBack);
			check(!qApp->isRightToLeft(), "interface direction returns to LTR after the RTL swing");
			check(window.menuBar()->actions().first()->text() == QStringLiteral("&Datei"), "menu bar back in german after the RTL swing");
			check(editor->send(SCI_GETMODIFY) && editor->send(SCI_CANUNDO), "dirty document with undo survives the return to LTR");
			const QString backContent = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
			check(backContent == editedContent, "document bytes unchanged through the return to LTR");
			check(NppTextDirection::isRTL(*editor), "per-document RTL direction survives the return to LTR");
			qApp->processEvents();
			list = preferences->findChild<QComboBox *>("uiLanguage");
			check(list, "selector re-created after the return to german");
		}
		if (integrity)
		{
			// The hidden case for the final switch: both dialogs closed, the
			// retranslation must still reach them in place.
			stage90->findChars->findChild<QPushButton *>(QStringLiteral("findCharsClose"))->click();
			check(!stage90->findChars->isVisible(), "FindCharsInRange hidden for the final switch");
			stage90->column->findChild<QPushButton *>(QStringLiteral("columnCancel"))->click();
			check(!stage90->column->isVisible(), "Column Editor hidden for the final switch");
			// Stage 91 hidden case: the dock shell itself is hidden — no close
			// button of the panel involved, so nothing is committed or written.
			stage90->udlDock->hide();
			check(!stage90->udlDock->isVisible(), "UDL panel hidden for the final switch");
			// Stage 93 hidden case: the workspace panel and the character table
			// — visible through the intermediate switches — are hidden for the
			// final one, joining the never-shown project panels two and three.
			window.findChild<QDockWidget *>(QStringLiteral("folderWorkspace"))->hide();
			window.findChild<QDockWidget *>(QStringLiteral("characterPanel"))->hide();
			check(!window.findChild<QDockWidget *>(QStringLiteral("folderWorkspace"))->isVisible()
				&& !window.findChild<QDockWidget *>(QStringLiteral("characterPanel"))->isVisible(), "two more panels hidden for the final switch");
			// The incremental search legitimately moved the selection; the work
			// selection of the integrity scenario is restored before the switch.
			editor->send(SCI_SETSEL, 0, 3);
		}
		preferences->setFocus();
		auto *focusBefore = QApplication::focusWidget();
		list->setCurrentIndex(index);
		check(QApplication::focusWidget() == focusBefore, "the live switch itself does not move the focus");

		// The IDC_COMBO_LOCALIZATION moment of the original, verified while the
		// dialog is still open: the menu bar already speaks the new language,
		// the Preferences title and its rebuilt category list follow, the page
		// row survives the in-place rebuild.
		if (window.menuBar()->actions().first()->text() != QString::fromUtf8(targetMenu->file))
			qFatal("Interface language: main menu retranslated live while Preferences is open — caption '%s' expected '%s' catalog '%s' combo '%s' idx %d",
				qPrintable(window.menuBar()->actions().first()->text()), targetMenu->file,
				qPrintable(NppUiLanguage::catalog().id), qPrintable(list->currentData().toString()), list->currentIndex());
		check(preferences->windowTitle() == QString::fromUtf8(targetPreference->title), "Preferences title retranslated live");
		auto *categories = preferences->findChild<QListWidget *>();
		check(categories && categories->item(0)->text() == QString::fromUtf8(targetPreference->global), "rebuilt category list in the new language");
		check(categories->currentRow() == 0, "the current page survives the rebuild");
		check(preferences->findChild<QComboBox *>("uiLanguage"), "the rebuilt General page still has the selector");
		preferences->accept();

		QTimer::singleShot(150, [&window, target, targetMenu, integrity, editor, editedContent, shortcutsBefore, labels, findDialog, navigation, findWhat, targetInput, countStatusBefore, stage90, anyEditor, docBefore] {
			// Menus keep every command and binding: same action count, same ids,
			// same shortcuts — and triggering one command fires exactly one slot.
			if (integrity)
			{
				// Per-id verification against the pre-switch snapshot: a command
				// that disappeared from the action tree or lost/changed its
				// binding fails individually and by name — never silently.
				QStringList broken;
				for (auto it = shortcutsBefore.constBegin(); it != shortcutsBefore.constEnd(); ++it)
				{
					QString after;
					bool present = false;
					for (auto *action : window.findChildren<QAction *>())
						if (action->data().toInt() == it.key())
						{
							present = true;
							after = action->shortcut().toString();
							break;
						}
					if (!present)
						broken.append(QStringLiteral("id %1 vanished").arg(it.key()));
					else if (after != it.value())
						broken.append(QStringLiteral("id %1 changed %2->%3").arg(it.key()).arg(it.value(), after));
				}
				int extra = 0;
				for (auto *action : window.findChildren<QAction *>())
					if (action->data().toInt() > 0 && !shortcutsBefore.contains(action->data().toInt()))
						++extra;
				if (extra)
					broken.append(QStringLiteral("%1 commands appeared").arg(extra));
				if (!broken.isEmpty())
					qFatal("Interface language: bindings broken by the switches: %s", qPrintable(broken.join(u';')));
				// The focus sits in the clone view after the split: count both
				// tab widgets — the new tab may land in either.
				auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
				auto *subTabs = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
				check(tabs && subTabs, "tab widgets for the slot check");
				const auto totalTabs = [&] { return tabs->count() + subTabs->count(); };
				const int before = totalTabs();
				command(window, IDM_FILE_NEW);
				check(totalTabs() == before + 1, "one trigger creates exactly one tab — no multiplied slots");
				command(window, IDM_FILE_CLOSE);
				check(totalTabs() == before, "the scratch tab closes again");

				// The work in progress is untouched: content, dirtiness, undo
				// depth, selection and both views of the clone.
				check(editor && editor->send(SCI_GETMODIFY), "document still dirty after the switch");
				check(editor->send(SCI_CANUNDO), "undo history survives the switch");
				const QString now = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
				check(now == editedContent, "document bytes unchanged by the switch");
				check(NppTextDirection::isRTL(*editor), "per-document RTL direction survives the interface switches");
				check(editor->send(SCI_GETSELECTIONSTART) == 0 && editor->send(SCI_GETSELECTIONEND) == 3, "selection survives the switch");
				check(window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs")), "the second view survives the switch");

				// The live retranslation of the running window reaches the
				// toolbar copies, the TranslateID folders of the editor context
				// menu and the Qt standard buttons of newly created dialogs.
				if (target == "russian")
				{
					QString saveTip;
					for (auto *action : window.findChildren<QAction *>())
						if (action->data().toInt() == IDM_FILE_SAVE)
							saveTip = action->toolTip();
					check(saveTip == QStringLiteral("Сохранить"), "Save tool tip retranslated live");
					auto *toolBar = window.findChild<QToolBar *>(QStringLiteral("editorToolBar"));
					check(toolBar, "editor toolbar present");
					bool namedButton = false;
					for (auto *button : toolBar->findChildren<QToolButton *>())
						if (button->accessibleName() == QStringLiteral("Сохранить"))
							namedButton = true;
					check(namedButton, "toolbar button accessible name retranslated live");
					check(!toolBar->windowTitle().isEmpty() && toolBar->windowTitle() != QStringLiteral("Toolbar"), "toolbar caption follows the catalog");

					if (editor)
					{
						QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
						QApplication::sendEvent(editor, &popup);
						qApp->processEvents();
						auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
						check(menu && menu->objectName() == QLatin1String("editorContextMenu"), "editor context menu reopens after the switch");
						QString folderTitle;
						for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
							if (folderTitle.isEmpty() && !sub->title().isEmpty())
								folderTitle = sub->title();
						check(folderTitle == QStringLiteral("Пометить все Совпадения"), "TranslateID folder retranslated live");
						menu->hide();
						qApp->processEvents();
					}

					QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel, &window);
					auto *cancelButton = box.button(QMessageBox::Cancel);
					check(cancelButton && NppUiLanguage::plainCaption(cancelButton->text()) == QStringLiteral("Отмена"),
						"Qt standard Cancel button of a new dialog in Russian");

					// changeFindReplaceDlgLang/changeDlgLang of the original: the two
					// open modeless dialogs retranslated in place — captions, input,
					// caret positions, flags, visibility and the current tab intact.
					check(navigation->isVisible() && navigation->windowTitle() == QStringLiteral("Перейти к..."), "open Go To retranslated live");
					QRadioButton *lineRadioRu = nullptr, *offsetRadioRu = nullptr;
					for (auto *radio : navigation->findChildren<QRadioButton *>())
					{
						if (radio->text() == QStringLiteral("Строка"))
							lineRadioRu = radio;
						if (radio->text() == QStringLiteral("Символ"))
							offsetRadioRu = radio;
					}
					check(lineRadioRu && offsetRadioRu, "Go To mode radios retranslated live");
					check(offsetRadioRu->isChecked(), "offset mode survives the switch");
					QPushButton *goButton = nullptr;
					for (auto *button : navigation->findChildren<QPushButton *>())
						if (NppUiLanguage::plainCaption(button->text()) == QStringLiteral("Вперед!"))
							goButton = button;
					check(goButton, "Go button retranslated live");
					check(targetInput->text() == QStringLiteral("12") && targetInput->cursorPosition() == 2, "Go To input and caret survive the switch");
					check(findDialog->isVisible(), "Find visibility survives the switch");
					auto *findTabs = findDialog->findChild<QTabBar *>();
					check(findTabs->tabText(0) == QStringLiteral("Найти") && findTabs->tabText(1) == QStringLiteral("Замена")
						&& findTabs->tabText(2) == QStringLiteral("Найти в файлах") && findTabs->tabText(3) == QStringLiteral("Найти в Проектах")
						&& findTabs->tabText(4) == QStringLiteral("Пометки"), "all five tabs retranslated live");
					check(findTabs->currentIndex() == 1 && findDialog->windowTitle() == QStringLiteral("Замена"), "current tab and window title survive the switch");
					check(findWhat->currentText() == QStringLiteral("needle") && findWhat->lineEdit()->cursorPosition() == 3, "find input and caret survive the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"))->currentText() == QStringLiteral("Ersatz"), "replace input survives the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("findFilters"))->currentText() == QStringLiteral("*.cpp *.h"), "filters input survives the switch");
					check(findDialog->findChild<QComboBox *>(QStringLiteral("findDirectory"))->currentText() == QStringLiteral("/tmp/stage88"), "directory input survives the switch");
					check(findDialog->findChild<QCheckBox *>(QStringLiteral("matchCase"))->isChecked(), "match case flag survives the switch");
					auto *nextButton = findDialog->findChild<QPushButton *>(QStringLiteral("findNext"));
					check(nextButton && NppUiLanguage::plainCaption(nextButton->text()) == QStringLiteral("Найти Далее"), "Find Next retranslated live");
					auto *countButton = findDialog->findChild<QPushButton *>(QStringLiteral("countAll"));
					check(countButton && NppUiLanguage::plainCaption(countButton->text()) == QStringLiteral("Подсчитать"), "Count retranslated live");

					// The status of the count executed before the switch is a
					// result, not a caption: it survives verbatim in the startup
					// language instead of being re-written or cleared.
					check(findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text() == countStatusBefore,
						"executed count status survives the switch verbatim");
					// The accessible name of Find Next is the stable meaningful
					// id-1 caption in both direction modes — never the bare arrow
					// of the split-mode caption (Russian 1723 is literally "▼").
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name without the arrow");
					auto *twoDirections = findDialog->findChild<QCheckBox *>(QStringLiteral("twoFindButtons"));
					check(twoDirections, "two-buttons toggle present");
					twoDirections->setChecked(true);
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name stable in the split mode");
					twoDirections->setChecked(false);
					check(nextButton->accessibleName() == QStringLiteral("Найти Далее"), "Find Next accessible name stable back in the single mode");

					// Repeated work after the switch: a counted search reports in the
					// new language, Go To navigates and clears its input on accept.
					lineRadioRu->click();
					check(lineRadioRu->isChecked(), "line mode selectable after the switch");
					findTabs->setCurrentIndex(0);
					findWhat->setEditText(QStringLiteral("fn"));
					countButton->click();
					check(findDialog->findChild<QLabel *>(QStringLiteral("findStatus"))->text().startsWith(QStringLiteral("Подсчёт: 2")),
						"counted search reports in Russian after the switch");
					targetInput->setText(QStringLiteral("2"));
					goButton->click();
					check(!navigation->isVisible() && targetInput->text().isEmpty(), "Go To accepts and clears input after the switch");
					check(editor->send(SCI_LINEFROMPOSITION, editor->send(SCI_GETCURRENTPOS)) == 1, "Go To navigates to the line after the switch");
					const QString afterGoto = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
					check(afterGoto == editedContent, "document bytes unchanged by the post-switch navigation");

					// — Stage 90 verification in Russian —
					// The bar retranslated in place while visible: captions,
					// tooltips from the real Commands ids, input and options
					// preserved — and neither the status nor the highlight
					// re-run or rewritten.
					auto *bar = stage90->bar;
					check(bar && bar->isVisible(), "incremental bar visibility survives the switch");
					check(bar->findChild<QLabel *>(QStringLiteral("incrementalLabel"))->text() == QStringLiteral("Найти"), "bar label retranslated live");
					check(bar->findChild<QCheckBox *>(QStringLiteral("incrementalMatchCase"))->text() == QStringLiteral("Учитывать регистр"), "bar match case retranslated live");
					check(bar->findChild<QCheckBox *>(QStringLiteral("incrementalHighlightAll"))->text() == QStringLiteral("Подсветка всех"), "bar highlight-all retranslated live");
					check(bar->findChild<QCheckBox *>(QStringLiteral("incrementalCount"))->text() == QStringLiteral("Подсчёт"), "bar count retranslated live");
					auto *incNext = bar->findChild<QToolButton *>(QStringLiteral("incrementalNext"));
					auto *incPrevious = bar->findChild<QToolButton *>(QStringLiteral("incrementalPrevious"));
					check(incNext->toolTip() == QStringLiteral("Искать далее"), "next tooltip from the real 43002 — never the English fallback");
					check(incPrevious->toolTip() == QStringLiteral("Искать ранее"), "previous tooltip from the real 43010 — never the English fallback");
					check(incNext->accessibleName() == QStringLiteral("Искать далее"), "next accessible name retranslated live");
					check(incPrevious->accessibleName() == QStringLiteral("Искать ранее"), "previous accessible name retranslated live");
					check(bar->findChild<QLineEdit *>(QStringLiteral("incrementalField"))->text() == QStringLiteral("fn"), "bar query survives the switch");
					check(bar->findChild<QLineEdit *>(QStringLiteral("incrementalField"))->accessibleName() == QStringLiteral("Найти"), "field accessible name retranslated live");
					check(bar->findChild<QCheckBox *>(QStringLiteral("incrementalHighlightAll"))->isChecked()
						&& bar->findChild<QCheckBox *>(QStringLiteral("incrementalCount"))->isChecked()
						&& !bar->findChild<QCheckBox *>(QStringLiteral("incrementalMatchCase"))->isChecked(), "bar options survive the switch");
					check(bar->findChild<QLabel *>(QStringLiteral("incrementalStatus"))->text() == stage90->statusEn,
						"search status survives verbatim — no re-run in the new language");
					check(highlightBits(editor) == stage90->bitsEn, "highlight coverage survives untouched");
					// A real command after the switch: next advances the search.
					incNext->click();
					char selBuf[8] = {};
					editor->send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(selBuf));
					check(QByteArray(selBuf) == QByteArray("fn"), "incremental next finds after the switch");

					// FindCharsInRange retranslated while hidden: reopened in
					// Russian with every input preserved, Find still works.
					check(!stage90->findChars->isVisible() && stage90->findChars->windowTitle() == QStringLiteral("Найти символы в диапазоне...."),
						"hidden FindCharsInRange retranslated in place");
					command(window, IDM_SEARCH_FINDCHARINRANGE);
					check(stage90->findChars->isVisible(), "FindCharsInRange reopens after the hidden switch");
					check(NppUiLanguage::plainCaption(stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsNonAscii"))->text()) == QStringLiteral("Не-ASCII символы (128-255)"),
						"FindCharsInRange radio retranslated live");
					check(NppUiLanguage::plainCaption(stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsUp"))->text()) == QStringLiteral("Вверх"), "direction radio retranslated live");
					check(stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsCustom"))->isChecked(), "custom range choice survives the switch");
					check(stage90->findChars->findChild<QLineEdit *>(QStringLiteral("findCharsStart"))->text() == QStringLiteral("65")
						&& stage90->findChars->findChild<QLineEdit *>(QStringLiteral("findCharsEnd"))->text() == QStringLiteral("90"), "range fields survive the switch");
					check(stage90->findChars->findChild<QRadioButton *>(QStringLiteral("findCharsUp"))->isChecked()
						&& stage90->findChars->findChild<QCheckBox *>(QStringLiteral("findCharsWrap"))->isChecked(), "direction and wrap survive the switch");
					stage90->findChars->findChild<QPushButton *>(QStringLiteral("findCharsFind"))->click();
					const auto selStart = editor->send(SCI_GETSELECTIONSTART), selEnd = editor->send(SCI_GETSELECTIONEND);
					check(selEnd - selStart == 1, "Find in range selects one byte after the switch");
					const int hit = static_cast<unsigned char>(editor->send(SCI_GETCHARAT, selStart));
					check(hit >= 65 && hit <= 90, "Find in range lands inside the custom range after the switch");

					// The Column Editor retranslated while hidden: captions and
					// combo entries in Russian, mode and numbers preserved — and
					// the base switch still re-renders after the switch.
					check(!stage90->column->isVisible() && stage90->column->windowTitle() == QStringLiteral("Генератор Столбца"),
						"hidden Column Editor retranslated in place");
					command(window, IDM_EDIT_COLUMNMODE);
					check(stage90->column->isVisible(), "Column Editor reopens after the hidden switch");
					check(NppUiLanguage::plainCaption(stage90->column->findChild<QRadioButton *>(QStringLiteral("columnNumberMode"))->text()) == QStringLiteral("Числа для вставки"),
						"column mode radio retranslated live");
					check(NppUiLanguage::plainCaption(stage90->column->findChild<QRadioButton *>(QStringLiteral("columnDecimal"))->text()) == QStringLiteral("Десятич."), "base radio retranslated live");
					check(stage90->column->findChild<QRadioButton *>(QStringLiteral("columnNumberMode"))->isChecked(), "numeric mode survives the switch");
					auto *columnInitial = stage90->column->findChild<QLineEdit *>(QStringLiteral("columnInitial"));
					auto *columnIncrement = stage90->column->findChild<QLineEdit *>(QStringLiteral("columnIncrement"));
					check(columnInitial->text() == QStringLiteral("15") && columnIncrement->text() == QStringLiteral("2"), "number fields survive the switch");
					auto *leading = stage90->column->findChild<QComboBox *>(QStringLiteral("columnLeading"));
					check(leading->itemText(0) == QStringLiteral("Нет") && leading->itemText(1) == QStringLiteral("Нулями") && leading->itemText(2) == QStringLiteral("Пробелами"),
						"leading combo entries retranslated live");
					check(leading->currentIndex() == 0, "leading combo index survives the switch");
					stage90->column->findChild<QRadioButton *>(QStringLiteral("columnHex"))->click();
					check(columnInitial->text() == QStringLiteral("f"), "hex base re-renders the numbers after the switch");
					stage90->column->findChild<QComboBox *>(QStringLiteral("columnHexCase"))->setCurrentIndex(1);
					check(columnInitial->text() == QStringLiteral("F"), "uppercase hex after the switch");
					const QString afterDialogs = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
					check(afterDialogs == editedContent, "document bytes unchanged by all post-switch dialog commands");

					// Stage 91: the UDL panel retranslated while hidden — every
					// caption family in Russian, user work and docking state
					// exactly as they were left in German.
					check(!stage90->udlDock->isVisible(), "UDL panel still hidden after the switch");
					check(stage90->udlDock->windowTitle() == QStringLiteral("Пользовательский Синтаксис"), "hidden UDL dock title retranslated in place");
					auto *udlTabsRu = stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"));
					check(udlTabsRu->tabText(0) == QStringLiteral("Стандартный") && udlTabsRu->tabText(1) == QStringLiteral("Ключевые слова")
						&& udlTabsRu->tabText(2) == QStringLiteral("Комментарии и Числа") && udlTabsRu->tabText(3) == QStringLiteral("Операторы и разделители")
						&& udlTabsRu->tabText(4) == QStringLiteral("Настройки Стиля"), "hidden UDL tabs retranslated in place");
					check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlCreate"))->text() == QStringLiteral("Создать..."), "hidden create button retranslated");
					check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->text() == QStringLiteral("Любой регистр"), "hidden case checkbox retranslated");
					check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlFoldCompact"))->text() == QStringLiteral("Компакт. свёрт. (пустые линии тоже)"), "hidden fold checkbox retranslated");
					check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlDock"))->text() == QStringLiteral("Открепить"), "hidden docked caption retranslated");
					check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStyler"))->text() == QStringLiteral("Настроить"), "hidden styler button retranslated");
					check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlStylerKeyword1"))->text() == QStringLiteral("Стиль"), "hidden group styler button retranslated");
					bool firstGroupRu = false, operatorsRu = false;
					for (auto *group : stage90->udl->findChildren<QGroupBox *>())
					{
						firstGroupRu |= group->title() == QStringLiteral("1-я группа");
						operatorsRu |= group->title() == QStringLiteral("Активные операторы");
					}
					check(firstGroupRu && operatorsRu, "hidden group titles retranslated");
					check(stage90->udl->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"))->horizontalHeaderItem(0)->text() == QStringLiteral("Цвет текста"),
						"hidden style table header retranslated");
					check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlCommentLineOpen"))->accessibleName() == QStringLiteral("Открытие"),
						"hidden row caption accessible name retranslated");
					check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QStringLiteral("draftword"), "keyword draft survives the hidden switch");
					check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->isChecked(), "case flag survives the hidden switch");
					check(udlTabsRu->currentIndex() == 1, "current UDL tab survives the hidden switch");
					check(stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"))->currentIndex() == 0, "scratch selection survives the hidden switch");
					check(!stage90->udlDock->isFloating(), "docking state survives the hidden switch");
					// Continued work after the switch: the panel reopens in
					// Russian with every bit of the draft, accepts more input —
					// still without any write to the definition file.
					command(window, IDM_LANG_USER_DLG);
					check(stage90->udlDock->isVisible(), "UDL panel reopens after the hidden switch");
					auto *keywordsRu = stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"));
					check(keywordsRu->toPlainText() == QStringLiteral("draftword"), "draft intact when the panel reopens");
					keywordsRu->setPlainText(QStringLiteral("draftwordx"));
					const QString afterUdl = QString::fromUtf8(reinterpret_cast<const char *>(editor->send(SCI_GETCHARACTERPOINTER)), int(editor->send(SCI_GETLENGTH)));
					check(afterUdl == editedContent, "document bytes unchanged by the UDL work after the switch");
				}
				// Stage 93 in the final language: every panel caption — visible or
				// hidden through the switch — and the data rules. The workspace
				// file bytes are still exactly the seeded ones: no switch ever
				// wrote or reloaded them, the rename is unsaved dirty work.
				panelsCheck(window, *panelExpect("russian"), "in the final RU language");
				check(fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("Projekt-93")
					&& !fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("Draft-93"), "workspace file untouched by every switch");
				auto *firstRu = static_cast<ProjectPanel *>(window.findChild<QDockWidget *>(QStringLiteral("projectPanel1")));
				check(firstRu->isDirty() && firstRu->workspaceFilePath().endsWith(QStringLiteral("panel-ws.nppwsp")), "dirty work and path survive the switches");
				// Saving writes the file and reports in the new language.
				// Stage 93c checkpoint, part one: this save is the chain's single
				// legitimate document-list mutation point — the modified state of
				// the row changes, the debounced refresh rebuilds the list with
				// rebuild(false), and restoring the current row through
				// setCurrentItem(NoUpdate) fires currentChanged — QTreeView::
				// scrollTo — expand in Qt (the exact stack traced on the real
				// chain; NOT selectActive — the direct call site is
				// document-list.h:461 with flags 0). The tree's current row is
				// neither the active document nor the selection — capture it
				// and its group before the save.
				auto *dlSave = window.findChild<QTreeWidget *>(QStringLiteral("documentListView"));
				check(dlSave, "document list exists at the save checkpoint");
				const QList<bool> shapeBeforeSave = dlExpansionShape(dlSave);
				auto *currentBeforeSave = dlSave->currentItem();
				check(currentBeforeSave && currentBeforeSave->type() == QTreeWidgetItem::UserType
					&& currentBeforeSave->parent(), "a grouped document row is the current item before the save");
				auto *currentPageBeforeSave = currentBeforeSave->data(0, Qt::UserRole).value<QWidget *>();
				check(currentPageBeforeSave, "the current row carries its page");
				int currentGroupIndex = -1;
				{
					const auto groupsBefore = dlGroups(dlSave);
					for (int group = 0; group < groupsBefore.size(); ++group)
						if (groupsBefore[group] == currentBeforeSave->parent())
							currentGroupIndex = group;
				}
				check(currentGroupIndex >= 0, "the current row's group is known before the save");
				// The rebuild detection does not compare item addresses — a
				// freed group address may be reused. A persistent index of the
				// current row survives nothing: the reset of clear() invalidates
				// it, exactly the observed start of the rebuild.
				const QPersistentModelIndex currentIndexBeforeSave(dlSave->indexFromItem(currentBeforeSave, 0));
				bool saveRebuild = false;
				QMetaObject::Connection resetWatch = QObject::connect(dlSave->model(), &QAbstractItemModel::modelReset, dlSave, [&saveRebuild] { saveRebuild = true; });
				command(window, IDM_FILE_SAVE);
				check(!editor->send(SCI_GETMODIFY), "save after the switch succeeds");
				// Stage 93c checkpoint, part two: wait for the one legitimate
				// rebuild, then pin down exactly what it changes — the current
				// row is restored to the same page and ITS group ends expanded
				// (the scrollTo on currentChanged), every other group keeps its
				// exact expansion, rows and selection are bit-identical. The
				// re-capture below makes every following language switch fully
				// verified again — no switch escapes.
				for (int wait = 0; wait < 200 && !saveRebuild; ++wait)
				{
					QApplication::processEvents();
					if (!saveRebuild)
						QThread::msleep(10);
				}
				QObject::disconnect(resetWatch);
				check(saveRebuild, "the save triggers exactly the one legitimate rebuild of the chain");
				check(!currentIndexBeforeSave.isValid(), "the persistent index is invalidated by the rebuild reset");
				const QList<bool> shapeAfterSave = dlExpansionShape(dlSave);
				check(shapeAfterSave.size() == shapeBeforeSave.size(), "the same groups exist after the save rebuild");
				auto *currentAfterSave = dlSave->currentItem();
				check(currentAfterSave && currentAfterSave->type() == QTreeWidgetItem::UserType
					&& currentAfterSave->data(0, Qt::UserRole).value<QWidget *>() == currentPageBeforeSave,
					"the current row is restored to the same page across the rebuild");
				check(currentAfterSave->parent() && currentAfterSave->parent()->isExpanded(),
					"the group of the restored current row ends expanded — the scrollTo mechanism");
				const auto groupsAfter = dlGroups(dlSave);
				int currentGroupAfter = -1;
				for (int group = 0; group < groupsAfter.size(); ++group)
					if (groupsAfter[group] == currentAfterSave->parent())
						currentGroupAfter = group;
				check(currentGroupAfter == currentGroupIndex, "the current row's group keeps its position");
				check(!shapeBeforeSave[currentGroupIndex], "the current row's group was collapsed before the save — the transition is real");
				for (int group = 0; group < shapeAfterSave.size(); ++group)
				{
					if (group == currentGroupIndex)
						check(shapeAfterSave[group], "exactly the current row's group expands across the save");
					else
						check(shapeAfterSave[group] == shapeBeforeSave[group], "every other group keeps its exact expansion across the save");
				}
				check(dlSnapshot(dlSave) == doclistState.rows, "the rows are byte-identical across the save rebuild");
				auto *rowAfterSave = dlSelectedRow(dlSave);
				check(rowAfterSave && rowAfterSave->data(0, Qt::UserRole).value<QWidget *>() == doclistState.selectedPage, "the same document stays selected across the save");
				doclistCapture(window, dlSave);
				const QString message = window.statusBar()->currentMessage();
				if (target == "russian")
				{
					check(message.contains(QStringLiteral("Файл сохранён")), "save confirmation in Russian on the status bar");
					std::printf("PASS %s menus, Replace tabs, counted search and live language switch\n", labels.language);

					// The reverse direction RU→EN through the same Preferences
					// path: every retranslated surface switches back. The timer
					// is armed before the trigger because exec() of the modal
					// dialog does not return until it closes.
					findDialog->reject();
					check(!findDialog->isVisible() && !navigation->isVisible(), "both dialogs hidden for the hidden-dialog switch");
					QTimer::singleShot(100, [&window, editor, navigation, findDialog, findWhat, stage90] {
						auto *back = qobject_cast<QDialog *>(QApplication::activeModalWidget());
						check(back, "Preferences reopens in the new language");
						back->findChild<QListWidget *>()->setCurrentRow(0);
						auto *combo = back->findChild<QComboBox *>("uiLanguage");
						check(combo, "language selector after reopening");
						const int englishIndex = combo->findData(QStringLiteral("english"));
						check(englishIndex >= 0, "english selectable for the reverse switch");
						combo->setCurrentIndex(englishIndex);
						check(window.menuBar()->actions().first()->text() == QLatin1String("&File"), "reverse switch retranslates the menu bar");
						back->accept();
						QTimer::singleShot(150, [&window, editor, navigation, findDialog, findWhat, stage90] {
							QString saveTip;
							for (auto *action : window.findChildren<QAction *>())
								if (action->data().toInt() == IDM_FILE_SAVE)
									saveTip = action->toolTip();
							check(saveTip == QLatin1String("Save"), "Save tool tip retranslated back to English");
							auto *toolBar = window.findChild<QToolBar *>(QStringLiteral("editorToolBar"));
							bool namedButton = false;
							for (auto *button : toolBar->findChildren<QToolButton *>())
								if (button->accessibleName() == QLatin1String("Save"))
									namedButton = true;
							check(namedButton, "toolbar button accessible name retranslated back");
							if (editor)
							{
								QContextMenuEvent popup(QContextMenuEvent::Keyboard, QPoint(10, 10), editor->mapToGlobal(QPoint(10, 10)));
								QApplication::sendEvent(editor, &popup);
								qApp->processEvents();
								auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
								check(menu, "editor context menu reopens after the reverse switch");
								QString folderTitle;
								for (auto *sub : menu->findChildren<QMenu *>(QStringLiteral("editorContextSubMenu")))
									if (folderTitle.isEmpty() && !sub->title().isEmpty())
										folderTitle = sub->title();
								check(folderTitle == QLatin1String("Style all occurrences of token"), "TranslateID folder retranslated back to English");
								menu->hide();
								qApp->processEvents();
							}
							// The hidden dialogs retranslated in place: captions
							// follow English while the widgets were never shown,
							// the field input is exactly what the user left.
							check(!navigation->isVisible() && navigation->windowTitle() == QLatin1String("Go to..."), "hidden Go To retranslated in place");
							bool lineRadio = false, offsetRadio = false;
							for (auto *radio : navigation->findChildren<QRadioButton *>())
							{
								lineRadio |= NppUiLanguage::plainCaption(radio->text()) == QLatin1String("Line");
								offsetRadio |= NppUiLanguage::plainCaption(radio->text()) == QLatin1String("Offset");
							}
							check(lineRadio && offsetRadio, "hidden Go To radios retranslated in place");
							check(!findDialog->isVisible() && findDialog->findChild<QTabBar *>()->tabText(0) == QLatin1String("Find"),
								"hidden Find retranslated in place");
							check(findDialog->windowTitle() == QLatin1String("Find"), "hidden EN caption follows the current tab");
							check(findWhat->currentText() == QStringLiteral("fn"), "hidden find input preserved");
							check(findDialog->findChild<QComboBox *>(QStringLiteral("replaceWith"))->currentText() == QStringLiteral("Ersatz"),
								"hidden replace input preserved");
							auto *nextEn = findDialog->findChild<QPushButton *>(QStringLiteral("findNext"));
							check(nextEn && NppUiLanguage::plainCaption(nextEn->text()) == QLatin1String("Find Next"), "Find Next back in English while hidden");
							// The reverse switch reaches the stage-90 surfaces as
							// well: bar, range dialog and column editor speak
							// English again, the tooltips resolve from Commands.
							check(stage90->bar->findChild<QLabel *>(QStringLiteral("incrementalLabel"))->text() == QLatin1String("Find:"), "bar label back in English");
							check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalNext"))->toolTip() == QLatin1String("Find Next"),
								"next tooltip exact in English — no mnemonic literal");
							check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalPrevious"))->toolTip() == QLatin1String("Find Previous"),
								"previous tooltip exact in English — no mnemonic literal");
							check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalNext"))->accessibleName() == QLatin1String("Find Next"),
								"next accessible name exact in English");
							check(stage90->bar->findChild<QToolButton *>(QStringLiteral("incrementalPrevious"))->accessibleName() == QLatin1String("Find Previous"),
								"previous accessible name exact in English");
							check(stage90->findChars->windowTitle() == QLatin1String("Find Characters in Range..."), "FindCharsInRange back in English");
							check(stage90->column->windowTitle() == QLatin1String("Column Editor"), "Column Editor back in English");
							check(stage90->column->findChild<QLineEdit *>(QStringLiteral("columnIncrement"))->text() == QLatin1String("2"), "column input survives the reverse switch");
							check(stage90->bar->findChild<QLineEdit *>(QStringLiteral("incrementalField"))->text() == QLatin1String("fn"), "bar query survives the reverse switch");
						// Stage 91 reverse: the panel — visible since the
						// post-switch reopen — speaks English again, the draft
						// typed in Russian is exactly preserved.
						check(stage90->udlDock->windowTitle() == QLatin1String("User-Defined"), "UDL dock title back in English");
						check(stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"))->tabText(0) == QLatin1String("Folder && Default"), "UDL tabs back in English");
						check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlCreate"))->text() == QLatin1String("Create new..."), "create button back in English");
						check(stage90->udl->findChild<QPushButton *>(QStringLiteral("udlDock"))->text() == QLatin1String("Undock"), "docked caption back in English");
						check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->text() == QLatin1String("Ignore case"), "case checkbox back in English");
						check(stage90->udl->findChild<QTableWidget *>(QStringLiteral("udlStyleTable"))->horizontalHeaderItem(0)->text() == QLatin1String("Foreground color"),
							"style table header back in English");
						check(stage90->udl->findChild<QPlainTextEdit *>(QStringLiteral("udlKeywords1"))->toPlainText() == QLatin1String("draftwordx"), "keyword draft survives the reverse switch");
						check(stage90->udl->findChild<QCheckBox *>(QStringLiteral("udlCaseIgnored"))->isChecked(), "case flag survives the reverse switch");
						check(stage90->udl->findChild<QTabWidget *>(QStringLiteral("udlTabs"))->currentIndex() == 1, "current UDL tab survives the reverse switch");
						check(stage90->udl->findChild<QComboBox *>(QStringLiteral("udlLanguageCombo"))->currentIndex() == 0, "scratch selection survives the reverse switch");
						panelsCheck(window, *panelExpect("english"), "back in English on the reverse switch");
							// Reopened after the hidden switch: visible, English, and
							// the find history still offers the earlier needle entry.
							command(window, IDM_SEARCH_GOTOLINE);
							check(navigation->isVisible() && navigation->windowTitle() == QLatin1String("Go to..."), "Go To reopens in English");
							bool fnInHistory = false, needleInHistory = false;
							for (int i = 0; i < findWhat->count(); ++i)
							{
								fnInHistory |= findWhat->itemText(i) == QStringLiteral("fn");
								needleInHistory |= findWhat->itemText(i) == QStringLiteral("needle");
							}
							check(fnInHistory, "find history of the counted search survives the switches");
							check(needleInHistory, "history recorded before the switches survives them");
							QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel, &window);
							auto *cancelButton = box.button(QMessageBox::Cancel);
							check(cancelButton && NppUiLanguage::plainCaption(cancelButton->text()) == QLatin1String("Cancel"),
								"Qt standard Cancel button back in English");
							// The probe chain of documents.sh expects this run to
							// PERSIST the target language for the next launch:
							// restore it through the same combo — a third live
							// switch in the same session.
							QTimer::singleShot(100, [&window, navigation, findDialog] {
								auto *restore = qobject_cast<QDialog *>(QApplication::activeModalWidget());
								check(restore, "Preferences reopens for the restore switch");
								restore->findChild<QListWidget *>()->setCurrentRow(0);
								auto *combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "language selector for the restore switch");
								// The hidden-dialog title rule in both directions:
								// EN->DE applies the non-empty catalog title, DE->EN
								// returns to the current tab caption.
								const int germanIndex = combo->findData(QStringLiteral("german"));
								check(germanIndex >= 0, "german selectable for the hidden title switch");
								combo->setCurrentIndex(germanIndex);
								check(findDialog->windowTitle() == QStringLiteral("Suchen und ersetzen"), "hidden EN->DE applies the title attribute");
								qApp->processEvents();
								combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "selector re-created after the hidden german switch");
								const int englishIndex = combo->findData(QStringLiteral("english"));
								check(englishIndex >= 0, "english selectable for the hidden reverse title switch");
								combo->setCurrentIndex(englishIndex);
								check(findDialog->windowTitle() == QLatin1String("Find"), "hidden DE->EN returns to the tab caption");
								qApp->processEvents();
								combo = restore->findChild<QComboBox *>("uiLanguage");
								check(combo, "selector re-created after the hidden english switch");
								const int russianIndex = combo->findData(QStringLiteral("russian"));
								check(russianIndex >= 0, "russian selectable for the restore switch");
								combo->setCurrentIndex(russianIndex);
								check(findDialog->windowTitle() == QStringLiteral("Найти"), "final hidden switch returns the Russian tab caption");
								check(window.menuBar()->actions().first()->text() == QStringLiteral("&Файл"),
									"third consecutive switch retranslates the menu bar");
								check(navigation->windowTitle() == QStringLiteral("Перейти к..."), "third switch retranslates Go To back to Russian");
								panelsCheck(window, *panelExpect("russian"), "restored to Russian at the end of the chain");
								restore->accept();
								// Continued work after every switch of the chain:
								// the dirty workspace saves exactly the typed edit —
								// the proof that retranslating never rebuilt the
								// tree, rewired the commands or lost the draft.
								auto *firstFinal = static_cast<ProjectPanel *>(window.findChild<QDockWidget *>(QStringLiteral("projectPanel1")));
								check(firstFinal->saveWorkspace(), "workspace save after all the switches succeeds");
								check(!firstFinal->isDirty(), "the save clears the dirty flag");
								check(fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("Draft-93"), "the typed edit lands in the file");
								check(fileBytes(QStringLiteral("panel-ws.nppwsp")).contains("datei.rs"), "the original nodes survive in the written file");
								std::printf("PASS reverse switch RU->EN: menus, toolbar, context folders, standard buttons\n");
								qApp->quit();
							});
							command(window, IDM_SETTING_PREFERENCE);
						});
					});
					command(window, IDM_SETTING_PREFERENCE);
					return;
				}
			}
			// The interface direction follows the switch target exactly — the
			// RTL group in both directions, LTR restored when the chain leaves it.
			check(qApp->isRightToLeft() == rtlLanguage(target), "interface layout direction follows the switch target");
			// The open document is user content, not chrome: byte-identical
			// across the switch, and the tab keeps the exact file name — the
			// mixed-direction display of the document identity in RTL chrome.
			if (anyEditor)
			{
				const QByteArray docNow(reinterpret_cast<const char *>(anyEditor->send(SCI_GETCHARACTERPOINTER)), int(anyEditor->send(SCI_GETLENGTH)));
				check(docNow == docBefore, "document bytes unchanged by the language switch");
				auto *tabsNow = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
				bool nameKept = false;
				for (int tab = 0; tabsNow && tab < tabsNow->count(); ++tab)
					nameKept |= tabsNow->tabText(tab).contains(QStringLiteral("livetest.txt"));
				check(nameKept, "document file name byte-exact in the tab after the switch");
			}

			// The port brand layer follows the switch live: the About link
			// caption of the ? menu in the target language.
			QString aboutAfter;
			for (auto *action : window.findChildren<QAction *>())
				if (action->data().toInt() == IDM_ABOUT)
					aboutAfter = action->text();
			if (aboutAfter != QString::fromUtf8(targetMenu->about))
				qFatal("Interface language: brand caption after the switch '%s' expected '%s'", qPrintable(aboutAfter), targetMenu->about);
			// The status bar panes speak the new language: the position pane of
			// the upstream statusbar-Ln-Col string.
			if (target == "russian")
			{
				QString paneText;
				for (auto *pane : window.statusBar()->findChildren<QLabel *>())
					paneText += pane->text() + u'|';
				check(paneText.contains(QStringLiteral("Стр:")) || paneText.contains(QStringLiteral("Кол:")), "status bar position pane in Russian");
			}
			std::printf("PASS %s menus, Replace tabs, counted search and live language switch\n", labels.language);
			qApp->quit();
		});
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void schedule()
{
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
				for (const auto &labels : cases)
					if (qEnvironmentVariable("PREVIEW_EXPECT_LANGUAGE") == labels.language)
					{
						verify(*window, labels);
						return;
					}
		qFatal("Missing editor or unknown language case");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
