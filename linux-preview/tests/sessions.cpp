#include "ScintillaEditBase.h"
#include "../../lexilla/include/SciLexer.h"
#include "menuCmdID.h"
#include "dialog-drive.h"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QDir>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QLabel>
#include <QThread>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMessageBox>
#include <QTabWidget>
#include <QTimer>
#include <initializer_list>
#include <unistd.h>

// C++20 makes u8 literals char8_t arrays that no longer decay to const char *.
// Reinterpreting preserves the exact compile-time UTF-8 bytes at the
// QByteArray/QString boundary; the u8 prefix stays as proof of the encoding.
inline const char *asUtf8(const char8_t *text)
{
	return reinterpret_cast<const char *>(text);
}


namespace {
const QString cleanName = QStringLiteral("внешний.txt");
const QString editedName = QStringLiteral("правки.txt");
const QString draftName = QStringLiteral("новый 1");
const QByteArray draft = asUtf8(u8"draft 🌍\r\nещё строка\r\n");
const QByteArray original = "alpha\r\nbeta\r\n";
const QString bomName = QStringLiteral("бом.txt");
const QByteArray bomOriginal = "\xef\xbb\xbf" "alpha\r\nbeta\r\n";
const QByteArray edit = asUtf8(u8"изменено\r\n");
const QByteArray latest = asUtf8(u8"последняя правка");

void require(bool ok, const char *message)
{
	if (!ok)
		qFatal("Session stage %s: %s", qgetenv("NPP_SESSION_TEST_STAGE").constData(), message);
}

QByteArray bytes(const QString &name)
{
	QFile file(name);
	require(file.open(QIODevice::ReadOnly), "open test document");
	return file.readAll();
}

QByteArray text(const ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void append(ScintillaEditBase &page, const QByteArray &extra)
{
	page.send(SCI_GOTOPOS, page.send(SCI_GETLENGTH));
	page.sends(SCI_ADDTEXT, extra.size(), extra.constData());
}

void command(QMainWindow &window, int id)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == id && action->isEnabled())
		{
			action->trigger();
			return;
		}
	qFatal("Missing enabled menu command %d", id);
}

void closeWindow(QMainWindow &window)
{
	QTimer::singleShot(0, &window, [] {
		auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (dialog)
			qFatal("Unexpected exit dialog: %s", qPrintable(dialog->text()));
	});
	require(window.close(), "normal window close accepted");
}

void answerCommand(QMainWindow &window, int id, std::initializer_list<QMessageBox::ButtonRole> roles)
{
	bool answered = false;
	QTimer guard;
	guard.setSingleShot(true);
	QObject::connect(&guard, &QTimer::timeout, [&] {
		auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		require(dialog, "expected a confirmation dialog");
		for (const auto role : roles)
			for (auto *button : dialog->buttons())
				if (dialog->buttonRole(button) == role)
				{
					answered = true;
					button->click();
					return;
				}
		qFatal("Missing requested response in dialog: %s", qPrintable(dialog->text()));
	});
	guard.start(0);
	command(window, id);
	require(answered, "command asked before changing or closing a document");
}

// (stable-tick accept driver)
void choose(QMainWindow &window, int commandId, const QString &path)
{
	driveFileDialog(path, true, "session file picker");
	command(window, commandId);
}

ScintillaEditBase &pageAt(QTabWidget &tabs, int index)
{
	auto *page = qobject_cast<ScintillaEditBase *>(tabs.widget(index));
	require(page, "Scintilla editor at requested tab index");
	return *page;
}

void makeChanges(QMainWindow &window, QTabWidget &tabs)
{
	require(tabs.count() == 2 && tabs.tabText(0) == cleanName && tabs.tabText(1) == editedName,
		"command line opened the two original files in order");
	tabs.setCurrentIndex(0);
	pageAt(tabs, 0).send(SCI_SETSEL, 1, 5);
	tabs.setCurrentIndex(1);
	auto &edited = pageAt(tabs, 1);
	require(text(edited) == original, "original named document loaded");
	append(edited, edit);
	command(window, IDM_FILE_NEW);
	require(tabs.count() == 3 && tabs.tabText(2) == draftName, "new untitled document");
	auto &untitled = pageAt(tabs, 2);
	append(untitled, draft);
	untitled.send(SCI_SETSEL, 5, 1);
	// Per-buffer direction is session state like the original File@RTL: the
	// draft goes RTL here and must come back RTL after the restart, while the
	// other documents keep the default LTR.
	tabs.setCurrentIndex(2);
	command(window, IDM_EDIT_RTL);
	tabs.setCurrentIndex(1);
	// Finish pending tab-switch snapshots before making the last in-place edit.
	QCoreApplication::processEvents();
	append(edited, latest);
	edited.send(SCI_SETSEL, 9, 2);
	require(window.isWindowModified(), "last active file has pending edits");
}

void verifyRestored(QMainWindow &window, QTabWidget &tabs)
{
	require(tabs.count() == 3 && tabs.currentIndex() == 1, "restored tab count and active middle tab");
	require(window.windowFilePath() == QDir::current().absoluteFilePath(editedName) && window.isWindowModified(),
		"active tab still points to the original path and is marked modified");
	require(tabs.tabText(0) == cleanName && tabs.tabText(1) == editedName + '*' && tabs.tabText(2) == draftName + '*',
		"tab order, draft number and modified indicators");
	const auto &clean = pageAt(tabs, 0);
	const auto &edited = pageAt(tabs, 1);
	const auto &untitled = pageAt(tabs, 2);
	require(text(clean) == bytes(cleanName), "clean file is reopened from its current bytes on disk");
	require(text(edited) == original + edit + latest && text(untitled) == draft, "both unsaved documents recovered exactly");
	require(clean.send(SCI_GETANCHOR) == 1 && clean.send(SCI_GETCURRENTPOS) == 5, "selection on clean file");
	require(edited.send(SCI_GETANCHOR) == 9 && edited.send(SCI_GETCURRENTPOS) == 2, "backward selection on active file");
	require(untitled.send(SCI_GETANCHOR) == 5 && untitled.send(SCI_GETCURRENTPOS) == 1, "backward selection on draft");
	require(untitled.viewport() && untitled.viewport()->property("nppRTL").toBool(), "restored draft kept its per-buffer RTL direction");
	require(!clean.viewport()->property("nppRTL").toBool() && !edited.viewport()->property("nppRTL").toBool(),
		"other restored documents keep default LTR");
	require(const_cast<ScintillaEditBase &>(untitled).layoutDirection() == Qt::RightToLeft, "restored RTL chrome direction");
}

void divergenceStage(QMainWindow &window, QTabWidget &tabs, bool restart)
{
	auto &page = pageAt(tabs, 0);
	const QByteArray replacement = "replacement on disk\n";
	bool answered = false;
	QTimer observer;
	QObject::connect(&observer, &QTimer::timeout, [&] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box)
			return;
		require(!restart && !answered && box->text().contains(editedName), "ask only for a new disk revision");
		answered = true;
		box->button(QMessageBox::No)->click();
	});
	if (!restart)
	{
		QFile file(editedName);
		require(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(replacement) == replacement.size(),
			"replace clean file");
	}
	observer.start(1);
	qApp->applicationStateChanged(Qt::ApplicationActive);
	QCoreApplication::processEvents();
	observer.stop();
	require(answered != restart && window.isWindowModified() && text(page) == original && bytes(editedName) == replacement,
		"retained buffer with no text edits stays dirty and keeps its bytes");
	if (restart)
	{
		append(page, edit);
		page.send(SCI_UNDO);
		require(window.isWindowModified() && text(page) == original, "Undo preserves recovered divergence");
		answerCommand(window, IDM_FILE_SAVE, {QMessageBox::NoRole});
		require(bytes(editedName) == replacement, "save still checks the original disk revision");
		answerCommand(window, IDM_FILE_SAVE, {QMessageBox::YesRole});
		require(!window.isWindowModified() && bytes(editedName) == original, "approved save resynchronizes the recovered file");
	}
}

