#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "indentation-preferences.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <functional>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("Indentation: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("Indentation: missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	check(item.isEnabled(), "menu command enabled");
	item.trigger();
	QApplication::processEvents();
}

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "an editor tab is active");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

template <typename T>
T &control(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("control %1 exists").arg(name)));
	return *item;
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void key(QWidget &widget, int code, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString &text = {})
{
	QKeyEvent press(QEvent::KeyPress, code, mods, text);
	QApplication::sendEvent(&widget, &press);
	QCoreApplication::processEvents();
}

void type(ScintillaEditBase &page, const char *text)
{
	for (const char *it = text; *it; ++it)
		QTest::keyClick(&page, *it);
}

void enter(ScintillaEditBase &page)
{
	key(page, Qt::Key_Return);
	QApplication::processEvents();
}

void resetEditor(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_SETREADONLY, 0);
	page.send(SCI_CLEARALL);
	page.send(SCI_EMPTYUNDOBUFFER);
	if (!bytes.isEmpty())
		page.sends(SCI_INSERTTEXT, 0, bytes.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	QApplication::processEvents();
}

QSettings iniStore()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
}

int lineIndent(ScintillaEditBase &page, int line)
{
	return page.send(SCI_GETLINEINDENTATION, line);
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	const QString title = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Отступы") : QStringLiteral("Indentation");
	QTimer::singleShot(0, [title, use] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		check(list, "category list");
		const auto matches = list->findItems(title, Qt::MatchExactly);
		check(matches.size() == 1, "Indentation category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

// --- stages ---------------------------------------------------------------

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &langs = control<QListWidget>(dialog, "indentLangList");
		auto &useDefault = control<QCheckBox>(dialog, "indentUseDefault");
		auto &size = control<QSpinBox>(dialog, "indentSizeEdit");
		auto &usingTab = control<QRadioButton>(dialog, "indentUsingTab");
		auto &usingSpace = control<QRadioButton>(dialog, "indentUsingSpace");
		auto &unindent = control<QCheckBox>(dialog, "indentBackspaceUnindent");
		auto &autoNone = control<QRadioButton>(dialog, "autoIndentNone");
		auto &autoBasic = control<QRadioButton>(dialog, "autoIndentBasic");
		auto &autoAdvanced = control<QRadioButton>(dialog, "autoIndentAdvanced");
		const QString wantSettings = russian ? QStringLiteral("Настройка Отступа") : QStringLiteral("Indent Settings");
		const QString wantUseDefault = russian ? QStringLiteral("Исп. значение по умолч.") : QStringLiteral("Use default value");
		const QString wantSize = russian ? QStringLiteral("Размер отступа:") : QStringLiteral("Indent size:");
		const QString wantUsing = russian ? QStringLiteral("Вид отступа:") : QStringLiteral("Indent using:");
		const QString wantTab = russian ? QStringLiteral("Символ табуляции") : QStringLiteral("Tab character");
		const QString wantSpace = russian ? QStringLiteral("Символ пробела") : QStringLiteral("Space character(s)");
		const QString wantUnindent = russian ? QStringLiteral("Удаление отступов клавишей Backspace\n вместо удаления одного пробела") : QStringLiteral("Backspace key unindents instead of removing single space");
		(void)0;
		const QString wantAuto = russian ? QStringLiteral("Авто-отступ") : QStringLiteral("Auto-indent");
		const QString wantNone = russian ? QStringLiteral("Нет") : QStringLiteral("None");
		const QString wantBasic = russian ? QStringLiteral("Базовый") : QStringLiteral("Basic");
		const QString wantAdvanced = russian ? QStringLiteral("Продвинутый") : QStringLiteral("Advanced");
		QStringList groupTitles;
		for (auto *box : dialog.findChildren<QGroupBox *>())
			groupTitles << box->title();
		std::printf("FACT groups='%s' useDefault='%s' tab='%s' space='%s' unindent='%s' auto='%s/%s/%s'\n",
			qPrintable(groupTitles.join('|')), qPrintable(useDefault.text()), qPrintable(usingTab.text()), qPrintable(usingSpace.text()),
			qPrintable(unindent.text()), qPrintable(autoNone.text()), qPrintable(autoBasic.text()), qPrintable(autoAdvanced.text()));
		check(groupTitles.contains(wantSettings), "exact localized Indent Settings group");
		check(groupTitles.contains(wantAuto), "exact localized Auto-indent group");
		check(useDefault.text() == wantUseDefault, "exact use-default label");
		check(usingTab.text() == wantTab && usingSpace.text() == wantSpace, "exact indent-using labels");
		check(unindent.text() == wantUnindent, "exact backspace-unindent label");
		check(autoNone.text() == wantNone && autoBasic.text() == wantBasic && autoAdvanced.text() == wantAdvanced, "exact auto-indent labels");
		// Factory state: size 4, hard tab, no unindent, advanced mode.
		check(size.value() == 4 && usingTab.isChecked() && !unindent.isChecked(), "upstream factory defaults in the controls");
		check(autoAdvanced.isChecked() && !autoBasic.isChecked() && !autoNone.isChecked(), "Advanced is the factory auto-indent");
		// [Default] row first, then languages; useDefault hidden on the default row.
		check(langs.count() > 30, "language rows present");
		check(langs.item(0)->text() == QStringLiteral("[Default]"), "[Default] row first");
		check(langs.currentRow() == 0, "default row selected initially");
		check(!useDefault.isVisible(), "use-default hidden on the [Default] row");
		check(size.isEnabled() && usingTab.isEnabled() && unindent.isEnabled(), "controls editable for the global row");
		QStringList rows;
		for (int i = 0; i < langs.count(); ++i)
			rows << langs.item(i)->text();
		std::printf("FACT rows='%s'\n", qPrintable(rows.join(',')));
		check(rows.contains(QStringLiteral("C++")) && rows.contains(QStringLiteral("Python")), "C++ and Python rows exist");
		// Select C++: use-default appears, checked (no model pin), controls disabled.
		for (int i = 0; i < langs.count(); ++i)
			if (langs.item(i)->text() == QStringLiteral("C++"))
			{
				langs.setCurrentRow(i);
				break;
			}
		QApplication::processEvents();
		check(useDefault.isVisible() && useDefault.isChecked(), "C++ starts on the default values");
		check(!size.isEnabled() && !usingTab.isEnabled() && !unindent.isEnabled(), "controls disabled under use-default");
		// Python carries the model pin: use-default unchecked, 4 spaces shown.
		for (int i = 0; i < langs.count(); ++i)
			if (langs.item(i)->text() == QStringLiteral("Python"))
			{
				langs.setCurrentRow(i);
				break;
			}
		QApplication::processEvents();
		check(!useDefault.isChecked(), "Python model tabSettings mean a non-default row");
		check(size.value() == 4 && usingSpace.isChecked(), "Python shows the model 4 spaces");
		check(size.isEnabled() && usingSpace.isEnabled(), "controls editable on the pinned row");
	});
	std::puts("PASS indentation preferences composition, exact labels and enabled logic");
}

