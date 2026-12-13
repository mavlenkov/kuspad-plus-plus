// Live checks of Preferences > Editing 2: exact EN/RU captions, factory
// defaults, the EOL (CRLF) representation modes with the custom colour of
// the theme, non-printing character abbreviation/codepoint appearance with
// custom colour and the C0/C1/Unicode-EOL include switch, the C0 input
// prevention through real IME commit events, clones in both views, undo and
// restart persistence.
#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QComboBox>
#include <QInputMethodEvent>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Editing2: %s", what);
}

void command(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
		{
			entry->trigger();
			QApplication::processEvents();
			return;
		}
	qFatal("Editing2: missing menu command %d", id);
}

void settle(int ms)
{
	if (ms)
		QTest::qWait(ms);
	QCoreApplication::processEvents();
}

QTabWidget &tabs(QMainWindow &window, const char *name = "mainDocumentTabs")
{
	auto *widget = window.findChild<QTabWidget *>(name);
	check(widget, "document tabs exist");
	return *widget;
}

ScintillaEditBase &pageAt(QMainWindow &window, int index)
{
	auto &widget = tabs(window);
	check(index < widget.count(), "tab index exists");
	widget.setCurrentIndex(index);
	QApplication::processEvents();
	settle(0);
	return *static_cast<ScintillaEditBase *>(widget.widget(index));
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Правка 2") : QStringLiteral("Editing 2");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, qPrintable(QStringLiteral("Editing 2 category present once, title '%1'").arg(title)));
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
	settle(150);
}

long representationAppearance(ScintillaEditBase &editor, const char *bytes)
{
	return editor.send(SCI_GETREPRESENTATIONAPPEARANCE, reinterpret_cast<uptr_t>(bytes));
}

QByteArray representation(ScintillaEditBase &editor, const char *bytes)
{
	const auto key = reinterpret_cast<uptr_t>(bytes);
	const auto length = editor.send(SCI_GETREPRESENTATION, key);
	QByteArray value(length + 1, 0);
	editor.send(SCI_GETREPRESENTATION, key, reinterpret_cast<sptr_t>(value.data()));
	value.truncate(length);
	return value;
}

void commitText(ScintillaEditBase &editor, const QString &text)
{
	QInputMethodEvent event(QString(), {});
	event.setCommitString(text);
	QApplication::sendEvent(&editor, &event);
	QApplication::processEvents();
}