void monitoringSession(QMainWindow &window, QTabWidget &main, const QByteArray &stage)
{
	if (stage == "monitor-literal")
	{
		require(main.count() == 1 && main.tabText(0) == "-monitor" && !pageAt(main, 0).send(SCI_GETREADONLY),
			"-- opens a file literally named -monitor for editing");
		return;
	}
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	require(main.count() == 2 && sub, "both command-line files are present");
	if (stage != "monitor-save")
	{
		require(sub->count() == 1 && pageAt(main, 0).send(SCI_GETREADONLY) &&
			!pageAt(main, 1).send(SCI_GETREADONLY) && !pageAt(*sub, 0).send(SCI_GETREADONLY),
			"restart restores the manual lock and both writable copies of the former monitor");
		return;
	}
	require(pageAt(main, 0).send(SCI_GETREADONLY) && pageAt(main, 1).send(SCI_GETREADONLY),
		"-monitor started watching every named file");
	main.setCurrentIndex(0);
	command(window, IDM_VIEW_MONITORING);
	require(!pageAt(main, 0).send(SCI_GETREADONLY), "stopping a command-line monitor unlocks its buffer");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	main.setCurrentIndex(1);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	require(sub->count() == 1 && pageAt(*sub, 0).send(SCI_GETREADONLY), "the cloned log is also protected");
	driveFileDialog({}, false, "save session picker", [](QFileDialog &dialog, QLineEdit &edit) {
		typeFileNameKeys(&edit, QStringLiteral("logs.xml"));
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		return true;
	});
	command(window, IDM_FILE_SAVESESSION);
}

void encodingSession(QMainWindow &window, QTabWidget &tabs, const QByteArray &stage)
{
	const auto displayed = QByteArray(asUtf8(u8"Ã©"));
	auto *charset = window.findChild<QLabel *>("statusCharset");
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	require(tabs.count() == 1 && sub && sub->count() == 1 && charset, "shared encoded file in both views");
	auto &page = pageAt(tabs, 0);
	require(page.send(SCI_GETDOCPOINTER) == pageAt(*sub, 0).send(SCI_GETDOCPOINTER), "one decoded document for both views");
	if (stage == "encoding-recovered")
	{
		require(charset->text() == "UTF-8" && window.isWindowModified() && !page.send(SCI_GETMODIFY),
			"a pending conversion survives restart with a clean text save point");
		require(text(page) == displayed + asUtf8(u8"€"), "backup contains the visible characters");
		command(window, IDM_FILE_SAVE);
		require(bytes("ambiguous.txt") == text(page) && !window.isWindowModified(), "recovered conversion writes actual UTF-8");
		return;
	}
	require(charset->text() == "Windows-1252" && text(page) == displayed && !window.isWindowModified(),
		"explicit Windows code page overrides valid UTF-8 in both session formats");
	if (stage == "encoding-import")
	{
		driveFileDialog({}, false, "save session as picker", [](QFileDialog &dialog, QLineEdit &edit) {
			typeFileNameKeys(&edit, QStringLiteral("exported.xml"));
			QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
			return true;
		});
		command(window, IDM_FILE_SAVESESSION);
		return;
	}
	command(window, IDM_VIEW_MONITORING);
	QFile file("ambiguous.txt");
	require(file.open(QIODevice::Append) && file.write("\x80", 1) == 1, "append a single Windows-1252 euro sign");
	file.close();
	QElapsedTimer clock;
	clock.start();
	while (text(page) != displayed + asUtf8(u8"€") && clock.elapsed() < 5000)
	{
		QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
		QThread::msleep(5);
	}
	require(text(page) == displayed + asUtf8(u8"€") && charset->text() == "Windows-1252", "monitor retains the selected decoder");
	command(window, IDM_VIEW_MONITORING);
	command(window, IDM_FORMAT_CONV2_AS_UTF_8);
	require(window.isWindowModified() && !page.send(SCI_GETMODIFY), "only the save encoding changed");
}

void existingFileDefaults(QMainWindow &window, QTabWidget &tabs, const QByteArray &stage)
{
	require(tabs.count() == 1, "one named file opens with the new document preferences configured");
	auto &page = pageAt(tabs, 0);
	auto *charset = window.findChild<QLabel *>("statusCharset");
	const bool ansi = stage == "defaults-ansi";
	const auto before = bytes("input.txt");
	require(charset && charset->text() == (ansi ? "ANSI" : "UTF-8"), "the system ANSI preference controls unmarked ASCII");
	require(text(page) == before && page.send(SCI_GETEOLMODE) == SC_EOL_CR, "a file without a line ending uses the configured input EOL");
	page.send(SCI_DOCUMENTEND);
	page.send(SCI_NEWLINE);
	append(page, asUtf8(u8"Я"));
	command(window, IDM_FILE_SAVE);
	const auto expected = before + '\r' + (ansi ? QByteArray::fromHex("df") : QByteArray(asUtf8(u8"Я")));
	require(bytes("input.txt") == expected, "save uses the actual decoder and configured input EOL, including after an embedded NUL");
	command(window, IDM_FILE_RELOAD);
	require(text(page) == before + asUtf8(u8"\rЯ") && !window.isWindowModified(), "reload retains the saved characters");
}

void draftTitles(QMainWindow &window, QTabWidget &main, const QByteArray &stage)
{
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	require(sub, "second tab strip exists");
	if (stage == "draft-no-session")
	{
		require(main.count() == 2 && main.tabText(0) == cleanName && main.currentIndex() == 1 && main.tabText(1) == draftName
			&& sub->count() == 0, "-nosession loads the requested file and honors the extra startup tab");
		return;
	}
	if (stage == "draft-no-remember")
	{
		require(main.count() == 1 && main.tabText(0) == cleanName && sub->count() == 0,
			"disabled session memory also disables the extra startup tab");
		return;
	}
	const QString title = QStringLiteral("План & сроки.rs");
	auto shown = title;
	shown.replace('&', "&&");
	if (stage == "draft-restored")
	{
		require(main.count() == 2 && main.tabText(1) == shown + '*', "content title restored from the saved session");
		require(sub->count() == 3 && sub->tabText(0) == shown + '*' && sub->tabText(1) == QStringLiteral("Задачи*")
			&& sub->currentIndex() == 2 && sub->tabText(2) == draftName, "add one fresh tab after restoring the active pane");
		require(pageAt(main, 1).send(SCI_GETDOCPOINTER) == pageAt(*sub, 0).send(SCI_GETDOCPOINTER), "clones share the restored title and text");
		auto &second = pageAt(*sub, 1);
		second.send(SCI_GOTOPOS, 0);
		second.sends(SCI_REPLACESEL, 0, "More ");
		require(sub->tabText(1) == QStringLiteral("Задачи*"), "turning automatic titles off preserves the last title while editing");
		return;
	}

	require(main.count() == 2 && main.tabText(0) == cleanName && main.tabText(1) == draftName && main.currentIndex() == 1,
		"new untitled tab is selected after the named command-line file loaded");
	auto &first = pageAt(main, 1);
	append(first, asUtf8(u8"  Пл/ан :& ср*ок|и.rs  \nвторая строка"));
	require(main.tabText(1) == shown + '*' && window.windowTitle().contains(title), "first line supplies a sanitized, literal title");
	require(first.send(SCI_GETLEXER) == SCLEX_RUST, "extension in the content title selects the Rust lexer");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	require(sub->count() == 1 && sub->tabText(0) == shown + '*', "content title appears in both panes");
	command(window, IDM_FILE_NEW);
	auto &second = pageAt(*sub, 1);
	require(sub->tabText(1) == draftName, "a renamed draft frees its new-document number");
	append(second, title.toUpper().toUtf8());
	require(sub->tabText(1) == draftName + '*', "duplicate first line is refused across both panes ignoring case");
	auto replace = [&](const QByteArray &value) {
		second.send(SCI_SETSEL, 0, second.send(SCI_GETLENGTH));
		second.sends(SCI_REPLACESEL, 0, value.constData());
	};
	const QString longName(62, QChar('a'));
	replace(longName.toUtf8() + asUtf8(u8"🌍x"));
	require(sub->tabText(1) == longName + '*', "63 UTF-16 units do not leave a split surrogate in a title");
	replace(QByteArray(255, '/') + asUtf8(u8"т🌍"));
	require(sub->tabText(1) == QStringLiteral("т🌍*"), "stripping invalid characters preserves UTF-8 split across read chunks");
	replace(asUtf8(u8"Задачи\nвторая"));
	require(sub->tabText(1) == QStringLiteral("Задачи*"), "first line supplies the new title");
	append(second, asUtf8(u8" строка"));
	require(sub->tabText(1) == QStringLiteral("Задачи*"), "changes on later lines keep the title");
	replace("<>/?*");
	require(sub->tabText(1) == QStringLiteral("Задачи*"), "an empty sanitized first line keeps the previous title");
	second.send(SCI_UNDO);
	require(sub->tabText(1) == QStringLiteral("Задачи*") && text(second).startsWith(asUtf8(u8"Задачи")), "Undo recomputes the first line");
	replace(asUtf8(u8"Убрать"));
	second.send(SCI_UNDO);
	require(sub->tabText(1) == QStringLiteral("Задачи*"), "Undo restores a different first-line title");
}