void stageUiEdit(QMainWindow &window)
{
	// Drive the real controls: global 3 spaces on the default row, per-language
	// C++ override of 2 spaces, auto-indent Basic; verify live application and
	// persisted keys.
	auto &page = editor(window);
	check(page.send(SCI_GETTABWIDTH) == 4 && page.send(SCI_GETUSETABS) == 1, "document starts at factory 4 hard tabs");
	preferences(window, [&](QWidget &dialog) {
		auto &langs = control<QListWidget>(dialog, "indentLangList");
		auto &size = control<QSpinBox>(dialog, "indentSizeEdit");
		auto &usingSpace = control<QRadioButton>(dialog, "indentUsingSpace");
		auto &unindent = control<QCheckBox>(dialog, "indentBackspaceUnindent");
		auto &autoBasic = control<QRadioButton>(dialog, "autoIndentBasic");
		langs.setCurrentRow(0);
		QApplication::processEvents();
		size.setValue(3);
		QApplication::processEvents();
		usingSpace.click();
		QApplication::processEvents();
		unindent.click();
		QApplication::processEvents();
		autoBasic.click();
		QApplication::processEvents();
	});
	QApplication::processEvents();
	QSettings store = iniStore();
	store.sync();
	check(store.value(QStringLiteral("Indentation/tabSize")).toInt() == 3, "global size persisted");
	check(store.value(QStringLiteral("Indentation/replaceBySpace")).toBool(), "global spaces persisted");
	check(store.value(QStringLiteral("Indentation/backspaceUnindent")).toBool(), "global unindent persisted");
	check(store.value(QStringLiteral("Indentation/autoIndent")).toInt() == 1, "auto-indent Basic persisted");
	check(page.send(SCI_GETTABWIDTH) == 3 && page.send(SCI_GETUSETABS) == 0, "current document follows the new global immediately");
	check(page.send(SCI_GETBACKSPACEUNINDENTS) == 1, "backspace unindent applied live");
	preferences(window, [&](QWidget &dialog) {
		auto &langs = control<QListWidget>(dialog, "indentLangList");
		auto &useDefault = control<QCheckBox>(dialog, "indentUseDefault");
		auto &size = control<QSpinBox>(dialog, "indentSizeEdit");
		for (int i = 0; i < langs.count(); ++i)
			if (langs.item(i)->text() == QStringLiteral("C++"))
			{
				langs.setCurrentRow(i);
				break;
			}
		QApplication::processEvents();
		useDefault.click(); // uncheck: copy the global values into the language row
		QApplication::processEvents();
		check(size.isEnabled(), "row editable after unchecking use-default");
		size.setValue(2);
		QApplication::processEvents();
	});
	store.sync();
	check(store.value(QStringLiteral("Indentation/lang/cpp/useDefault")).toBool() == false, "C++ marked non-default");
	check(store.value(QStringLiteral("Indentation/lang/cpp/size")).toInt() == 2, "C++ size override persisted");
	std::puts("PASS preferences edits apply live and persist global and per-language layers");
}

