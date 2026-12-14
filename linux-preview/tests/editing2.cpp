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
#include <QFile>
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

void commitText(ScintillaEditBase &editor, const QString &text, int replacementStart = 0, int replacementLength = 0)
{
	QInputMethodEvent event(QString(), {});
	event.setCommitString(text, replacementStart, replacementLength);
	QApplication::sendEvent(&editor, &event);
	QApplication::processEvents();
}

QByteArray documentBytes(ScintillaEditBase &editor)
{
	const auto length = editor.send(SCI_GETTEXTLENGTH);
	QByteArray value(length + 1, 0);
	editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(value.data()));
	value.truncate(length);
	return value;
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

void stageImeReject(QMainWindow &window)
{
	// The acceptance scenario: UTF-8 text with a surrogate pair and a Unicode
	// EOL, caret inside, a fully-control commit carrying a replacement range.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_SETUNDOCOLLECTION, 1);
	const QByteArray original = QByteArray::fromHex("616263c2a0f09f998220d0bcd0b8d180e280a8656e640d0ad0bcd0b8d180");
	page.send(SCI_ADDTEXT, original.size(), reinterpret_cast<sptr_t>(original.constData()));
	page.send(SCI_SETSAVEPOINT);
	check(!page.send(SCI_GETMODIFY), "fixture starts clean");
	page.send(SCI_GOTOPOS, 3);
	// default npcNoInputC0=true: the refused commit must be a true no-op.
	commitText(page, QString(QChar(1)), -2, 2);
	check(documentBytes(page) == original, "fully refused commit leaves the bytes untouched");
	check(page.send(SCI_GETCURRENTPOS) == 3, "caret untouched by refused commit");
	check(!page.send(SCI_GETMODIFY), "clean state untouched by refused commit");
	// the refusal itself added nothing: a single undo reverts the fixture
	// insert straight back to the empty document.
	page.send(SCI_UNDO);
	check(documentBytes(page).isEmpty(), "no undo action created by refused commit");
	page.send(SCI_REDO);
	check(documentBytes(page) == original, "redo restores the fixture");
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, 3);
	// selection survives the refusal too.
	page.send(SCI_SETSEL, 1, 5);
	commitText(page, QString(QChar(2)), -2, 2);
	check(documentBytes(page) == original && page.send(SCI_GETSELECTIONSTART) == 1 && page.send(SCI_GETSELECTIONEND) == 5,
		"selection and bytes survive the refusal");
	page.send(SCI_SETEMPTYSELECTION, 3);
	// an intentionally empty commit keeps its deleting replacement.
	commitText(page, QString(), -2, 2);
	QByteArray afterDelete = original;
	afterDelete.remove(1, 2);
	check(documentBytes(page) == afterDelete, "intentional empty commit still deletes the replacement range");
	check(page.send(SCI_CANUNDO), "intentional delete is undoable");
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "undo restores the intentionally deleted range");
	page.send(SCI_REDO);
	check(documentBytes(page) == afterDelete, "redo reapplies the intentional delete");
	page.send(SCI_UNDO);
	// mixed commit: the control character drops, the rest replaces atomically.
	page.send(SCI_GOTOPOS, 3);
	commitText(page, QStringLiteral("X") + QChar(2) + QStringLiteral("Y"), -2, 2);
	QByteArray afterMixed = original;
	afterMixed.remove(1, 2);
	afterMixed.insert(1, "XY");
	check(documentBytes(page) == afterMixed, "mixed commit inserts allowed characters only");
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "single undo reverts the mixed replacement completely");
	page.send(SCI_REDO);
	check(documentBytes(page) == afterMixed, "single redo reapplies the mixed replacement completely");
	page.send(SCI_UNDO);
	// preedit composition still reaches the document while the commit is refused.
	{
		page.send(SCI_GOTOPOS, 3);
		QInputMethodEvent composing(QString::fromUtf8("\xD0\xB6"), {});
		QApplication::sendEvent(&page, &composing);
		QApplication::processEvents();
		QByteArray withPreedit = original;
		withPreedit.insert(3, "\xD0\xB6");
		check(documentBytes(page) == withPreedit, "preedit composition shows tentatively");
		QInputMethodEvent finish(QString(), {});
		finish.setCommitString(QString::fromUtf8("\xD0\xB6"));
		QApplication::sendEvent(&page, &finish);
		QApplication::processEvents();
		check(documentBytes(page) == withPreedit, "committed preedit text lands once");
		page.send(SCI_UNDO);
		check(documentBytes(page) == original, "undo after committed preedit restores");
	}
	// read-only documents reject the commit entirely, replacement included.
	page.send(SCI_SETREADONLY, 1);
	page.send(SCI_GOTOPOS, 3);
	commitText(page, QStringLiteral("Q"), -2, 2);
	check(documentBytes(page) == original, "read-only document untouched by replacing commit");
	page.send(SCI_SETREADONLY, 0);
	// clones share the document and its filtered input path.
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	clone.send(SCI_GOTOPOS, 3);
	const auto beforeClone = documentBytes(clone);
	commitText(clone, QString(QChar(1)), -2, 2);
	check(documentBytes(clone) == beforeClone, "clone refuses the control commit without damage");
	check(documentBytes(page) == beforeClone, "shared document untouched from the main view too");
	std::puts("PASS editing2 ime-reject");
}