void ambiguousBytesSession(QMainWindow &window, QTabWidget &tabs, bool restart)
{
	require(tabs.count() == 1, "one Windows-932 file");
	auto &page = pageAt(tabs, 0);
	if (!restart)
	{
		command(window, IDM_FORMAT_SHIFT_JIS);
		require(text(page) == asUtf8(u8"ⅰ") && !window.isWindowModified(), "display the noncanonical CP932 input");
		append(page, "!");
		return;
	}
	require(text(page) == asUtf8(u8"ⅰ!") && window.isWindowModified(), "recover the edit and its source encoding");
	command(window, IDM_FILE_SAVE);
	require(bytes("alias.txt") == QByteArray::fromHex("eeef21") && !window.isWindowModified(),
		"the recovered document saves the original spelling of the unchanged character");
	command(window, IDM_FORMAT_CONV2_AS_UTF_8);
	command(window, IDM_FILE_SAVE);
	require(bytes("alias.txt") == asUtf8(u8"ⅰ!") && !window.isWindowModified(), "explicit conversion saves the recovered text");
}


void legacySingleByteSession(QMainWindow &window, QTabWidget &tabs, bool restart)
{
	require(tabs.count() == 1, "one auto-detected Windows-1251 file");
	auto &page = pageAt(tabs, 0);
	auto *charset = window.findChild<QLabel *>("statusCharset");
	require(charset, "status bar encoding display");
	const QByteArray expected = asUtf8(u8"Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. Сегодня утром мы проверяем сохранение документа без потери данных. ");
	if (!restart)
	{
		require(charset->text() == "Windows-1251", "auto-detection chose Windows-1251");
		require(text(page) == expected && !window.isWindowModified(), "decoded Cyrillic exact and clean");
		append(page, "!");
		require(window.isWindowModified(), "the ASCII edit is dirty before the close");
		return;
	}
	require(text(page) == expected + "!" && window.isWindowModified(),
		"restart recovery restores the exact dirty text");
	require(charset->text() == "Windows-1251", "recovered document keeps Windows-1251");
	command(window, IDM_FILE_SAVE);
	require(!window.isWindowModified(),
		"a recovered single-byte legacy document saves — single-byte encodings are bijective, never ambiguous");
}


void spellingSnapshotSession(QMainWindow &window, QTabWidget &tabs, bool restart)
{
	require(tabs.count() == 1, "one mixed-spelling CP932 file");
	auto &page = pageAt(tabs, 0);
	const QByteArray original = QByteArray::fromHex("eeeffa40eeef");
	if (!restart)
	{
		command(window, IDM_FORMAT_SHIFT_JIS);
		require(text(page) == asUtf8(u8"ⅰⅰⅰ") && !window.isWindowModified(), "three mixed-spelling characters display");
		append(page, "!");
		require(window.isWindowModified(), "the ASCII edit is dirty");
		// Mirror the acceptance repro exactly: IntervalSeconds=1 in the profile,
		// then keep the editor alive until the PERIODIC snapshot captures the
		// edit. The close afterwards reuses that backup instead of re-capturing.
		const QString sessionDir = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) + "/kuspad-plus-plus/session";
		const QByteArray wanted = asUtf8(u8"ⅰⅰⅰ!");
		bool captured = false;
		QElapsedTimer deadline;
		deadline.start();
		while (!captured && deadline.elapsed() < 8000)
		{
			QCoreApplication::processEvents();
			for (const auto &name : QDir(sessionDir).entryList({"buffer-*"}, QDir::Files))
			{
				QFile candidate(sessionDir + '/' + name);
				if (candidate.open(QIODevice::ReadOnly) && candidate.readAll() == wanted)
					captured = true;
			}
			if (!captured)
				QThread::msleep(40);
		}
		require(captured, "periodic snapshot captured the exact edit bytes before the close");
		return;
	}
	require(text(page) == asUtf8(u8"ⅰⅰⅰ!") && window.isWindowModified(),
		"recovery after a periodic snapshot restores the exact dirty text");
	command(window, IDM_FILE_SAVE);
	require(!window.isWindowModified() && bytes("snap.txt") == original + "!",
		"restored document saves the exact original spellings plus the edit");
}