void stageDefaults(QMainWindow &window)
{
	auto &page = editor(window);
	check(page.send(SCI_GETTABWIDTH) == 4, "factory tab width 4, not the Scintilla default 8");
	check(page.send(SCI_GETUSETABS) == 1, "factory hard tabs");
	check(page.send(SCI_GETBACKSPACEUNINDENTS) == 0, "factory no backspace unindent");
	// Advanced mode falls back to basic copying for plain text: four spaces of
	// indentation survive Enter — the exact regression of the installed .232.
	resetEditor(page, {});
	type(page, "    next");
	enter(page);
	std::printf("FACT after-enter='%s'\n", contents(page).constData());
	check(contents(page) == "    next\n\t", "Enter after 4 spaces + text keeps the indent (one hard tab of width 4)");
	std::puts("PASS factory defaults width 4 hard tab, enter keeps the indent");
}

void stagePerLang(QMainWindow &window)
{
	// The harness passes sample.py or sample.cpp; a fresh profile must show the
	// model/override layering per language.
	auto &page = editor(window);
	const auto which = qEnvironmentVariable("PREVIEW_INDENT_FILE");
	if (which == "py")
	{
		check(page.send(SCI_GETTABWIDTH) == 4 && page.send(SCI_GETUSETABS) == 0, "python follows the model 4 spaces on a fresh profile");
		std::puts("PASS python model tabSettings applied without any user setting");
	}
	else if (which == "cpp")
	{
		check(page.send(SCI_GETTABWIDTH) == 4 && page.send(SCI_GETUSETABS) == 1, "C++ follows the global hard tabs");
		std::puts("PASS C++ global default applied");
	}
	else if (which == "cpp-override")
	{
		check(page.send(SCI_GETTABWIDTH) == 2 && page.send(SCI_GETUSETABS) == 0, "C++ user override 2 spaces wins over the global");
		std::puts("PASS per-language override applied on open");
	}
	else if (which == "yaml")
	{
		check(page.send(SCI_GETTABWIDTH) == 4 && page.send(SCI_GETUSETABS) == 0, "yaml follows the model 4 spaces");
		std::puts("PASS yaml model tabSettings applied");
	}
	else
		qFatal("Indentation: unknown perlang variant");
}

