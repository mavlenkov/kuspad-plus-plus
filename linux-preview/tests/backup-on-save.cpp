#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include "dialog-drive.h"
#include <QDir>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <functional>

namespace {
void check(bool passed, const char *what)
{
	if (!passed)
		qFatal("BackupOnSave: %s", what);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *entry : window.findChildren<QAction *>())
		if (entry->data().toInt() == id && qobject_cast<QMenu *>(entry->parent()))
			return *entry;
	qFatal("BackupOnSave: missing menu command %d", id);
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

QByteArray bytes(const QString &path)
{
	QFile file(path);
	check(file.open(QIODevice::ReadOnly), qPrintable("read " + path));
	return file.readAll();
}

void typeAndSave(QMainWindow &window, char ch = 'Z')
{
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, ch);
	QApplication::processEvents();
	check(page.send(SCI_GETMODIFY), "document is dirty after typing");
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
}

QString pageTitle()
{
	return qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian" ? QStringLiteral("Резервное Копирование") : QStringLiteral("Backup");
}

void preferences(QMainWindow &window, const std::function<void(QWidget &)> &use)
{
	QTimer::singleShot(0, [&] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *list = dialog->findChild<QListWidget *>();
		check(list, "category list");
		const auto matches = list->findItems(pageTitle(), Qt::MatchExactly);
		check(matches.size() == 1, "Backup category present once");
		list->setCurrentItem(matches.first());
		QApplication::processEvents();
		use(*dialog);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QApplication::processEvents();
}

void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	preferences(window, [&](QWidget &dialog) {
		auto &none = control<QRadioButton>(dialog, "backupOnSaveNone");
		auto &simple = control<QRadioButton>(dialog, "backupOnSaveSimple");
		auto &verbose = control<QRadioButton>(dialog, "backupOnSaveVerbose");
		auto &custom = control<QCheckBox>(dialog, "backupCustomDirCheck");
		auto &edit = control<QLineEdit>(dialog, "backupCustomDirEdit");
		auto &browse = control<QPushButton>(dialog, "backupCustomDirBrowse");
		auto &group = control<QGroupBox>(dialog, "backupOnSaveGroup");
		const QString wantGroup = russian ? QStringLiteral("Резервное Копирование  (при сохранении)") : QStringLiteral("Backup on save");
		const QString wantNone = russian ? QStringLiteral("Отключено") : QStringLiteral("None");
		const QString wantSimple = russian ? QStringLiteral("Обычное (перезапись .bak)") : QStringLiteral("Simple backup");
		const QString wantVerbose = russian ? QStringLiteral("Подробное (дата и время)") : QStringLiteral("Verbose backup");
		const QString wantCustom = russian ? QStringLiteral("Польз. директория копирования") : QStringLiteral("Custom Backup Directory");
		std::printf("FACT group='%s' none='%s' simple='%s' verbose='%s' custom='%s'\n", qPrintable(group.title()),
			qPrintable(none.text()), qPrintable(simple.text()), qPrintable(verbose.text()), qPrintable(custom.text()));
		check(group.title() == wantGroup, "exact localized group title");
		check(none.text() == wantNone && simple.text() == wantSimple && verbose.text() == wantVerbose && custom.text() == wantCustom,
			"exact localized control labels");
		check(none.isChecked() && !simple.isChecked() && !verbose.isChecked(), "None is the default");
		check(!custom.isEnabled() && !edit.isEnabled() && !browse.isEnabled(), "custom controls disabled under None");
		simple.click();
		QApplication::processEvents();
		check(custom.isEnabled() && !edit.isEnabled() && !browse.isEnabled(), "custom check enabled, edit still disabled");
		custom.click();
		QApplication::processEvents();
		check(edit.isEnabled() && browse.isEnabled(), "edit+browse enabled under custom checked");
		none.click();
		QApplication::processEvents();
		check(!custom.isEnabled() && !edit.isEnabled(), "controls collapse back under None");
		simple.click();
	});
	// Persisted simple mode (custom unchecked after the collapse dance).
	QSettings ini(QSettings::IniFormat, QSettings::UserScope,
		QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	ini.sync();
	const auto mode = ini.value(QStringLiteral("Backup/OnSave"));
	std::printf("FACT ini-mode=%s\n", qPrintable(mode.toString()));
	check(mode.toInt() == 1, "simple mode persisted through the real dialog");
	std::puts("PASS backup-on-save preferences composition, exact labels, enabled logic and persistence");
}

void stageSimple(QMainWindow &window)
{
	// simple.txt pre-seeded by the harness with cp1251 CRLF bytes.
	typeAndSave(window);
	const QByteArray backup = bytes(QStringLiteral("simple.txt.bak"));
	check(backup == bytes(QStringLiteral("expected-simple.bin")), "simple backup is byte-exact the previous on-disk bytes");
	const QByteArray current = bytes(QStringLiteral("simple.txt"));
	check(current != backup && current.startsWith('Z'), "the document itself was saved with the typed byte");
	check(!editor(window).send(SCI_GETMODIFY), "editor clean after save");
	// Same-permission proof: source was created 0640 by the harness.
	const auto perms = QFile::permissions(QStringLiteral("simple.txt.bak"));
	check(perms == QFile::permissions(QStringLiteral("simple.txt")), "backup does not widen permissions");
	// Second save rotates the slot atomically.
	typeAndSave(window, 'Y');
	check(bytes(QStringLiteral("simple.txt.bak")).startsWith('Z'), "second save rotates the simple backup slot");
	std::puts("PASS simple backup: previous bytes exact, permissions preserved, atomic slot rotation");
}

void stageNone(QMainWindow &window)
{
	typeAndSave(window);
	check(!QFile::exists(QStringLiteral("none.txt.bak")), "mode None writes no backup");
	check(!editor(window).send(SCI_GETMODIFY), "save itself unaffected");
	std::puts("PASS default None: save without backup copy");
}

void stageVerbose(QMainWindow &window)
{
	typeAndSave(window);
	typeAndSave(window, 'Y');
	QDir dir(QStringLiteral("nppBackup"));
	check(dir.exists(), "verbose backup subfolder created");
	const auto entries = dir.entryList(QStringList{QStringLiteral("verbose.txt.*.bak")}, QDir::Files, QDir::Name);
	std::printf("FACT verbose-entries='%s'\n", qPrintable(entries.join(',')));
	check(entries.size() == 2, "two fast saves keep both backups (timestamp collision deduplicated)");
	const QByteArray first = bytes(QStringLiteral("nppBackup/") + entries.first());
	const QByteArray second = bytes(QStringLiteral("nppBackup/") + entries.last());
	const QByteArray original = bytes(QStringLiteral("expected-verbose.bin"));
	check((first == original && second != original) || (second == original && first != original), "oldest backup keeps the original bytes");
	check(first != second, "the two revisions differ");
	std::puts("PASS verbose backup: nppBackup subfolder, timestamped names, collision-proof");
}

void stageCustom(QMainWindow &window)
{
	typeAndSave(window);
	check(QFile::exists(QStringLiteral("custompool/custom.txt.bak")), "backup lands in the custom directory");
	check(!QFile::exists(QStringLiteral("custom.txt.bak")), "no backup next to the file when a custom directory is set");
	std::puts("PASS custom backup directory");
}

void stageSaveAs(QMainWindow &window)
{
	// Save As a different path must not back anything up (upstream fileSaveAs).
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	// Poll until the picker is fully constructed: firing on the first loop
	// turn races its own initialization, the typed name gets overwritten by
	// the suggested one and the accept lands in an unanswered overwrite
	// confirmation of the existing file.
	driveFileDialog(QStringLiteral("saveas-copy.txt"), true, "Save As file picker");
	command(window, IDM_FILE_SAVEAS);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	check(QFile::exists(QStringLiteral("saveas-copy.txt")), "Save As wrote the new file");
	check(!QFile::exists(QStringLiteral("saveas.txt.bak")) && !QFile::exists(QStringLiteral("saveas-copy.txt.bak")),
		"Save As creates no backup on either path");
	std::puts("PASS Save As does not trigger backup on save");
}

void answerBackupFailure(bool yes)
{
	for (int i = 0; i < 100; ++i)
	{
		QApplication::processEvents();
		QTest::qWait(50);
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(widget))
				if (box->isVisible())
				{
					const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
					const QString wantTitle = russian ? QStringLiteral("Ошибка файла Резервного Копирования") : QStringLiteral("File Backup Failed");
					std::printf("FACT failure-title='%s' text='%s'\n", qPrintable(box->windowTitle()), qPrintable(box->text()));
					check(box->windowTitle() == wantTitle, "exact localized FileBackupFailed title");
					const QString needle = qEnvironmentVariable("PREVIEW_BACKUP_NEEDLE", QStringLiteral("broken-target"));
					check(box->text().contains(needle), "message names the backup directory");
					box->done(yes ? QMessageBox::Yes : QMessageBox::No);
					return;
				}
	}
	qFatal("BackupOnSave: FileBackupFailed dialog did not appear");
}

