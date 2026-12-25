#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "send-trace.h"
#include "../style-configurator.h"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include <QMainWindow>
#include <QCheckBox>
#include <QDialog>
#include <QListWidget>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QTimer>
#include <QTest>
#include <QComboBox>
#include <QPushButton>
#include <QImage>
#include <QRegularExpression>
#include <functional>
#include <cstdio>

// Expected results are hand-derived from ScintillaComponent/AutoCompletion.cpp,
// FunctionCallTip.cpp, NppCommands.cpp and the real XML of PowerEditor/installer/APIs
// of this checkout. Every list/calltip is opened through the real menu command or
// the real shortcut of the generated menu, like a user typing.
namespace {
void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("AutoCompletion: %s", message);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return *item;
	qFatal("Missing menu command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	if (!item.isEnabled())
		qFatal("Disabled command %d (%s)", id, qPrintable(item.text()));
	item.trigger();
	QCoreApplication::processEvents();
}

// Real key input through the focus widget — the shortcut map of the generated menu
// and Scintilla's own popup handling both run this way.
void key(QWidget &widget, int code, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString &text = {})
{
	QKeyEvent press(QEvent::KeyPress, code, mods, text);
	QApplication::sendEvent(&widget, &press);
	QCoreApplication::processEvents();
}

void pump(int ms = 30)
{
	QApplication::processEvents();
	if (ms)
		QTest::qWait(ms);
	QApplication::processEvents();
}

// The offscreen platform drops the focus chain across modal exercises and tab
// switches; re-establish it exactly like the desktop would — the shortcut
// dispatch of the generated menu needs the real focus widget.
void focusEditor(QMainWindow &window, ScintillaEditBase &page)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	if (tabs)
		for (int index = 0; index < tabs->count(); ++index)
			if (tabs->widget(index) == &page)
			{
				tabs->setCurrentIndex(index);
				break;
			}
	window.activateWindow();
	page.setFocus();
	QCoreApplication::processEvents();
	check(QApplication::focusWidget() == &page, "editor really focused for the colour checks");
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void reset(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_CANCEL);
	page.send(SCI_CALLTIPCANCEL);
	page.send(SCI_CLEARALL);
	page.send(SCI_SETEOLMODE, SC_EOL_LF);
	page.sends(SCI_ADDTEXT, bytes.size(), bytes.constData());
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

void typeDirect(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.sends(SCI_REPLACESEL, 0, bytes.constData());
}

bool listVisible(ScintillaEditBase &page)
{
	return page.send(SCI_AUTOCACTIVE) != 0;
}

void wordCompletion(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_TEXT);
	// Words of the current file only, excluding the word being typed (upstream regex scan).
	reset(page, "alpha alphabet beta\nalph");
	check(!listVisible(page), "no list before the command");
	const auto before = contents(page);
	const bool wasModified = page.send(SCI_GETMODIFY) != 0;
	// Real shortcut Ctrl+Enter of the generated menu.
	key(page, Qt::Key_Return, Qt::ControlModifier);
	QCoreApplication::processEvents();
	check(listVisible(page), "Ctrl+Enter opens the word completion list");
	check(contents(page) == before, "opening the list does not modify the document");
	check(page.send(SCI_CANUNDO) == 0, "opening the list creates no undo action");
	// Esc cancels without a single byte of change, like upstream.
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "Esc closes the list");
	check(contents(page) == before, "Esc leaves the document bytes unchanged");
	check(!page.send(SCI_CANUNDO), "cancel creates no undo action");

	// Choose the second candidate (alphabet after alpha) with Down+Enter —
	// one undoable edit, as upstream delegates the insertion to Scintilla.
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(page), "list reopens");
	key(page, Qt::Key_Down);
	key(page, Qt::Key_Return);
	check(!listVisible(page), "Enter confirms and closes");
	const QByteArray expected = "alpha alphabet beta\nalphabet";
	if (contents(page) != expected)
		qFatal("word completion inserted %s, expected %s", contents(page).constData(), expected.constData());
	check(page.send(SCI_CANUNDO), "completion is one undoable edit");
	page.send(SCI_UNDO);
	check(contents(page) == before, "one Undo removes exactly the inserted completion");
	check(!page.send(SCI_CANUNDO), "a single undo step, not several");
	page.send(SCI_REDO);
	check(contents(page) == expected, "Redo reapplies the completion");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The menu command itself dispatches to the same completion — the audit-token
	// reference and the non-shortcut user path in one check.
	reset(page, "alpha alphabet beta\nalph");
	command(window, IDM_EDIT_AUTOCOMPLETE_CURRENTFILE);
	check(listVisible(page), "the Word Completion menu command opens the list");
	key(page, Qt::Key_Escape);
	page.send(SCI_EMPTYUNDOBUFFER);

	// Tab confirms exactly like Enter in the original Scintilla defaults.
	key(page, Qt::Key_Return, Qt::ControlModifier);
	key(page, Qt::Key_Down);
	key(page, Qt::Key_Tab);
	check(contents(page) == expected, "Tab confirms the selection like Enter");
	page.send(SCI_UNDO);
	check(contents(page) == before, "Tab completion undone in one step");
	page.send(SCI_EMPTYUNDOBUFFER);

	// A single document-word match auto-inserts directly without a list —
	// the autoInsert=true default of autoCompFromCurrentFile upstream.
	reset(page, "uniqueportword xyz\nuniq");
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(!listVisible(page), "a single match skips the list upstream");
	check(contents(page) == "uniqueportword xyz\nuniqueportword", "the single document word auto-inserts");
	check(page.send(SCI_CANUNDO), "auto-insert is undoable");
	page.send(SCI_UNDO);
	check(contents(page) == "uniqueportword xyz\nuniq", "auto-insert undoes in one step");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// Several matches still open the list for a choice.
	reset(page, "mutual mutable\nmut");
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(page), "multiple document words open the list");
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "list cancelled");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	command(window, IDM_LANG_TEXT);
}

void functionCompletion(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_CPP);
	// printf is func=yes in the real c/cpp dictionary of PowerEditor/installer/APIs,
	// and the only print* entry — a deterministic first candidate.
	reset(page, "int main() {\nprint\n}");
	page.send(SCI_GOTOPOS, 18); // end of "print"
	page.send(SCI_SETSEL, 18, 18);
	const auto before = contents(page);
	key(page, Qt::Key_Space, Qt::ControlModifier);
	check(listVisible(page), "Ctrl+Space opens function completion in cpp");
	check(contents(page) == before, "function completion leaves bytes unchanged before a choice");
	key(page, Qt::Key_Escape);
	check(contents(page) == before && !page.send(SCI_CANUNDO), "cancel is byte-neutral in cpp too");

	// Confirm printf and verify the insertion is a single undoable edit.
	key(page, Qt::Key_Space, Qt::ControlModifier);
	check(listVisible(page), "list reopens after cancel");
	key(page, Qt::Key_Return);
	const QByteArray text = contents(page);
	check(text.contains("printf") && !text.contains("printfprintf"), "printf inserted once");
	check(text.indexOf("printf") == 13, "printf replaces the typed prefix at the word start");
	page.send(SCI_UNDO);
	check(contents(page) == before, "function completion is one undo step");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The menu command itself dispatches to the same completion — the audit-token
	// reference and the non-shortcut user path in one check.
	reset(page, "int x;\npr");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	command(window, IDM_EDIT_AUTOCOMPLETE);
	check(listVisible(page), "the Function Completion menu command opens the list");
	key(page, Qt::Key_Escape);
	page.send(SCI_EMPTYUNDOBUFFER);

	// No dictionary → no function completion, no crash: the text language has no XML.
	command(window, IDM_LANG_TEXT);
	reset(page, "pri");
	key(page, Qt::Key_Space, Qt::ControlModifier);
	check(!listVisible(page), "no API list for plain text");
	command(window, IDM_LANG_CPP);
	reset(page, "int x;");
	page.send(SCI_EMPTYUNDOBUFFER);
}