void typeLine(ScintillaEditBase &page, const char *text)
{
	type(page, text);
	enter(page);
}

void stageTypingCpp(QMainWindow &window)
{
	auto &page = editor(window);
	// Language comes from the opened sample.cpp. Advanced mode, factory 4.
	resetEditor(page, {});
	type(page, "int main() {");
	enter(page);
	std::printf("FACT brace-enter='%s'\n", contents(page).constData());
	check(contents(page) == "int main() {\n\t", "Enter after { indents one level (hard tab of width 4)");
	type(page, "x;");
	enter(page);
	check(contents(page) == "int main() {\n\tx;\n\t", "indent copied inside the block");
	type(page, "}");
	std::printf("FACT close-brace='%s'\n", contents(page).constData());
	check(contents(page) == "int main() {\n\tx;\n}", "} dedents to the matching brace line");

	// Enter between braces: a middle line opens, the closing brace keeps its indent.
	resetEditor(page, "{}");
	page.send(SCI_GOTOPOS, 1);
	enter(page);
	std::printf("FACT brace-split='%s'\n", contents(page).constData());
	check(contents(page) == "{\n\t\n}", "Enter inside {} opens an indented middle line");

	// Brace typed at the start of a line aligns with the previous block opener.
	resetEditor(page, "if (x) {\n\ty();\n");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	type(page, "}");
	check(contents(page) == "if (x) {\n\ty();\n}", "closing brace aligns with the opening line");

	// Condition expression: Enter after if (...) indents the controlled statement.
	resetEditor(page, {});
	typeLine(page, "int x;");
	type(page, "if (x)");
	enter(page);
	std::printf("FACT condition='%s'\n", contents(page).constData());
	check(contents(page) == "int x;\nif (x)\n\t", "Enter after a control expression indents");
	typeLine(page, "y();");
	std::printf("FACT after-stmt='%s'\n", contents(page).constData());
	check(contents(page) == "int x;\nif (x)\n\ty();\n", "the line after a single controlled statement dedents back");

	// Repeated enters carry the indent through blank lines, exactly like the
	// original; Enter at the very start of a line adds nothing (the original
	// guard against indentation when splitting at the line start).
	resetEditor(page, "\t\tdeep");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	enter(page);
	enter(page);
	std::printf("FACT empty-line='%s'\n", contents(page).constData());
	check(contents(page) == "\t\tdeep\n\t\t\n\t\t", "repeated enters carry the indent through blank lines");
	resetEditor(page, "\t\tdeep");
	page.send(SCI_GOTOPOS, 0);
	enter(page);
	std::printf("FACT line-start='%s'\n", contents(page).constData());
	check(contents(page) == "\n\t\tdeep", "Enter at the very start of a line adds no indentation");
	std::puts("PASS advanced C-like auto-indent: braces, control expressions, empty lines");
}

void stageTypingPython(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, {});
	type(page, "def f():");
	enter(page);
	std::printf("FACT python-colon='%s'\n", contents(page).constData());
	check(contents(page) == "def f():\n    ", "Enter after a python colon indents one level (4 spaces)");
	typeLine(page, "x = 1");
	check(contents(page) == "def f():\n    x = 1\n    ", "python indent copied inside the block");
	resetEditor(page, {});
	typeLine(page, "x = 1");
	check(contents(page) == "x = 1\n", "no colon, no indent on the top level");
	std::puts("PASS python advanced auto-indent: colon rule and copying");
}

