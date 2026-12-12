#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace {
void check(bool passed, const char *message)
{
	if (!passed)
		qFatal("System read-only: %s", message);
}

void settle(int milliseconds = 45)
{
	QEventLoop loop;
	QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
	loop.exec();
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return *item;
	qFatal("System read-only: missing command %d", id);
}

void command(QMainWindow &window, int id)
{
	auto &item = action(window, id);
	check(item.isEnabled(), "requested menu command is enabled");
	item.trigger();
	settle();
}

struct stat statPath(const QString &path, bool follow = true)
{
	struct stat info{};
	const auto name = QFile::encodeName(path);
	const int rc = follow ? ::stat(name.constData(), &info) : ::lstat(name.constData(), &info);
	check(rc == 0, "stat fixture");
	return info;
}

void expectMode(const QString &path, mode_t expected)
{
	const auto actual = statPath(path).st_mode & 07777;
	if (actual != expected)
		qFatal("System read-only: mode of %s is %03o, expected %03o", qPrintable(path), actual, expected);
}

QByteArray disk(const QString &path)
{
	QFile file(path);
	check(file.open(QIODevice::ReadOnly), "read fixture bytes");
	return file.readAll();
}

void writeDisk(const QString &path, const QByteArray &bytes)
{
	QFile file(path);
	check(file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size(), "rewrite fixture in place");
}

void atomicReplace(const QString &path, const QByteArray &bytes, mode_t mode)
{
	const auto name = QFile::encodeName(path);
	const QByteArray temporary = name + ".replacement";
	::unlink(temporary.constData());
	{
		QFile file(QString::fromLocal8Bit(temporary));
		check(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "write replacement fixture");
	}
	check(::chmod(temporary.constData(), mode) == 0 && ::rename(temporary.constData(), name.constData()) == 0,
		"atomically replace fixture");
}

void replaceSymlink(const QString &link, const QString &target)
{
	const auto linkName = QFile::encodeName(link);
	const auto temporary = linkName + ".next";
	::unlink(temporary.constData());
	check(::symlink(QFile::encodeName(target).constData(), temporary.constData()) == 0 &&
		::rename(temporary.constData(), linkName.constData()) == 0, "atomically replace symlink");
}