void stageImeAtomic(QMainWindow &window)
{
	// npcNoInputC0=false seeded: even the control character commits, and the
	// replacement is a single undo/redo action.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	const QByteArray original = QByteArray::fromHex("616263c2a0f09f998220d0bcd0b8d180e280a8656e640d0ad0bcd0b8d180");
	page.send(SCI_ADDTEXT, original.size(), reinterpret_cast<sptr_t>(original.constData()));
	page.send(SCI_GOTOPOS, 3);
	commitText(page, QString(QChar(1)), -2, 2);
	QByteArray after = original;
	after.remove(1, 2);
	after.insert(1, '\x01');
	check(documentBytes(page) == after, "allowed C0 commit replaces the range");
	check(page.send(SCI_GETCURRENTPOS) == 2, "caret after the inserted control character");
	const int undoSteps = [&] {
		int steps = 0;
		while (page.send(SCI_CANUNDO))
		{
			page.send(SCI_UNDO);
			++steps;
		}
		return steps;
	}();
	check(documentBytes(page).isEmpty(), "undo chain reaches the empty fixture start");
	check(undoSteps == 2, "replacement is a single undo action after the fixture insert");
	while (page.send(SCI_CANREDO))
		page.send(SCI_REDO);
	check(documentBytes(page) == after, "redo chain restores the replaced state");
	// surrogate pair input with replacement: the pair survives as one unit.
	page.send(SCI_GOTOPOS, 2);
	commitText(page, QString::fromUtf8("\xf0\x9f\x99\x82"), -1, 1);
	QByteArray withEmoji = after;
	withEmoji.remove(1, 1);
	withEmoji.insert(1, "\xf0\x9f\x99\x82");
	check(documentBytes(page) == withEmoji, "surrogate pair commit replaces atomically");
	page.send(SCI_UNDO);
	check(documentBytes(page) == after, "single undo reverts the surrogate replacement");
	// ordinary typing path untouched: key input still inserts.
	QTest::keyClick(&page, Qt::Key_Z);
	check(documentBytes(page) != after, "normal key input still works");
	std::puts("PASS editing2 ime-atomic");
}