void stageModes(QMainWindow &window)
{
	// Auto-indent None: nothing is copied. Basic: copied but no brace logic.
	auto &page = editor(window);
	const auto mode = qEnvironmentVariable("PREVIEW_INDENT_MODE");
	resetEditor(page, {});
	if (mode == "none")
	{
		type(page, "int main() {");
		enter(page);
		check(contents(page) == "int main() {\n", "None mode inserts no indentation at all");
		std::puts("PASS auto-indent None");
	}
	else if (mode == "basic")
	{
		type(page, "\tint main() {");
		enter(page);
		check(contents(page) == "\tint main() {\n\t", "Basic copies the previous indent without brace logic");
		std::puts("PASS auto-indent Basic copies, no brace awareness");
	}
	else
		qFatal("Indentation: unknown mode variant");
}

void stageUnindent(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "        x");
	page.send(SCI_GOTOPOS, 8);
	key(page, Qt::Key_Backspace);
	const auto variant = qEnvironmentVariable("PREVIEW_INDENT_VARIANT");
	if (variant == "on")
	{
		std::printf("FACT unindent-on='%s'\n", contents(page).constData());
		check(contents(page) == "\tx", "Backspace unindents a whole level instead of one space (hard tab of width 4)");
		std::puts("PASS backspace unindent on");
	}
	else
	{
		check(contents(page) == "       x", "factory Backspace removes a single space");
		std::puts("PASS backspace single space default");
	}
}

void stageMisc(QMainWindow &window)
{
	auto &page = editor(window);
	// Undo/redo: the newline and its indentation are undoable steps back to the original bytes.
	resetEditor(page, "int main() {");
	const QByteArray original = contents(page);
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	enter(page);
	check(contents(page) != original, "enter modified");
	for (int i = 0; i < 6 && contents(page) != original; ++i)
		page.send(SCI_UNDO);
	check(contents(page) == original, "undo returns to the exact original bytes");
	page.send(SCI_REDO);
	check(contents(page) != original, "redo reapplies");
	page.send(SCI_EMPTYUNDOBUFFER);

	// CRLF mode: the same brace logic.
	resetEditor(page, {});
	page.send(SCI_SETEOLMODE, SC_EOL_CRLF);
	type(page, "if (x) {");
	enter(page);
	std::printf("FACT crlf='%s'\n", contents(page).constData());
	check(contents(page) == "if (x) {\r\n\t", "CRLF brace indent");
	page.send(SCI_SETEOLMODE, SC_EOL_LF);

	// CR mode.
	resetEditor(page, {});
	page.send(SCI_SETEOLMODE, SC_EOL_CR);
	type(page, "if (x) {");
	enter(page);
	check(contents(page) == "if (x) {\r\t", "CR brace indent");
	page.send(SCI_SETEOLMODE, SC_EOL_LF);

	// Multi-line insertions through SCI_REPLACESEL trigger no auto-indent
	// (charAdded is typing-only), the bytes land verbatim.
	resetEditor(page, {});
	page.sends(SCI_REPLACESEL, 0, "if (x) {\n");
	check(contents(page) == "if (x) {\n", "programmatic multi-line insert untouched by auto-indent");
	const QByteArray pasted = "if (x) {\n";

	// Read-only protection: typing and Enter change nothing.
	resetEditor(page, "if (x) {");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETREADONLY, 1);
	enter(page);
	type(page, "z");
	check(contents(page) == "if (x) {", "read-only document unchanged");
	page.send(SCI_SETREADONLY, 0);

	// Macro consistency: with recording active the live trigger is suppressed
	// exactly like the original guard, so the recorded bytes carry no hidden
	// indentation and the playback reproduces them verbatim — never doubled.
	resetEditor(page, {});
	command(window, IDM_MACRO_STARTRECORDINGMACRO);
	type(page, "{");
	enter(page);
	type(page, "x;");
	command(window, IDM_MACRO_STOPRECORDINGMACRO);
	const QByteArray recorded = contents(page);
	std::printf("FACT macro-recorded='%s'\n", recorded.constData());
	check(recorded == "{\nx;", "recording suppresses the live auto-indent like the original");
	resetEditor(page, {});
	command(window, IDM_MACRO_PLAYBACKRECORDEDMACRO);
	QCoreApplication::processEvents();
	std::printf("FACT macro-played='%s'\n", contents(page).constData());
	check(contents(page) == recorded, "playback reproduces the recorded bytes exactly once");
	// After the recording stops the live trigger is back.
	resetEditor(page, {});
	type(page, "{");
	enter(page);
	check(contents(page) == "{\n\t", "auto-indent is live again after recording");

	// Multiple carets: Enter at every caret must not corrupt the document or
	// the indentation logic of the main line.
	resetEditor(page, "if (x) {\n\tzz");
	page.send(SCI_SETSEL, 9, 9);
	page.send(SCI_ADDSELECTION, 13, 13);
	enter(page);
	std::printf("FACT multisel='%s'\n", contents(page).constData());
	check(contents(page).count('\n') >= 2, "multi-selection enter inserts at every caret without corruption");
	page.send(SCI_SETSEL, 0, 0);
	std::puts("PASS undo/redo, CRLF/LF/CR, paste isolation, macros, multi-selection and read-only protection");
}