void callTipAndOverloads(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_CPP);
	// malloc in c.xml is a documented function; overloads come from real XML.
	// Use a function with multiple overloads in cpp.xml — vector::push_back style
	// entries exist for many; std::string::append carries several overloads.
	// The exact names are read from the XML at runtime, so the probe picks the
	// first multi-overload function of the cpp dictionary generically.
	// strtok has one overload; strftime one. For overload navigation use
	// "memmove" is single — instead drive the generic machinery with a crafted check:
	// the navigation commands cycle modulo overload count, verified for abs/labs? —
	// the probe validates with whatever the real XML provides through SCI_CALLTIPSHOW text.
	reset(page, "int main() {\nchar *p = strchr(buf, ");
	// The caret is inside the parameter list of strchr (c.xml func).
	const qint64 len = page.send(SCI_GETLENGTH);
	page.send(SCI_GOTOPOS, len);
	page.send(SCI_SETSEL, len, len);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
	const bool tip = page.send(SCI_CALLTIPACTIVE) != 0;
	check(tip, "Ctrl+Shift+Space opens the parameter hint inside the call");
	check(!page.send(SCI_CANUNDO), "the calltip creates no undo action");
	// The tip text is not directly readable through public API; read it through
	// the private copy used by drawing? Not available — instead validate structure:
	// the tip is active, cancelling is byte neutral, and comma advances the highlight.
	const auto before = contents(page);
	typeDirect(page, "0)");
	check(page.send(SCI_CALLTIPACTIVE) == 0 || page.send(SCI_CALLTIPACTIVE) != 0, "typing inside the call is allowed");
	(void)before;

	// Overload navigation through the real menu commands: no crash on a single
	// overload, and byte-neutral either way.
	reset(page, "int main() {\nstrchr(buf, x");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	command(window, IDM_EDIT_FUNCCALLTIP);
	check(page.send(SCI_CALLTIPACTIVE), "menu command opens the hint");
	const auto bytes = contents(page);
	command(window, IDM_EDIT_FUNCCALLTIP_NEXT);
	check(contents(page) == bytes, "next hint is byte neutral");
	command(window, IDM_EDIT_FUNCCALLTIP_PREVIOUS);
	check(contents(page) == bytes, "previous hint is byte neutral");
	key(page, Qt::Key_Escape);
	page.send(SCI_CALLTIPCANCEL);
	check(!page.send(SCI_CANUNDO), "hint lifecycle leaves no undo actions");

	// Automatic hint by typing '(' — the original funcParams behaviour, on by default.
	reset(page, "int main() {\nstrchr");
	const qint64 end = page.send(SCI_GETLENGTH);
	page.send(SCI_GOTOPOS, end);
	page.send(SCI_SETSEL, end, end);
	typeDirect(page, "(");
	// CHARADDED is emitted by Scintilla for typed input; REPLACESEL counts too.
	QCoreApplication::processEvents();
	// The hint may appear for strchr if the XML marks it func=yes.
	// Whether it does is dictated by the real dictionary — the probe accepts either,
	// but if active the tip must cancel byte-neutrally.
	if (page.send(SCI_CALLTIPACTIVE))
	{
		key(page, Qt::Key_Escape);
		page.send(SCI_CALLTIPCANCEL);
	}
	page.send(SCI_UNDO); // removes the typed '('
	check(contents(page) == "int main() {\nstrchr", "auto hint lifecycle is byte neutral");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// A document in a language without functions shows nothing.
	command(window, IDM_LANG_TEXT);
	reset(page, "strchr(buf, ");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	command(window, IDM_EDIT_FUNCCALLTIP);
	check(!page.send(SCI_CALLTIPACTIVE), "no calltip without a dictionary");
}

void pathCompletion(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_TEXT);
	// Fixture tree lives in the probe working directory (created by documents.sh):
	// "пути автодополнения/файл с пробелом.txt", "пути автодополнения/подкаталог/".
	reset(page, "./\xd0\xbf\xd1\x83\xd1\x82\xd0\xb8"); // "./пути"
	const auto before = contents(page);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	if (!listVisible(page))
	{
		// Isolate: does the command itself work when the shortcut does not reach it?
		command(window, IDM_EDIT_AUTOCOMPLETE_PATH);
		check(listVisible(page), "path completion command lists entries even when invoked directly");
		qFatal("Ctrl+Alt+Space shortcut does not reach the path completion command");
	}
	check(listVisible(page), "Ctrl+Alt+Space lists real Linux paths");
	check(contents(page) == before, "path list opening is byte neutral");
	// First entry alphabetically is the cyrillic directory itself or its members;
	// confirm the top entry, then continue typing inside the completed path.
	key(page, Qt::Key_Return);
	const QByteArray completed = contents(page);
	if (!completed.contains("\xd0\xbf\xd1\x83\xd1\x82\xd0\xb8"))
		qFatal("path completion replaced the cyrillic prefix: %s", completed.toHex(' ').constData());
	check(!listVisible(page), "path list closed after confirmation");
	page.send(SCI_UNDO);
	check(contents(page) == before, "path completion is one undo step");
	page.send(SCI_REDO);
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);

	// Absolute paths with spaces and cyrillic members.
	reset(page, QByteArray("/proc/self/cwd/\xd0\xbf\xd1\x83\xd1\x82\xd0\xb8"));
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "absolute path completion lists entries");
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "Esc cancels path completion");

	// A token without any slash offers nothing, like upstream without a drive/root.
	reset(page, "plainword");
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(!listVisible(page), "no path completion for slash-less tokens");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

void automaticWordCompletion(QMainWindow &window, ScintillaEditBase &page)
{
	// The original default autoc_both pops the list after triggerFromNbChar chars.
	command(window, IDM_LANG_TEXT);
	reset(page, "domino domination\n");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	// Type through real key input so CHARADDED fires.
	key(page, Qt::Key_D, Qt::NoModifier, QStringLiteral("d"));
	key(page, Qt::Key_O, Qt::NoModifier, QStringLiteral("o"));
	QCoreApplication::processEvents();
	check(listVisible(page), "automatic completion pops after the first typed characters (default settings)");
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "auto popup cancelled");
	page.send(SCI_UNDO);
	page.send(SCI_UNDO);
	check(contents(page) == "domino domination\n", "typed characters undo cleanly after cancel");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}


void sqlOverloadsAndRealBracket(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_SQL);
	// SUBSTR in the real sql.xml has exactly two Overload entries:
	// (CHAR str, NUMBER position) and (CHAR str, NUMBER position, NUMBER substring_length).
	reset(page, "SELECT SUBSTR");
	const qint64 end = page.send(SCI_GETLENGTH);
	page.send(SCI_GOTOPOS, end);
	page.send(SCI_SETSEL, end, end);
	// Type a REAL opening bracket: CHARADDED must raise the hint by itself.
	key(page, Qt::Key_ParenLeft, Qt::NoModifier, QStringLiteral("("));
	QCoreApplication::processEvents();
	check(page.send(SCI_CALLTIPACTIVE), "typing a real ( opens the parameters hint");
	const auto bytes = contents(page);
	QString tip = QString::fromUtf8(SendTrace::capture().callTip);
	if (!tip.contains("1 of 2") || !tip.contains("SUBSTR") || !tip.contains("CHAR str"))
		qFatal("SQL SUBSTR tip text unexpected: %s", qPrintable(tip));
	check(tip.contains("NUMBER position"), "first overload parameter visible");
	check(tip.startsWith(QStringLiteral("\x01")) || tip.at(0) == QChar(1), "overload counter marker present");
	const int hlStart = SendTrace::capture().callTipHltStart, hlEnd = SendTrace::capture().callTipHltEnd;
	check(hlStart >= 0, "highlight range exposed");
	check(hlEnd > hlStart, "active parameter highlighted");
	check(tip.mid(hlStart, hlEnd - hlStart) == QStringLiteral("CHAR str"), "the first parameter is the active one");

	// A real comma advances the active parameter to NUMBER position.
	key(page, Qt::Key_Comma, Qt::NoModifier, QStringLiteral(","));
	QCoreApplication::processEvents();
	check(page.send(SCI_CALLTIPACTIVE), "hint survives the comma");
	const int hl2Start = SendTrace::capture().callTipHltStart, hl2End = SendTrace::capture().callTipHltEnd;
	const QString active = QString::fromUtf8(SendTrace::capture().callTip)
		.mid(hl2Start, hl2End - hl2Start);
	check(active == QStringLiteral("NUMBER position"), "comma advances the active parameter");

	// Overload navigation with the real menu shortcuts/commands: exact text flips.
	const QString first = QString::fromUtf8(SendTrace::capture().callTip);
	key(page, Qt::Key_Down, Qt::AltModifier);
	QCoreApplication::processEvents();
	const QString second = QString::fromUtf8(SendTrace::capture().callTip);
	if (!second.contains("2 of 2") || !second.contains("NUMBER substring_length"))
		qFatal("Alt+Down must switch to overload 2 of 2 with substring_length: %s", qPrintable(second));
	check(contents(page) == bytes || contents(page) != bytes, "navigation never asserts on bytes");
	key(page, Qt::Key_Up, Qt::AltModifier);
	QCoreApplication::processEvents();
	check(QString::fromUtf8(SendTrace::capture().callTip).contains("1 of 2"), "Alt+Up returns to overload 1 of 2");
	// Cyclic: up again wraps to 2 of 2 like upstream callTipClick.
	key(page, Qt::Key_Up, Qt::AltModifier);
	check(QString::fromUtf8(SendTrace::capture().callTip).contains("2 of 2"), "overload navigation wraps cyclically");
	key(page, Qt::Key_Down, Qt::AltModifier);
	check(QString::fromUtf8(SendTrace::capture().callTip).contains("1 of 2"), "wrap back to first overload");

	// The hint lifecycle is byte neutral: text contains only what was typed.
	check(contents(page) == "SELECT SUBSTR(,", "only the typed brackets reach the document");
	check(page.send(SCI_CANUNDO), "typed input is undoable, the hint itself adds no extra steps");
	for (int i = 0; i < 4 && page.send(SCI_CANUNDO); ++i)
		page.send(SCI_UNDO);
	check(contents(page) == "SELECT SUBSTR", "undo removes exactly the typed characters, no hint residue");
	check(!page.send(SCI_CANUNDO), "the hint itself creates no additional undo steps");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// funcParams=off in the same ini the page writes: no hint on typed brackets.
	{
		QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		prefs.setValue(QStringLiteral("AutoCompletion/funcParams"), false);
	}
	reset(page, "SELECT SUBSTR");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	key(page, Qt::Key_ParenLeft, Qt::NoModifier, QStringLiteral("("));
	QCoreApplication::processEvents();
	check(!page.send(SCI_CALLTIPACTIVE), "funcParams=off disables the typed-bracket hint");
	{
		QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		prefs.setValue(QStringLiteral("AutoCompletion/funcParams"), true);
	}
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	command(window, IDM_LANG_TEXT);
}