void stageImeCompose(QMainWindow &window)
{
	// The real Ctrl+Shift+U sequence: preedit digits land tentatively first,
	// then the refused control commit arrives as a separate event.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	const QByteArray original = QByteArray::fromHex("616263c2a0f09f998220d0bcd0b8d180");
	page.send(SCI_ADDTEXT, original.size(), reinterpret_cast<sptr_t>(original.constData()));
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, 3);
	QApplication::processEvents();
	// step one: the composition shows the digits tentatively.
	{
		QInputMethodEvent preedit(QStringLiteral("u0001"), {});
		QApplication::sendEvent(&page, &preedit);
		QApplication::processEvents();
	}
	QByteArray tentative = original;
	tentative.insert(3, "u0001");
	check(documentBytes(page) == tentative, "preedit digits show tentatively");
	// step two: the refused control commit must roll the composition back.
	{
		QInputMethodEvent reject(QString(), {});
		reject.setCommitString(QString(QChar(1)));
		QApplication::sendEvent(&page, &reject);
		QApplication::processEvents();
	}
	check(documentBytes(page) == original, "interrupted composition rolled back completely");
	check(!page.send(SCI_GETMODIFY), "document clean after the rolled-back composition");
	check(page.send(SCI_GETCURRENTPOS) == 3, "caret back at the composition start");
	// undo history of the fixture is the only one, the composition left none.
	page.send(SCI_UNDO);
	check(documentBytes(page).isEmpty(), "single undo reaches the empty start — no composition actions");
	page.send(SCI_REDO);
	check(documentBytes(page) == original, "redo restores the fixture");
	// previous unsaved edits survive the interrupted composition with their undo.
	QTest::keyClick(&page, Qt::Key_Home);
	QTest::keyClick(&page, Qt::Key_X);
	QByteArray edited = original;
	edited.insert(0, 'x');
	check(documentBytes(page) == edited, "plain edit before the composition");
	{
		QInputMethodEvent preedit(QStringLiteral("u0001"), {});
		QApplication::sendEvent(&page, &preedit);
		QApplication::processEvents();
		QInputMethodEvent reject(QString(), {});
		reject.setCommitString(QString(QChar(1)));
		QApplication::sendEvent(&page, &reject);
		QApplication::processEvents();
	}
	check(documentBytes(page) == edited, "unsaved edit intact after the refused sequence");
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "undo of the pre-composition edit still exact");
	page.send(SCI_REDO);
	check(documentBytes(page) == edited, "redo of the pre-composition edit exact");
	// without an active composition the refusal leaves the selection alone.
	page.send(SCI_SETSEL, 1, 5);
	{
		QInputMethodEvent reject(QString(), {});
		reject.setCommitString(QString(QChar(1)));
		QApplication::sendEvent(&page, &reject);
		QApplication::processEvents();
	}
	check(page.send(SCI_GETSELECTIONSTART) == 1 && page.send(SCI_GETSELECTIONEND) == 5,
		"selection intact without an active composition");
	page.send(SCI_SETEMPTYSELECTION, 3);
	// normal input after the rolled-back composition works and saves exactly.
	QTest::keyClick(&page, Qt::Key_Z);
	QByteArray afterTyping = edited;
	afterTyping.insert(3, 'z');
	check(documentBytes(page) == afterTyping, "normal typing after the rolled-back composition");
	std::puts("PASS editing2 ime-compose");
}

void stageImeReadonlyToggle(QMainWindow &window)
{
	// Composition interrupted by the read-only toggle itself: the tentative
	// digits must roll back before the protection lands.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	const QByteArray original = QByteArray::fromHex("616263c2a0f09f998220d0bcd0b8d180");
	page.send(SCI_ADDTEXT, original.size(), reinterpret_cast<sptr_t>(original.constData()));
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, 3);
	{
		QInputMethodEvent preedit(QStringLiteral("u0001"), {});
		QApplication::sendEvent(&page, &preedit);
		QApplication::processEvents();
	}
	check(documentBytes(page).contains("u0001"), "composition active before the toggle");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	check(page.send(SCI_GETREADONLY) == 1, "read-only engaged");
	check(documentBytes(page) == original, "tentative digits rolled back by the toggle, exact bytes");
	check(!page.send(SCI_GETMODIFY), "buffer clean after the rollback");
	// the refused control commit under protection is a no-op as well.
	{
		QInputMethodEvent reject(QString(), {});
		reject.setCommitString(QString(QChar(1)));
		QApplication::sendEvent(&page, &reject);
		QApplication::processEvents();
	}
	check(documentBytes(page) == original, "refused commit under read-only changes nothing");
	// same with an unsaved edit present: the edit survives the toggle.
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	check(page.send(SCI_GETREADONLY) == 0, "read-only lifted");
	QTest::keyClick(&page, Qt::Key_Home);
	QTest::keyClick(&page, Qt::Key_X);
	QByteArray edited = original;
	edited.insert(0, 'x');
	{
		QInputMethodEvent preedit(QStringLiteral("u0001"), {});
		QApplication::sendEvent(&page, &preedit);
		QApplication::processEvents();
	}
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	check(documentBytes(page) == edited, "unsaved edit intact, digits rolled back");
	check(page.send(SCI_GETREADONLY) == 1, "protection engaged with the edit intact");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	page.send(SCI_UNDO);
	check(documentBytes(page) == original, "undo of the pre-toggle edit exact");
	page.send(SCI_REDO);
	check(documentBytes(page) == edited, "redo exact");
	// after lifting: typing works and the bytes stay exact.
	page.setFocus();
	QApplication::processEvents();
	const auto pos = page.send(SCI_GETCURRENTPOS);
	QTest::keyClick(&page, Qt::Key_Z);
	QByteArray typed = edited;
	typed.insert(pos, 'z');
	check(documentBytes(page) == typed, "typing after lifting the protection");
	std::puts("PASS editing2 ime-ro-toggle");
}