void stageClone(QMainWindow &window)
{
	// Two documents keep their per-language settings across tab switches; a
	// clone shares the document state exactly like the original buffer.
	auto &page = editor(window);
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *dialog = qobject_cast<QDialog *>(widget))
				dialog->accept();
	});
	command(window, IDM_FILE_NEW);
	QApplication::processEvents();
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs->count() == 2, "two documents open");
	// First tab: sample.cpp with hard tabs; second tab: plain text default.
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	const int widthCpp = editor(window).send(SCI_GETTABWIDTH);
	tabs->setCurrentIndex(1);
	QApplication::processEvents();
	const int widthTxt = editor(window).send(SCI_GETTABWIDTH);
	std::printf("FACT widths cpp=%d txt=%d\n", widthCpp, widthTxt);
	check(widthCpp == 4 && widthTxt == 4, "per-document width state stable across switches");
	// Change the plain-text document language to python: it switches to the model spaces.
	command(window, IDM_LANG_PYTHON);
	QApplication::processEvents();
	check(editor(window).send(SCI_GETTABWIDTH) == 4 && editor(window).send(SCI_GETUSETABS) == 0, "language switch applies the python model spaces");
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	check(editor(window).send(SCI_GETUSETABS) == 1, "the C++ document keeps hard tabs");
	// Clone to the other view: the cloned Scintilla carries the same settings,
	// and both views keep them while the focus moves between the views.
	auto *before = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(before, "active cpp editor before cloning");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QApplication::processEvents();
	ScintillaEditBase *cloned = nullptr;
	for (auto *widget : window.findChildren<ScintillaEditBase *>())
		if (widget != before && widget->isVisible())
			cloned = widget;
	check(cloned, "clone created in the other view");
	check(cloned->send(SCI_GETTABWIDTH) == before->send(SCI_GETTABWIDTH) && cloned->send(SCI_GETUSETABS) == before->send(SCI_GETUSETABS), "cloned view shares the document indentation settings");
	std::puts("PASS per-document indentation state across languages, tab switches and the cloned view");
}