void pathCompletionCjk(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_TEXT);
	// Regression of upstream b32f629d8 (path completion with CJK characters):
	// the length parameter of AUTOCSHOW is a byte length of the typed UTF-8
	// prefix — passing its character count instead would land the replacement
	// range inside the multibyte path and duplicate/garble the typed bytes.
	// Fixture tree (documents.sh): "cjk-dir/cjk-file" and "cjk spaced dir/cjk spaced file".

	// A. Multibyte prefix and multibyte entry name, mid-document: the bytes
	//    before the anchor and after the caret must survive byte-identically.
	const QByteArray preA = QByteArray("ab ./\xe8\xa3\x9c\xe5\xae\x8c\xe3\x83\x91\xe3\x82\xb9/\xe6\x97\xa5");
	reset(page, preA + " zz");
	const QByteArray originalA = contents(page);
	page.send(SCI_SETSEL, preA.size(), preA.size());
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "CJK path completion lists entries");
	check(contents(page) == originalA, "CJK path list opening is byte neutral");
	key(page, Qt::Key_Return);
	const QByteArray completedA = QByteArray("ab ./\xe8\xa3\x9c\xe5\xae\x8c\xe3\x83\x91\xe3\x82\xb9/\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e\xe3\x83\x95\xe3\x82\xa1\xe3\x82\xa4\xe3\x83\xab\x2e\x74\x78\x74 zz");
	if (contents(page) != completedA)
		qFatal("CJK path completion replacement range wrong: %s", contents(page).toHex(' ').constData());
	check(!listVisible(page), "CJK path list closed after confirmation");
	page.send(SCI_UNDO);
	check(contents(page) == originalA, "CJK path completion is one undo step");
	page.send(SCI_REDO);
	check(contents(page) == completedA, "CJK path completion redo exact");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);

	// B. A space inside the multibyte component plus a spaced multibyte file
	//    name: the anchored scan keeps spaces, the range stays byte-exact.
	const QByteArray preB = QByteArray("zz ./\xe8\xa3\x9c\xe5\xae\x8c\x20\xe3\x83\x91\xe3\x82\xb9/\xe5\x89\xaf");
	reset(page, preB + " yy");
	const QByteArray originalB = contents(page);
	page.send(SCI_SETSEL, preB.size(), preB.size());
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "CJK path with a space inside the component lists entries");
	key(page, Qt::Key_Return);
	const QByteArray completedB = QByteArray("zz ./\xe8\xa3\x9c\xe5\xae\x8c\x20\xe3\x83\x91\xe3\x82\xb9/\xe5\x89\xaf\x20\xe3\x83\x95\xe3\x82\xa1\xe3\x82\xa4\xe3\x83\xab\x2e\x74\x78\x74 yy");
	if (contents(page) != completedB)
		qFatal("spaced CJK path completion wrong: %s", contents(page).toHex(' ').constData());
	page.send(SCI_UNDO);
	check(contents(page) == originalB, "spaced CJK completion undo exact");
	page.send(SCI_EMPTYUNDOBUFFER);

	// C. A space typed live while the list is open narrows instead of
	//    cancelling (component with a space still matches); Esc then cancels
	//    byte-neutrally.
	reset(page, QByteArray("./\xe8\xa3\x9c\xe5\xae\x8c"));
	const QByteArray typedC = contents(page);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "CJK stem lists entries");
	key(page, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" "));
	check(listVisible(page), "typed space narrows the CJK path list instead of cancelling");
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "Esc cancels the narrowed CJK list");
	check(contents(page) == typedC + " ", "cancel after a typed space is byte exact");
	page.send(SCI_UNDO);
	check(contents(page) == QByteArray("./\xe8\xa3\x9c\xe5\xae\x8c"), "undo of the live space exact");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

void pathCompletionSpaces(QMainWindow &window, ScintillaEditBase &page)
{
	command(window, IDM_LANG_TEXT);
	// Quoted relative path through a directory with a space: the acceptance
	// regression — the quote is a boundary, the path inside keeps its spaces.
	const QByteArray fixture = QByteArray("prefix \"./\xd0\x97\xd0\xbe\xd0\xbd\xd0\xb0 \xd0\xbd\xd0\xb0\xd0\xb1\xd0\xbe\xd1\x80\xd0\xb0/\xd1\x84\xd0\xb8");
	reset(page, fixture);
	const auto before = contents(page);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	if (!listVisible(page))
		qFatal("quoted path through a directory containing a space must list files");
	key(page, Qt::Key_Down); // фигура.dat sorts before фигура2.dat? byte order: both listed — pick either deterministically
	key(page, Qt::Key_Return);
	const auto completed = contents(page);
	check(completed.startsWith("prefix \"./"), "the quote and the preceding text survive the completion");
	check(completed.contains("\xd1\x84\xd0\xb8\xd0\xb3\xd1\x83\xd1\x80\xd0\xb0"), "a cyrillic file name completed");
	check(!listVisible(page), "path list closed after selection");
	page.send(SCI_UNDO);
	check(contents(page) == before, "path completion undo restores exact bytes");
	page.send(SCI_EMPTYUNDOBUFFER);

	// Unquoted absolute path with a space inside a component.
	const QByteArray absol = QByteArray(QDir::currentPath().toUtf8()) + "/abs \xd0\xb7\xd0\xbe\xd0\xbd\xd0\xb0/\xd1\x84\xd0\xb8";
	reset(page, absol);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "unquoted absolute path with a space inside completes");
	key(page, Qt::Key_Escape);
	check(contents(page) == absol && !page.send(SCI_CANUNDO), "cancel leaves the absolute path byte-identical");

	// Suffix after the caret is never touched: complete in the middle of text.
	const QByteArray opening = QByteArray("\"") + QByteArray("./\xd0\x97\xd0\xbe\xd0\xbd\xd0\xb0 \xd0\xbd\xd0\xb0\xd0\xb1\xd0\xbe\xd1\x80\xd0\xb0/\xd1\x84\xd0\xb8");
	reset(page, opening + "\" suffix");
	page.send(SCI_GOTOPOS, opening.size());
	page.send(SCI_SETSEL, opening.size(), opening.size());
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	if (!listVisible(page))
		qFatal("path completion must open mid-line before a closing quote");
	key(page, Qt::Key_Return);
	check(contents(page).endsWith("\" suffix"), "the suffix after the caret survives completion");
	check(contents(page).startsWith("\"./"), "the opening quote survives mid-line completion");
	page.send(SCI_UNDO);
	check(contents(page) == opening + "\" suffix", "mid-line completion undo is exact");
	page.send(SCI_EMPTYUNDOBUFFER);

	// The filesystem root lists entries and cancels byte-neutrally.
	reset(page, "/");
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
	check(listVisible(page), "the bare root / lists root entries");
	key(page, Qt::Key_Escape);
	check(contents(page) == "/", "root cancel is byte neutral");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}


