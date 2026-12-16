// Multi-instance handoff probe. Rides inside the REAL editor binary through
// LD_PRELOAD — including every forwarded, independent or child instance,
// since they inherit the preload. The probe is purely observational: every
// tick it republishes a report file named after its own pid — open documents
// with per-document text digests and dirty flags, window minimized/active
// state — and reacts to trigger files named after its pid, so the driver
// addresses exactly one process even when several share the directory.
#include <QAction>
#include <QDialog>
#include <QRadioButton>
#include <QMessageBox>
#include <QApplication>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QMainWindow>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
#include <unistd.h>

#include "Scintilla.h"
#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "dialog-drive.h"

namespace {

QMainWindow *mainWindow()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return main;
	return nullptr;
}

void tick()
{
	const QByteArray dir = qgetenv("NPP_MI_DIR");
	if (dir.isEmpty())
		return;
	auto *window = mainWindow();
	if (!window)
		return;
	const auto pid = QString::number(QCoreApplication::applicationPid());
	const QString base = QString::fromUtf8(dir);

	// Triggers — each names exactly one process, so simultaneous instances
	// never answer another one's command.
	const QString editTrigger = base + "/edit-" + pid;
	if (QFile::exists(editTrigger))
	{
		QFile::remove(editTrigger);
		if (auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs"))
			if (auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget()))
			{
				const auto end = page->send(SCI_GETLENGTH);
				page->sends(SCI_INSERTTEXT, end, "mi-insert");
			}
	}
	const QString minimizeTrigger = base + "/minimize-" + pid;
	if (QFile::exists(minimizeTrigger))
	{
		QFile::remove(minimizeTrigger);
		window->showMinimized();
	}
	const QString quitTrigger = base + "/quit-" + pid;
	if (QFile::exists(quitTrigger))
	{
		QFile::remove(quitTrigger);
		window->close();
	}
	// While this trigger exists, error dialogs of negative scenarios are
	// answered exactly like a user reading them: OK closes the message box.
	const QString dismissTrigger = base + "/dismiss-" + pid;
	if (QFile::exists(dismissTrigger))
		if (auto *modal = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			modal->done(QDialog::Accepted);
	// The absent-files question of a session load answered exactly like the
	// user pressing its Yes button — never a synthetic accept of whatever
	// happens to be modal, only this exact dialog.
	const QString absentYesTrigger = base + "/absent-yes-" + pid;
	if (QFile::exists(absentYesTrigger))
		if (auto *modal = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			if (modal->objectName() == QLatin1String("sessionAbsentFilesQuestion"))
				if (auto *yes = modal->button(QMessageBox::Yes))
				{
					QFile::remove(absentYesTrigger);
					yes->click();
				}
	const QString prefsTrigger = base + "/prefs-" + pid;
	if (QFile::exists(prefsTrigger))
	{
		QFile::remove(prefsTrigger);
		// The menu command runs the modal dialog synchronously — trigger()
		// only returns after exec() finishes. The poller must therefore be
		// armed BEFORE triggering or it never comes into existence at all.
		auto armPoller = [&] {
		// flips the Always-multi radio — the setting persists on toggle —
		// verifies the mono default was checked first, then closes.
		auto *state = new int(0);
		auto *timer = new QTimer(qApp);
		timer->setInterval(100);
		QObject::connect(timer, &QTimer::timeout, qApp, [timer, state] {
			auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
			if (!dialog)
			{
				if (++*state > 100)
				{
					timer->stop(); timer->deleteLater(); delete state;
					std::fprintf(stderr, "probe: preferences dialog never appeared\n");
				}
				return;
			}
			auto *mono = dialog->findChild<QRadioButton *>(QStringLiteral("multiInstanceMono"));
			auto *always = dialog->findChild<QRadioButton *>(QStringLiteral("multiInstanceAlways"));
			auto *session = dialog->findChild<QRadioButton *>(QStringLiteral("multiInstanceSession"));
			if (!mono || !always || !session)
			{
				timer->stop(); timer->deleteLater(); delete state;
				std::fprintf(stderr, "probe: multi-instance radios missing\n");
				dialog->close();
				return;
			}
			if (!mono->isChecked())
				std::fprintf(stderr, "probe: mono-instance is not the default\n");
			always->setChecked(true);
			std::fprintf(stderr, "probe: after toggle mono=%d always=%d enabled=%d\n",
			             mono->isChecked() ? 1 : 0, always->isChecked() ? 1 : 0, always->isEnabled() ? 1 : 0);
			dialog->close();
			timer->stop();
			timer->deleteLater();
			delete state;
		});
		timer->start();
		};
		armPoller();
		bool triggered = false;
		for (auto *action : window->findChildren<QAction *>())
			if (action->data().toInt() == IDM_SETTING_PREFERENCE)
			{
				action->trigger();
				triggered = true;
				break;
			}
		if (!triggered)
			std::fprintf(stderr, "probe: IDM_SETTING_PREFERENCE missing\n");
	}
	const QString sessionTrigger = base + "/session-open-" + pid;
	if (QFile::exists(sessionTrigger))
	{
		QFile triggerFile(sessionTrigger);
		QString sessionPath;
		if (triggerFile.open(QIODevice::ReadOnly))
			sessionPath = QString::fromUtf8(triggerFile.readAll()).trimmed();
		QFile::remove(sessionTrigger);
		// Drive the real Load Session dialog exactly like the user: menu
		// command, modal picker, typed file name, accept. Like the preferences
		// trigger above this runs deferred: the menu command and any error
		// dialog it produces are modal, and a blocking call inside this tick
		// would freeze every other probe duty for the dialog's lifetime.
		QTimer::singleShot(0, qApp, [window, sessionPath] {
			driveFileDialog(sessionPath, false, "session dialog never appeared");
			bool triggered = false;
			for (auto *action : window->findChildren<QAction *>())
				if (action->data().toInt() == IDM_FILE_LOADSESSION)
				{
					action->trigger();
					triggered = true;
					break;
				}
			if (!triggered)
				std::fprintf(stderr, "probe: IDM_FILE_LOADSESSION missing\n");
		});
	}

	QString out;
	out += QStringLiteral("pid=%1\n").arg(pid);
	out += QStringLiteral("args=") + QCoreApplication::arguments().mid(1).join(QStringLiteral("\x1f")) + QStringLiteral("\n");
	out += QStringLiteral("minimized=%1\n").arg(window->isMinimized() ? 1 : 0);
	out += QStringLiteral("active=%1\n").arg(window->isActiveWindow() ? 1 : 0);
	// Caret of the currently focused document: a file-less handoff must never
	// move it, a positioned handoff must move it exactly once.
	for (const char *name : {"mainDocumentTabs"})
	{
		auto *tabs = window->findChild<QTabWidget *>(QLatin1String(name));
		if (tabs && tabs->currentWidget())
		{
			auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
			const auto pos = page->send(SCI_GETCURRENTPOS);
			const auto line = page->send(SCI_LINEFROMPOSITION, static_cast<uptr_t>(pos));
			const auto col = pos - page->send(SCI_POSITIONFROMLINE, static_cast<uptr_t>(line));
			out += QStringLiteral("caretline=%1\n").arg(line);
			out += QStringLiteral("caretcol=%1\n").arg(col);
		}
	}
	int dirty = 0, docs = 0;
	for (const char *name : {"mainDocumentTabs", "subDocumentTabs"})
	{
		auto *tabs = window->findChild<QTabWidget *>(QLatin1String(name));
		if (!tabs)
			continue;
		for (int i = 0; i < tabs->count(); ++i)
		{
			auto *page = static_cast<ScintillaEditBase *>(tabs->widget(i));
			const auto length = page->send(SCI_GETLENGTH);
			QByteArray text(static_cast<int>(length), '\0');
			if (length)
				text = QByteArray(reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER)), static_cast<int>(length));
			const auto digest = QCryptographicHash::hash(text, QCryptographicHash::Sha256).toHex().left(16);
			const bool isDirty = page->send(SCI_GETMODIFY) != 0;
			dirty += isDirty;
			++docs;
			// The tab tooltip of a file document is its full path in this port;
			// untitled tabs report their non-path text, which the driver treats as absence.
			out += QStringLiteral("doc=%1:%2:%3\n").arg(QString::fromUtf8(digest)).arg(isDirty ? 1 : 0).arg(tabs->tabToolTip(i));
		}
	}
	out += QStringLiteral("dirty=%1\ndocs=%2\n").arg(dirty).arg(docs);
	const QString finalPath = base + "/" + pid + ".report";
	const QString tempPath = finalPath + ".tmp";
	QFile file(tempPath);
	if (file.open(QIODevice::WriteOnly))
	{
		file.write(out.toUtf8());
		file.close();
		// POSIX rename replaces atomically: a polling reader never observes a gap.
		::rename(QFile::encodeName(tempPath).constData(), QFile::encodeName(finalPath).constData());
	}
}

void schedule()
{
	if (qgetenv("NPP_MI_DIR").isEmpty())
		return;
	auto *timer = new QTimer(qApp);
	timer->setInterval(200);
	QObject::connect(timer, &QTimer::timeout, qApp, &tick);
	timer->start();
	QTimer::singleShot(400, qApp, &tick);
}

} // namespace

Q_COREAPP_STARTUP_FUNCTION(schedule)