void stageLiveApply(QMainWindow &window)
{
	// The acceptance scenario: a.cpp and a.py are both open, Python active.
	// Editing the [Default] row and the Python row in Preferences must reach
	// every already-open tab immediately — the upstream shared-view behavior
	// — without a restart, and persist across one.
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "both files are open in two tabs");
	auto *cppPage = static_cast<ScintillaEditBase *>(tabs->widget(0));
	auto *pyPage = static_cast<ScintillaEditBase *>(tabs->widget(1));
	check(cppPage && pyPage, "both editor pages accessible");
	tabs->setCurrentIndex(1);
	QApplication::processEvents();
	check(tabs->currentWidget() == pyPage, "python tab active like the acceptance profile");
	const auto state = [](ScintillaEditBase *page, int &width, int &useTabs, int &bu) {
		width = page->send(SCI_GETTABWIDTH);
		useTabs = page->send(SCI_GETUSETABS);
		bu = page->send(SCI_GETBACKSPACEUNINDENTS);
	};
	int w = 0, t = 0, b = 0;
	state(cppPage, w, t, b);
	check(w == 4 && t == 1 && b == 0, "cpp starts at the factory hard tabs");
	state(pyPage, w, t, b);
	check(w == 4 && t == 0 && b == 0, "python starts at the model 4 spaces");
	const bool inherit = qEnvironmentVariable("PREVIEW_INDENT_VARIANT") == "inherit";
	// Clone the cpp document into the second view before the edits: the
	// settings must reach the clone too, not just the primary tabs.
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QApplication::processEvents();
	ScintillaEditBase *cppClone = nullptr;
	for (auto *widget : window.findChildren<ScintillaEditBase *>())
		if (widget != cppPage && widget != pyPage && widget->isVisible())
			cppClone = widget;
	check(cppClone, "cpp cloned into the second view");
	tabs->setCurrentIndex(1);
	QApplication::processEvents();
	preferences(window, [&](QWidget &dialog) {
		auto &langs = control<QListWidget>(dialog, "indentLangList");
		auto &useDefault = control<QCheckBox>(dialog, "indentUseDefault");
		auto &size = control<QSpinBox>(dialog, "indentSizeEdit");
		auto &usingSpace = control<QRadioButton>(dialog, "indentUsingSpace");
		auto &unindent = control<QCheckBox>(dialog, "indentBackspaceUnindent");
		auto &autoAdvanced = control<QRadioButton>(dialog, "autoIndentAdvanced");
		langs.setCurrentRow(0);
		QApplication::processEvents();
		size.setValue(3);
		QApplication::processEvents();
		usingSpace.click();
		QApplication::processEvents();
		unindent.click();
		QApplication::processEvents();
		autoAdvanced.click();
		QApplication::processEvents();
		for (int i = 0; i < langs.count(); ++i)
			if (langs.item(i)->text() == QStringLiteral("Python"))
			{
				langs.setCurrentRow(i);
				break;
			}
		QApplication::processEvents();
		if (inherit)
		{
			// The model pin means the row starts customized; opting back into
			// the default must make python follow the global layer at once.
			check(!useDefault.isChecked(), "python row starts customized from the model pin");
			useDefault.click();
			QApplication::processEvents();
			check(useDefault.isChecked(), "use default engaged for python");
		}
		else
		{
			check(!useDefault.isChecked(), "python row is already customized through the model, no toggle needed");
			size.setValue(2);
			QApplication::processEvents();
			if (!unindent.isChecked())
				unindent.click();
			QApplication::processEvents();
		}
	});
	QApplication::processEvents();
	// Without any restart: the cpp tab must already carry the new global
	// settings even though it never had the focus during the edits.
	state(cppPage, w, t, b);
	std::printf("FACT cpp-live=%d/%d/%d\n", w, t, b);
	check(w == 3 && t == 0 && b == 1, "cpp tab updated live: width 3 spaces backspace-unindent");
	state(cppClone, w, t, b);
	std::printf("FACT cppclone-live=%d/%d/%d\n", w, t, b);
	check(w == 3 && t == 0 && b == 1, "the cloned view in the second area updated live too");
	state(pyPage, w, t, b);
	std::printf("FACT py-live=%d/%d/%d\n", w, t, b);
	if (inherit)
		check(w == 3 && t == 0 && b == 1, "python with use-default inherits the new global 3 spaces live");
	else
		check(w == 2 && t == 0 && b == 1, "python keeps its own 2 spaces live");
	// Bytes, caret, selection and undo of both documents untouched.
	for (auto *page : {cppPage, pyPage})
	{
		check(!page->send(SCI_GETMODIFY), "document not marked modified by the settings application");
		check(!page->send(SCI_CANUNDO), "no undo steps added by the settings application");
	}
	// Real input on the cpp tab after switching to it: Tab inserts spaces,
	// Enter auto-indents, Backspace unindents a whole level.
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	check(tabs->currentWidget() == cppPage, "cpp tab active after switching");
	resetEditor(*cppPage, {});
	key(*cppPage, Qt::Key_Tab);
	std::printf("FACT cpp-tab-key='%s'\n", contents(*cppPage).constData());
	check(contents(*cppPage) == "   ", "Tab inserts three spaces under the live 3-space settings");
	resetEditor(*cppPage, "if (x) {");
	cppPage->send(SCI_GOTOPOS, cppPage->send(SCI_GETLENGTH));
	enter(*cppPage);
	std::printf("FACT cpp-enter='%s'\n", contents(*cppPage).constData());
	check(contents(*cppPage) == "if (x) {\n   ", "Enter after a brace auto-indents three spaces live");
	key(*cppPage, Qt::Key_Backspace);
	std::printf("FACT cpp-backspace='%s'\n", contents(*cppPage).constData());
	check(contents(*cppPage) == "if (x) {\n", "Backspace unindents the whole level at once");
	// The python tab keeps its own rules for real input too.
	tabs->setCurrentIndex(1);
	QApplication::processEvents();
	resetEditor(*pyPage, {});
	type(*pyPage, "if x:");
	enter(*pyPage);
	std::printf("FACT py-enter='%s'\n", contents(*pyPage).constData());
	if (inherit)
		check(contents(*pyPage) == "if x:\n   ", "python with use-default indents by the global width");
	else
		check(contents(*pyPage) == "if x:\n  ", "python indents by its own width of two spaces");
	std::puts(inherit ? "PASS live application to all open tabs, inherit variant" : "PASS live application to all open tabs, customized variant");
}