// The user-defined session file extension of the original (MISC IDC_EDIT_SESSIONFILEEXT,
// GUIConfig sessionExt): recognition in every open path, save dialog suffix and
// filters, anti-recursion on load. Sessions use the "mysession" extension.
void sessionExtStage(QMainWindow &window, QTabWidget &tabs, const QByteArray &stage)
{
	if (stage == "sext-ui" || stage == "sext-reset")
	{
		const bool clearing = stage == "sext-reset";
		QTimer::singleShot(0, [&window, clearing] {
			auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			require(dlg, "Preferences is visible");
			auto *categories = dlg->findChild<QListWidget *>();
			const auto misc = categories->findItems(QString::fromUtf8(asUtf8(u8"Разное")), Qt::MatchExactly);
			require(misc.size() == 1, "MISC preferences category");
			categories->setCurrentItem(misc.first());
			auto *edit = dlg->findChild<QLineEdit *>("sessionFileExt");
			require(edit && edit->isVisible(), "session extension field on the MISC page");
			if (!clearing)
			{
				require(edit->text().isEmpty(), "factory default has no custom session extension");
				edit->setText(QStringLiteral("mysession"));
			}
			else
			{
				require(edit->text() == "mysession", "the stored value survives the restart");
				edit->clear();
			}
			QMetaObject::invokeMethod(dlg, "accept", Qt::DirectConnection);
		});
		command(window, IDM_SETTING_PREFERENCE);
		return;
	}
	if (stage == "sext-save")
	{
		require(tabs.count() == 1, "one document for the session save");
		// Round one: a bare chosen name gets the configured extension appended.
		driveFileDialog({}, false, "save session picker", [](QFileDialog &dialog, QLineEdit &edit) {
			typeFileNameKeys(&edit, QStringLiteral("keep"));
			QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
			return true;
		});
		command(window, IDM_FILE_SAVESESSION);
		QByteArray written;
		for (int i = 0; i < 100 && written.isEmpty(); ++i)
		{
			QCoreApplication::processEvents();
			QFile candidate(QStringLiteral("keep.mysession"));
			if (candidate.open(QIODevice::ReadOnly))
				written = candidate.readAll();
			if (written.isEmpty())
				QThread::msleep(20);
		}
		require(!written.isEmpty(), "bare save-session name is stored with the custom extension appended");
		require(!QFileInfo::exists(QStringLiteral("keep")), "no extensionless file is written");
		require(written.contains("<NotepadPlus>") || written.contains("Session"), "written session is xml");
		// Round two: the same target exists now — exactly one overwrite
		// confirmation on the final path, and cancelling writes nothing. The
		// save then returns to the file chooser, exactly like a user who picks
		// another name; the test rejects it to end the save without writing.
		const QByteArray before = bytes("keep.mysession");
		int confirms = 0, phase = 0;
		auto *driver = new QTimer(&window);
		QObject::connect(driver, &QTimer::timeout, &window, [&confirms, &phase] {
			if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			{
				if (dialog->objectName() != "sessionOverwriteConfirm" || phase != 1)
					return;
				++confirms;
				for (auto *button : dialog->buttons())
					if (dialog->buttonRole(button) == QMessageBox::RejectRole)
					{
						phase = 2;
						button->click();
						return;
					}
				return;
			}
			auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
			if (!chooser)
				return;
			if (phase == 0)
			{
				auto *edit = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
				if (!edit)
					return;
				phase = 1;
				typeFileNameKeys(edit, QStringLiteral("keep"));
				QMetaObject::invokeMethod(chooser, "accept", Qt::DirectConnection);
			}
			else if (phase == 2)
			{
				phase = 3;
				QMetaObject::invokeMethod(chooser, "reject", Qt::DirectConnection);
			}
		});
		driver->start(30);
		command(window, IDM_FILE_SAVESESSION);
		QElapsedTimer settle;
		settle.start();
		while (phase != 3 && settle.elapsed() < 6000)
		{
			QCoreApplication::processEvents();
			QThread::msleep(20);
		}
		driver->stop();
		driver->deleteLater();
		require(phase == 3, "cancelled overwrite returned to the chooser and the save ended");
		require(confirms == 1, "exactly one overwrite confirmation for the existing final path");
		require(bytes("keep.mysession") == before, "cancelled overwrite preserves the file byte for byte");
		// Round three: accepting the single confirmation writes the session.
		confirms = 0;
		phase = 0;
		auto *acceptDriver = new QTimer(&window);
		QObject::connect(acceptDriver, &QTimer::timeout, &window, [&confirms, &phase] {
			if (auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			{
				if (dialog->objectName() != "sessionOverwriteConfirm" || phase != 1)
					return;
				++confirms;
				for (auto *button : dialog->buttons())
					if (dialog->buttonRole(button) == QMessageBox::AcceptRole)
					{
						phase = 2;
						button->click();
						return;
					}
				return;
			}
			auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
			if (chooser && phase == 0)
			{
				auto *edit = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
				if (!edit)
					return;
				phase = 1;
				typeFileNameKeys(edit, QStringLiteral("keep"));
				QMetaObject::invokeMethod(chooser, "accept", Qt::DirectConnection);
			}
		});
		acceptDriver->start(30);
		command(window, IDM_FILE_SAVESESSION);
		settle.restart();
		while (phase != 2 && settle.elapsed() < 6000)
		{
			QCoreApplication::processEvents();
			QThread::msleep(20);
		}
		acceptDriver->stop();
		acceptDriver->deleteLater();
		require(phase == 2, "accepted overwrite completed the save");
		require(confirms == 1, "overwrite is confirmed once again");
		require(bytes("keep.mysession").contains("Session"), "accepted overwrite writes the session file");
		return;
	}
	if (stage == "sext-open" || stage == "sext-recursion" || stage == "sext-tie")
	{
		// The session file named on the command line loaded as a session: the
		// real document is open and no tab shows the session xml itself.
		require(tabs.count() == 1 && tabs.tabText(0) == QString::fromUtf8(asUtf8(u8"файл.txt")),
			"session file argument loads the referenced document, not itself");
		require(text(pageAt(tabs, 0)) == QByteArray(asUtf8(u8"строка данных\n")), "referenced document bytes exact");
		return;
	}
	if (stage == "sext-interactive")
	{
		require(tabs.count() == 1 && tabs.tabText(0) == QString::fromUtf8(asUtf8(u8"другой.txt")), "one dirty starter document");
		auto &dirty = pageAt(tabs, 0);
		append(dirty, "!");
		require(window.isWindowModified(), "starter document is dirty before the interactive open");
		// File > Open fed the .mysession file: the recognition of the original
		// is central, so the interactive dialog loads it as a session too.
		driveFileDialog(QStringLiteral("x.mysession"), false, "interactive open picker");
		command(window, IDM_FILE_OPEN);
		bool merged = false;
		QElapsedTimer clock;
		clock.start();
		while (!merged && clock.elapsed() < 6000)
		{
			QCoreApplication::processEvents();
			for (int i = 0; i < tabs.count(); ++i)
				if (tabs.tabText(i) == QString::fromUtf8(asUtf8(u8"файл.txt")))
					merged = true;
			if (!merged)
				QThread::msleep(30);
		}
		require(merged, "interactively opened session file merges its documents");
		for (int i = 0; i < tabs.count(); ++i)
			require(!tabs.tabText(i).endsWith(".mysession"), "the session xml never opens as a document");
		require(text(dirty).endsWith("!") && tabs.tabText(0).contains(u'*'), "the dirty tab survives the merge with its edit");
		dirty.send(SCI_UNDO);
		require(!window.isWindowModified(), "undoing the probe edit leaves a clean close");
		return;
	}
	if (stage == "sext-invalid")
	{
		// A damaged session file reports the parse error instead of opening as
		// a document; the recognition happens before any content decision.
		require(tabs.count() == 1, "only the implicit draft at startup");
		bool answered = false;
		auto *answerer = new QTimer(&window);
		QObject::connect(answerer, &QTimer::timeout, &window, [&answered] {
			auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (!dialog)
				return;
			for (auto *button : dialog->buttons())
				if (dialog->buttonRole(button) == QMessageBox::AcceptRole)
				{
					answered = true;
					button->click();
					return;
				}
		});
		answerer->start(40);
		driveFileDialog(QStringLiteral("broken.mysession"), false, "invalid session open picker");
		command(window, IDM_FILE_OPEN);
		QElapsedTimer clock;
		clock.start();
		while (!answered && clock.elapsed() < 6000)
		{
			QCoreApplication::processEvents();
			QThread::msleep(30);
		}
		answerer->stop();
		require(answered, "invalid session file shows the localized error dialog");
		for (int i = 0; i < tabs.count(); ++i)
			require(!tabs.tabText(i).endsWith(".mysession"), "the broken session never opens as a document");
		require(tabs.count() == 1, "only the implicit draft remains");
		return;
	}
	if (stage == "sext-plain" || stage == "sext-garbage")
	{
		// Without a configured extension (or with a garbage one) the same file
		// is an ordinary document again.
		require(tabs.count() == 1 && tabs.tabText(0) == QStringLiteral("x.mysession"), "unrecognized file opens as a document");
		require(text(pageAt(tabs, 0)).contains("<NotepadPlus>"), "the xml bytes are plain document content");
		return;
	}
	if (stage == "sext-save-invalid" || stage == "sext-save-unicode")
	{
		require(tabs.count() == 1, "one document for the validation save");
		const bool unicode = stage == "sext-save-unicode";
		const QString wanted = unicode ? QString::fromUtf8(asUtf8(u8"keepu.сеанс")) : QStringLiteral("existing");
		// The invalid value must not even become a filter or a default
		// suffix: no redirection, no arbitrary mask — exactly like absent.
		driveFileDialog({}, false, "validation save picker", [unicode](QFileDialog &dialog, QLineEdit &edit) {
			if (!unicode)
				require(dialog.defaultSuffix().isEmpty(), "path separators in the value disable the default suffix");
			typeFileNameKeys(&edit, unicode ? QStringLiteral("keepu") : QStringLiteral("existing"));
			QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
			return true;
		});
		command(window, IDM_FILE_SAVESESSION);
		QByteArray written;
		for (int i = 0; i < 100 && written.isEmpty(); ++i)
		{
			QCoreApplication::processEvents();
			QFile candidate(wanted);
			if (candidate.open(QIODevice::ReadOnly))
				written = candidate.readAll();
			if (written.isEmpty())
				QThread::msleep(20);
		}
		if (unicode)
		{
			require(!written.isEmpty() && written.contains("Session"), "a correct Unicode extension is appended to the bare name");
			return;
		}
		require(!written.isEmpty() && written.contains("Session"), "invalid extension: the session is saved under the typed name");
		require(!QFileInfo::exists(QStringLiteral("wrong")), "invalid extension: no traversal-resolved file is created");
		require(QFileInfo(QStringLiteral("existing.x")).isDir()
			&& QDir(QStringLiteral("existing.x")).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty(),
			"invalid extension: the look-alike directory stays untouched");
		return;
	}
	if (stage == "sext-dot")
	{
		// GUI/sessionExt="." must never capture extensionless names: the file
		// LICENSE with valid session content is an ordinary document here.
		require(tabs.count() == 1 && tabs.tabText(0) == QStringLiteral("LICENSE"), "extensionless file opens as a document");
		require(text(pageAt(tabs, 0)).contains("<NotepadPlus>"), "the session-looking bytes stay plain content");
		return;
	}
	require(false, "unknown sext stage");
}

void spellingSession(QMainWindow &window, QTabWidget &tabs)
{
	require(tabs.count() == 1, "one mixed-spelling CP932 file");
	auto &page = pageAt(tabs, 0);
	command(window, IDM_FORMAT_SHIFT_JIS);
	require(text(page) == asUtf8(u8"ⅰⅰa") && !window.isWindowModified(), "mixed spellings display as ordinary Unicode");
	const QByteArray original = QByteArray::fromHex("eeeffa4061");
	require(bytes("mixed.txt") == original, "mixed fixture on disk");
	auto save = [&] {
		if (!window.isWindowModified())
			return; // Undo can return exactly to the saved content; nothing to write.
		command(window, IDM_FILE_SAVE);
		require(!window.isWindowModified(), "saving the mixed document succeeds");
	};
	auto select = [&](sptr_t from, sptr_t to, const char *with) {
		page.send(SCI_SETSEL, from, to);
		page.sends(SCI_REPLACESEL, 0, with);
	};

	append(page, "X");
	save();
	require(bytes("mixed.txt") == original + "X", "an ASCII edit at the end preserves both original spellings");
	page.send(SCI_UNDO);
	require(window.isWindowModified(), "Undo marks the document dirty again");
	save();
	require(bytes("mixed.txt") == original, "saving right after Undo restores the exact initial bytes");

	select(3, 3, "b");
	save();
	require(bytes("mixed.txt") == QByteArray::fromHex("eeef62fa4061"), "insertion between the neighbours keeps each spelling");
	page.send(SCI_UNDO);
	save();

	select(0, 3, "");
	save();
	require(bytes("mixed.txt") == QByteArray::fromHex("fa4061"), "deleting the first neighbour removes EE EF");
	page.send(SCI_UNDO);
	save();
	require(bytes("mixed.txt") == original, "Undo of the deletion restores exact bytes again");

	select(3, 6, "");
	save();
	require(bytes("mixed.txt") == QByteArray::fromHex("eeef61"), "deleting the second neighbour removes FA 40");
	page.send(SCI_UNDO);
	save();

	select(7, 7, "ⅰ");
	save();
	const QByteArray grown = bytes("mixed.txt");
	require(grown.startsWith(original) && grown.size() == original.size() + 2
		&& (grown.endsWith(QByteArray::fromHex("eeef")) || grown.endsWith(QByteArray::fromHex("fa40"))),
		"an inserted copy of the same character gets the two-byte canonical spelling");
	page.send(SCI_UNDO);
	save();

	select(0, 3, "");
	select(0, 0, "ⅰ");
	select(0, 3, "");
	page.send(SCI_UNDO);
	save();
	require(bytes("mixed.txt") == QByteArray::fromHex("fa40fa4061"),
		"undoing the deletion of retyped text keeps its canonical spelling, not the older look-alike tag");
	page.send(SCI_UNDO);
	page.send(SCI_UNDO);
	save();
	require(bytes("mixed.txt") == original, "undoing the genuine original deletion still restores its spelling");

	select(7, 7, "🌍");
	answerCommand(window, IDM_FILE_SAVE, {QMessageBox::AcceptRole});
	require(bytes("mixed.txt") == original && window.isWindowModified(),
		"a genuinely unrepresentable character is still rejected with the disk untouched");
	page.send(SCI_UNDO);
	save();

	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	require(sub && sub->count() == 1, "the document is shared with the second view");
	auto &clone = pageAt(*sub, 0);
	require(text(clone) == asUtf8(u8"ⅰⅰa"), "the clone shows the same text");
	clone.send(SCI_SETSEL, 7, 7);
	clone.sends(SCI_REPLACESEL, 0, "z");
	save();
	require(bytes("mixed.txt") == original + "z", "editing through the shared second view preserves the spellings");

	select(0, 3, "");
	select(0, 3, "");
	save();
	require(bytes("mixed.txt") == "az", "two deletions at one position of the shared document are both tracked");
	page.send(SCI_UNDO);
	page.send(SCI_UNDO);
	save();
	require(bytes("mixed.txt") == original + "z", "undoing both shared deletions restores both exact spellings");

	choose(window, IDM_FILE_SAVEAS, QStringLiteral("copied.txt"));
	require(bytes("copied.txt") == original + "z" && bytes("mixed.txt") == original + "z",
		"Save As writes the exact spellings under the new name and leaves the source file intact");
	require(!window.isWindowModified(), "Save As marks the copy saved");
}



// A real mouse press inside an editor activates its view, like a user clicking
// the pane before using menu commands on it.
void click(ScintillaEditBase &page)
{
	QMouseEvent press(QEvent::MouseButtonPress, QPointF(page.rect().center()), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
	QApplication::sendEvent(&page, &press);
	QMouseEvent release(QEvent::MouseButtonRelease, QPointF(page.rect().center()), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
	QApplication::sendEvent(&page, &release);
}

void spellingLifecycle(QMainWindow &window, QTabWidget &tabs)
{
	// A shared document whose clone tab closes mid-editing must stay fully
	// tracked in the surviving view, and later unrelated open/close cycles
	// (which destroy and recycle editor widgets) must not disturb it.
	require(tabs.count() == 2, "lifecycle opens the spelling file and an ordinary file");
	tabs.setCurrentIndex(0);
	auto &page = pageAt(tabs, 0);
	command(window, IDM_FORMAT_SHIFT_JIS);
	require(text(page) == asUtf8(u8"ⅰⅰa"), "lifecycle fixture decoded");
	const QByteArray original = QByteArray::fromHex("eeeffa4061");

	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	require(sub && sub->count() == 1, "lifecycle clone in the second view");
	auto &clone = pageAt(*sub, 0);
	// The first tracked edit goes through the clone, so its widget owns the
	// election; closing that very tab must hand the responsibility over safely.
	append(clone, "x");
	click(clone);
	command(window, IDM_FILE_CLOSE);
	require(sub->count() == 0 && tabs.count() == 2, "closing the clone tab keeps the document in the main view");
	auto &survivor = pageAt(tabs, 0);
	require(text(survivor) == asUtf8(u8"ⅰⅰax"), "the surviving view keeps the shared edits");

	click(survivor);
	// A separate insertion away from the earlier append: contiguous appends would
	// legitimately coalesce into one undo step inside Scintilla.
	survivor.send(SCI_SETSEL, 0, 0);
	survivor.sends(SCI_REPLACESEL, 0, "y");
	survivor.send(SCI_UNDO);
	require(text(survivor) == asUtf8(u8"ⅰⅰax"), "undo in the surviving view reverts only the last edit");
	command(window, IDM_FILE_SAVE);
	require(bytes("life.txt") == original + "x", "saving from the surviving view preserves both spellings");

	// Unrelated documents opening and closing recycle editor widgets in the
	// same session; neither the tracked document nor the editing must break.
	tabs.setCurrentIndex(1);
	append(pageAt(tabs, 1), "temporary");
	answerCommand(window, IDM_FILE_CLOSE, {QMessageBox::DestructiveRole, QMessageBox::NoRole});
	require(tabs.count() == 1, "the ordinary document closes independently");
	command(window, IDM_FILE_NEW);
	require(tabs.count() == 2, "a new draft opens after the recycling");
	append(pageAt(tabs, 1), "scratch");
	answerCommand(window, IDM_FILE_CLOSE, {QMessageBox::DestructiveRole, QMessageBox::NoRole});
	tabs.setCurrentIndex(0);

	append(survivor, "z");
	command(window, IDM_FILE_SAVE);
	require(bytes("life.txt") == original + "xz", "the tracked document still saves exact spellings after widget recycling");
	survivor.send(SCI_UNDO);
	command(window, IDM_FILE_SAVE);
	require(bytes("life.txt") == original + "x", "undo after widget recycling still restores exact bytes");
}

void paint(ScintillaEditBase &page)
{
	require(page.isVisible(), "can paint the active editor");
	QEventLoop loop;
	QTimer timeout;
	QObject::connect(&timeout, &QTimer::timeout, &loop, [] { qFatal("No Scintilla paint on private display"); });
	QObject::connect(&page, &ScintillaEditBase::painted, &loop, &QEventLoop::quit);
	timeout.start(3000);
	page.viewport()->update();
	loop.exec();
}

void viewIs(ScintillaEditBase &page, sptr_t docLine, sptr_t subLine, sptr_t horizontal)
{
	paint(page);
	paint(page);
	const auto display = page.send(SCI_GETFIRSTVISIBLELINE);
	const auto line = page.send(SCI_DOCLINEFROMVISIBLE, display);
	const auto offset = display - page.send(SCI_VISIBLEFROMDOCLINE, line);
	const auto x = page.send(SCI_GETXOFFSET);
	if (line != docLine || offset != subLine || x != horizontal)
		qFatal("Session stage %s: viewport line/subline/x %lld/%lld/%lld, expected %lld/%lld/%lld",
			qgetenv("NPP_SESSION_TEST_STAGE").constData(), qlonglong(line), qlonglong(offset), qlonglong(x),
			qlonglong(docLine), qlonglong(subLine), qlonglong(horizontal));
}

void viewportStage(QMainWindow &window, QTabWidget &tabs, const QByteArray &stage)
{
	constexpr int wideLine = 1123, wrappedLine = 493, horizontal = 407, subLine = 2;
	require(tabs.count() == 2, "large plain file and wrapped Rust file");
	auto &wide = pageAt(tabs, 0);
	auto &wrapped = pageAt(tabs, 1);
	if (stage == "viewport-quick-close")
	{
		require(tabs.currentIndex() == 0 && !wrapped.isVisible(), "wrapped file stays in the background");
		return;
	}
	if (stage == "viewport-user-scroll")
	{
		require(tabs.currentIndex() == 0 && !wrapped.isVisible(), "second file has not been shown");
		tabs.setCurrentIndex(1);
		constexpr int newTop = 689;
		const auto position = wrapped.send(SCI_POSITIONFROMLINE, newTop + 2);
		wrapped.send(SCI_GOTOPOS, position);
		wrapped.sends(SCI_ADDTEXT, 1, "x");
		wrapped.send(SCI_SETFIRSTVISIBLELINE, wrapped.send(SCI_VISIBLEFROMDOCLINE, newTop));
		viewIs(wrapped, newTop, 0, 0);
		require(wrapped.send(SCI_GETCURRENTPOS) == position + 1 && window.isWindowModified(),
			"edits before paint retain the new caret and viewport");
		return;
	}
	if (stage == "viewport-save")
	{
		tabs.setCurrentIndex(0);
		paint(wide);
		wide.send(SCI_GOTOPOS, wide.send(SCI_POSITIONFROMLINE, wideLine + 3) + 63);
		wide.send(SCI_SETSCROLLWIDTH, 5000);
		wide.send(SCI_SETFIRSTVISIBLELINE, wideLine);
		wide.send(SCI_SETXOFFSET, horizontal);
		viewIs(wide, wideLine, 0, horizontal);
		tabs.setCurrentIndex(1);
		command(window, IDM_VIEW_WRAP);
		wrapped.send(SCI_COLOURISE, 0, -1);
		for (const int header : {8, 84, 436})
			wrapped.send(SCI_FOLDLINE, header, SC_FOLDACTION_CONTRACT);
		wrapped.send(SCI_GOTOPOS, wrapped.send(SCI_POSITIONFROMLINE, wrappedLine + 1));
		wrapped.send(SCI_SETFIRSTVISIBLELINE, wrapped.send(SCI_VISIBLEFROMDOCLINE, wrappedLine));
		paint(wrapped);
		require(wrapped.send(SCI_WRAPCOUNT, wrappedLine) > subLine, "long Rust source line wraps at least three times");
		wrapped.send(SCI_SETFIRSTVISIBLELINE, wrapped.send(SCI_VISIBLEFROMDOCLINE, wrappedLine) + subLine);
	}
	else if (stage == "viewport-active-plain")
	{
		require(tabs.currentIndex() == 0, "plain tab active after restart");
		viewIs(wide, wideLine, 0, horizontal);
		tabs.setCurrentIndex(1);
	}
	else
		require(stage == "viewport-active-wrapped" && tabs.currentIndex() == 1, "wrapped tab active after restart");
	require(wrapped.send(SCI_GETWRAPMODE) == SC_WRAP_WORD, "word wrap restored on this file");
	for (const int header : {8, 84, 436})
		require(!wrapped.send(SCI_GETFOLDEXPANDED, header) && !wrapped.send(SCI_GETLINEVISIBLE, header + 1),
			"folds before the visible region are collapsed");
	viewIs(wrapped, wrappedLine, subLine, 0);
	if (stage != "viewport-save")
	{
		tabs.setCurrentIndex(0);
		viewIs(wide, wideLine, 0, horizontal);
		tabs.setCurrentIndex(1);
		viewIs(wrapped, wrappedLine, subLine, 0);
		tabs.setCurrentIndex(0);
	}
}

void selectionStage(QTabWidget &tabs, bool prepare)
{
	const int modes[] = {SC_SEL_STREAM, SC_SEL_RECTANGLE, SC_SEL_LINES, SC_SEL_THIN};
	require(tabs.count() == 4, "one document for each native selection mode");
	for (int i = 0; i < tabs.count(); ++i)
	{
		tabs.setCurrentIndex(i);
		auto &page = pageAt(tabs, i);
		const auto mode = modes[i];
		const auto anchor = mode == SC_SEL_LINES ? page.send(SCI_GETLINEENDPOSITION, 3) : page.send(SCI_POSITIONFROMLINE, 3) + 4;
		const int column = mode == SC_SEL_LINES ? 0 : (mode == SC_SEL_THIN ? 4 : 1);
		const auto caret = page.send(SCI_POSITIONFROMLINE, 1) + column;
		auto select = [&] {
			page.send(SCI_CLEARSELECTIONS);
			page.send(SCI_CHANGESELECTIONMODE, mode);
			page.send(SCI_SETANCHOR, anchor);
			page.send(SCI_SETCURRENTPOS, caret);
		};
		if (prepare)
			select();
		if (page.send(SCI_GETSELECTIONMODE) != mode || page.send(SCI_GETMOVEEXTENDSSELECTION)
			|| page.send(SCI_GETANCHOR) != anchor || page.send(SCI_GETCURRENTPOS) != caret)
			qFatal("Session stage %s: selection mode %d restored as %lld, extend=%lld, anchor/caret=%lld/%lld, expected %lld/%lld",
				qgetenv("NPP_SESSION_TEST_STAGE").constData(), mode, qlonglong(page.send(SCI_GETSELECTIONMODE)),
				qlonglong(page.send(SCI_GETMOVEEXTENDSSELECTION)), qlonglong(page.send(SCI_GETANCHOR)),
				qlonglong(page.send(SCI_GETCURRENTPOS)), qlonglong(anchor), qlonglong(caret));
		auto state = [&] {
			return QByteArray::number(page.send(SCI_GETSELECTIONMODE)) + ' ' + QByteArray::number(page.send(SCI_GETANCHOR)) + ' '
				+ QByteArray::number(page.send(SCI_GETCURRENTPOS)) + ' ' + QByteArray::number(page.send(SCI_GETMOVEEXTENDSSELECTION));
		};
		QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
		QApplication::sendEvent(&page, &right);
		const auto after = state();
		if (mode == SC_SEL_STREAM)
			require(page.send(SCI_GETSELECTIONEMPTY), "ordinary Right key collapses a stream selection");
		const auto name = QStringLiteral("right-%1.txt").arg(mode);
		if (prepare)
		{
			QFile expected(name);
			require(expected.open(QIODevice::WriteOnly) && expected.write(after) == after.size(),
				"record ordinary Right-key behaviour for each selection mode");
			select();
		}
		else if (bytes(name) != after)
			qFatal("Right key after restore, mode %d: resulting state %s, expected %s", mode, after.constData(), bytes(name).constData());
	}
}

// Batch replacement crash consistency: a successful Replace in Files publishes
// the disk bytes, applies them to the live document and reaches the save point
// before the session snapshot — a crash right after the command must restart
// into exactly that state, never into the pre-replacement backup.
const QByteArray scanOriginal = QByteArray(asUtf8(u8"метка первая\r\n")) + '\0' + asUtf8(u8"метка вторая\r\n");
const QString scanDirName = QStringLiteral("скан");
const QString scanTargetName = scanDirName + u'/' + QStringLiteral("замена.txt");

template <typename T> T *scanControl(QWidget *root, const char *name)
{
	auto *control = root->findChild<T *>(QString::fromUtf8(name));
	require(control, "scan dialog control exists");
	return control;
}

void answerReplaceConfirmRound(int rounds)
{
	QTimer::singleShot(rounds ? 5 : 0, [rounds] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		if (!box)
		{
			if (rounds < 1400)
				answerReplaceConfirmRound(rounds + 1);
			return;
		}
		// The batch confirmation offers both choices; anything else is left alone.
		if (box->button(QMessageBox::Ok) && box->button(QMessageBox::Cancel))
			box->button(QMessageBox::Ok)->click();
	});
}

void answerReplaceConfirm()
{
	answerReplaceConfirmRound(0);
}

void pumpBatch()
{
	for (int i = 0; i < 400; ++i)
	{
		QCoreApplication::processEvents();
		if (!QApplication::activeModalWidget())
			break;
		QThread::msleep(2);
	}
	for (int i = 0; i < 120; ++i)
		QCoreApplication::processEvents();
}

QByteArray replacedScan()
{
	auto expected = scanOriginal;
	expected.replace(asUtf8(u8"метка"), asUtf8(u8"итог"));
	return expected;
}

void replaceCrashPrepare(QMainWindow &window, QTabWidget &tabs)
{
	require(tabs.count() == 1 && tabs.tabText(0) == QStringLiteral("замена.txt"), "scan target open from the command line");
	auto *page = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	require(page, "scan target editor");
	require(text(*page) == scanOriginal, "scan target loads without the byte order mark");
	const auto typeQ = [&] {
		page->send(SCI_SETSEL, 0, 0);
		page->sends(SCI_REPLACESEL, 0, "Q");
	};
	typeQ();
	// The unrelated unsaved neighbor draft that must survive everything.
	command(window, IDM_FILE_NEW);
	for (int i = 0; i < 15; ++i)
		QCoreApplication::processEvents();
	auto *draftPage = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	require(draftPage && draftPage != page, "untitled neighbor draft");
	draftPage->sends(SCI_REPLACESEL, 0, "!");
	tabs.setCurrentWidget(page);
	QCoreApplication::processEvents();
	// Record the file replacement exactly like a user, through the real dialog.
	command(window, IDM_MACRO_STARTRECORDINGMACRO);
	command(window, IDM_SEARCH_FINDINFILES);
	for (int i = 0; i < 80; ++i)
		QCoreApplication::processEvents();
	QWidget *dialog = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *candidate = qobject_cast<QDialog *>(widget))
			if (candidate->findChild<QComboBox *>(QStringLiteral("findWhat")))
				dialog = candidate;
	require(dialog, "find-in-files dialog open");
	scanControl<QComboBox>(dialog, "findWhat")->setEditText(QString::fromUtf8("метка"));
	scanControl<QComboBox>(dialog, "replaceWith")->setEditText(QString::fromUtf8("итог"));
	scanControl<QComboBox>(dialog, "findDirectory")->setEditText(QDir::current().absoluteFilePath(scanDirName));
	scanControl<QComboBox>(dialog, "findFilters")->setEditText(QStringLiteral("*.txt"));
	answerReplaceConfirm();
	scanControl<QPushButton>(dialog, "replaceInFiles")->click();
	pumpBatch();
	dialog->close();
	for (int i = 0; i < 30; ++i)
		QCoreApplication::processEvents();
	command(window, IDM_MACRO_STOPRECORDINGMACRO);
	// Reset the fixture through the editor like a user retyping the original:
	// the save publishes a disk revision the application itself knows.
	page->send(SCI_SETUNDOCOLLECTION, 0);
	page->send(SCI_CLEARALL);
	page->send(SCI_SETUNDOCOLLECTION, 1);
	page->sends(SCI_ADDTEXT, scanOriginal.size(), scanOriginal.constData());
	tabs.setCurrentWidget(page);
	QCoreApplication::processEvents();
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 20; ++i)
		QCoreApplication::processEvents();
	require(bytes(scanTargetName) == "\xef\xbb\xbf" + scanOriginal, "fixture restored through a real save");
	typeQ();
	// The actual test: accepted batch replacement of the recorded macro, then
	// an immediate hard exit. Nothing between the synchronous return and the
	// exit may pump events: even one processed round lets the deferred snapshot
	// publish a newer generation and hides the regression this stage proves.
	answerReplaceConfirm();
	command(window, IDM_MACRO_PLAYBACKRECORDEDMACRO);
	const auto editorExpected = "Q" + replacedScan();
	require(text(*page) == editorExpected, "editor shows the exact replacement synchronously");
	require(!page->send(SCI_GETMODIFY), "document clean after the successful batch replacement");
	require(bytes(scanTargetName) == "\xef\xbb\xbf" + editorExpected, "published disk bytes exact");
	require(bytes(scanDirName + u'/' + QStringLiteral("соседний.txt")).contains(asUtf8(u8"итог")), "neighbor file replaced");
	std::puts("PASS batch-replacement consistent return before the crash");
	fflush(stdout);
	::_exit(0);
}

