// Two-instance handoff (Move/Open in New Instance) and View-in-browser probes.
// The probe library rides inside the REAL editor binary through LD_PRELOAD —
// including the second instance it launches, which inherits the preload and
// reports its own received state: the child is told apart by -multiInst in
// its arguments. No test double replaces the editor anywhere.
#include <QApplication>
#include <QMainWindow>
#include <QAction>
#include <QTabWidget>
#include <QTabBar>
#include <QTimer>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QTextStream>
#include <QMessageBox>
#include <QAbstractButton>
#include <QProcess>
#include <QTest>
#include <QRegularExpression>
#include <cstdio>
#include <sys/stat.h>
#include <cstring>
#include "Scintilla.h"
#include "ScintillaEditBase.h"
#include "menuCmdID.h"

namespace {
int failures = 0;
void check(bool ok, const char *message)
{
	if (!ok)
	{
		++failures;
		std::fprintf(stderr, "FAIL new-instance: %s\n", message);
	}
	else
		std::printf("PASS %s\n", message);
}

QAction &action(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id)
			return *item;
	qFatal("new-instance: missing command %d", id);
}

void trigger(QMainWindow &window, int id)
{
	action(window, id).trigger();
	QCoreApplication::processEvents();
}

ScintillaEditBase *editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	if (!tabs)
		qFatal("new-instance: no document tabs");
	return static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

QMainWindow *mainWindow()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return main;
	return nullptr;
}

void pump(int ms)
{
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
}

// Scan /proc for a child process whose cmdline carries the exact handoff.
QStringList findInstance(const QString &path)
{
	for (const auto &pid : QDir("/proc").entryList(QDir::Dirs | QDir::NoDotAndDotDot))
	{
		bool digits = true;
		for (const auto ch : pid)
			if (!ch.isDigit())
				digits = false;
		if (!digits)
			continue;
		QFile f("/proc/" + pid + "/cmdline");
		if (!f.open(QIODevice::ReadOnly))
			continue;
		auto parts = QString::fromUtf8(f.readAll()).split(QLatin1Char('\0'), Qt::SkipEmptyParts);
		if (parts.size() >= 4 && parts.contains(path) && parts.contains("-multiInst") && parts.contains("-nosession"))
			return parts;
	}
	return {};
}


// The real drag-out gesture of upstream NppNotification: press on the tab,
// drag beyond the window frame, release — Ctrl meaning clone. QTest window
// events are the same input path the desktop delivers.
void dragTabOut(QMainWindow &win, QWidget *page, const QPoint &globalDrop, bool ctrl)
{
	auto *tabs = win.findChild<QTabWidget *>("mainDocumentTabs");
	auto *bar = tabs->tabBar();
	const int index = tabs->indexOf(page);
	if (index < 0)
		qFatal("new-instance: drag source tab missing");
	auto *handle = win.windowHandle();
	const QPoint pressWin = handle->mapFromGlobal(bar->mapToGlobal(bar->tabRect(index).center()));
	const QPoint dropWin = handle->mapFromGlobal(globalDrop);
	const auto mods = ctrl ? Qt::KeyboardModifiers(Qt::ControlModifier) : Qt::KeyboardModifiers();
	QTest::mousePress(handle, Qt::LeftButton, mods, pressWin);
	pump(40);
	for (int i = 1; i <= 4; ++i)
	{
		const QPoint mid = pressWin + (dropWin - pressWin) * i / 4;
		QTest::mouseMove(handle, mid);
		pump(40);
	}
	QTest::mouseRelease(handle, Qt::LeftButton, mods, dropWin);
	pump(120);
}