void stageLiveApplyRestart(QMainWindow &window)
{
	// Same profile after a full restart: the persisted layering holds.
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() == 2, "both files restored or reopened");
	auto *cppPage = static_cast<ScintillaEditBase *>(tabs->widget(0));
	auto *pyPage = static_cast<ScintillaEditBase *>(tabs->widget(1));
	const bool inherit = qEnvironmentVariable("PREVIEW_INDENT_VARIANT") == "inherit";
	const int wc = cppPage->send(SCI_GETTABWIDTH), tc = cppPage->send(SCI_GETUSETABS), bc = cppPage->send(SCI_GETBACKSPACEUNINDENTS);
	const int wp = pyPage->send(SCI_GETTABWIDTH), tp = pyPage->send(SCI_GETUSETABS), bp = pyPage->send(SCI_GETBACKSPACEUNINDENTS);
	std::printf("FACT cpp-restart=%d/%d/%d py-restart=%d/%d/%d\n", wc, tc, bc, wp, tp, bp);
	check(wc == 3 && tc == 0 && bc == 1, "cpp keeps the global settings across the restart");
	if (inherit)
		check(wp == 3 && tp == 0 && bp == 1, "python inherits across the restart");
	else
		check(wp == 2 && tp == 0 && bp == 1, "python keeps its override across the restart");
	std::puts("PASS indentation layering stable across the restart");
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_INDENT_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "ui-edit") stageUiEdit(window);
	else if (stage == "defaults") stageDefaults(window);
	else if (stage == "perlang") stagePerLang(window);
	else if (stage == "typing-cpp") stageTypingCpp(window);
	else if (stage == "typing-python") stageTypingPython(window);
	else if (stage == "modes") stageModes(window);
	else if (stage == "unindent") stageUnindent(window);
	else if (stage == "misc") stageMisc(window);
	else if (stage == "clone") stageClone(window);
	else if (stage == "live-apply") stageLiveApply(window);
	else if (stage == "live-apply-restart") stageLiveApplyRestart(window);
	else qFatal("Indentation: unknown stage");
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
		qFatal("Indentation: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