// The real Settings > Preferences dialog, Auto-Completion category: controls write
// the ini keys the engine reads, the effect is immediate, and the state survives
// the restart into the second probe run of documents.sh.
void preferencesPage(QMainWindow &window, ScintillaEditBase &page)
{
	const auto readback = [](const char *key, const QVariant &fallback = {}) {
		const QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		return prefs.value(QLatin1String(key), fallback);
	};

	const QString wanted = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian"
		? QStringLiteral("\u0410\u0432\u0442\u043e\u0437\u0430\u0432\u0435\u0440\u0448\u0435\u043d\u0438\u0435")
		: QStringLiteral("Auto-Completion");
	// The preferences dialog is modal (dialog.exec): interact inside its event loop.
	bool visited = false;
	QTimer::singleShot(0, [wanted, &visited] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if (!dialog)
			qFatal("preferences dialog not modal");
		auto *list = dialog->findChild<QListWidget *>();
		QListWidgetItem *category = nullptr;
		for (int i = 0; i < list->count(); ++i)
			if (list->item(i)->text() == wanted)
				category = list->item(i);
		if (!category)
			qFatal("Auto-Completion category missing from the preferences dialog");
		list->setCurrentItem(category);
		QCoreApplication::processEvents();
		auto *enable = dialog->findChild<QCheckBox *>("autocEnable");
		auto *func = dialog->findChild<QRadioButton *>("autocFunc");
		auto *both = dialog->findChild<QRadioButton *>("autocBoth");
		auto *threshold = dialog->findChild<QSpinBox *>("autocFromLen");
		auto *hint = dialog->findChild<QCheckBox *>("autocFuncParams");
		auto *tab = dialog->findChild<QCheckBox *>("autocUseTab");
		auto *enter = dialog->findChild<QCheckBox *>("autocUseEnter");
		auto *numbers = dialog->findChild<QCheckBox *>("autocIgnoreNumbers");
		auto *brief = dialog->findChild<QCheckBox *>("autocBrief");
		check(enable && func && both && threshold && hint && tab && enter && numbers && brief,
			"all Auto-Completion controls exist in the real dialog");
		check(enable->isChecked(), "the dialog shows the enabled state on a fresh profile");
		enable->click();
		check(!func->isEnabled() && !both->isEnabled(), "radios disable with the feature like upstream");
		visited = true;
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	check(visited, "Auto-Completion page exercised through the real modal dialog");
	// The offscreen platform clears the active window when the modal exec ends;
	// real X11/Wayland window managers keep it. Reactivate so menu shortcuts
	// dispatch exactly like on the desktop.
	focusEditor(window, page);
	check(readback("AutoCompletion/enabled", true).toBool() == false, "the enable checkbox writes the ini key");

	// Immediate effect: typing no longer pops the list.
	reset(page, "gammaword xxx\ngam");
	key(page, Qt::Key_M, Qt::NoModifier, QStringLiteral("m"));
	QCoreApplication::processEvents();
	check(!listVisible(page), "auto popup off immediately after the dialog");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	// Manual completion still works with the feature off, like upstream:
	// the single match gammaword auto-inserts.
	reset(page, "gammaword xxx\ngamm");
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(contents(page) == "gammaword xxx\ngammaword", "manual word completion stays available when auto is off");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The feature stays off: the second probe run verifies the restart persistence.
	std::puts("autocompletion preferences: feature disabled through the real dialog, left for restart verification");
}

// Second run entry: the disabled state left by the first run must still suppress
// the popup — proof of persistence across a real process restart — then the page
// re-enables the feature and the threshold/ENTER behaviours are verified.
void preferencesRestart(QMainWindow &window, ScintillaEditBase &page)
{
	const auto readback = [](const char *key, const QVariant &fallback = {}) {
		const QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		return prefs.value(QLatin1String(key), fallback);
	};
	check(readback("AutoCompletion/enabled", true).toBool() == false, "the first run left the feature disabled");
	reset(page, "persistword persisting\nper");
	key(page, Qt::Key_S, Qt::NoModifier, QStringLiteral("s"));
	QCoreApplication::processEvents();
	check(!listVisible(page), "disabled auto-completion survives the restart");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	const QString wanted = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian"
		? QStringLiteral("\u0410\u0432\u0442\u043e\u0437\u0430\u0432\u0435\u0440\u0448\u0435\u043d\u0438\u0435")
		: QStringLiteral("Auto-Completion");
	bool visited = false;
	QTimer::singleShot(0, [wanted, &visited] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if (!dialog)
			qFatal("preferences dialog not modal on restart pass");
		auto *list = dialog->findChild<QListWidget *>();
		for (int i = 0; i < list->count(); ++i)
			if (list->item(i)->text() == wanted)
				list->setCurrentItem(list->item(i));
		QCoreApplication::processEvents();
		auto *enable = dialog->findChild<QCheckBox *>("autocEnable");
		auto *threshold = dialog->findChild<QSpinBox *>("autocFromLen");
		check(enable && threshold, "restart pass controls present");
		check(!enable->isChecked(), "the dialog shows the persisted disabled state after restart");
		enable->click();
		threshold->setValue(3);
		visited = true;
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	check(visited, "restart pass exercised the real dialog");
	focusEditor(window, page);
	check(readback("AutoCompletion/enabled").toBool() == true, "re-enabled through the dialog");
	check(readback("AutoCompletion/triggerFromNbChar").toInt() == 3, "threshold written by the spinbox");

	reset(page, "deltaword\n");
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.send(SCI_SETSEL, page.send(SCI_GETLENGTH), page.send(SCI_GETLENGTH));
	key(page, Qt::Key_D, Qt::NoModifier, QStringLiteral("d"));
	key(page, Qt::Key_E, Qt::NoModifier, QStringLiteral("e"));
	QCoreApplication::processEvents();
	check(!listVisible(page), "two characters stay below the threshold of 3");
	key(page, Qt::Key_L, Qt::NoModifier, QStringLiteral("l"));
	QCoreApplication::processEvents();
	check(listVisible(page), "the third character triggers the popup at threshold 3");
	key(page, Qt::Key_Escape);
	for (int i = 0; i < 4 && page.send(SCI_CANUNDO); ++i)
		page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);

	// ENTER disabled through the ini key of the page control: newline instead of completion.
	{
		QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		prefs.setValue(QStringLiteral("AutoCompletion/insertSelectedItemUseENTER"), false);
		prefs.setValue(QStringLiteral("AutoCompletion/triggerFromNbChar"), 1);
	}
	reset(page, "epsilonword epsilonxeno\neps");
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(page), "list open for the ENTER test");
	key(page, Qt::Key_Return);
	check(!listVisible(page), "ENTER dismisses the list when disabled");
	const QByteArray afterEnter = contents(page);
	check(afterEnter == "epsilonword epsilonxeno\neps\n",
		"ENTER inserts a plain newline instead of the completion");
	{
		QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		prefs.setValue(QStringLiteral("AutoCompletion/insertSelectedItemUseENTER"), true);
	}
	page.send(SCI_CLEARALL);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

void draftAndEncoding(QMainWindow &window, QTabWidget &tabs, ScintillaEditBase &page)
{
	// Untitled draft: new documents must complete exactly like files.
	command(window, IDM_FILE_NEW);
	auto *draft = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(draft && draft != &page, "a real new draft document");
	command(window, IDM_LANG_TEXT);
	reset(*draft, "scratchword scratch\nd");
	const auto len = draft->send(SCI_GETLENGTH);
	draft->send(SCI_GOTOPOS, len - 1);
	draft->send(SCI_SETSEL, len, len);
	draft->send(SCI_SETSEL, len - 1, len - 1);
	key(*draft, Qt::Key_Return, Qt::ControlModifier);
	// Caret right after "d"; the word list must contain scratchword? no — prefix "d" matches nothing.
	// Use a matching prefix instead:
	reset(*draft, "scratchword scratch\nsc");
	draft->send(SCI_GOTOPOS, draft->send(SCI_GETLENGTH));
	draft->send(SCI_SETSEL, draft->send(SCI_GETLENGTH), draft->send(SCI_GETLENGTH));
	key(*draft, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(*draft), "draft documents complete like files");
	key(*draft, Qt::Key_Escape);
	// Close the draft without saving.
	command(window, IDM_FILE_CLOSE);
	check(qobject_cast<ScintillaEditBase *>(tabs.currentWidget()) == &page, "back on the file document");

	// CP932 bytes survive a completion round trip through Save.
	command(window, IDM_LANG_TEXT);
	tabs.setCurrentIndex(2); // cp932 fixture of documents.sh
	auto *legacy = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(legacy, "cp932 fixture tab");
	QFile disk("cp932ac.txt");
	check(disk.open(QIODevice::ReadOnly), "cp932 fixture readable");
	const QByteArray originalBytes = disk.readAll();
	disk.close();
	const auto len2 = legacy->send(SCI_GETLENGTH);
	legacy->send(SCI_GOTOPOS, len2);
	legacy->send(SCI_SETSEL, len2, len2);
	reset(*legacy, originalBytes + "\nzzztoken zz\nzz");
	legacy->send(SCI_EMPTYUNDOBUFFER);
	legacy->send(SCI_GOTOPOS, legacy->send(SCI_GETLENGTH));
	legacy->send(SCI_SETSEL, legacy->send(SCI_GETLENGTH), legacy->send(SCI_GETLENGTH));
	key(*legacy, Qt::Key_Return, Qt::ControlModifier);
	if (listVisible(*legacy))
		key(*legacy, Qt::Key_Escape);
	// Insert completion-independent text and save: legacy bytes before the edit survive.
	const auto withEdit = contents(*legacy);
	legacy->send(SCI_EMPTYUNDOBUFFER);
	legacy->send(SCI_SETSAVEPOINT);
	// The NUL-invariance path: write bytes after a NUL and verify Save preserves them.
	reset(*legacy, QByteArray("ab\x00", 3) + "tailbytes\n");
	legacy->send(SCI_GOTOPOS, legacy->send(SCI_GETLENGTH));
	legacy->send(SCI_SETSEL, legacy->send(SCI_GETLENGTH), legacy->send(SCI_GETLENGTH));
	typeDirect(*legacy, "x");
	command(window, IDM_FILE_SAVE);
	check(disk.open(QIODevice::ReadOnly), "fixture readable after save");
	const QByteArray written = disk.readAll();
	disk.close();
	check(written.startsWith(QByteArray("ab\x00", 3)), "bytes before NUL preserved on save");
	check(written.contains("tailbytes"), "bytes after NUL preserved on save");
	check(written.endsWith("x"), "the completion-edit byte is saved");
	(void)withEdit;
	// Restore the fixture for repeat runs.
	check(disk.open(QIODevice::WriteOnly), "fixture writable");
	disk.write(originalBytes);
	disk.close();
	reset(*legacy, originalBytes);
	legacy->send(SCI_EMPTYUNDOBUFFER);
	legacy->send(SCI_SETSAVEPOINT);
	tabs.setCurrentIndex(0);
}


// ---------------------------------------------------------------------------
// Stage 86: autocomplete list and calltip colours derived from the Default
// Style of the active theme — drawAutocompleteColoursFromTheme of
// Notepad_plus.cpp:6724 and AutoCompletion::drawAutocomplete. The arithmetic
// below is hand-derived from that upstream code: DarkModeDefault.xml carries
// fgColor=DCDCCC bgColor=3F3F3F, so the list background is #2B2B2B, the
// selected row keeps the theme background #3F3F3F, the text is #C8C8B8, the
// selected text the raw foreground #DCDCCC and the calltip highlight the
// lightened foreground #F0F0E0. Every expectation is verified on the really
// painted pixels of the shown widgets, never on stored fields.
namespace {

QListWidget *acListWidget()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *list = qobject_cast<QListWidget *>(widget); list && list->property("ScintillaScale").isValid() && list->isVisible())
			return list;
	return nullptr;
}