void childReport()
{
	// Only instances carrying a tracked fixture report; the interference
	// fixtures spawn their own children which must not clobber the files.
	// The victim of the session scenarios reports into its own suffix file —
	// the driver proves the receiver genuinely loaded the transferred document,
	// not merely started a process.
	const auto args = QCoreApplication::arguments();
	const QString mainFixture = QString::fromUtf8(qgetenv("NPP_TEST_DOC"));
	const QString victimFixture = QString::fromUtf8(qgetenv("NPP_TEST_VICTIM"));
	const bool mainInstance = args.contains(mainFixture);
	const bool victimInstance = !victimFixture.isEmpty() && !mainInstance && args.contains(victimFixture);
	if (!mainInstance && !victimInstance)
	{
		QTimer::singleShot(2500, qApp, [] { std::fflush(stdout); ::exit(0); });
		return;
	}
	if (victimInstance)
		qputenv("NPP_TEST_CHILD_REPORT", QByteArray(qgetenv("NPP_TEST_CHILD_REPORT")) + ".victim");
	// The second instance: verify what the handoff actually delivered and
	// write it down for the parent probe — language, caret line/column, and
	// the document path itself.
	QTimer::singleShot(2500, qApp, [] {
		auto *window = mainWindow();
		if (!window)
			return;
		auto *page = editor(*window);
		const auto caret = page->send(SCI_GETCURRENTPOS);
		const int line = static_cast<int>(page->send(SCI_LINEFROMPOSITION, caret)) + 1;
		const int col = static_cast<int>(page->send(SCI_GETCOLUMN, caret)) + 1;
		const QString out = QString::fromUtf8(qgetenv("NPP_TEST_CHILD_REPORT"));
		QFile f(out);
		if (f.open(QIODevice::WriteOnly))
		{
			f.write(QString("line=%1 col=%2 len=%3\n").arg(line).arg(col).arg(page->send(SCI_GETLENGTH)).toUtf8());
			// The receiver-side positioning evidence of 2ccef4531: where the
			// window actually landed and which work area its screen reports —
			// the parent probe derives the upstream 10/170 rule independently.
			const auto frame = window->frameGeometry();
			QString geo = QString("frame=%1,%2\n").arg(frame.x()).arg(frame.y());
			if (auto *screen = window->screen())
			{
				const auto work = screen->availableGeometry();
				geo += QString("work=%1,%2,%3,%4\n").arg(work.x()).arg(work.y()).arg(work.width()).arg(work.height());
			}
			f.write(geo.toUtf8());
			f.close();
		}
		std::printf("PASS child instance: opened document, caret at line %d col %d\n", line, col);
		std::fflush(stdout);
		// Caret stability: the user's own input (Ctrl+Home then a character)
		// must never be repositioned by anything the startup sequence still
		// has pending — the independent acceptance caught exactly that jump.
		page->send(SCI_SETSEL, 0, 0);
		page->sends(SCI_INSERTTEXT, 0, "X");
		page->send(SCI_SETSEL, 1, 1);
		const auto afterInput = page->send(SCI_GETCURRENTPOS);
		auto *samples = new int(0);
		auto *moved = new bool(false);
		auto *timer = new QTimer(qApp);
		timer->setInterval(300);
		QObject::connect(timer, &QTimer::timeout, qApp, [page, afterInput, samples, moved, timer] {
			++*samples;
			if (page->send(SCI_GETCURRENTPOS) != afterInput)
				*moved = true;
			if (*samples >= 4)
			{
				timer->stop();
				const QString out = QString::fromUtf8(qgetenv("NPP_TEST_CHILD_REPORT"));
				QFile f(out);
				if (f.open(QIODevice::WriteOnly | QIODevice::Append))
				{
					f.write(*moved ? "caret=unstable\n" : "caret=stable\n");
					f.close();
				}
				delete samples;
				delete moved;
				timer->deleteLater();
				// A modal error dialog (the interference fixtures provoke one)
				// would pin this process inside its nested loop forever; the
				// report is already on disk and -nosession owns nothing, so
				// the probe child ends itself decisively.
				std::fflush(stdout);
				::exit(0);
			}
		});
		timer->start();
	});
}

bool dialogSeen = false;
QWidget *doc2PageGlobal = nullptr;