void replaceCrashVerify(QMainWindow &window, QTabWidget &tabs)
{
	int fileTab = -1, draftTab = -1;
	for (int i = 0; i < tabs.count(); ++i)
	{
		const QString title = tabs.tabText(i);
		if (title.contains(QStringLiteral("замена.txt")))
			fileTab = i;
		else if (title.contains(QStringLiteral("новый")))
			draftTab = i;
	}
	require(fileTab >= 0, "scan target tab restored");
	require(!tabs.tabText(fileTab).contains(u'*'), "restored scan target is clean, not pre-replacement dirty");
	auto &page = pageAt(tabs, fileTab);
	require(text(page) == "Q" + replacedScan(), "restored text is the published replacement, not the stale backup");
	require(!page.send(SCI_GETMODIFY), "restored scan target unmodified");
	require(draftTab >= 0, "unrelated draft tab restored");
	require(tabs.tabText(draftTab).contains(u'*'), "unrelated draft keeps its unsaved indicator");
	require(text(pageAt(tabs, draftTab)) == "!", "unrelated draft bytes exact");
	std::puts("PASS batch-replacement crash recovery is the published state");
	fflush(stdout);
	::_exit(0);
}

void verify()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			window = main;
	require(window, "main window exists");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	require(tabs, "document tabs exist");
	const auto stage = qgetenv("NPP_SESSION_TEST_STAGE");
	if (stage.startsWith("defaults-"))
		existingFileDefaults(*window, *tabs, stage);
	else if (stage.startsWith("draft-"))
		draftTitles(*window, *tabs, stage);
	else if (stage.startsWith("alias-"))
		ambiguousBytesSession(*window, *tabs, stage == "alias-recovered");
	else if (stage.startsWith("legacy1251-"))
		legacySingleByteSession(*window, *tabs, stage == "legacy1251-recovered");
	else if (stage.startsWith("sext-"))
		sessionExtStage(*window, *tabs, stage);
	else if (stage == "spell-life")
		spellingLifecycle(*window, *tabs);
	else if (stage == "spell-edit")
		spellingSession(*window, *tabs);
	else if (stage.startsWith("spellsnap-"))
		spellingSnapshotSession(*window, *tabs, stage == "spellsnap-recovered");
	else if (stage.startsWith("encoding-"))
		encodingSession(*window, *tabs, stage);
	else if (stage.startsWith("monitor-"))
		monitoringSession(*window, *tabs, stage);
	else if (stage == "retain-external-change" || stage == "recover-external-change")
		divergenceStage(*window, *tabs, stage == "recover-external-change");
	else if (stage.startsWith("viewport-"))
		viewportStage(*window, *tabs, stage);
	else if (stage == "selections-save" || stage == "selections-open")
		selectionStage(*tabs, stage == "selections-save");
	else if (stage == "replcrash-prepare")
	{
		replaceCrashPrepare(*window, *tabs);
		return;
	}
	else if (stage == "replcrash-verify")
	{
		replaceCrashVerify(*window, *tabs);
		return;
	}
	else if (stage == "clear-history-crash")
	{
		require(tabs->count() == 2 && tabs->tabText(1) == bomName, "clean neighbor and the UTF-8 BOM file opened");
		auto &page = pageAt(*tabs, 1);
		require(text(page) == original, "BOM file loads without its byte order mark");
		append(page, "!");
		command(*window, IDM_SEARCH_CLEAR_CHANGE_HISTORY);
		// Clear Change History must keep the unsaved indicator in the live session
		// and in every snapshot written afterwards — the parent SIGKILLs once the
		// backup of exactly this text is published.
		require(window->isWindowModified(), "clearing change history keeps the dirty state");
		return;
	}
	else if (stage == "clear-history-restored")
	{
		require(tabs->count() == 2 && tabs->tabText(0) == cleanName, "recovered tab count with the clean neighbor");
		require(tabs->tabText(1) == bomName + '*', "recovered document carries the unsaved indicator");
		require(window->isWindowModified(), "recovered document is dirty");
		auto &page = pageAt(*tabs, 1);
		require(text(page) == original + "!", "recovered text contains the edit made before the crash");
		require(text(pageAt(*tabs, 0)) == bytes(cleanName), "clean neighbor keeps its disk bytes");
		// command() proves the save action is enabled before triggering it.
		command(*window, IDM_FILE_SAVE);
		require(!window->isWindowModified() && tabs->tabText(1) == bomName, "Ctrl+S clears the unsaved indicator");
		require(bytes(bomName) == bomOriginal + "!", "Ctrl+S writes exact BOM and CRLF bytes");
		require(text(pageAt(*tabs, 0)) == bytes(cleanName) && bytes(cleanName).startsWith("external line one"),
			"clean neighbor untouched by the recovery and the save");
	}
	else if (stage == "lost-backup-exit" || stage == "damaged-backup-exit")
	{
		// Regression of the close-time loss of ordinary small files: an edit
		// captured by an early snapshot keeps needsBackup=false, then its backup
		// file vanishes or is damaged externally. The next snapshot must either
		// transparently re-capture the correct bytes from memory or fail closed —
		// never write the document clean.
		require(tabs->count() == 2 && tabs->tabText(0) == cleanName && tabs->tabText(1) == editedName,
			"the two original files opened in order");
		tabs->setCurrentIndex(1);
		append(pageAt(*tabs, 1), "Z");
		QCoreApplication::processEvents();
		const QString sessionDir = QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) + "/kuspad-plus-plus/session";
		const QByteArray wanted = original + "Z";
		QString backupPath;
		QElapsedTimer deadline;
		deadline.start();
		while (backupPath.isEmpty() && deadline.elapsed() < 9000)
		{
			QCoreApplication::processEvents();
			for (const auto &name : QDir(sessionDir).entryList({"buffer-*.utf8"}, QDir::Files))
			{
				QFile candidate(sessionDir + '/' + name);
				if (candidate.open(QIODevice::ReadOnly) && candidate.readAll() == wanted)
					backupPath = sessionDir + '/' + name;
			}
			if (backupPath.isEmpty())
				QThread::msleep(40);
		}
		require(!backupPath.isEmpty(), "periodic snapshot captured the exact edit bytes");
		if (stage == "lost-backup-exit")
		{
			require(QFile::rename(backupPath, backupPath + ".moved-away"), "backup moved away");
			// The mixed part of the repro: a second file edited and explicitly
			// saved in between, the exit itself before the next timer tick.
			tabs->setCurrentIndex(0);
			append(pageAt(*tabs, 0), "Z");
			command(*window, IDM_FILE_SAVE);
			require(!pageAt(*tabs, 0).send(SCI_GETMODIFY) && bytes(cleanName).endsWith("Z"), "second file explicitly saved");
			// The plain closeWindow() at the end of verify() must be accepted
			// without any prompt: the re-captured backup protects the first file.
		}
		else
		{
			QFile damaged(backupPath);
			require(damaged.open(QIODevice::WriteOnly) && damaged.write("BROKEN") == 6, "backup damaged");
			damaged.close();
			// Fail closed: the exit snapshot cannot verify the generation, so the
			// close is aborted with an error and the ordinary save question.
			bool saved = false;
			auto *answerer = new QTimer(window);
			answerer->setInterval(60);
			int phase = 0;
			QObject::connect(answerer, &QTimer::timeout, window, [answerer, &phase, &saved] {
				auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (!dialog)
					return;
				if (phase == 0)
				{
					// The snapshot failure notice only offers OK.
					for (auto *button : dialog->buttons())
						if (dialog->buttonRole(button) == QMessageBox::AcceptRole)
						{
							phase = 1;
							button->click();
							return;
						}
					return;
				}
				// The fail-closed exit re-asks the ordinary save question.
				for (auto *button : dialog->buttons())
					if (dialog->buttonRole(button) == QMessageBox::AcceptRole)
					{
						saved = true;
						answerer->stop();
						answerer->deleteLater();
						button->click();
						return;
					}
			});
			answerer->start();
			QTimer::singleShot(10000, window, [] { qFatal("damaged-backup-exit: dialogs unanswered"); });
			require(window->close(), "close chain completed");
			require(saved, "the fail-closed exit re-asked the save question");
			require(bytes(editedName) == original + "Z", "explicit save wrote the exact bytes");
			require(!window->isVisible(), "editor exited after the save");
			return;
		}
	}
	else if (stage == "lost-backup-restored")
	{
		require(tabs->count() == 2 && tabs->tabText(1) == editedName + '*', "edited file recovered dirty");
		require(text(pageAt(*tabs, 1)) == original + "Z", "recovered bytes are the exact edit");
		require(pageAt(*tabs, 1).send(SCI_GETMODIFY), "recovered edit is unsaved");
		require(text(pageAt(*tabs, 0)) == bytes(cleanName), "saved neighbour clean");
	}
	else if (stage == "edit-close" || stage == "edit-crash")
	{
		makeChanges(*window, *tabs);
		if (stage == "edit-crash")
		{
			// The parent waits for the backup referenced by session.xml before sending SIGKILL.
			return;
		}
	}
	else if (stage == "no-session" || stage == "demo" || stage == "empty")
	{
		const bool demo = stage == "demo";
		require(tabs->count() == 1 && tabs->tabText(0) == (demo ? QStringLiteral("пример.rs") : draftName),
			"isolated or empty startup has the expected tab");
		require(text(pageAt(*tabs, 0)).isEmpty() == !demo && !window->isWindowModified(), "initial document content");
	}
	else if (stage == "only-clean")
	{
		require(tabs->count() == 1 && tabs->tabText(0) == cleanName && text(pageAt(*tabs, 0)) == bytes(cleanName),
			"manually discarded documents stay closed");
		command(*window, IDM_FILE_CLOSE);
	}
	else if (stage == "ask-on-exit")
	{
		require(tabs->count() == 2 && tabs->currentIndex() == 1, "opened files for preferences test");
		append(pageAt(*tabs, 1), edit);
		answerCommand(*window, IDM_FILE_EXIT, {QMessageBox::RejectRole});
		require(window->isVisible() && window->isWindowModified() && text(pageAt(*tabs, 1)) == original + edit,
			"cancelled exit leaves the editor and edits intact");
		answerCommand(*window, IDM_FILE_EXIT, {QMessageBox::DestructiveRole, QMessageBox::NoRole});
		require(!window->isVisible(), "exit accepted after explicit discard");
		return;
	}
	else if (stage == "remember-paths")
	{
		require(tabs->count() == 2 && tabs->tabText(0) == cleanName && tabs->tabText(1) == editedName,
			"session remembers named files with periodic backups disabled");
		require(!window->isWindowModified() && text(pageAt(*tabs, 1)) == original, "discarded text was not recovered");
	}
	else
	{
		verifyRestored(*window, *tabs);
		if (stage == "cancel")
		{
			tabs->setCurrentIndex(2);
			answerCommand(*window, IDM_FILE_CLOSE, {QMessageBox::RejectRole});
			require(tabs->count() == 3 && tabs->currentIndex() == 2 && text(pageAt(*tabs, 2)) == draft,
				"cancel keeps the active draft and every byte");
			tabs->setCurrentIndex(1);
		}
		else if (stage == "discard")
		{
			for (const int i : {2, 1})
			{
				tabs->setCurrentIndex(i);
				answerCommand(*window, IDM_FILE_CLOSE, {QMessageBox::DestructiveRole, QMessageBox::NoRole});
				require(tabs->count() == i, "confirmed discard closed exactly one document");
			}
		}
		else if (stage == "conflict")
		{
			const auto external = bytes(editedName);
			answerCommand(*window, IDM_FILE_SAVE, {QMessageBox::NoRole, QMessageBox::RejectRole});
			require(window->isWindowModified() && bytes(editedName) == external,
				"declining overwrite preserves the external file and unsaved edits");
			answerCommand(*window, IDM_FILE_SAVE, {QMessageBox::YesRole, QMessageBox::AcceptRole});
			require(!window->isWindowModified() && bytes(editedName) == original + edit + latest,
				"explicit approval saves recovered bytes to the named file");
		}
		else
			require(stage == "restored", "known fixture stage");
	}
	closeWindow(*window);
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(0, verify);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