void stageImeCoalesce(QMainWindow &window)
{
	// A refused replacement under read-only must not split the typing run:
	// undo afterwards still reverts the whole run at once.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	for (int i = 0; i < 3; ++i)
	{
		QTest::keyClick(&page, Qt::Key_A + i);
		QApplication::processEvents();
	}
	check(documentBytes(page) == "ABC", "typed run");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	commitText(page, QStringLiteral("R"), -1, 1);
	command(window, IDM_EDIT_TOGGLEREADONLY);
	settle(100);
	for (int i = 0; i < 3; ++i)
	{
		QTest::keyClick(&page, Qt::Key_D + i);
		QApplication::processEvents();
	}
	check(documentBytes(page) == "ABCDEF", "second run typed");
	// upstream typing coalescing joins adjacent character input; the refused
	// replacement in between must not have cut the chain.
	int undos = 0;
	while (page.send(SCI_CANUNDO) && undos < 8)
	{
		page.send(SCI_UNDO);
		++undos;
	}
	check(documentBytes(page).isEmpty(), "undo chain reaches empty");
	check(undos == 1, "both runs undo as a single coalesced action");
	while (page.send(SCI_CANREDO))
		page.send(SCI_REDO);
	check(documentBytes(page) == "ABCDEF", "redo restores everything");
	std::puts("PASS editing2 ime-coalesce");
}

void stageImeMultiCrlf(QMainWindow &window)
{
	// Tab/CR/LF inside a commit string are C0 codes and drop with the rest;
	// multi-selection typing inserts the allowed characters at every caret.
	auto &page = pageAt(window, 0);
	page.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(""));
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_ADDTEXT, 8, reinterpret_cast<sptr_t>("xa\nyb\nzc"));
	page.send(SCI_EMPTYUNDOBUFFER);
	// commit containing tab, CR, LF around allowed letters: only letters land.
	page.send(SCI_SETEMPTYSELECTION, 0);
	commitText(page, QStringLiteral("A\tB\rC\nD") + QChar(7));
	check(documentBytes(page) == "ABCDxa\nyb\nzc", "tab CR LF and C0 all drop from the commit");
	page.send(SCI_UNDO);
	check(documentBytes(page) == "xa\nyb\nzc", "mixed commit undo exact");
	// multi-selection: three carets, one commit inserts at each.
	page.send(SCI_SETEMPTYSELECTION, 1);
	page.send(SCI_SETSELECTIONMODE, SC_SEL_STREAM);
	page.send(SCI_SETMULTIPLESELECTION, 1);
	page.send(SCI_SETMAINSELECTION, 0);
	page.send(SCI_SETSELECTIONNANCHOR, 0, 1);
	page.send(SCI_SETSELECTIONNCARET, 0, 1);
	page.send(SCI_ADDSELECTION, 4, 4);
	page.send(SCI_ADDSELECTION, 7, 7);
	commitText(page, QStringLiteral("Q") + QChar(1));
	const QByteArray multi = documentBytes(page);
	check(multi.count('Q') == 3, "commit lands at every caret of the multi-selection");
	check(!multi.contains('\x01'), "control character dropped at every caret");
	page.send(SCI_UNDO);
	check(documentBytes(page) == "xa\nyb\nzc", "single undo reverts all three insertions");
	std::puts("PASS editing2 ime-multicrlf");
}

