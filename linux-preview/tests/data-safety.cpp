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

void command(int id)
{
	for (auto *action : window()->findChildren<QAction *>())
		if (action->data().toInt() == id)
		{
			if (action->isEnabled())
			{
				action->trigger();
				return;
			}
			qFatal("Data safety [%s]: command %d disabled", qgetenv("NPP_DS_STAGE").constData(), id);
		}
	qFatal("Data safety [%s]: command %d missing", qgetenv("NPP_DS_STAGE").constData(), id);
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

// The close prompt is modal: the answer is armed before the trigger and
// clicks the reject-role Keep/Cancel button — the user refusing every save.
void armCancel()
{
	QTimer::singleShot(0, [] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		require(box, "the close prompt appears");
		for (auto *button : box->buttons())
			if (box->buttonRole(button) == QMessageBox::RejectRole)
			{
				button->click();
				return;
			}
		qFatal("Data safety: close prompt has no cancel button");
	});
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

// A clean exit: probes quit without the application close prompt by marking
// every document in both views saved — the verified dirtiness is already
// evidence, the quit itself is not part of the test.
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

	// A new unsaved document with content, and an untouched empty one.
	command(IDM_FILE_NEW);
	auto *untitled = editor(main->currentWidget());
	untitled->send(SCI_REPLACESEL, 0, sptr_t("draft"));
	require(untitled->send(SCI_GETMODIFY), "untitled document dirty");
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
	require(remaining.size() == 2, "only the two dirty documents remain in the main view");
	require(!remaining.contains("clean2.txt") && !remaining.contains("clean1.txt"), "clean documents closed");
	require(main->count() == mainBefore - 3, "clean1, clean2 and the empty untitled closed");
	require(sub->count() == 1, "the clone keeps the clean buffer alive in the second view");

	require(bytes(dirty) == editedBytes, "dirty document bytes untouched");
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "dirty state and undo depth survive");
	require(dirty->send(SCI_GETSELECTIONSTART) == 0 && dirty->send(SCI_GETSELECTIONEND) == 2, "selection survives");
	require(untitled->send(SCI_GETMODIFY), "untitled draft still dirty");
	require(diskBytes("dirty-file.txt") == diskBefore, "no unrequested write to the dirty file");
	require(diskBytes("clean1.txt") == QByteArray("alpha-first\n") && diskBytes("clean2.txt") == QByteArray("beta-second\n"),
		"clean fixtures byte-identical — nothing was written");
	markAllClean();
	std::puts("PASS close-all-unchanged: clean closed, dirty existing+untitled and clone survive, no writes");
}

void stageToRight()
{
	auto *main = tabs("mainDocumentTabs");
	require(main->count() == 4, "four fixture tabs open");
	// r3.txt dirty with undo and a selection; activation on r1.txt.
	main->setCurrentIndex(names(main).indexOf("r3.txt"));
	auto *dirty = editor(main->currentWidget());
	dirty->send(SCI_REPLACESEL, 0, sptr_t("EDIT"));
	require(dirty->send(SCI_GETMODIFY) && dirty->send(SCI_CANUNDO), "r3 dirty with undo");
	dirty->send(SCI_SETSEL, 1, 3);
	const QByteArray editedBytes = bytes(dirty);
	const QByteArray diskBefore = diskBytes("r3.txt");
	main->setCurrentIndex(names(main).indexOf("r1.txt"));

	// High-to-low of the original: r4 (clean) closes first, then r3 prompts.
	// Cancel stops the operation — r4 stays closed, nothing rolls back.
	armCancel();
	command(IDM_FILE_CLOSEALL_TORIGHT);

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
	for (int i = 0; i < main->count(); ++i)
		require(!editor(main->widget(i))->send(SCI_GETREADONLY), "read-only cleared");
	first->setFocus();
	QTest::keyClicks(first, "q");
	QApplication::processEvents();
	require(first->send(SCI_GETMODIFY), "editing possible again after the clear");
	first->send(SCI_UNDO);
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
	command(IDM_FILE_NEW);
	auto *main = tabs("mainDocumentTabs");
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
	require(bytes(doc) == cr, "exact CR bytes");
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
	require(main->count() == 3, "the three saved files reopen");
	const QByteArray expect = mixedContentCrlf();
	for (int i = 0; i < main->count(); ++i)
	{
		auto *doc = editor(main->widget(i));
		require(doc && bytes(doc) == expect, qPrintable("reopened file decodes losslessly: " + names(main).at(i)));
		require(doc && !doc->send(SCI_GETMODIFY), "reopened file is clean");
	}
	std::puts("PASS encodings-verify: UTF16LE/BE and CRLF files re-read losslessly");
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