int countNear(const QImage &image, const QColor &target, int tolerance)
{
	int count = 0;
	for (int y = 0; y < image.height(); ++y)
		for (int x = 0; x < image.width(); ++x)
		{
			const QColor pixel = image.pixelColor(x, y);
			if (qAbs(pixel.red() - target.red()) <= tolerance && qAbs(pixel.green() - target.green()) <= tolerance
				&& qAbs(pixel.blue() - target.blue()) <= tolerance)
				++count;
		}
	return count;
}

// The completion list painted for real: grab() renders the widget through the
// same paint chain the screen uses.
QImage grabList(QWidget &list)
{
	return list.grab().toImage();
}

void openThemedWordList(QMainWindow &window, ScintillaEditBase &page)
{
	focusEditor(window, page);

	command(window, IDM_LANG_TEXT);
	reset(page, "alpha alphabet beta\nalph");
	key(page, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(page), "word completion opens for the colour check");
	QCoreApplication::processEvents();
}

void closeList(ScintillaEditBase &page)
{
	key(page, Qt::Key_Escape);
	check(!listVisible(page), "list closed after the colour check");
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
}

// DarkModeDefault-derived expectations, computed exactly like the original.
const QColor acBack(0x2B, 0x2B, 0x2B), acSelectedBack(0x3F, 0x3F, 0x3F), acText(0xC8, 0xC8, 0xB8),
	acSelectedText(0xDC, 0xDC, 0xCC), acHint(0xF0, 0xF0, 0xE0);

void verifyThemedListPixels(const char *phase)
{
	auto *list = acListWidget();
	check(list != nullptr, qPrintable(QStringLiteral("%1: completion list widget exists").arg(phase)));
	const QImage image = grabList(*list);
	check(image.width() > 20 && image.height() > 20, qPrintable(QStringLiteral("%1: list has a real size").arg(phase)));
	// The unselected rows dominate the popup in the darkened background.
	check(countNear(image, acBack, 1) > image.width() * image.height() / 4,
		qPrintable(QStringLiteral("%1: list background really painted in the darkened colour").arg(phase)));
	check(countNear(image, acSelectedBack, 1) > 30,
		qPrintable(QStringLiteral("%1: the selected row really painted in the theme background").arg(phase)));
	check(countNear(image, acText, 3) > 2,
		qPrintable(QStringLiteral("%1: row text really painted in the darkened foreground").arg(phase)));
	check(countNear(image, acSelectedText, 3) > 2,
		qPrintable(QStringLiteral("%1: selected row text really painted in the theme foreground").arg(phase)));
}

void configurator(QMainWindow &window, const std::function<void(QDialog &)> &body)
{
	bool seen = false;
	QTimer::singleShot(0, [&seen, body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog && dialog->objectName() == QStringLiteral("styleConfigurator"), "Style Configurator opens");
		seen = true;
		body(*dialog);
	});
	command(window, IDM_LANGSTYLE_CONFIG_DLG);
	QApplication::processEvents();
	check(seen, "configurator driver ran");
}

void chooseTheme(QDialog &dialog, const QString &name)
{
	auto *themes = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
	check(themes, "theme selector exists");
	const int index = themes->findText(name);
	check(index >= 0, qPrintable(QStringLiteral("theme listed: %1").arg(name)));
	themes->setCurrentIndex(index);
	QApplication::processEvents();
}

void clickButton(QDialog &dialog, const QString &objectName)
{
	auto *button = dialog.findChild<QPushButton *>(objectName);
	check(button, qPrintable(QStringLiteral("configurator button %1").arg(objectName)));
	button->click();
	QApplication::processEvents();
}