// npc colour rows of the active theme — stylers.model.xml ships
// fgColor="DADADA" (EOL) and fgColor="FFB56A" (non-printing); the widget
// colour format is BGR like every Scintilla colour.
unsigned xmlColour(const char *hex)
{
	// theme values are RRGGBB in the XML, Scintilla colours are BGR — the same
	// conversion as xmlColour of the theme store.
	const unsigned rgb = static_cast<unsigned>(std::strtoul(hex, nullptr, 16));
	return ((rgb >> 16) & 0xff) | (rgb & 0xff00) | ((rgb & 0xff) << 16);
}

}

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &multi = control<QCheckBox>(dialog, "multiEdit");
		auto &column = control<QCheckBox>(dialog, "columnToMultiEdit");
		auto &eolDefault = control<QRadioButton>(dialog, "eolDefault");
		auto &eolPlain = control<QRadioButton>(dialog, "eolPlain");
		auto &eolColour = control<QCheckBox>(dialog, "eolCustomColor");
		auto &eolLaunch = control<QPushButton>(dialog, "eolLaunchStyleConf");
		auto &npcAbbreviation = control<QRadioButton>(dialog, "npcAbbreviation");
		auto &npcCodepoint = control<QRadioButton>(dialog, "npcCodepoint");
		auto &npcNote = control<QPushButton>(dialog, "npcNote");
		auto &npcColour = control<QCheckBox>(dialog, "npcCustomColor");
		auto &npcLaunch = control<QPushButton>(dialog, "npcLaunchStyleConf");
		auto &npcInclude = control<QCheckBox>(dialog, "npcIncludeCcUniEol");
		auto &npcNoInput = control<QCheckBox>(dialog, "npcNoInputC0");
		if (russian)
		{
			check(multi.text() == QStringLiteral("Включить (Ctrl + Мышь клик / выделение)"), "RU multi caption");
			check(column.text() == QStringLiteral("Включить Выделение Столбцом при Мультиредактировании"), "RU column caption");
			check(eolDefault.text() == QStringLiteral("По Умолчанию"), "RU eol default caption");
			check(eolPlain.text() == QStringLiteral("Обычный текст"), "RU eol plain caption");
			check(eolColour.text() == QStringLiteral("Пользовательский Цвет"), "RU eol colour caption");
			check(npcAbbreviation.text() == QStringLiteral("Аббревиатура"), "RU npc abbreviation caption");
			check(npcCodepoint.text() == QStringLiteral("Кодовая Точка"), "RU npc codepoint caption");
			check(npcColour.text() == QStringLiteral("Пользовательский Цвет"), "RU npc colour caption");
			check(npcInclude.text() == QStringLiteral("Применить настройки внешнего вида к C0, C1 и Юникод EOL"), "RU include caption");
			check(npcNoInput.text() == QStringLiteral("Запретить ввод управляющего символа (кода C0) в документ"), "RU noinput caption");
		}
		else
		{
			check(multi.text() == QStringLiteral("Enable Multi-Editing (Ctrl+Mouse click/selection)"), "EN multi caption");
			check(column.text() == QStringLiteral("Enable Column Selection to Multi-Editing"), "EN column caption");
			check(eolDefault.text() == QStringLiteral("Default"), "EN eol default caption");
			check(eolPlain.text() == QStringLiteral("Plain Text"), "EN eol plain caption");
			check(eolColour.text() == QStringLiteral("Custom Color"), "EN eol colour caption");
			check(npcAbbreviation.text() == QStringLiteral("Abbreviation"), "EN npc abbreviation caption");
			check(npcCodepoint.text() == QStringLiteral("Codepoint"), "EN npc codepoint caption");
			check(npcColour.text() == QStringLiteral("Custom Color"), "EN npc colour caption");
			check(npcInclude.text() == QStringLiteral("Apply Appearance settings to C0, C1 && Unicode EOL"), "EN include caption");
			check(npcNoInput.text() == QStringLiteral("Prevent control character (C0 code) typing into document"), "EN noinput caption");
		}
		check(npcNote.text() == QStringLiteral("?") && eolLaunch.text() == QStringLiteral("...") && npcLaunch.text() == QStringLiteral("..."),
			"note and launch button labels");
		check(!eolLaunch.toolTip().isEmpty() && !npcLaunch.toolTip().isEmpty() && !npcNote.toolTip().isEmpty()
			&& !npcAbbreviation.toolTip().isEmpty() && !npcCodepoint.toolTip().isEmpty() && !npcInclude.toolTip().isEmpty(),
			"upstream tooltips present");
		// Factory defaults of ScintillaViewParams.
		check(multi.isChecked() && column.isChecked(), "multi-editing defaults on");
		check(eolDefault.isChecked() && !eolPlain.isChecked() && !eolColour.isChecked(), "EOL defaults: rounded rectangle");
		check(npcAbbreviation.isChecked() && !npcCodepoint.isChecked(), "npc abbreviation default");
		check(!npcColour.isChecked() && !npcInclude.isChecked() && npcNoInput.isChecked(), "npc colour/include off, C0 prevention on");
	});
	std::puts("PASS editing2 ui");
}

void stageDefaults(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	check(representationAppearance(page, "\x0d") == SC_REPRESENTATION_BLOB, "CRLF blob appearance by default");
	check(representationAppearance(page, "\x0a") == SC_REPRESENTATION_BLOB, "LF blob appearance by default");
	std::puts("PASS editing2 defaults");
}

void stageEolLive(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	// a real document with text and undo history: the representation changes
	// must never rewrite the bytes.
	const QByteArray text("first line\r\nsecond line\n");
	page.send(SCI_ADDTEXT, text.size(), reinterpret_cast<sptr_t>(text.constData()));
	page.send(SCI_SETSEL, 0, 5);
	page.send(SCI_COPY);
	page.send(SCI_SETEMPTYSELECTION, 0);
	const auto undoDepthBefore = page.send(SCI_GETTEXTLENGTH);
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "eolPlain").click();
		QApplication::processEvents();
	});
	check(representationAppearance(page, "\x0d") == SC_REPRESENTATION_PLAIN, "plain text CRLF appearance");
	check(representationAppearance(page, "\x0a") == SC_REPRESENTATION_PLAIN, "plain text LF appearance");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "eolCustomColor").click();
		QApplication::processEvents();
	});
	const long plainColoured = SC_REPRESENTATION_PLAIN | SC_REPRESENTATION_COLOUR;
	check(representationAppearance(page, "\x0d") == plainColoured, "plain custom-colour CRLF appearance");
	const long crColour = page.send(SCI_GETREPRESENTATIONCOLOUR, reinterpret_cast<uptr_t>("\x0d"));
	check((crColour & 0xffffff) == xmlColour("DADADA"), "CRLF representation colour comes from the EOL custom color style row");
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "eolDefault").click();
		QApplication::processEvents();
	});
	check(representationAppearance(page, "\x0d") == (SC_REPRESENTATION_BLOB | SC_REPRESENTATION_COLOUR), "default custom-colour CRLF appearance");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "eolCustomColor").click();
		QApplication::processEvents();
	});
	check(representationAppearance(page, "\x0d") == SC_REPRESENTATION_BLOB, "back to default blob");
	check(page.send(SCI_GETTEXTLENGTH) == undoDepthBefore && page.send(SCI_GETCURRENTPOS) >= 0, "document bytes untouched");
	check(page.send(SCI_CANUNDO), "undo history kept across representation changes");
	// Clone to the second view: the clone shows the same appearance.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists in second view");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check(representationAppearance(clone, "\x0d") == SC_REPRESENTATION_BLOB, "clone CRLF appearance matches");
	// Live change with both views open: the clone follows too.
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "eolPlain").click();
		control<QCheckBox>(dialog, "eolCustomColor").click();
		QApplication::processEvents();
	});
	check(representationAppearance(clone, "\x0d") == plainColoured && representationAppearance(page, "\x0d") == plainColoured,
		"live change applies to both views");
	std::puts("PASS editing2 eol-live");
}