void stageImeReadonlyClone(QMainWindow &window)
{
	// The shared document cloned into the second view, the composition
	// sitting in the clone: the read-only toggle through the real menu
	// command must roll the tentative digits back in both views — the
	// tentative state lives in the shared Scintilla document — and the
	// real save afterwards must write the exact bytes, never the input
	// sequence text. The file content is the fixture as loaded from disk.
	auto &page = pageAt(window, 0);
	const QByteArray original = documentBytes(page);
	check(!original.isEmpty(), "fixture file loaded");
	check(!page.send(SCI_GETMODIFY), "fresh file starts clean");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	settle(200);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(sub && sub->count() == 1, "clone exists in the second view");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	sub->setCurrentIndex(0);
	clone.setFocus();
	QApplication::processEvents();
	settle(50);
	const auto toggleProbe = [&](const char *round) {
		clone.send(SCI_GOTOPOS, 3);
		{
			QInputMethodEvent preedit(QStringLiteral("u0001"), {});
			QApplication::sendEvent(&clone, &preedit);
			QApplication::processEvents();
		}
		check(documentBytes(clone).contains("u0001"), qPrintable(QStringLiteral("composition active in the clone: %1").arg(round)));
		check(documentBytes(page).contains("u0001"), qPrintable(QStringLiteral("composition visible in the main view of the shared document: %1").arg(round)));
		command(window, IDM_EDIT_TOGGLEREADONLY);
		settle(100);
		check(clone.send(SCI_GETREADONLY) == 1, qPrintable(QStringLiteral("clone read-only: %1").arg(round)));
		check(page.send(SCI_GETREADONLY) == 1, qPrintable(QStringLiteral("main view read-only: %1").arg(round)));
		check(documentBytes(clone) == original, qPrintable(QStringLiteral("tentative digits rolled back in the clone, exact bytes: %1").arg(round)));
		check(documentBytes(page) == original, qPrintable(QStringLiteral("rollback visible in the main view too: %1").arg(round)));
		check(!clone.send(SCI_GETMODIFY), qPrintable(QStringLiteral("buffer clean after the rollback: %1").arg(round)));
		command(window, IDM_EDIT_TOGGLEREADONLY);
		settle(100);
		check(clone.send(SCI_GETREADONLY) == 0 && page.send(SCI_GETREADONLY) == 0,
			qPrintable(QStringLiteral("protection lifted in both views: %1").arg(round)));
	};
	// First with the clone itself active, then with the main view current
	// while the digits sit in the clone — the rollback is the shared
	// document state either way.
	toggleProbe("clone active");
	auto &mainTabs = tabs(window);
	mainTabs.setCurrentIndex(0);
	page.setFocus();
	QApplication::processEvents();
	settle(50);
	toggleProbe("main view active");
	// Type into the clone and save through the real command: the bytes on
	// disk must be exact — no composition text, no control characters.
	clone.send(SCI_GOTOPOS, 3);
	commitText(clone, QStringLiteral("Z"));
	QByteArray expected = original;
	expected.insert(3, 'Z');
	check(documentBytes(clone) == expected, "clone edit lands in the shared document");
	check(documentBytes(page) == expected, "edit visible in the main view");
	command(window, IDM_FILE_SAVE);
	settle(200);
	check(!clone.send(SCI_GETMODIFY), "buffer clean after the real save");
	const QString path = qEnvironmentVariable("PREVIEW_ROCLONE_FILE");
	check(!path.isEmpty(), "fixture path passed");
	QFile disk(path);
	check(disk.open(QIODevice::ReadOnly), "fixture readable after save");
	const QByteArray written = disk.readAll();
	check(written == expected, qPrintable(QStringLiteral("exact bytes on disk, no composition text: [%1]").arg(QString(written.toHex()))));
	for (const char byte : written)
		check(static_cast<unsigned char>(byte) >= 32 || byte == '\n' || byte == '\r' || byte == '\t',
			"no control byte written to disk");
	std::puts("PASS editing2 ime-ro-clone");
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
	else if (stage == "ime-compose") stageImeCompose(window);
	else if (stage == "ime-ro-toggle") stageImeReadonlyToggle(window);
	else if (stage == "ime-ro-clone") stageImeReadonlyClone(window);
	else if (stage == "ime-coalesce") stageImeCoalesce(window);
	else if (stage == "ime-multicrlf") stageImeMultiCrlf(window);
	else if (stage == "ime-reject") stageImeReject(window);
	else if (stage == "ime-atomic") stageImeAtomic(window);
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