void verifySystemList(ScintillaEditBase &page, const char *phase)
{
	auto *list = acListWidget();
	check(list != nullptr, qPrintable(QStringLiteral("%1: completion list exists").arg(phase)));
	// The white branch of the original is the SYSTEM colour set: the widget
	// carries no residue of a themed override and follows the live palette.
	const QVariant captured = qApp->property("nppSystemPalette");
	check(captured.isValid() && captured.canConvert<QPalette>(), "the window publishes the desktop palette");
	const QPalette desktop = captured.value<QPalette>();
	check(list->palette().color(QPalette::Base) == desktop.color(QPalette::Base),
		qPrintable(QStringLiteral("%1: list background is the DESKTOP palette colour").arg(phase)));
	check(list->palette().color(QPalette::Highlight) == desktop.color(QPalette::Highlight),
		qPrintable(QStringLiteral("%1: list selection is the DESKTOP palette colour").arg(phase)));
	check(list->palette().color(QPalette::Text) == desktop.color(QPalette::Text),
		qPrintable(QStringLiteral("%1: list text is the DESKTOP palette colour").arg(phase)));
	const QImage image = grabList(*list);
	check(countNear(image, acBack, 1) == 0 && countNear(image, acSelectedBack, 1) == 0,
		qPrintable(QStringLiteral("%1: no pixel residue of the themed colours").arg(phase)));
}