void run()
{
	const auto args = QCoreApplication::arguments();
	if (args.contains("-multiInst"))
	{
		childReport();
		return;
	}
	if (qgetenv("NPP_TEST_MOVEONLY") == "1")
	{
		// The last document of the window moves out: the window itself must
		// close exactly like the original — the process simply ends.
		QTimer::singleShot(1200, qApp, [] {
			auto &win = *mainWindow();
			trigger(win, IDM_VIEW_GOTO_NEW_INSTANCE);
		});
		return;
	}

	// --- Session resurrection regression of stage 137a: the parent process owns
	// a real writable session (no -nosession anywhere here). The scenarios prove
	// the transferred document never lands back into session.xml while every
	// other entry — including absent-file placeholders — survives. ---
	const QByteArray sessionMode = qgetenv("NPP_TEST_SESSION_MODE");
	if (!sessionMode.isEmpty())
	{
		// The seeded session carries an absent-file entry on purpose: the restore
		// asks the upstream FileInaccessible question exactly once, inside a modal
		// nested loop possibly earlier than the scenario itself. "Yes" keeps the
		// placeholder — the entry whose survival the scenario then proves.
		auto *answerer = new QTimer(qApp);
		answerer->setInterval(100);
		QObject::connect(answerer, &QTimer::timeout, qApp, [] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			if (box && box->isVisible() && box->objectName() == QLatin1String("sessionAbsentFilesQuestion")
				&& box->button(QMessageBox::Yes))
				box->button(QMessageBox::Yes)->click();
		});
		answerer->start();
		QTimer::singleShot(1400, qApp, [mode = QString::fromUtf8(sessionMode)] {
			auto *win = mainWindow();
			if (!win)
				qFatal("new-instance session: no window");
			auto *tabs = win->findChild<QTabWidget *>("mainDocumentTabs");
			const QString victim = QString::fromUtf8(qgetenv("NPP_TEST_VICTIM"));
			const QString keep = QString::fromUtf8(qgetenv("NPP_TEST_KEEP"));
			const QString missing = QString::fromUtf8(qgetenv("NPP_TEST_MISSING"));
			// Documents are identified by their tab captions — the exact file
			// names of the fixtures are unique within every scenario.
			auto indexOfPath = [tabs](const QString &path) {
				const QString name = QFileInfo(path).fileName();
				for (int i = 0; i < tabs->count(); ++i)
					if (tabs->tabText(i) == name)
						return i;
				return -1;
			};
			auto finish = [] {
				std::printf(failures ? "FAILURES %d\n" : "ALL PASS\n", failures);
				std::fflush(stdout);
				::exit(failures ? 1 : 0);
			};
			if (mode == QLatin1String("exit"))
			{
				// The seeding run: close the window through the genuine close
				// path so the session writeback produces real entries.
				if (auto *w = mainWindow())
					w->close();
				auto *watchdog = new QTimer(qApp);
				auto *ticks = new int(0);
				watchdog->setInterval(500);
				QObject::connect(watchdog, &QTimer::timeout, qApp, [watchdog, ticks] {
					if (++*ticks > 30)
					{
						std::fprintf(stderr, "FAIL new-instance session: seed exit never finished\n");
						::exit(1);
					}
				});
				watchdog->start();
				return;
			}
			if (mode == QLatin1String("verify"))
			{
				// Relaunch proof: report exactly which file documents the session
				// restore actually opened — the driver greps this file.
				QString report;
				for (int i = 0; i < tabs->count(); ++i)
					report += tabs->tabText(i) + QLatin1Char('\n');
				QFile f(QString::fromUtf8(qgetenv("NPP_TEST_SESSION_REPORT")));
				if (f.open(QIODevice::WriteOnly))
				{
					f.write(report.toUtf8());
					f.close();
				}
				finish();
				return;
			}
			if (mode == QLatin1String("move-last-menu") || mode == QLatin1String("move-last-drag"))
			{
				// Exactly one file document: its transfer empties the window, so
				// the process ends by itself — session write at exit is the test.
				const int victimAt = indexOfPath(victim);
				check(victimAt >= 0, "move-last: victim document open");
				if (victimAt < 0)
					return finish();
				tabs->setCurrentIndex(victimAt);
				QCoreApplication::processEvents();
				if (mode == QLatin1String("move-last-menu"))
					trigger(*win, IDM_VIEW_GOTO_NEW_INSTANCE);
				else
				{
					auto *page = tabs->widget(victimAt);
					dragTabOut(*win, page, win->frameGeometry().topRight() + QPoint(260, 140), false);
				}
				// The window closes on its own once the receiver confirms; a
				// watchdog ends the probe red if that never happens.
				auto *watchdog = new QTimer(qApp);
				auto *ticks = new int(0);
				watchdog->setInterval(500);
				QObject::connect(watchdog, &QTimer::timeout, qApp, [watchdog, ticks] {
					if (++*ticks > 40)
					{
						std::fprintf(stderr, "FAIL new-instance session: move-last window never closed\n");
						std::fflush(stderr);
						::exit(1);
					}
				});
				watchdog->start();
				return;
			}
			// The preservation scenarios: victim + keep + absent-placeholder all
			// restored from the pre-seeded session.
			const bool preserveFamily = mode != QLatin1String("refuse-close");
			const int victimAt = indexOfPath(victim);
			check(victimAt >= 0, "preserve: victim restored from the seeded session");
			if (preserveFamily)
			{
				check(indexOfPath(keep) >= 0, "preserve: keep document restored from the seeded session");
				check(indexOfPath(missing) >= 0, "preserve: absent-file placeholder restored from the seeded session");
			}
			if (victimAt < 0)
				return finish();
			auto exitSoon = [] {
				// The real File > Exit command of the menu — the session write
				// under test happens inside the genuine close path.
				QTimer::singleShot(400, qApp, [] {
					if (auto *w = mainWindow())
						trigger(*w, IDM_FILE_EXIT);
				});
				// The process must end by itself through the real exit path;
				// the watchdog only guards against a hang.
				auto *watchdog = new QTimer(qApp);
				auto *ticks = new int(0);
				watchdog->setInterval(500);
				QObject::connect(watchdog, &QTimer::timeout, qApp, [watchdog, ticks] {
					if (++*ticks > 40)
					{
						std::fprintf(stderr, "FAIL new-instance session: exit never finished\n");
						std::fflush(stderr);
						::exit(1);
					}
				});
				watchdog->start();
			};
			tabs->setCurrentIndex(victimAt);
			QCoreApplication::processEvents();
			if (mode == QLatin1String("preserve"))
			{
				// Non-last move: the victim closes after the handshake while the
				// window — and the other documents — stay.
				const int before = tabs->count();
				trigger(*win, IDM_VIEW_GOTO_NEW_INSTANCE);
				auto *poller = new QTimer(qApp);
				auto *ticks = new int(0);
				poller->setInterval(200);
				QObject::connect(poller, &QTimer::timeout, qApp, [poller, ticks, tabs, victim, before, exitSoon, indexOfPath]() mutable {
					if (++*ticks > 60)
					{
						poller->stop();
						check(false, "preserve: victim never closed after the confirmed move");
						exitSoon();
						return;
					}
					if (indexOfPath(victim) < 0)
					{
						poller->stop();
						check(tabs->count() == before - 1, "preserve: exactly the victim tab closed, others untouched");
						exitSoon();
					}
				});
				poller->start();
				return;
			}
			if (mode == QLatin1String("clone-keep"))
			{
				const int before = tabs->count();
				dragTabOut(*win, tabs->widget(victimAt), win->frameGeometry().topRight() + QPoint(260, 140), true);
				auto *poller = new QTimer(qApp);
				auto *ticks = new int(0);
				poller->setInterval(200);
				QObject::connect(poller, &QTimer::timeout, qApp, [poller, ticks, tabs, victim, before, exitSoon]() mutable {
					// Give the receiver time to start and confirm — then the
					// victim must STILL be open, clone never closes anything.
					if (++*ticks > 25)
					{
						poller->stop();
						check(tabs->count() == before, "clone-keep: victim still open after the clone transfer");
						exitSoon();
					}
				});
				poller->start();
				return;
			}
			if (mode == QLatin1String("dirty-keep"))
			{
				auto *page = static_cast<ScintillaEditBase *>(tabs->widget(victimAt));
				page->sends(SCI_INSERTTEXT, 0, "d");
				QCoreApplication::processEvents();
				const int before = tabs->count();
				// The port now answers this gesture with the upstream
				// CannotMoveDoc warning — a modal box the probe must both
				// verify and dismiss, exactly like a user reading it.
				bool sawWarning = false;
				auto *dismisser = new QTimer(qApp);
				dismisser->setInterval(80);
				QObject::connect(dismisser, &QTimer::timeout, qApp, [&sawWarning] {
					auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
					if (box && box->isVisible())
					{
						if ((box->text().contains(QLatin1String("Document is modified")) || box->text().contains(QString::fromUtf8("Документ был изменен"))))
							sawWarning = true;
						box->done(0);
					}
				});
				dismisser->start();
				dragTabOut(*win, tabs->widget(victimAt), win->frameGeometry().topRight() + QPoint(260, 140), false);
				for (int i = 0; i < 10; ++i) pump(200);
				check(tabs->count() == before, "dirty-keep: dirty victim refused, still open");
				check(sawWarning, "dirty-keep: upstream CannotMoveDoc warning shown");
				dismisser->stop();
				auto *leftover = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (leftover)
					leftover->done(0);
				page->send(SCI_UNDO);
				QCoreApplication::processEvents();
				exitSoon();
				return;
			}
			if (mode == QLatin1String("refuse-close"))
			{
				// The victim moved out is already removed when closeEvent runs:
				// the loaded-session writeback failure (the manual session file
				// lives in a read-only directory) makes closeEvent IGNORE the
				// close. The living window must not stay tab-less — the fix
				// restores the ordinary empty draft with working focus.
				// Every modal here is the writeback error box: dismiss it.
				auto *dismisser = new QTimer(qApp);
				dismisser->setInterval(100);
				QObject::connect(dismisser, &QTimer::timeout, qApp, [] {
					auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
					if (box && box->isVisible() && box->objectName() != QLatin1String("sessionAbsentFilesQuestion"))
						box->done(0);
				});
				dismisser->start();
				check(victimAt >= 0, "refuse-close: victim restored from the manual session");
				if (victimAt < 0)
					return finish();
				tabs->setCurrentIndex(victimAt);
				QCoreApplication::processEvents();
				trigger(*win, IDM_VIEW_GOTO_NEW_INSTANCE);
				// Wait for the handshake refusal-of-close cycle: the victim tab
				// disappears while the window stays alive.
				auto *poller = new QTimer(qApp);
				auto *ticks = new int(0);
				poller->setInterval(200);
				QObject::connect(poller, &QTimer::timeout, qApp, [poller, ticks, tabs, win, victim, exitSoon, indexOfPath]() mutable {
					if (++*ticks > 60)
					{
						poller->stop();
						check(false, "refuse-close: victim never transferred");
						exitSoon();
						return;
					}
					if (indexOfPath(victim) >= 0)
						return; // handshake still pending
					// The victim is gone — but the probe may be looking from inside
					// the nested modal loop of the very writeback error that refuses
					// the close: the restore of the empty draft happens only after
					// closeEvent returns. Evaluating in between would measure the
					// mid-close window, not the outcome.
					if (QApplication::activeModalWidget() || tabs->count() == 0)
						return;
					poller->stop();
					// The refusal point: window alive, victim gone. The restored
					// document must be a normal empty draft accepting real input.
					check(win->isVisible(), "refuse-close: window alive after the refused close");
					check(tabs->count() == 1, "refuse-close: exactly one restored document, no tab-less window");
					auto *draft = static_cast<ScintillaEditBase *>(tabs->currentWidget());
					check(draft && draft->send(SCI_GETLENGTH) == 0, "refuse-close: restored document is empty");
					if (!draft)
					{
						exitSoon();
						return;
					}
					const QString draftCaption = tabs->tabText(tabs->currentIndex());
					check(!draftCaption.contains(QLatin1String("perenos")) && draft->send(SCI_GETMODIFY) == 0,
						"refuse-close: restored document is a clean untitled draft");
					// Working focus: real keyboard input lands in the draft.
					const auto before = draft->send(SCI_GETLENGTH);
					QTest::keyClicks(draft, QStringLiteral("abc"));
					QCoreApplication::processEvents();
					check(draft->send(SCI_GETLENGTH) == before + 3, "refuse-close: keyboard input lands in the restored draft");
					draft->send(SCI_UNDO); // back to clean-empty: the exit must not ask anything
					draft->send(SCI_SETSAVEPOINT);
					QCoreApplication::processEvents();
					// The correct next exit: the manual session directory becomes
					// writable — File > Exit now finishes the process genuinely.
					::chmod(QString::fromUtf8(qgetenv("NPP_TEST_SESSIONDIR")).toUtf8().constData(), 0755);
					exitSoon();
				});
				poller->start();
				return;
			}
			if (mode == QLatin1String("late-edit"))
			{
				// Start the move, then edit+save the victim while the receiver is
				// still starting: the captured revision is gone, the transfer is
				// off, the tab stays — and so does its session entry.
				const int before = tabs->count();
				trigger(*win, IDM_VIEW_GOTO_NEW_INSTANCE);
				auto *page = static_cast<ScintillaEditBase *>(tabs->widget(victimAt));
				page->sends(SCI_INSERTTEXT, 0, "u");
				trigger(*win, IDM_FILE_SAVE);
				QCoreApplication::processEvents();
				auto *poller = new QTimer(qApp);
				auto *ticks = new int(0);
				poller->setInterval(200);
				QObject::connect(poller, &QTimer::timeout, qApp, [poller, ticks, tabs, before, exitSoon]() mutable {
					if (++*ticks > 30)
					{
						poller->stop();
						check(tabs->count() == before, "late-edit: victim survives the aborted transfer");
						exitSoon();
					}
				});
				poller->start();
				return;
			}
			std::fprintf(stderr, "FAIL new-instance session: unknown mode\n");
			::exit(1);
		});
		return;
	}
	QTimer::singleShot(1200, qApp, [] {
		auto &win = *mainWindow();
		// The driver passes two files; the fixture is the FIRST tab — make it
		// unambiguously current (startup activates the last one).
		win.findChild<QTabWidget *>("mainDocumentTabs")->setCurrentIndex(0);
		QCoreApplication::processEvents();
		if (!win.isVisible() && qgetenv("QT_QPA_PLATFORM") != "offscreen")
			std::fprintf(stderr, "WARN new-instance: window not visible\n");
		auto *page = editor(win);
		const QString dir = QString::fromUtf8(qgetenv("NPP_TEST_DIR"));
		auto *allTabs = win.findChild<QTabWidget *>("mainDocumentTabs");
		doc2PageGlobal = allTabs->count() > 1 ? allTabs->widget(1) : nullptr;
		// The driver started the editor with the fixture file as its argument:
		// a clean, named document — both commands must be enabled.
		const bool gotoOk = action(win, IDM_VIEW_GOTO_NEW_INSTANCE).isEnabled();
		const bool loadOk = action(win, IDM_VIEW_LOAD_IN_NEW_INSTANCE).isEnabled();
		check(gotoOk && loadOk, "clean named document: both instance commands enabled");
		// Dirty it: both commands must go off (Notepad_plus.cpp:2826-2827).
		page->sends(SCI_INSERTTEXT, 0, "x");
		QCoreApplication::processEvents();
		check(!action(win, IDM_VIEW_GOTO_NEW_INSTANCE).isEnabled() && !action(win, IDM_VIEW_LOAD_IN_NEW_INSTANCE).isEnabled(),
			"dirty document: both instance commands disabled");
		page->send(SCI_UNDO);
		QCoreApplication::processEvents();
		check(action(win, IDM_VIEW_GOTO_NEW_INSTANCE).isEnabled(), "undirtied document: commands enabled again");
		// Untitled tab: disabled.
		trigger(win, IDM_FILE_NEW);
		check(!action(win, IDM_VIEW_GOTO_NEW_INSTANCE).isEnabled() && !action(win, IDM_VIEW_LOAD_IN_NEW_INSTANCE).isEnabled(),
			"untitled document: both instance commands disabled");
		trigger(win, IDM_FILE_CLOSE);
		QCoreApplication::processEvents();
		win.findChild<QTabWidget *>("mainDocumentTabs")->setCurrentIndex(0);
		QCoreApplication::processEvents();
		page = editor(win);
		check(action(win, IDM_VIEW_GOTO_NEW_INSTANCE).isEnabled(), "back on the named document: enabled");

		// Explicitly chosen language + caret position to travel with the file.
		// Python is chosen by hand through the real menu command.
		trigger(win, IDM_LANG_PYTHON);
		// caret to line 3 ("gamma"), column 4: byte position of line start +3
		const auto lineStart = page->send(SCI_POSITIONFROMLINE, 2);
		page->send(SCI_SETSEL, lineStart + 3, lineStart + 3);
		const int tabsBefore = win.findChild<QTabWidget *>("mainDocumentTabs")->count();

		// LOAD: opens in a second instance, the source tab stays.
		trigger(win, IDM_VIEW_LOAD_IN_NEW_INSTANCE);
		QString docPath;
		{
			// recover the exact path the editor holds for this document: it is the fixture argument.
			docPath = QString::fromUtf8(qgetenv("NPP_TEST_DOC"));
		}
		QStringList childArgs;
		for (int i = 0; i < 30 && childArgs.isEmpty(); ++i)
		{
			pump(200);
			childArgs = findInstance(docPath);
		}
		check(!childArgs.isEmpty(), "LOAD: second instance process started with -multiInst -nosession");
		if (!childArgs.isEmpty())
		{
			const auto langArg = childArgs.filter(QRegularExpression("^-l[a-z]"));
			const auto lineArg = childArgs.filter(QRegularExpression("^-n[0-9]"));
			const auto colArg = childArgs.filter(QRegularExpression("^-c[0-9]"));
			check(langArg.size() == 1 && langArg.first() == "-lpython", "LOAD handoff: explicitly chosen language -lpython");
			check(lineArg.size() == 1 && lineArg.first() == "-n3", "LOAD handoff: 1-based line -n3");
			check(colArg.size() == 1 && colArg.first() == "-c4", "LOAD handoff: 1-based column -c4");
			check(childArgs.first().endsWith("kuspad-plus-plus") || childArgs.first().contains("npp"),
				"LOAD handoff: real editor binary is the launcher");
		}
		pump(600);
		check(win.findChild<QTabWidget *>("mainDocumentTabs")->count() == tabsBefore,
			"LOAD: source document stays open in the first instance");

		// The child's own report: caret line/column as delivered by -n/-c.
		const QString report = QString::fromUtf8(qgetenv("NPP_TEST_CHILD_REPORT"));
		QString received;
		for (int i = 0; i < 60 && !received.contains("caret="); ++i)
		{
			pump(200);
			QFile f(report);
			if (f.open(QIODevice::ReadOnly))
				received = QString::fromUtf8(f.readAll());
		}
		check(received.contains("line=3") && received.contains("col=4"), "child instance: caret delivered at the exact line/column");
		check(received.contains("len=17"), "child instance: document bytes complete");
		check(received.contains("caret=stable"), "child instance: user input never repositioned by pending startup events");

		// --- View in browser ---
		// The fixture document is still named and clean; the disk file is what opens.
		const QString logDir = QString::fromUtf8(qgetenv("NPP_TEST_BROWSERLOG"));
		const auto readLog = [&logDir](const char *name) {
			QFile f(logDir + "/" + name);
			if (!f.open(QIODevice::ReadOnly))
				return QString();
			return QString::fromUtf8(f.readAll());
		};
		for (int id : {IDM_VIEW_IN_FIREFOX, IDM_VIEW_IN_CHROME, IDM_VIEW_IN_EDGE, IDM_VIEW_IN_IE})
			check(action(win, id).isEnabled(), "browser commands enabled for existing file");

		trigger(win, IDM_VIEW_IN_FIREFOX);
		pump(900);
		const QString ff = readLog("firefox.log");
		// The forwarding-style registration Exec="<prog>" @@u %u @@ must receive
		// the file exactly at the field code's own position — the same sequence
		// gio launch produces.
		check(ff == "argc=3\n@@u\n" + docPath + "\n@@\n", "firefox desktop forwarding: document at the exact field-code position");

		trigger(win, IDM_VIEW_IN_CHROME);
		pump(700);
		check(readLog("chrome.log") == "argc=1\n" + docPath + "\n", "chrome PATH fallback: exactly one argument, the document path verbatim");

		// Edge/IE are not registered in the test PATH: the original's honest
		// localized box must appear. A closer timer answers it inside the
		// nested dialog loop.
		QTimer::singleShot(500, qApp, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(widget))
					if (box->isVisible() && !box->text().isEmpty())
					{
						dialogSeen = true;
						box->done(0);
					}
		});
		trigger(win, IDM_VIEW_IN_IE);
		pump(900);
		check(dialogSeen, "IE unavailable: the original localized cannot-be-found dialog appears");
		check(readLog("firefox.log") == "argc=3\n@@u\n" + docPath + "\n@@\n" && readLog("edge.log").isEmpty(),
			"missing programs are never substituted by another browser");

		// Unsaved edits: the command still opens the DISK file — enabled.
		page->sends(SCI_INSERTTEXT, 0, "z");
		QCoreApplication::processEvents();
		check(action(win, IDM_VIEW_IN_FIREFOX).isEnabled(), "browser command enabled with unsaved edits (disk file opens)");
		page->send(SCI_UNDO);
		QCoreApplication::processEvents();

		// Untitled document: browser commands disabled.
		trigger(win, IDM_FILE_NEW);
		check(!action(win, IDM_VIEW_IN_FIREFOX).isEnabled() && !action(win, IDM_VIEW_IN_IE).isEnabled(),
			"untitled document: browser commands disabled");
		trigger(win, IDM_FILE_CLOSE);

		// External interference during a move: the receiver can only ever load
		// what is on disk NOW, so when the file was moved away or replaced
		// underneath us, the acknowledgement can never match the document in
		// memory and this window MUST keep its original — the exact regression
		// the independent acceptance reproduced on both servers.
		{
			auto *tabs = win.findChild<QTabWidget *>("mainDocumentTabs");
			// The second fixture is still a clean named document here.
			const QString doc3 = QString::fromUtf8(qgetenv("NPP_TEST_DOC3"));
			const QString stash = doc3 + ".moved-away";
			for (int i = 0; i < tabs->count(); ++i)
				tabs->setCurrentIndex(i); // settle on the last tab — doc2
			QCoreApplication::processEvents();
			const int beforeMove = tabs->count();
			// The file watcher is expected to notice the interference and ask
			// inside its own nested dialog loop — only a timer can answer there.
			// The answer preserving the in-memory original is always "No".
			auto *watcher = new QTimer(qApp);
			watcher->setInterval(120);
			QObject::connect(watcher, &QTimer::timeout, qApp, [] {
				for (auto *widget : QApplication::topLevelWidgets())
					if (auto *box = qobject_cast<QMessageBox *>(widget))
						if (box->isVisible() && box->button(QMessageBox::No))
							box->done(QMessageBox::No);
			});
			watcher->start();
			// The transfer targets the page by identity, not focus — so the
			// probe steps away to another tab: the file watcher's default
			// scope is the current document only, and the interference stays
			// a pure transfer-mechanism test exactly like the acceptance
			// scenario, where the watcher cache had not yet updated.
			// Case 1: the file disappears right before the command.
			QFile::rename(doc3, stash);
			trigger(win, IDM_VIEW_GOTO_NEW_INSTANCE);
			tabs->setCurrentIndex(0);
			for (int i = 0; i < 12; ++i) pump(200);
			check(tabs->count() == beforeMove, "move with the file externally missing: source document preserved");
			// Case 2: the file is replaced by different bytes.
			QFile::rename(stash, doc3);
			{
				QFile f(doc3);
				if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
				{
					f.write("replaced-by-another-revision\n");
					f.close();
				}
			}
			tabs->setCurrentIndex(tabs->count() - 1);
			QCoreApplication::processEvents();
			trigger(win, IDM_VIEW_GOTO_NEW_INSTANCE);
			tabs->setCurrentIndex(0);
			for (int i = 0; i < 12; ++i) pump(200);
			check(tabs->count() == beforeMove, "move with the file externally replaced: source document preserved");

			// The in-memory original is intact and still editable — read the
			// page directly: re-activating the tab would itself wake the file
			// watcher, which is not what this transfer check is about.
			auto *victim = static_cast<ScintillaEditBase *>(tabs->widget(tabs->count() - 1));
			check(victim && victim->send(SCI_GETLENGTH) == 5, "interference cases: in-memory bytes of the original intact");
		}

		// Edit-and-save DURING a transfer: the user types and saves while the
		// receiver is still starting — the version the transfer captured is
		// gone, so the tab must stay even though the buffer is clean again.
		{
			auto *tabs = win.findChild<QTabWidget *>("mainDocumentTabs");
			tabs->setCurrentIndex(0);
			QCoreApplication::processEvents();
			const int beforeCount = tabs->count();
			trigger(win, IDM_VIEW_GOTO_NEW_INSTANCE);
			auto *edited = editor(win);
			edited->sends(SCI_INSERTTEXT, 0, "u");
			trigger(win, IDM_FILE_SAVE);
			QCoreApplication::processEvents();
			for (int i = 0; i < 40; ++i)
			{
				pump(200);
				if (tabs->count() != beforeCount)
					break;
			}
			check(tabs->count() == beforeCount, "edit-and-save during the transfer: newer saved version is never closed");
			// restore the fixture bytes for the final successful move
			edited->send(SCI_SETSAVEPOINT); // content already saved with the extra char
		}

				// GOTO (move): the source tab closes in this window. An untitled tab
		// keeps the window alive so the rest of the probe can run; the genuine
		// last-document window close is verified by the driver's MOVEONLY pass.
		trigger(win, IDM_FILE_NEW);
		win.findChild<QTabWidget *>("mainDocumentTabs")->setCurrentIndex(0);
		QCoreApplication::processEvents();
		const int tabsAtMove = win.findChild<QTabWidget *>("mainDocumentTabs")->count();
		trigger(win, IDM_VIEW_GOTO_NEW_INSTANCE);
		// The close is confirmed by the receiver actually loading the same
		// revision — that handshake takes a process start, not milliseconds.
		int tabsAfter = win.findChild<QTabWidget *>("mainDocumentTabs")->count();
		for (int i = 0; i < 50 && tabsAfter != tabsAtMove - 1; ++i)
		{
			pump(200);
			tabsAfter = win.findChild<QTabWidget *>("mainDocumentTabs")->count();
		}
		check(tabsAfter == tabsAtMove - 1, "GOTO move: source document closed in the first instance once the receiver confirmed the same revision");

		// --- Dragging a tab out of the window (upstream 2ccef4531 applicability) ---
		{
			auto *tabs = win.findChild<QTabWidget *>("mainDocumentTabs");
			const QString doc2 = QString::fromUtf8(qgetenv("NPP_TEST_DOC2"));
			auto *doc2Page = doc2PageGlobal;
			check(doc2Page && tabs->indexOf(doc2Page) >= 0, "the untouched doc2 fixture is still open for the drag checks");
			tabs->setCurrentWidget(doc2Page);
			QCoreApplication::processEvents();
			const int countBefore = tabs->count();

			// 1. Ctrl-drag clone: the receiver carries the exact drop point and
			//    the source document stays open.
			const QPoint dropA = win.frameGeometry().topRight() + QPoint(260, 140);
			dragTabOut(win, doc2Page, dropA, true);
			QStringList cloneArgs;
			for (int i = 0; i < 30 && cloneArgs.isEmpty(); ++i)
			{
				pump(200);
				cloneArgs = findInstance(doc2);
			}
			check(!cloneArgs.isEmpty(), "drag-out clone: receiver instance started");
			if (!cloneArgs.isEmpty())
				check(cloneArgs.contains("-x" + QString::number(dropA.x())) && cloneArgs.contains("-y" + QString::number(dropA.y())),
					"drag-out clone: receiver carries the exact drop point, negative-safe");
			for (int i = 0; i < 20; ++i) pump(200);
			check(tabs->count() == countBefore && tabs->indexOf(doc2Page) >= 0, "drag-out clone: source document stays open");

			// 3. Dirty document: the drag never travels — no receiver, no close —
			//    and the port surfaces the upstream CannotMoveDoc warning for the
			//    attempt, verified and dismissed here exactly like a user would.
			auto *dirtyPage = static_cast<ScintillaEditBase *>(doc2Page);
			dirtyPage->sends(SCI_INSERTTEXT, 0, "d");
			QCoreApplication::processEvents();
			const int dirtyCount = tabs->count();
			bool sawMoveWarning = false;
			auto *moveWarner = new QTimer(qApp);
			moveWarner->setInterval(80);
			QObject::connect(moveWarner, &QTimer::timeout, qApp, [&sawMoveWarning] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				if (box && box->isVisible())
				{
					if ((box->text().contains(QLatin1String("Document is modified")) || box->text().contains(QString::fromUtf8("Документ был изменен"))))
						sawMoveWarning = true;
					box->done(0);
				}
			});
			moveWarner->start();
			dragTabOut(win, doc2Page, dropA + QPoint(90, 90), false);
			for (int i = 0; i < 10; ++i) pump(200);
			check(tabs->count() == dirtyCount && dirtyPage->send(SCI_GETMODIFY),
				"drag-out of a dirty document: refused, tab and edits intact");
			check(findInstance(doc2).isEmpty(), "drag-out of a dirty document: no receiver process ever started");
			check(sawMoveWarning, "drag-out of a dirty document: upstream CannotMoveDoc warning shown");
			moveWarner->stop();
			if (auto *leftover = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
				leftover->done(0);
			dirtyPage->send(SCI_UNDO);
			QCoreApplication::processEvents();

			// 2. Plain drag move: the source closes only after the receiver
			//    confirms the same disk revision — the handshake of the menu
			//    command covers the drag gesture exactly the same way.
			const QPoint dropB = dropA + QPoint(40, 30);
			dragTabOut(win, doc2Page, dropB, false);
			int afterMove = tabs->count();
			for (int i = 0; i < 50 && afterMove != countBefore - 1; ++i)
			{
				pump(200);
				afterMove = tabs->count();
			}
			check(afterMove == countBefore - 1 && tabs->indexOf(doc2Page) < 0,
				"drag-out move: source document closed once the receiver confirmed");

			// 4. Receiver-side positioning rule: dedicated launches with crafted
			//    coordinates — the clamp engages only within 10px of the work
			//    area right/bottom edge, negative coordinates travel verbatim.
			const QString binary = QCoreApplication::applicationFilePath();
			const QString docPath = QString::fromUtf8(qgetenv("NPP_TEST_DOC"));
			auto *screen = QGuiApplication::primaryScreen();
			const auto work = screen ? screen->availableGeometry() : QRect(0, 0, 1024, 768);
			struct Launch { QString tag; int x, y; int expectX, expectY; bool scaled = false; };
			const int midX = work.x() + 60, midY = work.y() + 60;
			const int edgeX = work.right() - 5, edgeY = work.bottom() - 5;
			// The scaled case: at Qt scale factor 2 every logical measurement of
			// the child halves — aim inside the child's own scaled-down edge zone.
			const int scaledX = work.x() + work.width() / 2 - 5;
			const int scaledY = work.y() + work.height() / 2 - 5;
			const QList<Launch> launches{
				{"mid", midX, midY, midX, midY},
				{"edge", edgeX, edgeY, edgeX - 170, edgeY - 170},
				{"neg", -300, midY, -300, midY},
				{"scaled", scaledX, scaledY, scaledX - 170, scaledY - 170, true},
			};
			const auto baseEnv = QProcessEnvironment::systemEnvironment();
			for (const auto &one : launches)
			{
				const QString reportPath = QString::fromUtf8(qgetenv("NPP_TEST_DIR")) + "/geo-" + one.tag + ".txt";
				QFile::remove(reportPath);
				auto env = baseEnv;
				env.insert("NPP_TEST_CHILD_REPORT", reportPath);
				if (one.scaled)
					env.insert("QT_SCALE_FACTOR", "2");
				auto *proc = new QProcess();
				QObject::connect(proc, &QProcess::finished, proc, &QObject::deleteLater);
				proc->setProcessEnvironment(env);
				proc->start(binary, {docPath, "-multiInst", "-nosession", "-x" + QString::number(one.x), "-y" + QString::number(one.y)});
			}
			for (const auto &one : launches)
			{
				const QString reportPath = QString::fromUtf8(qgetenv("NPP_TEST_DIR")) + "/geo-" + one.tag + ".txt";
				QString report;
				for (int i = 0; i < 50 && !report.contains("frame="); ++i)
				{
					pump(200);
					QFile f(reportPath);
					if (f.open(QIODevice::ReadOnly))
						report = QString::fromUtf8(f.readAll());
				}
				const auto frameAt = report.indexOf("frame=");
				check(frameAt >= 0, ("receiver report present for the " + one.tag.toLatin1() + " launch").constData());
				if (frameAt >= 0)
				{
					const auto xy = report.mid(frameAt + 6, report.indexOf('\n', frameAt) - frameAt - 6).split(',');
					const int fx = xy.value(0).toInt(), fy = xy.value(1).toInt();
					if (one.scaled)
					{
						// Scale factor 2, verified in isolation: every coordinate of
						// the handoff and every constant of the upstream rule is in
						// Qt LOGICAL pixels — the scale must apply nowhere twice.
						// The child's own reported work area proves the scale really
						// engaged (logical width halves), and the rule is re-derived
						// from that very area rather than assumed: the 170 shift is
						// logical, never 340/85, and the drop point arrives unscaled.
						const auto workAt = report.indexOf("work=");
						check(workAt >= 0, "scaled launch: child reported its work area");
						if (workAt >= 0)
						{
							const auto wxy = report.mid(workAt + 5, report.indexOf('\n', workAt) - workAt - 5).split(',');
							const int cw = wxy.value(2).toInt(), ch = wxy.value(3).toInt();
							const bool scaleEngaged = cw > 0 && cw <= work.width() / 2 + 8 && ch <= work.height() / 2 + 8;
							check(scaleEngaged, "scaled launch: scale factor 2 measurably halves the logical work area");
							const qint64 childRight = wxy.value(0).toLongLong() + cw;
							const qint64 childBottom = wxy.value(1).toLongLong() + ch;
							const int wantX = one.x > childRight - 10 ? one.x - 170 : one.x;
							const int wantY = one.y > childBottom - 10 ? one.y - 170 : one.y;
							const bool ok = fx == wantX && fy == wantY && wantX == one.x - 170;
							if (!ok)
								std::fprintf(stderr, "GEO scaled: got %d,%d rule-want %d,%d childwork %d,%d,%d,%d\n",
									fx, fy, wantX, wantY, wxy.value(0).toInt(), wxy.value(1).toInt(), cw, ch);
							check(ok, "scaled launch: logical-pixel rule exact under scale factor 2, no double scaling");
						}
					}
					else
					{
						// The negative-coordinate case proves the validity-flag fix:
						// before it the value never travelled at all. Offscreen platform
						// geometry nudges partially offscreen windows by a couple of
						// pixels, so that case is verified by sign and close tolerance
						// rather than bit-exact equality — the edge/middle cases, where
						// the upstream rule itself lives, stay exact.
						const bool negative = one.tag == QLatin1String("neg");
						const bool ok = negative
							? (fx < 0 && qAbs(fx - one.expectX) <= 4 && fy == one.expectY)
							: (fx == one.expectX && fy == one.expectY);
						if (!ok)
							std::fprintf(stderr, "GEO %s: got %d,%d want %d,%d\n", one.tag.toLatin1().constData(), fx, fy, one.expectX, one.expectY);
						check(ok, (one.tag.toLatin1() + " launch: upstream 10/170 positioning rule honoured").constData());
					}
				}
			}
		}


		std::printf(failures ? "FAILURES %d\n" : "ALL PASS\n", failures);
		std::fflush(stdout);
		// A stray modal dialog (the file watcher can still be inside its own
		// nested loop) must never turn the probe into a timeout: the report
		// is printed, the exit code carries the verdict.
		::exit(failures ? 1 : 0);
	});
}

void schedule() { QTimer::singleShot(600, run); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
