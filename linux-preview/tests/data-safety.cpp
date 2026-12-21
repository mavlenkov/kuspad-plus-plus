// Data-safety regressions of the mass-close, read-only-for-all and
// encoding/EOL conversion commands, driven through the real menu commands of
// the running window — the repository mirror of the external acceptance.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QAction>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QMainWindow>
#include <QMessageBox>
#include <QTabWidget>
#include <QTest>
#include <QTimer>

#include <cstdio>
#include <cstring>

namespace {
void require(bool ok, const char *message)
{
	if (!ok)
		qFatal("Data safety [%s]: %s", qgetenv("NPP_DS_STAGE").constData(), message);
}

QMainWindow *window()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return main;
	qFatal("Data safety: no main window");
	return nullptr;
}

QAction *actionById(int id)
{
	for (auto *action : window()->findChildren<QAction *>())
		if (action->data().toInt() == id)
			return action;
	qFatal("Data safety [%s]: command %d missing", qgetenv("NPP_DS_STAGE").constData(), id);
	return nullptr;
}

void command(int id)
{
	auto *action = actionById(id);
	if (!action->isEnabled())
		qFatal("Data safety [%s]: command %d disabled", qgetenv("NPP_DS_STAGE").constData(), id);
	action->trigger();
}

// The availability of the Save command follows the dirty state of the active
// document — including the encoding != savedEncoding dirtiness that
// SCI_GETMODIFY never reports (window.cpp:687-690). The enabled state is
// updated through queued signals, so events must be processed first.
bool saveEnabled()
{
	QApplication::processEvents();
	return actionById(IDM_FILE_SAVE)->isEnabled();
}

QTabWidget *tabs(const char *name)
{
	auto *widget = window()->findChild<QTabWidget *>(name);
	require(widget, name);
	return widget;
}

ScintillaEditBase *editor(QWidget *page)
{
	return qobject_cast<ScintillaEditBase *>(page);
}

QByteArray bytes(ScintillaEditBase *doc)
{
	return {reinterpret_cast<const char *>(doc->send(SCI_GETCHARACTERPOINTER)), int(doc->send(SCI_GETLENGTH))};
}

QByteArray diskBytes(const QString &name)
{
	QFile file(name);
	require(file.open(QIODevice::ReadOnly), qPrintable("readable fixture " + name));
	return file.readAll();
}

// The close prompt is modal: a repeating answerer counts every prompt of the
// mass close, remembers its text and clicks the reject-role Keep/Cancel
// button — the user refusing every save. Exactly one prompt for exactly the
// dirty document is the verified contract, never zero, never two.
int g_closePrompts = 0;
QString g_closePromptText;

QTimer *armCountingCancel()
{
	g_closePrompts = 0;
	g_closePromptText.clear();
	auto *timer = new QTimer(window());
	QObject::connect(timer, &QTimer::timeout, [] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box)
			return;
		++g_closePrompts;
		g_closePromptText = box->text();
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::RejectRole)
			{
				button->click();
				return;
			}
		qFatal("Data safety: close prompt has no cancel button");
	});
	timer->start(25);
	return timer;
}

void saveAsInto(const QString &name)
{
	QTimer::singleShot(0, [name] {
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		require(dialog, "save-as dialog appears");
		dialog->selectFile(QDir::current().filePath(name));
		QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
	});
	command(IDM_FILE_SAVEAS);
}

QStringList names(QTabWidget *widget)
{
	QStringList out;
	for (int i = 0; i < widget->count(); ++i)
		out.append(QFileInfo(widget->tabToolTip(i)).fileName());
	return out;
}

// Close-all-unchanged must never prompt: the watchdog turns any modal into a
// loud failure instead of letting a defective prompt deadlock the probe.
QTimer *assertNoModal()
{
	auto *timer = new QTimer(window());
	QObject::connect(timer, &QTimer::timeout, [] {
		if (auto *modal = QApplication::activeModalWidget())
		{
			auto *box = qobject_cast<QMessageBox *>(modal);
			qFatal("Data safety [%s]: unexpected modal during unchanged close: %s %s",
				qgetenv("NPP_DS_STAGE").constData(), modal->metaObject()->className(),
				box ? qPrintable(box->text()) : "");
		}
	});
	timer->start(50);
	return timer;
}