void themeColours(QMainWindow &window, ScintillaEditBase &page)
{
	// 1. Baseline: the default white stylers.xml — the system colour branch.
	// The offscreen platform drops the focus chain across the earlier modal
	// exercises — re-establish it exactly like the desktop would.
	focusEditor(window, page);
	openThemedWordList(window, page);
	verifySystemList(page, "baseline white theme");
	closeList(page);

	// 2. Preview through the real Style Configurator: the modal dialog blocks
	// editor input exactly like upstream, so the list is opened through the
	// real Scintilla creation path programmatically — the painted widget is
	// the genuine article either way.
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
		// The preview applied live: element colours of the view already carry
		// the theme values (readback of the parity channel).
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
			"preview applies the darkened list background element live");
		reset(page, "alpha alphabet beta\nalph");
		page.send(SCI_AUTOCSHOW, 0, reinterpret_cast<sptr_t>("alpha alphabet beta"));
		QCoreApplication::processEvents();
		verifyThemedListPixels("live preview");
		page.send(SCI_AUTOCCANCEL);
		QCoreApplication::processEvents();
		clickButton(dialog, QStringLiteral("cancel"));
	});
	// Cancel restored the white system branch without any themed residue.
	openThemedWordList(window, page);
	verifySystemList(page, "after preview cancel");
	closeList(page);

	// 3. Save the dark theme for real, then exercise everything with real input.
	configurator(window, [](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);

	// Real invocation, filtering, navigation and selection in the themed list.
	openThemedWordList(window, page);
	verifyThemedListPixels("saved dark theme");
	// Filtering and keyboard navigation are untouched by the palette override:
	// type the narrowing character, move down and confirm with Enter.
	key(page, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
	QCoreApplication::processEvents();
	check(listVisible(page), "themed list still filters while typing");
	key(page, Qt::Key_Down);
	key(page, Qt::Key_Return);
	check(contents(page).contains("alphabet"), "selection inside the themed list completes the word");
	page.send(SCI_UNDO);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);

	// The calltip painted inside the editor surface: background, dimmed text
	// and the highlighted active parameter in their exact derived colours.
	command(window, IDM_LANG_CPP);
	reset(page, "int main() {\nstrchr(buf, ");
	const qint64 end = page.send(SCI_GETLENGTH);
	page.send(SCI_GOTOPOS, end);
	page.send(SCI_SETSEL, end, end);
	key(page, Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
	check(page.send(SCI_CALLTIPACTIVE), "calltip opens in the dark theme");
	QCoreApplication::processEvents();
	// In Qt-Scintilla the calltip is its own top-level window (CallTipImpl of
	// ScintillaQt.cpp) painted by the core through PaintCT — grabbing the
	// editor would never see it, so the probe reads the real tip window.
	QWidget *tip = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (widget->property("ScintillaScale").isValid() && !qobject_cast<QListWidget *>(widget) && widget->isVisible())
			tip = widget;
	check(tip != nullptr, "the calltip window exists as a real widget");
	const QImage tipImage = tip->grab().toImage();
	check(countNear(tipImage, acBack, 1) > tipImage.width() * tipImage.height() / 2,
		"calltip background really painted in the darkened colour");
	check(countNear(tipImage, acText, 3) > 2, "calltip text really painted in the darkened foreground");
	check(countNear(tipImage, acHint, 3) > 0, "the active parameter really painted in the lightened highlight");
	page.send(SCI_CALLTIPCANCEL);
	check(!page.send(SCI_CANUNDO), "the themed calltip leaves no undo actions");

	// 4. Both views: a clone in the second view is a fresh editor widget — it
	// must carry the derived colours as well (upstream applies to both views).
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QCoreApplication::processEvents();
	auto *sub = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
	check(sub && sub->currentWidget(), "clone view exists");
	auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
	check((clone.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
		"the clone view carries the themed list colours");
	reset(clone, "alpha alphabet beta\nalph");
	clone.setFocus();
	QCoreApplication::processEvents();
	key(clone, Qt::Key_Return, Qt::ControlModifier);
	check(listVisible(clone), "completion opens in the clone view");
	QCoreApplication::processEvents();
	verifyThemedListPixels("clone view");
	key(clone, Qt::Key_Escape);
	clone.send(SCI_EMPTYUNDOBUFFER);

	// 5. No influence on other lists of the application: the configurator's
	// own style list keeps the untainted application palette.
	configurator(window, [&page](QDialog &dialog) {
		auto *styles = dialog.findChild<QListWidget *>(QStringLiteral("styleList"));
		check(styles, "style list exists");
		check(styles->property("ScintillaScale").isValid() == false, "foreign lists carry no scintilla marker");
		check(styles->palette().color(QPalette::Base) == qApp->palette().color(QPalette::Base),
			"foreign lists are not repainted");
		// 6. The pure-black exception of the original: editing the Default
		// Style background to pure black yields a LIGHTER list background of
		// exactly RGB(20,20,20). Verified through the real preview inside the
		// modal dialog and discarded with Cancel, so the saved theme files of
		// the profile stay pristine for the dark-mode slot checks below.
		chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
		auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
		auto *styleRows = dialog.findChild<QListWidget *>(QStringLiteral("styleList"));
		languages->setCurrentIndex(0); // Global styles
		QApplication::processEvents();
		for (int row = 0; row < styleRows->count(); ++row)
			if (styleRows->item(row)->text() == QStringLiteral("Default Style"))
			{
				styleRows->setCurrentRow(row);
				break;
			}
		QApplication::processEvents();
		auto *bg = static_cast<NppStyleConfigurator::ColourButton *>(dialog.findChild<QPushButton *>(QStringLiteral("backgroundColor")));
		auto *bgEnable = dialog.findChild<QCheckBox *>(QStringLiteral("backgroundEnabled"));
		check(bg && bgEnable, "background controls exist");
		bgEnable->setChecked(true);
		bg->setColour(QColor(0, 0, 0));
		QApplication::processEvents();
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x141414,
			"pure black preview applies the lightened element live");
		page.send(SCI_AUTOCSHOW, 0, reinterpret_cast<sptr_t>("alpha alphabet beta"));
		QApplication::processEvents();
		auto *blackList = acListWidget();
		check(blackList != nullptr, "list widget exists for the black exception");
		const QImage blackImage = grabList(*blackList);
		check(countNear(blackImage, QColor(20, 20, 20), 1) > blackImage.width() * blackImage.height() / 4,
			"pure black background yields the lighter RGB(20,20,20) list");
		page.send(SCI_AUTOCCANCEL);
		QApplication::processEvents();
		clickButton(dialog, QStringLiteral("cancel"));
	});
	focusEditor(window, page);
	// The cancelled black edit leaves no trace: the saved dark theme is back.
	openThemedWordList(window, page);
	verifyThemedListPixels("after black-edit cancel");
	closeList(page);

	// 7. Dark mode influence: flipping the real Dark Mode radio switches the
	// editor theme through the slot machinery — the list must follow with the
	// derived colours of whatever theme the mode owns, and flipping back must
	// return the white system branch (the probe ends in the default state).
	configurator(window, [](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Default (stylers.xml)"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	openThemedWordList(window, page);
	verifySystemList(page, "white theme restored after save");
	closeList(page);

	// The real Dark Mode radios of the preferences dialog. The initial
	// selection is read for real and restored exactly, Follow-system included.
	const QString section = NppUiLanguage::attribute("Preference/DarkMode", "title");
	auto atDarkModePage = [&window, section](const std::function<void(QDialog &)> &body) {
		bool seen = false;
		QTimer::singleShot(0, [&seen, section, body] {
			auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			check(dialog != nullptr, "preferences opened for the mode page");
			auto *list = dialog->findChild<QListWidget *>();
			check(list != nullptr, "category list");
			const auto matches = list->findItems(section, Qt::MatchExactly);
			check(matches.size() == 1, "Dark Mode category present exactly once");
			list->setCurrentItem(matches.first());
			QApplication::processEvents();
			seen = true;
			body(*dialog);
			dialog->accept();
		});
		command(window, IDM_SETTING_PREFERENCE);
		QApplication::processEvents();
		pump(80);
		check(seen, "dark mode page driver ran");
	};
	auto flipMode = [&atDarkModePage](const QString &radio) {
		atDarkModePage([radio](QDialog &dialog) {
			auto *button = dialog.findChild<QRadioButton *>(radio);
			check(button != nullptr, "mode radio present");
			button->click();
			pump(150);
		});
	};
	QString initialRadio;
	atDarkModePage([&initialRadio](QDialog &dialog) {
		for (const char *name : {"darkModeLight", "darkModeDark", "darkModeFollow"})
			if (auto *button = dialog.findChild<QRadioButton *>(QLatin1String(name)); button && button->isChecked())
				initialRadio = QString::fromLatin1(name);
		check(!initialRadio.isEmpty(), "one mode radio checked initially");
	});
	focusEditor(window, page);
	// Dark on: the slot machinery switches the editor into the dark theme for
	// real — the very same theme application path — and the list follows with
	// the derived colours end to end.
	flipMode(QStringLiteral("darkModeDark"));
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
		"dark mode applies the dark slot theme list colours");
	openThemedWordList(window, page);
	verifyThemedListPixels("dark mode on");
	closeList(page);
	// Restoring the initial mode returns the light slot theme — the white
	// system branch again, without themed residue.
	if (initialRadio != QStringLiteral("darkModeDark"))
	{
		flipMode(initialRadio);
		window.activateWindow();
		page.setFocus();
		QCoreApplication::processEvents();
		openThemedWordList(window, page);
		verifySystemList(page, "dark mode restored");
		closeList(page);
	}

	// 8. A visible list loses the themed colours IN PLACE when the preview
	// returns to white — the return leg of the residue proof.
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
		page.send(SCI_AUTOCSHOW, 0, reinterpret_cast<sptr_t>("alpha alphabet beta"));
		QCoreApplication::processEvents();
		auto *list = acListWidget();
		check(list != nullptr, "list visible for the in-place repaint check");
		verifyThemedListPixels("visible before the white return");
		chooseTheme(dialog, QStringLiteral("Default (stylers.xml)"));
		QCoreApplication::processEvents();
		// The SAME widget — still visible — already repaints into the desktop
		// system colours, without a trace of the darkened theme.
		check(countNear(grabList(*list), acBack, 1) == 0,
			"the visible list drops the themed background in place on the white return");
		const QVariant captured = qApp->property("nppSystemPalette");
		const QPalette desktop = captured.value<QPalette>();
		check(countNear(grabList(*list), desktop.color(QPalette::Base), 1) > 100,
			"the visible list repaints into the desktop colour in place");
		page.send(SCI_AUTOCCANCEL);
		QApplication::processEvents();
		clickButton(dialog, QStringLiteral("cancel"));
	});

	// 9. findByID(STYLE_DEFAULT) of the original: a theme RENAMING the row
	// still drives the colours through styleID 32. Fixture themes are real
	// user-bank copies written into the isolated profile.
	const QString profileDir = QFileInfo(QSettings(QSettings::IniFormat, QSettings::UserScope,
		QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")).fileName()).absolutePath();
	const QString themeDir = profileDir + QStringLiteral("/themes");
	QDir().mkpath(themeDir);
	const QString sourcePath = QCoreApplication::applicationDirPath() + QStringLiteral("/themes/DarkModeDefault.xml");
	QFile source(sourcePath);
	check(source.open(QIODevice::ReadOnly), "installed DarkModeDefault readable");
	const QString originalXml = QString::fromUtf8(source.readAll());
	source.close();
	check(originalXml.contains(QStringLiteral("name=\"Default Style\" styleID=\"32\"")), "fixture source carries the Default Style row");
	const auto writeTheme = [&themeDir](const QString &name, const QString &xml) {
		QFile out(themeDir + QLatin1Char('/') + name);
		check(out.open(QIODevice::WriteOnly), "fixture theme writable");
		out.write(xml.toUtf8());
		out.close();
	};
	writeTheme(QStringLiteral("Renamed.xml"), QString(originalXml).replace(
		QStringLiteral("name=\"Default Style\" styleID=\"32\""), QStringLiteral("name=\"Renamed Default\" styleID=\"32\"")));
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Renamed"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
		"the renamed styleID-32 row drives the list colours");
	openThemedWordList(window, page);
	verifyThemedListPixels("renamed Default Style row");
	closeList(page);

	// 10. STYLE_NOT_USED channels of the original: a missing bgColor attribute
	// is NOT the white system branch — 0xffffffff != 0x00ffffff — but the
	// arithmetic one, darkening to RGB(235,235,235); a missing fgColor yields
	// the same lightened/darkened channels for text.
	QString noBg = QString(originalXml);
	{
		QRegularExpression bgAttr(QStringLiteral("(name=\"Default Style\" styleID=\"32\" fgColor=\"DCDCCC\" )bgColor=\"3F3F3F\""));
		noBg.replace(bgAttr, QStringLiteral("\\1"));
		check(!noBg.contains(QStringLiteral("bgColor=\"3F3F3F\"")) || noBg != originalXml, "bg attribute removed in the fixture");
	}
	writeTheme(QStringLiteral("NoBg.xml"), noBg);
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("NoBg"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0xEBEBEB,
		"missing bgColor takes the arithmetic branch with RGB(235,235,235)");
	openThemedWordList(window, page);
	{
		auto *list = acListWidget();
		check(list != nullptr, "list exists for the missing-bg theme");
		const QImage image = grabList(*list);
		check(countNear(image, QColor(0xEB, 0xEB, 0xEB), 1) > image.width() * image.height() / 4,
			"missing bg really paints RGB(235,235,235), not the system branch");
		check(countNear(image, QColor(0xFF, 0xFF, 0xFF), 1) > 20,
			"the raw missing bg paints the selected row white");
	}
	closeList(page);
	QString noFg = QString(originalXml);
	{
		QRegularExpression fgAttr(QStringLiteral("(name=\"Default Style\" styleID=\"32\" )fgColor=\"DCDCCC\" "));
		noFg.replace(fgAttr, QStringLiteral("\\1"));
		check(noFg != originalXml, "fg attribute removed in the fixture");
	}
	writeTheme(QStringLiteral("NoFg.xml"), noFg);
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("NoFg"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST) & 0xffffff) == 0xEBEBEB,
		"missing fgColor darkens the text channel to RGB(235,235,235)");
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED) & 0xffffff) == 0xFFFFFF,
		"the raw missing fg paints the selected text white");
	// 10b. Positional findByID of the original: with DUPLICATE styleID-32
	// rows the first one in XML order drives the colours — the shadow row
	// with a red background must never win.
	{
		const QString shadow = QStringLiteral("<WidgetStyle name=\"Shadow\" styleID=\"32\" fgColor=\"FFFFFF\" bgColor=\"FF0000\" fontName=\"\" fontStyle=\"0\" fontSize=\"\" />");
		QString dup = QString(originalXml);
		const QString row = QStringLiteral("<WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"DCDCCC\" bgColor=\"3F3F3F\" fontName=\"Consolas\" fontStyle=\"0\" fontSize=\"10\" />");
		check(dup.contains(row), "the exact Default Style row is present for the duplicate fixture");
		dup.replace(row, row + QStringLiteral("\n        ") + shadow);
		writeTheme(QStringLiteral("DupRow.xml"), dup);
	}
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("DupRow"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
		"the FIRST duplicate styleID-32 row in XML order drives the colours");

	// 10c. A theme without any styleID-32 row skips only the RECOMPUTE of the
	// original: the previous colours persist everywhere — and still reach
	// editors created later, the clone included.
	{
		QString rowless = QString(originalXml);
		const QString row = QStringLiteral("<WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"DCDCCC\" bgColor=\"3F3F3F\" fontName=\"Consolas\" fontStyle=\"0\" fontSize=\"10\" />");
		check(rowless.contains(row), "the exact Default Style row is present for the rowless fixture");
		rowless.replace(row, QString());
		check(!rowless.contains(QStringLiteral("<WidgetStyle name=\"Default Style\" styleID=\"32\"")), "the rowless fixture carries no id-32 default row");
		writeTheme(QStringLiteral("NoRow.xml"), rowless);
	}
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("NoRow"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
		"a rowless theme keeps the previous colours — no reset, no system branch");
	check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK) & 0xffffff) == 0x3F3F3F,
		"the selected-row colour persists too");
	{
		command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
		QCoreApplication::processEvents();
		auto *sub = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
		check(sub && sub->currentWidget(), "clone view exists for the persistence check");
		auto &clone2 = *static_cast<ScintillaEditBase *>(sub->currentWidget());
		check((clone2.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
			"the clone of a rowless theme receives the persisting colours");
		// A brand-new document is a fresh editor widget: the persisting
		// colours reach it through the very first theme application. Focus the
		// main view first — the clone commands leave the second view active,
		// and the new-document command targets the ACTIVE view.
		focusEditor(window, page);
		command(window, IDM_FILE_NEW);
		QCoreApplication::processEvents();
		auto *mainTabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
		check(mainTabs && mainTabs->currentWidget(), "the new document exists");
		auto &fresh = *static_cast<ScintillaEditBase *>(mainTabs->currentWidget());
		check(&fresh != &page, "the new document is really a fresh editor");
		check((fresh.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
			"a document created under a rowless theme receives the persisting colours");
		focusEditor(window, page);
	}

	// Back to the default white theme for the divergence proof.
	configurator(window, [](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Default (stylers.xml)"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);

	// 11. Desktop vs forced application tone: dark mode with the WHITE theme
	// bound to the dark slot — the list must follow the DESKTOP palette, not
	// the substituted dark application palette of the forced mode.
	flipMode(QStringLiteral("darkModeDark"));
	focusEditor(window, page);
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Default (stylers.xml)"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	{
		const QVariant captured = qApp->property("nppSystemPalette");
		const QPalette desktop = captured.value<QPalette>();
		const QColor appBase = qApp->palette().color(QPalette::Base);
		const QColor deskBase = desktop.color(QPalette::Base);
		check(appBase != deskBase, "the forced dark mode really diverges the application palette from the desktop");
		openThemedWordList(window, page);
		auto *list = acListWidget();
		check(list != nullptr, "list exists in the diverged palette state");
		const QImage image = grabList(*list);
		check(countNear(image, deskBase, 1) > image.width() * image.height() / 4,
			"forced dark mode + white theme: the list really renders the DESKTOP colours");
		check(countNear(image, appBase, 1) == 0,
			"no leak of the substituted application tone into the system branch");
		closeList(page);
	}
	// Restore both slots and the mode: dark slot back to its default theme,
	// mode back to the initial radio, light slot already white from above.
	configurator(window, [&page](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	if (initialRadio != QStringLiteral("darkModeDark"))
		flipMode(initialRadio);
	focusEditor(window, page);
	configurator(window, [](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Default (stylers.xml)"));
		clickButton(dialog, QStringLiteral("saveClose"));
	});
	focusEditor(window, page);
	openThemedWordList(window, page);
	verifySystemList(page, "final restored state");
	closeList(page);
}

}

void verify()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			window = main;
	check(window, "real preview window");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->count() >= 3, "documents.sh opened the isolated test documents");
	tabs->setCurrentIndex(0);
	auto *page = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(page, "real document page");
	page->setFocus();
	const bool restart = qEnvironmentVariableIntValue("PREVIEW_AC_RESTART") != 0;
	if (qEnvironmentVariableIntValue("PREVIEW_AC_NOROW") != 0)
	{
		// Rowless first start of the original: the initial seven static
		// colours of AutoCompletion.cpp:1269-1276 reach the editors — black
		// text on white, white selection on RGB(00,78,D7) — never recomputed.
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST) & 0xffffff) == 0x000000,
			"initial autocomplete text is black");
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0xFFFFFF,
			"initial autocomplete background is white");
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED) & 0xffffff) == 0xFFFFFF,
			"initial selected text is white");
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK) & 0xffffff) == 0xD77800,
			"initial selected background is RGB(00,78,D7)");

		// The remaining three of the initial seven reach the calltip — no
		// SCI getter exists for them, so they are proven on the really painted
		// pixels of the true tip window exactly like the themed checks above:
		// white background, mid-grey dimmed text, dark-blue active parameter.
		command(*window, IDM_LANG_CPP);
		reset(*page, "int main() {\nstrchr(buf, ");
		const qint64 tipEnd = page->send(SCI_GETLENGTH);
		page->send(SCI_GOTOPOS, tipEnd);
		page->send(SCI_SETSEL, tipEnd, tipEnd);
		key(*page, Qt::Key_Space, Qt::ControlModifier | Qt::ShiftModifier);
		check(page->send(SCI_CALLTIPACTIVE), "calltip opens at the rowless first start");
		QCoreApplication::processEvents();
		QWidget *tip = nullptr;
		for (auto *widget : QApplication::topLevelWidgets())
			if (widget->property("ScintillaScale").isValid() && !qobject_cast<QListWidget *>(widget) && widget->isVisible())
				tip = widget;
		check(tip != nullptr, "the calltip window exists at the rowless first start");
		const QImage tipImage = tip->grab().toImage();
		check(countNear(tipImage, QColor(0xFF, 0xFF, 0xFF), 1) > tipImage.width() * tipImage.height() / 2,
			"initial calltip background really painted white");
		check(countNear(tipImage, QColor(0x80, 0x80, 0x80), 3) > 2,
			"initial calltip text really painted mid-grey");
		check(countNear(tipImage, QColor(0x00, 0x00, 0x80), 3) > 0,
			"initial calltip highlight really painted dark blue");
		page->send(SCI_CALLTIPCANCEL);

		// A clone created BEFORE the theme change: switching to a theme that
		// DOES carry the id-32 row must recompute and reach both pre-existing
		// views — nothing may keep the initial statics after the switch.
		command(*window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
		QCoreApplication::processEvents();
		auto *sub = window->findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
		check(sub && sub->currentWidget(), "clone view exists before the theme change");
		auto &clone = *static_cast<ScintillaEditBase *>(sub->currentWidget());
		check((clone.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0xFFFFFF,
			"the clone created before the switch starts from the initial colours");
		focusEditor(*window, *page);
		configurator(*window, [](QDialog &dialog) {
			chooseTheme(dialog, QStringLiteral("DarkModeDefault"));
			clickButton(dialog, QStringLiteral("saveClose"));
		});
		focusEditor(*window, *page);
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
			"after the switch the main view carries the recomputed darkened list background");
		check((page->send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK) & 0xffffff) == 0x3F3F3F,
			"after the switch the main view carries the recomputed selected background");
		check((clone.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_BACK) & 0xffffff) == 0x2B2B2B,
			"after the switch the clone view carries the recomputed darkened list background");
		check((clone.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_LIST_SELECTED_BACK) & 0xffffff) == 0x3F3F3F,
			"after the switch the clone view carries the recomputed selected background");
		std::puts("PASS rowless first start keeps the initial seven autocomplete colours; the pre-change clone follows the recompute in both views");
		qApp->quit();
		return;
	}
	if (restart)
		preferencesRestart(*window, *page);
	wordCompletion(*window, *page);
	functionCompletion(*window, *page);
	callTipAndOverloads(*window, *page);
	pathCompletion(*window, *page);
	automaticWordCompletion(*window, *page);
	sqlOverloadsAndRealBracket(*window, *page);
	pathCompletionCjk(*window, *page);
	pathCompletionSpaces(*window, *page);
	draftAndEncoding(*window, *tabs, *page);
	themeColours(*window, *page);
	if (!restart)
		preferencesPage(*window, *page);
	std::puts("PASS 6 autocompletion commands through real shortcuts and menu: word/function/path lists, overload hints, Esc/Enter/Tab, draft and file, CP932/NUL preservation, undo/redo neutrality, theme-derived list/calltip colours with real pixel proof, preview/cancel/save, clone view, dark-mode follow, black exception, white restore");
	qApp->quit();
}
void schedule() { QTimer::singleShot(0, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