void sameIdentity(const struct stat &before, const QString &path)
{
	const auto after = statPath(path);
	check(after.st_dev == before.st_dev && after.st_ino == before.st_ino &&
		after.st_uid == before.st_uid && after.st_gid == before.st_gid,
		"chmod preserved inode, owner and group");
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

QStringList names(QTabWidget &tabs)
{
	QStringList result;
	for (int i = 0; i < tabs.count(); ++i)
	{
		auto name = tabs.tabText(i);
		name.remove('*');
		result.append(name.trimmed());
	}
	return result;
}

ScintillaEditBase &page(QTabWidget &tabs, const QString &name)
{
	const int index = names(tabs).indexOf(name);
	if (index < 0)
		qFatal("System read-only: missing tab %s in %s", qPrintable(name), qPrintable(names(tabs).join(", ")));
	return *static_cast<ScintillaEditBase *>(tabs.widget(index));
}

void select(QMainWindow &window, QTabWidget &tabs, ScintillaEditBase &editor)
{
	window.activateWindow();
	tabs.setCurrentWidget(&editor);
	editor.setFocus();
	settle();
}

ScintillaEditBase &activate(QMainWindow &window, QTabWidget &tabs, const QString &name)
{
	auto &editor = page(tabs, name);
	select(window, tabs, editor);
	return editor;
}

ScintillaEditBase &current(QTabWidget &tabs)
{
	auto *editor = qobject_cast<ScintillaEditBase *>(tabs.currentWidget());
	check(editor, "current tab is an editor");
	return *editor;
}

class Errors final : public QObject
{
public:
	enum class Kind { None, Replaced, Missing, Permission };
	explicit Errors(bool russian) : ru(russian) {}
	void expect(Kind kind, const QString &path)
	{
		check(expected == Kind::None, "one error expectation at a time");
		expected = kind;
		expectedPath = QFileInfo(path).absoluteFilePath();
	}
	void finished() const { check(expected == Kind::None, "missing expected error dialog"); }
protected:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		auto *box = qobject_cast<QMessageBox *>(object);
		if (!box || event->type() != QEvent::Show)
			return false;
		if (expected == Kind::None)
			qFatal("System read-only: unexpected dialog %s: %s", qPrintable(box->windowTitle()), qPrintable(box->text()));
		const QString title = ru ? QStringLiteral("Не удалось изменить атрибут файла 'только для чтения'")
			: QStringLiteral("Changing file read-only attribute failed");
		check(box->windowTitle() == title, "localized upstream failure title");
		check(box->informativeText() == expectedPath, "failure names the exact document path");
		if (expected == Kind::Replaced)
			check(box->text() == (ru ? QStringLiteral("Файл по этому пути был заменён или удалён. Его права не изменены.")
				: QStringLiteral("The file at this path was replaced or removed. Its permissions were not changed.")),
				"localized replacement refusal");
		if (expected == Kind::Missing)
			check(box->text() == (ru ? QStringLiteral("Файл не найден.") : QStringLiteral("File not found.")),
				"localized missing-file refusal");
		if (expected == Kind::Permission)
			check(box->text() == (ru ? QStringLiteral("Не удалось изменить права записи файла. Отказано в доступе.")
				: QStringLiteral("Could not change the file write permissions. Permission denied.")),
				"fully localized permission refusal without elevation advice");
		check(!box->text().contains(ru ? QStringLiteral("администратор") : QStringLiteral("administrator"), Qt::CaseInsensitive),
			"Linux failure never asks for elevation");
		expected = Kind::None;
		QTimer::singleShot(0, box->button(QMessageBox::Ok), &QAbstractButton::click);
		return false;
	}
private:
	bool ru;
	Kind expected = Kind::None;
	QString expectedPath;
};