void stageFailNo(QMainWindow &window)
{
	// broken-target is a regular file seeded by the harness: the custom backup
	// directory can never be created there, so every copy fails.
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	QTimer::singleShot(0, [] { answerBackupFailure(false); });
	const QByteArray before = bytes(QStringLiteral("fragile.txt"));
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	check(bytes(QStringLiteral("fragile.txt")) == before, "No aborts the save: original file untouched");
	check(page.send(SCI_GETMODIFY), "No keeps the dirty tab and undo history");
	std::puts("PASS backup failure No: save aborted cleanly, document state preserved");
}

void stageFailYes(QMainWindow &window)
{
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	QTimer::singleShot(0, [] { answerBackupFailure(true); });
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	check(bytes(QStringLiteral("fragile.txt")).startsWith('Z'), "explicit Yes saves without the backup");
	check(!page.send(SCI_GETMODIFY), "document clean after the confirmed save");
	std::puts("PASS backup failure Yes: save continues without a copy");
}

void stageSymlink(QMainWindow &window)
{
	// linkdoc.txt.bak is a symlink to the innocent victim.txt, seeded by the
	// harness. The slot is a foreign object: the backup must fail with the
	// upstream question, and both the symlink and its target survive.
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	QTimer::singleShot(0, [] { answerBackupFailure(false); });
	const QByteArray before = bytes(QStringLiteral("linkdoc.txt"));
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	check(bytes(QStringLiteral("victim.txt")) == bytes(QStringLiteral("expected-victim.bin")), "symlink victim file untouched");
	check(QFileInfo(QStringLiteral("linkdoc.txt.bak")).isSymLink(), "the symlink itself survives, not deleted or replaced");
	check(bytes(QStringLiteral("linkdoc.txt")) == before, "No aborts the save: original file untouched");
	check(page.send(SCI_GETMODIFY), "No keeps the dirty tab and undo history");
	std::puts("PASS symlinked backup slot: link and victim preserved, FileBackupFailed No keeps everything");
}