// A clean exit: probes quit without the application close prompt. The
// savepoint clears ONLY the Scintilla modify flag — encoding-derived
// dirtiness (encoding != savedEncoding) and dirtyBeyondUndo are not masked
// by it. The test documents are NOT all saved or reverted at this point:
// stageUnchanged deliberately keeps the unsaved draft and the undo-restored
// "temp" text — that surviving dirtiness is the verified evidence itself.
// Nothing is written anywhere: the flag reset only spares the quit prompt
// of the harness, which is not part of the test.
void markAllClean()
{
	for (auto *view : {tabs("mainDocumentTabs"), window()->findChild<QTabWidget *>("subDocumentTabs")})
		if (view)
			for (int i = 0; i < view->count(); ++i)
				if (auto *page = editor(view->widget(i)))
					page->send(SCI_SETSAVEPOINT);
}

void stageUnchanged()
{
	auto *main = tabs("mainDocumentTabs");
	require(main->count() == 3, "three fixture tabs open");
	// dirty-file.txt: real unsaved edits with undo depth and a live selection.
	int dirtyIndex = names(main).indexOf("dirty-file.txt");
	require(dirtyIndex >= 0, "dirty fixture present");
	main->setCurrentIndex(dirtyIndex);
	auto *dirty = editor(main->currentWidget());
	require(dirty, "dirty editor");
	dirty->send(SCI_SETSEL, 0, 0);
	dirty->send(SCI_REPLACESEL, 0, sptr_t("XYZ"));
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "existing document dirty with undo");
	dirty->send(SCI_SETSEL, 0, 2);
	const QByteArray editedBytes = bytes(dirty);
	const QByteArray diskBefore = diskBytes("dirty-file.txt");

	// A new unsaved document with content, an empty one whose text was typed
	// and then erased WITHOUT undo (real edits and undo depth at zero length),
	// and an untouched empty one.
	command(IDM_FILE_NEW);
	auto *untitled = editor(main->currentWidget());
	untitled->send(SCI_REPLACESEL, 0, sptr_t("draft"));
	require(untitled->send(SCI_GETMODIFY), "untitled document dirty");
	command(IDM_FILE_NEW);
	auto *erased = editor(main->currentWidget());
	erased->send(SCI_REPLACESEL, 0, sptr_t("temp"));
	erased->send(SCI_SELECTALL, 0, 0);
	erased->send(SCI_DELETEBACK, 0, 0);
	require(erased->send(SCI_GETLENGTH) == 0, "erased document empty again");
	require(erased->send(SCI_GETMODIFY) && erased->send(SCI_CANUNDO), "erased document still dirty with undo depth");
	command(IDM_FILE_NEW);
	auto *empty = editor(main->currentWidget());
	require(empty && !empty->send(SCI_GETMODIFY), "untouched empty document");

	// clean1.txt cloned into the second view: both views hold the clean buffer.
	main->setCurrentIndex(names(main).indexOf("clean1.txt"));
	command(IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto *sub = tabs("subDocumentTabs");
	require(sub->count() == 1, "clone visible in the second view");
	editor(main->currentWidget())->setFocus(); // FocusIn selects the active view
	QApplication::processEvents();

	const int mainBefore = main->count();
	// Synchronous return without any armed answer proves no save prompt appears:
	// unchanged closing never asks.
	[[maybe_unused]] auto *noModal = assertNoModal();
	command(IDM_FILE_CLOSEALL_UNCHANGED);

	const auto remaining = names(main);
	require(remaining.contains("dirty-file.txt"), "unsaved existing document survives");
	require(remaining.size() == 3, "the two dirty documents and the erased untitled remain in the main view");
	require(!remaining.contains("clean2.txt") && !remaining.contains("clean1.txt"), "clean documents closed");
	require(main->count() == mainBefore - 3, "clean1, clean2 and the untouched empty untitled closed");
	require(sub->count() == 1, "the clone keeps the clean buffer alive in the second view");

	require(bytes(dirty) == editedBytes, "dirty document bytes untouched");
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "dirty state and undo depth survive");
	require(dirty->send(SCI_GETSELECTIONSTART) == 0 && dirty->send(SCI_GETSELECTIONEND) == 2, "selection survives");
	require(untitled->send(SCI_GETMODIFY), "untitled draft still dirty");
	require(bytes(untitled) == QByteArray("draft"), "untitled draft body exact");
	require(diskBytes("dirty-file.txt") == diskBefore, "no unrequested write to the dirty file");
	require(diskBytes("clean1.txt") == QByteArray("alpha-first\n") && diskBytes("clean2.txt") == QByteArray("beta-second\n"),
		"clean fixtures byte-identical — nothing was written");
	require(names(sub).first() == "clean1.txt", "the clone tab is clean1");
	require(bytes(editor(sub->widget(0))) == QByteArray("alpha-first\n"), "the clone keeps the clean1 buffer bytes");
	// Deliberate data-safety divergence from the upstream filter of NppIO.cpp:1557 —
	// fileCloseAllUnchanged closes any untitled zero-length buffer even when dirty
	// with undo history; the port keeps it because isDirty() still holds, and the
	// undo history survives: one undo brings the erased text back.
	erased->send(SCI_UNDO);
	require(bytes(erased) == QByteArray("temp"), "the erased untitled keeps its undo history — text restored");
	dirty->send(SCI_UNDO);
	require(bytes(dirty) == QByteArray("gamma-dirty\n"), "one real undo restores the original dirty-file bytes");
	markAllClean();
	std::puts("PASS close-all-unchanged: clean closed, dirty existing+untitled and clone survive, no writes");
}