void stageNpcLive(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	const QByteArray text("A\xC2\xA0\x01\xC2\x85Z\xE2\x80\xA8");
	page.send(SCI_ADDTEXT, text.size(), reinterpret_cast<sptr_t>(text.constData()));
	const auto documentLength = page.send(SCI_GETTEXTLENGTH);
	// show both classes of characters through the real View menu.
	command(window, IDM_VIEW_NPC);
	settle(100);
	check(representation(page, "\xC2\xA0") == "NBSP", "abbreviation form of NBSP");
	check(representation(page, "\xC2\x85") == "NEL", "abbreviation form of NEL while include is off");
	preferences(window, [&](QWidget &dialog) {
		control<QRadioButton>(dialog, "npcCodepoint").click();
		QApplication::processEvents();
	});
	check(representation(page, "\xC2\xA0") == "U+00A0", "codepoint form of NBSP after switch");
	check(representation(page, "\xC2\x85") == "NEL", "ccUniEol keeps abbreviation while include is off");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcIncludeCcUniEol").click();
		QApplication::processEvents();
	});
	check(representation(page, "\xC2\x85") == "U+0085", "include switch brings the mode choice to ccUniEol");
	check(representation(page, "\xE2\x80\xA8") == "U+2028", "Unicode EOL codepoint form");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcCustomColor").click();
		QApplication::processEvents();
	});
	const long coloured = SC_REPRESENTATION_BLOB | SC_REPRESENTATION_COLOUR;
	check(representationAppearance(page, "\xC2\xA0") == coloured, "npc blob+colour appearance");
	check(representationAppearance(page, "\xC2\x85") == coloured, "ccUniEol colour joins through the include switch");
	const long npcColour = page.send(SCI_GETREPRESENTATIONCOLOUR, reinterpret_cast<uptr_t>("\xC2\xA0"));
	check((npcColour & 0xffffff) == xmlColour("FFB56A"), "npc colour comes from the Non-printing characters custom color style row");
	// Toggle everything back: appearance and representation text return.
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcCustomColor").click();
		control<QRadioButton>(dialog, "npcAbbreviation").click();
		QApplication::processEvents();
	});
	check(representationAppearance(page, "\xC2\xA0") == SC_REPRESENTATION_BLOB, "colour removed again");
	// showCcUniEol of the original: the included characters follow npcMode
	// itself, so the abbreviation mode brings NEL back too.
	check(representation(page, "\xC2\xA0") == "NBSP" && representation(page, "\xC2\x85") == "NEL",
		"abbreviation back for npc and included ccUniEol");
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcIncludeCcUniEol").click();
		QApplication::processEvents();
	});
	check(representation(page, "\xC2\x85") == "NEL" && representation(page, "\xE2\x80\xA8") == "LS",
		"ccUniEol back to abbreviations without include");
	// Hiding shows the zero-width-space placeholder again and re-showing restores.
	command(window, IDM_VIEW_NPC_CCUNIEOL);
	settle(100);
	check(representation(page, "\xC2\x85") == "\xE2\x80\x8B", "hidden ccUniEol placeholder");
	check(representationAppearance(page, "\xC2\x85") == SC_REPRESENTATION_PLAIN, "hidden ccUniEol plain appearance");
	command(window, IDM_VIEW_NPC_CCUNIEOL);
	settle(100);
	check(representation(page, "\xC2\x85") == "NEL" && representationAppearance(page, "\xC2\x85") == SC_REPRESENTATION_BLOB,
		"re-shown ccUniEol blob restored");
	check(page.send(SCI_GETTEXTLENGTH) == documentLength, "representation changes never touch the document");
	std::puts("PASS editing2 npc-live");
}