void disableOrdinaryDetection(QMainWindow &window, bool ru)
{
	QTimer::singleShot(0, [&] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opened");
		auto *categories = dialog->findChild<QListWidget *>();
		const auto misc = categories->findItems(ru ? QStringLiteral("Разное") : QStringLiteral("MISC."), Qt::MatchExactly);
		check(misc.size() == 1, "MISC preferences category");
		categories->setCurrentItem(misc.first());
		auto *scope = dialog->findChild<QComboBox *>("fileDetectionScope");
		check(scope && scope->isVisible(), "file auto-detection settings visible");
		scope->setCurrentIndex(2);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void expectPermissionFailure(QMainWindow &window, QTabWidget &main, Errors &errors)
{
	const QString denied = QStringLiteral("blockeddir/denied.txt");
	const QString directory = QStringLiteral("blockeddir");
	auto &editor = activate(window, main, QStringLiteral("denied.txt"));
	const auto before = statPath(denied);
	check(::chmod(QFile::encodeName(directory).constData(), 0) == 0, "make the fixture directory inaccessible");
	errors.expect(Errors::Kind::Permission, denied);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	errors.finished();
	check(::chmod(QFile::encodeName(directory).constData(), 0700) == 0, "restore the fixture directory");
	expectMode(denied, 0644);
	sameIdentity(before, denied);
	check(!action(window, IDM_EDIT_TOGGLESYSTEMREADONLY).isChecked() && !editor.send(SCI_GETREADONLY),
		"permission failure leaves the unchecked state aligned with the unchanged writable file");
}

void verifyErrorsOnly(QMainWindow &window)
{
	const bool ru = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	Errors errors(ru);
	qApp->installEventFilter(&errors);
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(main, "main tab widget");
	check(action(window, IDM_EDIT_TOGGLESYSTEMREADONLY).text() == QStringLiteral("Атрибут Только Чтение в Windows"),
		"Russian menu text matches nativeLang");
	expectPermissionFailure(window, *main, errors);
	command(window, IDM_FILE_NEW);
	const auto before = statPath(QStringLiteral("blockeddir/denied.txt"));
	auto &system = action(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	check(!system.isEnabled(), "system attribute command disabled for an untitled document");
	system.trigger();
	settle();
	expectMode(QStringLiteral("blockeddir/denied.txt"), 0644);
	sameIdentity(before, QStringLiteral("blockeddir/denied.txt"));
	std::printf("PASS Russian system read-only localized refusal and untitled safety\n");
	qApp->exit(0);
}

void verifyFull(QMainWindow &window)
{
	const bool ru = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	check(!ru, "full system read-only fixture runs in English");
	Errors errors(false);
	qApp->installEventFilter(&errors);
	auto *main = window.findChild<QTabWidget *>("mainDocumentTabs"), *sub = window.findChild<QTabWidget *>("subDocumentTabs");
	check(main && sub && main->count() == 7, "all startup fixtures opened");
	auto &system = action(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	auto &manual = action(window, IDM_EDIT_TOGGLEREADONLY);

	const QString cyclePath = QStringLiteral("cycle.txt");
	auto &cycle = activate(window, *main, QStringLiteral("cycle.txt"));
	const auto cycleBefore = statPath(cyclePath);
	const QByteArray cycleOriginal = disk(cyclePath);
	expectMode(cyclePath, 0640);
	check(system.isEnabled() && !system.isChecked() && !cycle.send(SCI_GETREADONLY), "writable cycle file starts unchecked");
	cycle.sends(SCI_APPENDTEXT, 6, " draft");
	const QByteArray cycleDraft = contents(cycle);
	check(cycle.send(SCI_GETMODIFY) && cycle.send(SCI_CANUNDO), "unsaved text and undo exist before chmod");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0440);
	sameIdentity(cycleBefore, cyclePath);
	check(disk(cyclePath) == cycleOriginal, "read-only chmod preserves exact disk bytes");
	check(contents(cycle) == cycleDraft, "read-only chmod preserves unsaved text");
	check(cycle.send(SCI_GETMODIFY), "read-only chmod preserves dirty state");
	check(system.isChecked() && cycle.send(SCI_GETREADONLY) && !manual.isEnabled(), "one click locks editor and disables only the manual command");
	activate(window, *main, QStringLiteral("other.txt"));
	activate(window, *main, QStringLiteral("cycle.txt"));
	check(contents(cycle) == cycleDraft && cycle.send(SCI_GETMODIFY) && disk(cyclePath) == cycleOriginal,
		"reactivating after the editor's own chmod neither prompts nor loses changes");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0640);
	sameIdentity(cycleBefore, cyclePath);
	check(!system.isChecked() && !cycle.send(SCI_GETREADONLY) && cycle.send(SCI_CANUNDO),
		"reverse toggle restores the remembered owner write bit and exposes the retained undo");
	command(window, IDM_EDIT_UNDO);
	check(contents(cycle) == cycleOriginal, "undo remains usable after write permission returns");

	const QString groupPath = QStringLiteral("group.txt");
	auto &group = activate(window, *main, QStringLiteral("group.txt"));
	const auto groupBefore = statPath(groupPath);
	const QByteArray groupBytes = disk(groupPath);
	expectMode(groupPath, 0664);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0664);
	sameIdentity(groupBefore, groupPath);
	check(disk(groupPath) == groupBytes && !group.send(SCI_GETMODIFY), "0664 round trip preserves bytes and restores group write");

	const auto externalChmod = [](const QString &path, mode_t mode) {
		check(::chmod(QFile::encodeName(path).constData(), mode) == 0, "external chmod fixture");
	};
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0444);
	externalChmod(groupPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0644);
	check(!(statPath(groupPath).st_mode & S_IWGRP), "ctime-only external chmod prevents restoring group write");
	externalChmod(groupPath, 0664);

	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0444);
	externalChmod(groupPath, 0400);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0600);
	check(!(statPath(groupPath).st_mode & S_IWGRP), "external mode change prevents restoring group write");
	externalChmod(groupPath, 0664);

	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0664);
	externalChmod(groupPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0644);
	check(!(statPath(groupPath).st_mode & S_IWGRP), "completed restoration resets the write-bit memory");
	externalChmod(groupPath, 0664);

	const QString execPath = QStringLiteral("exec.txt");
	auto &exec = activate(window, *main, QStringLiteral("exec.txt"));
	const auto execBefore = statPath(execPath);
	expectMode(execPath, 0751);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(execPath, 0551);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(execPath, 0751);
	sameIdentity(execBefore, execPath);
	check(disk(execPath) == QByteArray("exec bytes\n"), "execute and special permission bits survive the write-bit toggle");

	disableOrdinaryDetection(window, false);

	const QString unknownPath = QStringLiteral("unknown.txt");
	auto &unknown = activate(window, *main, QStringLiteral("unknown.txt"));
	expectMode(unknownPath, 0440);
	check(system.isChecked() && unknown.send(SCI_GETREADONLY) && !manual.isEnabled(), "initial 0440 file starts checked and locked");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(unknownPath, 0640);
	check(!system.isChecked() && !unknown.send(SCI_GETREADONLY), "unknown original mask enables owner write only");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(unknownPath, 0440);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(unknownPath, 0640);
	const QByteArray unknownOriginal = disk(unknownPath);
	unknown.sends(SCI_APPENDTEXT, 5, " plus");
	command(window, IDM_FILE_SAVE);
	check(disk(unknownPath) == unknownOriginal + " plus" && (statPath(unknownPath).st_mode & S_IWUSR),
		"ordinary save succeeds after write permission is enabled");
	check(unknown.send(SCI_CANUNDO), "undo history survives the ordinary save");
	command(window, IDM_EDIT_UNDO);
	check(contents(unknown) == unknownOriginal, "undo after save restores the pre-edit buffer text");

	activate(window, *main, QStringLiteral("cycle.txt"));
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &clone = current(*sub);
	check(clone.send(SCI_GETDOCPOINTER) == cycle.send(SCI_GETDOCPOINTER), "clone shares the Scintilla document");
	select(window, *sub, clone);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0440);
	check(cycle.send(SCI_GETREADONLY) && clone.send(SCI_GETREADONLY), "locking from a clone locks both representations");
	select(window, *main, cycle);
	check(system.isChecked(), "returning to the original clone representation keeps the checked state");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0640);
	check(!cycle.send(SCI_GETREADONLY) && !clone.send(SCI_GETREADONLY), "unlocking is visible in both clones");
	select(window, *sub, clone);
	command(window, IDM_FILE_CLOSE);

	activate(window, *main, QStringLiteral("exec.txt"));
	command(window, IDM_EDIT_TOGGLEREADONLY);
	check(manual.isChecked() && exec.send(SCI_GETREADONLY) && !system.isChecked() && system.isEnabled(),
		"manual read-only is independent and leaves the system command available");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(execPath, 0551);
	check(system.isChecked() && manual.isChecked() && !manual.isEnabled() && exec.send(SCI_GETREADONLY),
		"manual and filesystem read-only states compose");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(execPath, 0751);
	check(!system.isChecked() && manual.isChecked() && exec.send(SCI_GETREADONLY),
		"restoring filesystem write leaves the manual lock intact");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	check(!manual.isChecked() && !exec.send(SCI_GETREADONLY), "clearing only the manual lock makes the editor writable");

	activate(window, *main, QStringLiteral("group.txt"));
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0444);
	activate(window, *main, QStringLiteral("cycle.txt"));
	check(!system.isChecked(), "switching to a writable file clears the check mark");
	activate(window, *main, QStringLiteral("group.txt"));
	check(system.isChecked(), "switching back restores the read-only file's check mark");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(groupPath, 0664);

	activate(window, *main, QStringLiteral("cycle.txt"));
	const auto externalBefore = statPath(cyclePath);
	writeDisk(cyclePath, "external bytes\n");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0440);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0640);
	sameIdentity(externalBefore, cyclePath);
	check(disk(cyclePath) == QByteArray("external bytes\n"), "external in-place bytes survive both chmod directions");
	check(::chmod(QFile::encodeName(cyclePath).constData(), 0440) == 0, "external process removes the write bits on the same inode");
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(cyclePath, 0640);
	check(disk(cyclePath) == QByteArray("external bytes\n"),
		"an external chmod invalidates memory, so only owner write is restored on the owner-writable fixture");

	command(window, IDM_FILE_NEW);
	const auto untitledProtected = statPath(cyclePath);
	check(!system.isEnabled(), "system command disabled for untitled");
	system.trigger();
	settle();
	expectMode(cyclePath, 0640);
	sameIdentity(untitledProtected, cyclePath);
	command(window, IDM_FILE_CLOSE);

	const QString otherPath = QStringLiteral("other.txt");
	activate(window, *main, QStringLiteral("other.txt"));
	expectMode(otherPath, 0644);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(otherPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(otherPath, 0644);
	atomicReplace(otherPath, "foreign\n", 0444);
	const auto foreign = statPath(otherPath);
	errors.expect(Errors::Kind::Replaced, otherPath);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	errors.finished();
	expectMode(otherPath, 0444);
	sameIdentity(foreign, otherPath);
	check(disk(otherPath) == QByteArray("foreign\n") && system.isChecked(),
		"replacement refusal leaves the foreign inode, bytes and checked truth unchanged");
	check(QFile::remove(otherPath), "delete replaced fixture");
	errors.expect(Errors::Kind::Missing, otherPath);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	errors.finished();
	check(!QFileInfo::exists(otherPath) && !system.isChecked(), "missing file refusal creates nothing and clears the check");

	const QString linkPath = QStringLiteral("link.txt");
	const QString targetPath = QStringLiteral("target.txt");
	activate(window, *main, QStringLiteral("link.txt"));
	check(S_ISLNK(statPath(linkPath, false).st_mode), "fixture is a symbolic link");
	const auto targetBefore = statPath(targetPath);
	expectMode(targetPath, 0664);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(targetPath, 0444);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	expectMode(targetPath, 0664);
	sameIdentity(targetBefore, targetPath);
	check(S_ISLNK(statPath(linkPath, false).st_mode) && disk(targetPath) == QByteArray("linked bytes\n"),
		"symlink itself is preserved while the real target mode round-trips");
	writeDisk(QStringLiteral("foreign.txt"), "foreign target\n");
	check(::chmod(QFile::encodeName(QStringLiteral("foreign.txt")).constData(), 0444) == 0, "make redirected target read-only");
	const auto redirected = statPath(QStringLiteral("foreign.txt"));
	replaceSymlink(linkPath, QStringLiteral("foreign.txt"));
	errors.expect(Errors::Kind::Replaced, linkPath);
	command(window, IDM_EDIT_TOGGLESYSTEMREADONLY);
	errors.finished();
	expectMode(QStringLiteral("foreign.txt"), 0444);
	sameIdentity(redirected, QStringLiteral("foreign.txt"));
	expectMode(targetPath, 0664);
	check(S_ISLNK(statPath(linkPath, false).st_mode), "refusal does not replace the redirected symlink");

	expectPermissionFailure(window, *main, errors);
	std::printf("stat evidence: cycle.txt 0640->0440->0640; group.txt 0664->0444->0664; external ctime 0444->0644, external 0400->0600, completed cycle 0444->0644; exec.txt 0751->0551->0751; unknown.txt 0440->0640; link target 0664->0444->0664; foreign replacement stayed 0444\n");
	std::printf("PASS English system read-only POSIX bits, memory, clones, dirty undo, save, symlink, external replacement and refusal paths\n");
	qApp->exit(0);
}

void verify(QMainWindow &window)
{
	if (qEnvironmentVariable("PREVIEW_SYSTEM_STAGE") == "errors")
		verifyErrorsOnly(window);
	else
		verifyFull(window);
}

void schedule()
{
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
			{
				verify(*window);
				return;
			}
		qFatal("System read-only: no editor window");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