void stageToRight()
{
	auto *main = tabs("mainDocumentTabs");
	require(main->count() == 4, "four fixture tabs open");
	// r3.txt dirty with undo and a selection.
	main->setCurrentIndex(names(main).indexOf("r3.txt"));
	auto *dirty = editor(main->currentWidget());
	dirty->send(SCI_REPLACESEL, 0, sptr_t("EDIT"));
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "r3 dirty with undo");
	dirty->send(SCI_SETSEL, 1, 3);
	const QByteArray editedBytes = bytes(dirty);
	const QByteArray diskBefore = diskBytes("r3.txt");
	// The current tab is r2 — r1 to its left is a real left tab, not a vacuous check.
	main->setCurrentIndex(names(main).indexOf("r2.txt"));

	// High-to-low of the original: r4 (clean) closes first, then r3 prompts.
	// Cancel stops the operation — r4 stays closed, nothing rolls back.
	auto *answerer = armCountingCancel();
	command(IDM_FILE_CLOSEALL_TORIGHT);
	answerer->stop();
	answerer->deleteLater();
	require(g_closePrompts == 1, "exactly one save prompt during the whole mass close");
	require(g_closePromptText.contains("r3"), "the single prompt is for the dirty r3 document");

	const auto remaining = names(main);
	require(remaining.contains("r1.txt") && remaining.contains("r2.txt"), "current and left tabs untouched");
	require(remaining.contains("r3.txt"), "cancelled dirty tab survives");
	require(!remaining.contains("r4.txt"), "the clean tab closed before the cancel stays closed — no rollback");
	require(main->count() == 3, "exactly one tab closed");
	require(bytes(dirty) == editedBytes, "cancelled document bytes untouched");
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "edits and undo survive the cancel");
	require(dirty->send(SCI_GETSELECTIONSTART) == 1 && dirty->send(SCI_GETSELECTIONEND) == 3, "selection survives the cancel");
	require(diskBytes("r3.txt") == diskBefore, "no unrequested write on cancel");
	require(diskBytes("r4.txt") == QByteArray("r4-clean\n"), "closed clean fixture untouched on disk");
	const int leftIndex = names(main).indexOf("r1.txt");
	require(leftIndex >= 0 && bytes(editor(main->widget(leftIndex))) == QByteArray("r1-left\n"), "left tab in-memory bytes untouched");
	require(diskBytes("r1.txt") == QByteArray("r1-left\n"), "left tab bytes untouched on disk");
	dirty->send(SCI_UNDO);
	require(bytes(dirty) == QByteArray("r3-dirty\n"), "one real undo restores the original r3 bytes");
	markAllClean();
	std::puts("PASS close-all-to-right: cancel keeps dirty with edits/undo/selection, closed-before-cancel not rolled back");
}