void stageNoInputC0(QMainWindow &window)
{
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	// factory default prevents C0 input through the IME path.
	commitText(page, QString(QChar(1)));
	check(page.send(SCI_GETTEXTLENGTH) == 0, "C0 control input blocked by default");
	commitText(page, QString(QChar(127)));
	check(page.send(SCI_GETTEXTLENGTH) == 0, "DEL input blocked by default");
	commitText(page, QStringLiteral("\u00e9\u4e2d"));
	check(page.send(SCI_GETTEXTLENGTH) > 0, "Unicode input unaffected");
	const auto unicodeLength = page.send(SCI_GETTEXTLENGTH);
	check(page.send(SCI_CANUNDO), "Unicode input is undoable");
	page.send(SCI_UNDO);
	check(page.send(SCI_GETTEXTLENGTH) == 0, "undo of Unicode input works");
	commitText(page, QStringLiteral("A") + QChar(2) + QStringLiteral("B"));
	check(page.send(SCI_GETTEXTLENGTH) == 2, "mixed commit drops only the control character");
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcNoInputC0").click();
		QApplication::processEvents();
	});
	commitText(page, QString(QChar(1)));
	check(page.send(SCI_GETTEXTLENGTH) == 1, "C0 input passes with prevention off");
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	preferences(window, [&](QWidget &dialog) {
		control<QCheckBox>(dialog, "npcNoInputC0").click();
		QApplication::processEvents();
	});
	commitText(page, QString(QChar(1)));
	check(page.send(SCI_GETTEXTLENGTH) == 0, "prevention re-enabled live");
	// typing keys and newline handling stay intact.
	QTest::keyClick(&page, Qt::Key_A);
	QTest::keyClick(&page, Qt::Key_Return);
	QTest::keyClick(&page, Qt::Key_Tab);
	settle(0);
	check(page.send(SCI_GETTEXTLENGTH) >= 3, "normal keys, Enter and Tab still insert");
	Q_UNUSED(unicodeLength);
	std::puts("PASS editing2 noinputc0");
}

void stageLaunch(QMainWindow &window)
{
	pageAt(window, 0);
	for (const auto &entry : {std::pair<const char *, const char *>{"eolLaunchStyleConf", "EOL custom color"},
		{"npcLaunchStyleConf", "Non-printing characters custom color"}})
	{
		bool opened = false;
		preferences(window, [&](QWidget &dialog) {
			QTimer::singleShot(0, [&opened, wanted = entry.second] {
				auto *conf = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				check(conf, "style configurator opened");
				auto *styles = conf->findChild<QListWidget *>("styleList");
				check(styles, "style list exists");
				check(styles->currentItem() && styles->currentItem()->text() == QString::fromLatin1(wanted),
					qPrintable(QStringLiteral("preselected style row '%1'").arg(wanted)));
				auto *languages = conf->findChild<QComboBox *>("languageSelect");
				check(languages && languages->currentText() == QStringLiteral("Global Styles"), "global styles section");
				opened = true;
				conf->reject();
			});
			control<QPushButton>(dialog, entry.first).click();
			QApplication::processEvents();
			settle(300);
		});
		check(opened, "launch button opened the configurator");
	}
	std::puts("PASS editing2 launch");
}

void stageRestart(QMainWindow &window)
{
	// seeded ini: plain+custom EOL, codepoint npc, custom colour, include, no C0 prevention
	auto &page = pageAt(window, 0);
	check(representationAppearance(page, "\x0d") == (SC_REPRESENTATION_PLAIN | SC_REPRESENTATION_COLOUR), "seeded eolMode applied at startup");
	check((page.send(SCI_GETREPRESENTATIONCOLOUR, reinterpret_cast<uptr_t>("\x0d")) & 0xffffff) == xmlColour("DADADA"),
		"seeded eol colour applied at startup");
	command(window, IDM_VIEW_NPC);
	settle(100);
	check(representation(page, "\xC2\xA0") == "U+00A0", "seeded npcMode codepoint");
	check(representationAppearance(page, "\xC2\xA0") == (SC_REPRESENTATION_BLOB | SC_REPRESENTATION_COLOUR), "seeded npc custom colour");
	check(representation(page, "\xC2\x85") == "U+0085", "seeded include ccUniEol");
	const auto beforeInput = page.send(SCI_GETTEXTLENGTH);
	commitText(page, QString(QChar(1)));
	check(page.send(SCI_GETTEXTLENGTH) == beforeInput + 1, "seeded npcNoInputC0=false lets control input through");
	std::puts("PASS editing2 restart");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_EDITING2_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "defaults") stageDefaults(window);
	else if (stage == "eol-live") stageEolLive(window);
	else if (stage == "npc-live") stageNpcLive(window);
	else if (stage == "noinputc0") stageNoInputC0(window);
	else if (stage == "launch") stageLaunch(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("Editing2: unknown stage %s", stage.toUtf8().constData());
	std::fflush(stdout);
	std::exit(0);
}

void schedule()
{
	QTimer::singleShot(2500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("Editing2: no window");
	});

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