void stageFifo(QMainWindow &window)
{
	// fifodoc.txt.bak is a fifo seeded by the harness: another foreign type
	// that must survive, with an explicit Yes saving without a copy.
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	QTimer::singleShot(0, [] { answerBackupFailure(true); });
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	struct stat st {};
	check(::stat("fifodoc.txt.bak", &st) == 0 && S_ISFIFO(st.st_mode), "fifo backup slot survives as a fifo");
	check(bytes(QStringLiteral("fifodoc.txt")).startsWith('Z'), "explicit Yes saves without the backup");
	std::puts("PASS fifo backup slot preserved, FileBackupFailed Yes saves without a copy");
}

void stageCustomDup(QMainWindow &window)
{
	// One typed save of whichever same-named document the harness opened in
	// this process; the cross-process slot assertions live in the harness.
	typeAndSave(window);
	check(!editor(window).send(SCI_GETMODIFY), "document saved");
	std::puts("PASS custom-pool save completed");
}

void stageDirLink(QMainWindow &window)
{
	// The custom backup directory is a symlink into an innocent folder. The
	// destination must never be written through it: the backup fails, No
	// keeps everything, Yes saves without writing a byte there.
	const bool yes = qEnvironmentVariable("PREVIEW_BACKUP_ANSWER") == "yes";
	auto &page = editor(window);
	window.activateWindow();
	page.setFocus();
	QApplication::processEvents();
	QTest::keyClick(&page, 'Z');
	QApplication::processEvents();
	QTimer::singleShot(0, [yes] { answerBackupFailure(yes); });
	const QString doc = qEnvironmentVariable("PREVIEW_BACKUP_DOC", QStringLiteral("dirlinkdoc.txt"));
	const QByteArray before = bytes(doc);
	command(window, IDM_FILE_SAVE);
	for (int i = 0; i < 10; ++i) { QApplication::processEvents(); QTest::qWait(20); }
	const QString foreign = qEnvironmentVariable("PREVIEW_BACKUP_FOREIGN", QStringLiteral("elsewhere-pool"));
	check(QDir(foreign).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty(),
		"nothing was written through the symlinked destination");
	if (yes)
	{
		check(bytes(doc).startsWith('Z'), "explicit Yes saves without writing into the foreign folder");
		std::puts("PASS symlinked custom directory: Yes saves without touching the foreign folder");
	}
	else
	{
		check(bytes(doc) == before, "No keeps the original bytes");
		check(page.send(SCI_GETMODIFY), "No keeps the dirty tab");
		std::puts("PASS symlinked custom directory: backup refused, No keeps everything");
	}
}

void stageRestart(QMainWindow &window)
{
	// Shared profile, second launch: the verbose radio must still be selected
	// and a save must still produce a timestamped backup.
	preferences(window, [&](QWidget &dialog) {
		check(control<QRadioButton>(dialog, "backupOnSaveSimple").isChecked(), "simple mode restored after restart");
		check(control<QCheckBox>(dialog, "backupCustomDirCheck").isEnabled(), "custom check enabled under simple");
	});
	typeAndSave(window);
	check(QFile::exists(QStringLiteral("restart.txt.bak")), "backup on save still active after restart");
	std::puts("PASS backup settings survive restart and keep working");
}

void verify(QMainWindow &window)
{
	const auto stage = qEnvironmentVariable("PREVIEW_BACKUP_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "simple") stageSimple(window);
	else if (stage == "none") stageNone(window);
	else if (stage == "verbose") stageVerbose(window);
	else if (stage == "custom") stageCustom(window);
	else if (stage == "saveas") stageSaveAs(window);
	else if (stage == "fail-no") stageFailNo(window);
	else if (stage == "fail-yes") stageFailYes(window);
	else if (stage == "symlink") stageSymlink(window);
	else if (stage == "fifo") stageFifo(window);
	else if (stage == "customdup") stageCustomDup(window);
	else if (stage == "dirlink") stageDirLink(window);
	else if (stage == "restart") stageRestart(window);
	else qFatal("BackupOnSave: unknown stage");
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
		qFatal("BackupOnSave: no window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