void stageReadOnly()
{
	auto *main = tabs("mainDocumentTabs");
	require(main->count() == 2, "two fixture tabs open");
	main->setCurrentIndex(names(main).indexOf("ro1.txt"));
	command(IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto *sub = tabs("subDocumentTabs");
	require(sub->count() == 1, "ro1 cloned into the second view");
	editor(main->currentWidget())->setFocus();
	QApplication::processEvents();

	const auto mode1 = QFile::permissions("ro1.txt");
	const auto mode2 = QFile::permissions("ro2.txt");
	command(IDM_EDIT_SETREADONLYFORALLDOCS);
	for (auto *view : {main, sub})
		for (int i = 0; i < view->count(); ++i)
		{
			auto *page = editor(view->widget(i));
			require(page && page->send(SCI_GETREADONLY), "every document read-only in both views");
		}
	// Real keyboard input is rejected: the document does not even turn dirty.
	auto *first = editor(main->widget(names(main).indexOf("ro1.txt")));
	first->setFocus();
	QTest::keyClicks(first, "input");
	QApplication::processEvents();
	require(!first->send(SCI_GETMODIFY), "keyboard input rejected in the main view");
	auto *clone = editor(sub->widget(0));
	clone->setFocus();
	QTest::keyClicks(clone, "x");
	QApplication::processEvents();
	require(!clone->send(SCI_GETMODIFY), "keyboard input rejected in the clone");
	require(QFile::permissions("ro1.txt") == mode1 && QFile::permissions("ro2.txt") == mode2,
		"user read-only never touches disk permissions");

	command(IDM_EDIT_CLEARREADONLYFORALLDOCS);
	for (auto *view : {main, sub})
		for (int i = 0; i < view->count(); ++i)
			require(!editor(view->widget(i))->send(SCI_GETREADONLY), "read-only cleared in both views, clone included");
	// Input in the clone edits the one shared buffer of both representations;
	// a single undo returns the original bytes in both.
	const QByteArray sharedOriginal = bytes(clone);
	clone->setFocus();
	QTest::keyClicks(clone, "q");
	QApplication::processEvents();
	require(clone->send(SCI_GETMODIFY), "editing possible again after the clear");
	require(bytes(clone) != sharedOriginal && bytes(first) == bytes(clone), "input in the clone edits the shared buffer of both views");
	clone->send(SCI_UNDO);
	require(bytes(first) == sharedOriginal && bytes(clone) == sharedOriginal, "one undo restores the original bytes in both representations");
	markAllClean();
	require(QFile::permissions("ro1.txt") == mode1, "disk permissions still untouched");
	std::puts("PASS readonly-for-all: input protection in both views and clone, no disk chmod, clear restores editing");
}

QByteArray utf16(const QByteArray &utf8, bool littleEndian)
{
	const QString u = QString::fromUtf8(utf8);
	QByteArray out;
	out.append(littleEndian ? "\xff\xfe" : "\xfe\xff", 2);
	for (int i = 0; i < u.size(); ++i)
	{
		const char16_t v = u.at(i).unicode();
		if (littleEndian)
		{
			out.append(char(v & 0xFF));
			out.append(char(v >> 8));
		}
		else
		{
			out.append(char(v >> 8));
			out.append(char(v & 0xFF));
		}
	}
	return out;
}

// The clean non-empty UTF-8 fixture of the encoding-selection scenario:
// cyrillic, emoji, an interior NUL and a final line without any EOL.
QByteArray selectContent()
{
	QByteArray out;
	out.append("sel-");
	out.append(QString::fromUtf8("Я").toUtf8());
	out.append("-");
	out.append("\xf0\x9f\x8c\x8d", 4);
	out.append("\nrow2");
	out.append('\0');
	out.append("tail");
	return out;
}

// The fixture content: cyrillic and emoji as UTF-8 bytes, an interior NUL,
// mixed LF/CRLF/CR endings and a final line without any EOL.
QByteArray mixedContent()
{
	QByteArray out;
	out.append("a");
	out.append(QString::fromUtf8("Я").toUtf8());
	out.append("\r\n");
	out.append("b");
	out.append("\xf0\x9f\x8c\x8d", 4); // U+1F30D globe as UTF-8
	out.append("\n");
	out.append("c\r");
	out.append("d\0e", 3);
	return out;
}

QByteArray mixedContentCrlf()
{
	QByteArray out;
	const QByteArray globe("\xf0\x9f\x8c\x8d", 4);
	out.append("a").append(QString::fromUtf8("Я").toUtf8()).append("\r\n");
	out.append("b").append(globe).append("\r\n");
	out.append("c\r\n");
	out.append("d\0e", 3);
	return out;
}

QByteArray mixedContentCr()
{
	QByteArray out;
	const QByteArray globe("\xf0\x9f\x8c\x8d", 4);
	out.append("a").append(QString::fromUtf8("Я").toUtf8()).append("\r");
	out.append("b").append(globe).append("\r");
	out.append("c\r");
	out.append("d\0e", 3);
	return out;
}

void stageEncodings()
{
	auto *main = tabs("mainDocumentTabs");
	// Encoding selection is not conversion (NppCommands.cpp IDM_FORMAT_UTF_16BE):
	// the in-memory text is never rewritten, the document turns dirty through
	// encoding != savedEncoding and the next plain save writes the new spelling.
	require(main->count() == 1, "the clean UTF-8 selection fixture open");
	auto *sel = editor(main->currentWidget());
	const QByteArray selOriginal = selectContent();
	require(sel && bytes(sel) == selOriginal && !sel->send(SCI_GETMODIFY), "clean UTF-8 fixture in memory");
	require(!saveEnabled(), "Save disabled for the clean document");
	command(IDM_FORMAT_UTF_16BE);
	require(bytes(sel) == selOriginal, "selecting UTF-16 BE never rewrites the in-memory text");
	require(diskBytes("utf8-select.txt") == selOriginal, "the selection itself never writes to disk");
	require(saveEnabled(), "Save enabled through the encoding dirtiness — SCI_GETMODIFY alone would not show it");
	command(IDM_FILE_SAVE);
	require(diskBytes("utf8-select.txt") == utf16(selOriginal, false), "UTF-16BE selection save: FE FF BOM, cyrillic/emoji/NUL exact");
	require(!sel->send(SCI_GETMODIFY), "selection save leaves the document clean");
	require(!saveEnabled(), "Save disabled again after the save");

	command(IDM_FILE_NEW);
	auto *doc = editor(main->currentWidget());
	require(doc, "new document for the conversions");
	const QByteArray original = mixedContent();
	doc->send(SCI_SETCODEPAGE, SC_CP_UTF8);
	// SCI_SETTEXT is NUL-terminated: the interior-NUL fixture is appended in pieces.
	const int nul = original.indexOf('\0');
	doc->sends(SCI_APPENDTEXT, nul + 1, original.constData());
	doc->sends(SCI_APPENDTEXT, original.size() - nul - 1, original.constData() + nul + 1);
	require(bytes(doc) == original, "mixed fixture bytes in the editor");

	// CRLF conversion: every end-of-line sequence normalizes, the final line
	// without any terminator is untouched, NUL and multibyte content exact.
	const QByteArray crlf = mixedContentCrlf();
	command(IDM_FORMAT_TODOS);
	require(doc->send(SCI_GETEOLMODE) == SC_EOL_CRLF, "EOL mode follows the conversion");
	require(bytes(doc) == crlf, "exact CRLF bytes: mixed endings normalized, last line without EOL untouched");
	doc->send(SCI_UNDO);
	require(bytes(doc) == original, "single undo restores the mixed bytes");

	const QByteArray cr = mixedContentCr();
	command(IDM_FORMAT_TOMAC);
	require(doc->send(SCI_GETEOLMODE) == SC_EOL_CR, "EOL mode follows the CR conversion");
	require(bytes(doc) == cr, "exact CR bytes");
	// A real save of the CR spelling — in addition to the CRLF one — then undo
	// keeps walking the same history chain.
	saveAsInto("cr-out.txt");
	require(diskBytes("cr-out.txt") == cr, "CR file byte-exact on disk");
	doc->send(SCI_UNDO);
	require(bytes(doc) == original, "undo restores mixed bytes again");
	command(IDM_FORMAT_TODOS);
	require(bytes(doc) == crlf, "CRLF state for the save fixtures");

	// Real saves into the temporary directory: byte-exact on disk.
	saveAsInto("crlf-out.txt");
	require(diskBytes("crlf-out.txt") == crlf, "CRLF file byte-exact on disk");

	const QByteArray le = utf16(crlf, true);
	command(IDM_FORMAT_CONV2_UTF_16LE);
	saveAsInto("utf16le-out.txt");
	require(diskBytes("utf16le-out.txt") == le, "UTF-16LE file: FF FE BOM, cyrillic/emoji/NUL exact");

	const QByteArray be = utf16(crlf, false);
	command(IDM_FORMAT_CONV2_UTF_16BE);
	saveAsInto("utf16be-out.txt");
	require(diskBytes("utf16be-out.txt") == be, "UTF-16BE file: FE FF BOM, surrogate pair exact");

	// Re-reading inside the same editor: the content round-trips losslessly.
	require(bytes(doc) == crlf, "encoding conversion never rewrites the in-memory text");
	markAllClean();
	std::puts("PASS encodings: EOL CR/CRLF exact with NUL and no-EOL tail, UTF16 LE/BE real saves byte-exact");
}

void stageVerify()
{
	auto *main = tabs("mainDocumentTabs");
	require(main->count() == 5, "the five saved files reopen");
	const QByteArray crlf = mixedContentCrlf();
	for (int i = 0; i < main->count(); ++i)
	{
		const QString name = names(main).at(i);
		QByteArray expect;
		int eol = -1, encodingCommand = 0;
		if (name == "crlf-out.txt" || name == "utf16le-out.txt" || name == "utf16be-out.txt")
		{
			expect = crlf;
			eol = SC_EOL_CRLF;
		}
		else if (name == "cr-out.txt")
		{
			expect = mixedContentCr();
			eol = SC_EOL_CR;
		}
		else if (name == "utf8-select.txt")
		{
			expect = selectContent();
			eol = SC_EOL_LF;
		}
		else
			qFatal("Data safety [verify]: unexpected file %s", qPrintable(name));
		if (name == "utf16le-out.txt")
			encodingCommand = IDM_FORMAT_UTF_16LE;
		else if (name == "utf16be-out.txt" || name == "utf8-select.txt")
			encodingCommand = IDM_FORMAT_UTF_16BE;
		else
			encodingCommand = IDM_FORMAT_AS_UTF_8;
		auto *doc = editor(main->widget(i));
		require(doc && bytes(doc) == expect, qPrintable("reopened file decodes losslessly: " + name));
		require(doc && !doc->send(SCI_GETMODIFY), "reopened file is clean");
		require(doc->send(SCI_GETEOLMODE) == eol, qPrintable("reopened EOL mode matches the saved spelling: " + name));
		// The real encoding shows through the encoding menu checkmark of the
		// active document — SCI_GETCODEPAGE is only the internal UTF-8 mirror.
		main->setCurrentIndex(i);
		QApplication::processEvents();
		for (int id : {IDM_FORMAT_AS_UTF_8, IDM_FORMAT_UTF_8, IDM_FORMAT_UTF_16LE, IDM_FORMAT_UTF_16BE})
		{
			const bool checked = actionById(id)->isChecked();
			require(checked == (id == encodingCommand), qPrintable("encoding menu checkmark matches the file spelling: " + name));
		}
		require(!saveEnabled(), qPrintable("Save disabled for the clean reopened document: " + name));
	}
	std::puts("PASS encodings-verify: UTF16LE/BE conversion saves, UTF16BE selection save and CR/CRLF files re-read losslessly");
}

void run()
{
	const QByteArray stage = qgetenv("NPP_DS_STAGE");
	if (stage == "unchanged") stageUnchanged();
	else if (stage == "toright") stageToRight();
	else if (stage == "readonly") stageReadOnly();
	else if (stage == "encodings") stageEncodings();
	else if (stage == "verify") stageVerify();
	else qFatal("Data safety: unknown stage");
	qApp->quit();
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(0, run);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
