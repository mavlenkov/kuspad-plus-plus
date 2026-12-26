#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QCheckBox>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include "dialog-drive.h"
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <QDialogButtonBox>
#include <QTreeView>

namespace {
const QString keeper = QStringLiteral("keeper.txt");
const QString shared = QStringLiteral("общий.txt");
const QString renamed = QStringLiteral("новое имя.txt");
const QString manual = QStringLiteral("две области.xml");
const QByteArray draftBytes("draft 0123456789 — между панелями");
const QByteArray namedEdit(" + unsaved session edit");

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Split stage %s: %s", qgetenv("NPP_SESSION_TEST_STAGE").constData(), message);
}

void xdo(const QStringList &args)
{
	check(!qgetenv("DISPLAY").isEmpty() && qgetenv("DISPLAY") == qgetenv("NPP_SPLIT_TEST_DISPLAY"),
		"keyboard input requires the private test display");
	QProcess child;
	auto env = QProcessEnvironment::systemEnvironment();
	env.remove("LD_PRELOAD");
	child.setProcessEnvironment(env);
	child.start("xdotool", args);
	check(child.waitForFinished(5000) && child.exitCode() == 0, "xdotool input on the private display");
	QCoreApplication::processEvents();
}

void key(QMainWindow &window, const QString &sequence)
{
	// Bare Xvfb has no window manager to return native focus after a modal file dialog.
	xdo({"windowfocus", "--sync", QString::number(window.winId()), "key",
		sequence == "F8" ? qEnvironmentVariable("NPP_SPLIT_F8") : sequence});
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
		qFatal("Split stage %s: command %d is disabled", qgetenv("NPP_SESSION_TEST_STAGE").constData(), id);
	item.trigger();
	QCoreApplication::processEvents();
}

// Types the name and accepts only once the chooser really resolves it,
// reporting whether that happened; the caller polls, so a clobbered attempt
// simply retries on the next tick.
bool enterFilename(QFileDialog &dialog, const QString &name, bool save)
{
	const auto path = QDir::current().absoluteFilePath(name);
	auto *field = dialog.findChild<QLineEdit *>("fileNameEdit");
	check(field && field->isVisible(), "the file chooser shows an editable filename");
	// Save dialogs need real key input against the stale list selection of
	// the suggested existing file; open dialogs resolve plain entry exactly.
	if (save)
		typeFileNameKeys(field, path);
	else
	{
		field->setText(path);
		QApplication::processEvents();
	}
	if (dialog.selectedFiles() != QStringList{path})
		return false; // the suggested name clobbered this attempt; the next poll retries
	QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
	return true;
}

void choose(QMainWindow &window, int id, const QString &name)
{
	bool answered = false;
	const bool save = id != IDM_FILE_OPEN && id != IDM_FILE_LOADSESSION;
	// Only the document save dialogs carry a suggested name; the session
	// dialog starts empty.
	const bool prefill = id == IDM_FILE_SAVEAS || id == IDM_FILE_SAVECOPYAS;
	driveFileDialog({}, prefill, "split file chooser", [&](QFileDialog &dialog, QLineEdit &) {
		if (!enterFilename(dialog, name, save))
			return false;
		answered = true;
		return true;
	});
	command(window, id);
	check(answered, "the file chooser was used");
	// Bare Xvfb has no window manager to return the native focus stolen by
	// the modal chooser; put it back the way the harness does at startup.
	xdo({"windowfocus", "--sync", QString::number(window.winId())});
}

template <typename Function>
void answer(QMessageBox::ButtonRole role, Function run)
{
	bool answered = false;
	QTimer timer;
	timer.setSingleShot(true);
	QObject::connect(&timer, &QTimer::timeout, [&] {
		auto *dlg = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(dlg, "expected a confirmation dialog");
		for (auto *button : dlg->buttons())
			if (dlg->buttonRole(button) == role)
			{
				answered = true;
				button->click();
				return;
			}
		qFatal("No matching answer to %s", qPrintable(dlg->text()));
	});
	timer.start(0);
	run();
	check(answered, "confirmation was presented");
}

QByteArray disk(const QString &name)
{
	QFile file(name);
	if (!file.open(QIODevice::ReadOnly))
		qFatal("Split stage %s: opening %s: %s", qgetenv("NPP_SESSION_TEST_STAGE").constData(), qPrintable(name), qPrintable(file.errorString()));
	return file.readAll();
}

QByteArray contents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

void append(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.sends(SCI_APPENDTEXT, bytes.size(), bytes.constData());
	QCoreApplication::processEvents();
}

ScintillaEditBase &pageAt(QTabWidget &tabs, int index)
{
	auto *page = qobject_cast<ScintillaEditBase *>(tabs.widget(index));
	check(page, "expected a Scintilla editor in the tab");
	return *page;
}

QString name(QTabWidget &tabs, int index)
{
	return QFileInfo(tabs.tabToolTip(index)).fileName();
}

int indexOf(QTabWidget &tabs, const QString &file)
{
	for (int i = 0; i < tabs.count(); ++i)
		if (name(tabs, i) == file)
			return i;
	qFatal("Split stage %s: no tab for %s", qgetenv("NPP_SESSION_TEST_STAGE").constData(), qPrintable(file));
}

bool focused(ScintillaEditBase &page)
{
	auto *focus = QApplication::focusWidget();
	return focus && (focus == &page || page.isAncestorOf(focus));
}

ScintillaEditBase &select(QTabWidget &tabs, const QString &file)
{
	const int i = indexOf(tabs, file);
	tabs.setCurrentIndex(i);
	auto &page = pageAt(tabs, i);
	page.setFocus();
	QCoreApplication::processEvents();
	check(focused(page), "selected page receives editor focus");
	return page;
}

void selection(ScintillaEditBase &page, int anchor, int caret)
{
	check(page.send(SCI_GETANCHOR) == anchor && page.send(SCI_GETCURRENTPOS) == caret,
		"each view retains the direction and endpoints of its own selection");
}

void activeCopies(QTabWidget &left, QTabWidget &right, bool dirty)
{
	auto &a = pageAt(left, left.currentIndex());
	auto &b = pageAt(right, right.currentIndex());
	check(&a != &b && a.send(SCI_GETDOCPOINTER) == b.send(SCI_GETDOCPOINTER),
		"independent editors refer to the same Scintilla document");
	check(bool(a.send(SCI_GETMODIFY)) == dirty && bool(b.send(SCI_GETMODIFY)) == dirty
		&& left.tabText(left.currentIndex()).endsWith('*') == dirty
		&& right.tabText(right.currentIndex()).endsWith('*') == dirty,
		"both visible tab captions and save points reflect the shared modification");
}

void transfer(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	check(main.count() == 1 && !sub.isVisible(), "one startup file and one visible pane");
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	key(window, "F8");
	check(!sub.isVisible() && focused(pageAt(main, 0)), "a sole document stays in place on Move and F8");
	choose(window, IDM_FILE_OPEN, shared);
	auto &source = pageAt(main, indexOf(main, shared));
	source.send(SCI_SETSEL, 28, 15);
	source.send(SCI_SETFIRSTVISIBLELINE, 40);
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	check(main.count() == 1 && name(main, 0) == keeper && sub.count() == 1 && sub.isVisible(),
		"moving one of two files creates a second pane and removes its original tab");
	auto &right = pageAt(sub, 0);
	// Native focus settles through the event loop after the tab move; a bare
	// Xvfb has no window manager smoothing the transition over.
	bool settled = false;
	for (int turn = 0; turn < 50 && !settled; ++turn)
	{
		QEventLoop loopTurn;
		QTimer::singleShot(20, &loopTurn, &QEventLoop::quit);
		loopTurn.exec();
		settled = focused(right);
	}
	check(settled, "Move focuses the destination editor");
	selection(right, 28, 15);
	check(right.send(SCI_GETFIRSTVISIBLELINE) == 40, "moving the tab transfers its scroll position");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &left = pageAt(main, indexOf(main, shared));
	check(focused(left) && main.count() == 2 && sub.count() == 1, "clone opens and focuses the other pane");
	activeCopies(main, sub, false);
	selection(left, 28, 15);
	check(left.send(SCI_GETFIRSTVISIBLELINE) == 40, "first clone inherits the viewport");
	left.send(SCI_SETSEL, 3, 8);
	left.send(SCI_SETFIRSTVISIBLELINE, 80);
	key(window, "F8");
	check(focused(right), "F8 transfers keyboard focus between editors");
	right.send(SCI_SETSEL, 26, 12);
	right.send(SCI_SETFIRSTVISIBLELINE, 130);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	check(main.count() == 2 && sub.count() == 1 && focused(left), "cloning again activates the existing tab");
	selection(left, 3, 8);
	selection(right, 26, 12);
	check(left.send(SCI_GETFIRSTVISIBLELINE) == 80 && right.send(SCI_GETFIRSTVISIBLELINE) == 130,
		"repeated cloning retains both independent vertical scroll positions");

	const auto original = disk(shared);
	left.send(SCI_GOTOPOS, left.send(SCI_GETLENGTH));
	key(window, "x");
	check(contents(left) == original + 'x' && contents(right) == contents(left), "typing edits both views");
	activeCopies(main, sub, true);
	key(window, "F8");
	key(window, "ctrl+z");
	check(focused(right) && contents(left) == original && contents(right) == original, "Undo from the other pane");
	activeCopies(main, sub, false);
	key(window, "ctrl+y");
	activeCopies(main, sub, true);
	check(contents(left) == original + 'x', "Redo from the second pane reaches the same undo history");
	command(window, IDM_VIEW_GOTO_ANOTHER_VIEW);
	check(!sub.isVisible() && main.count() == 2 && focused(left), "moving onto an existing clone hides the emptied pane");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	QTimer unexpected;
	QObject::connect(&unexpected, &QTimer::timeout, [] {
		check(!QApplication::activeModalWidget(), "closing one representation of a dirty document must not prompt");
	});
	unexpected.start(30);
	key(window, "ctrl+w");
	unexpected.stop();
	check(!sub.isVisible() && main.count() == 2 && contents(left) == original + 'x',
		"closing the first dirty copy protects the remaining changes");
	select(main, shared);
	answer(QMessageBox::RejectRole, [&] { command(window, IDM_FILE_CLOSE); });
	check(main.count() == 2 && left.send(SCI_GETMODIFY), "cancel closing the last dirty copy");
	answer(QMessageBox::DestructiveRole, [&] { command(window, IDM_FILE_CLOSE); });
	check(main.count() == 1 && name(main, 0) == keeper && disk(shared) == original,
		"discard closes the last copy without touching disk");
}

void pinSelectedClone(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	auto &left = pageAt(main, 1);
	auto &right = pageAt(sub, 0);
	check(name(main, 1) == shared && main.currentWidget() == &left && focused(right),
		"the second main tab is already selected while its clean clone has keyboard focus");
	activeCopies(main, sub, false);
	auto stripe = [](QTabWidget &tabs) {
		auto *bar = tabs.tabBar();
		const auto r = bar->tabRect(tabs.currentIndex());
		const auto image = bar->grab(r).toImage();
		return image.pixelColor(qRound((r.width() / 2) * image.devicePixelRatio()), qRound(2 * image.devicePixelRatio()));
	};
	auto click = [](QPoint at, const QString &button) {
		xdo({"mousemove", QString::number(at.x()), QString::number(at.y()), "click", button});
	};
	command(window, IDM_VIEW_TAB_COLOUR_3);
	const auto activeColour = stripe(sub), inactiveColour = stripe(main);
	auto *bar = main.tabBar();
	click(bar->mapToGlobal(bar->tabRect(1).center()), "3");
	auto *menu = main.findChild<QMenu *>("tabContext");
	check(menu && menu->isVisible(), "right-click opens the tab context menu on the inactive pane");
	QAction *pin = nullptr;
	for (auto *item : menu->actions())
		if (item->data().toInt() == IDM_PINTAB)
			pin = item;
	check(pin && pin->isEnabled() && pin->text() == QStringLiteral("Закрепить Вкладку"), "context command pins this clean tab");
	click(menu->mapToGlobal(menu->actionGeometry(pin).center()), "1");
	check(!menu->isVisible() && main.widget(0) == &left && sub.widget(0) == &right && focused(left),
		"pinning moves the selected main clone to the front and retains focus in that pane");
	for (auto *view : {&main, &sub})
	{
		auto *group = view->tabBar()->tabButton(0, QTabBar::RightSide);
		auto *button = group ? group->findChild<QAbstractButton *>("tabPinButton") : nullptr;
		check(button && button->isVisible() && button->accessibleName() == QStringLiteral("Открепить Вкладку")
			&& view->tabBar()->tabData(0).toInt() == 2, "both clones retain their visible pin and tab colour");
	}
	check(stripe(main) == activeColour && stripe(sub) == inactiveColour, "the selected tab colour follows pane focus after the move");
	// The task list of the original spans both views in one MRU ordering: the
	// sub-view clone was current just before the pinning activated the main
	// one, so the first Ctrl+Tab commits it — not a same-pane neighbour.
	key(window, "ctrl+Tab");
	check(focused(right) && sub.currentWidget() == &right && main.currentWidget() == &left,
		"Ctrl+Tab commits the most recently used clone in the other pane");
	key(window, "ctrl+Tab");
	check(focused(left), "a second Ctrl+Tab toggles back to the main pane clone");
	command(window, IDM_VIEW_TAB1);
	check(focused(left), "the numbered tab command also targets the main pane");
	key(window, "F8");
	check(focused(right), "F8 returns to the other clone");
}

// Stage 141 — Shift at the confirming click of Save a Copy As opens and
// activates the written copy (NppIO.cpp:2068 + CustomFileDialog.cpp:879 of
// the original); without Shift the copy never redirects anything.
struct CopyDialogAnswers : QObject
{
	int overwriteCount = 0;
	QStringList messageTexts;
	QSet<const QMessageBox *> seen;
	void arm()
	{
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] {
			for (auto *widget : QApplication::topLevelWidgets())
			{
				auto *box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible() || seen.contains(box))
					continue;
				seen.insert(box);
				// A raw pointer set alone is an ABA trap: the allocator reuses
				// the address of a destroyed message box for the next one and
				// the fresh dialog would never be answered.
				connect(box, &QObject::destroyed, this, [this, box] { seen.remove(box); });
				const auto text = box->text() + QLatin1Char(' ') + box->informativeText();
				if (text.contains(QStringLiteral("already exists")) || text.contains(QStringLiteral("уже существует")))
				{
					++overwriteCount;
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && (box->buttonRole(button) == QMessageBox::AcceptRole
							|| box->buttonRole(button) == QMessageBox::YesRole))
						{
							button->click();
							break;
						}
					continue;
				}
				// Refusals and write errors are acknowledged with their only button.
				messageTexts.append(text.left(200));
				for (auto *button : box->findChildren<QPushButton *>())
					if (button->isVisible() && (box->buttonRole(button) == QMessageBox::AcceptRole
						|| box->buttonRole(button) == QMessageBox::YesRole))
					{
						button->click();
						break;
					}
			}
		});
		timer->start(50);
	}
};

// Types the target into the copy dialog and confirms — with or without Shift
// held at the confirming click, exactly the user gesture the original reads.
void chooseTarget(int commandId, QMainWindow &window, const QString &name, bool shift, bool *used = nullptr)
{
	bool answered = false;
	driveFileDialog({}, true, "copy-open chooser", [&](QFileDialog &dialog, QLineEdit &) {
		auto *field = dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!field)
			return false;
		// Type only the bare name: the dialog starts in the source
		// directory and typing a full absolute path lets the completer
		// auto-select a prefix-sharing existing file (keeper.txt here),
		// mangling the edit. The written bytes are verified after accept.
		field->selectAll();
		QTest::keyClick(field, Qt::Key_Backspace);
		for (const QChar ch : name)
		{
			QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(ch));
			QApplication::sendEvent(field, &press);
			QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(ch));
			QApplication::sendEvent(field, &release);
			QApplication::processEvents();
		}
		if (field->text() != name)
			return false;
		const auto path = QDir::current().absoluteFilePath(name);
		if (dialog.directory().absolutePath() != QDir::current().absolutePath())
			return false;
		if (shift)
		{
			auto *box = dialog.findChild<QDialogButtonBox *>();
			check(box, "widget copy dialog exposes its button box");
			for (auto *button : box->buttons())
				if (box->buttonRole(button) == QDialogButtonBox::AcceptRole)
				{
					// The catalog tooltip of the original rides the very button.
					if (commandId == IDM_FILE_SAVECOPYAS)
						check(button->toolTip().contains(QStringLiteral("Shift"))
							&& button->toolTip().contains(QStringLiteral("копи")),
							"save button of the copy dialog carries the localized Shift tip");
					QTest::mouseClick(button, Qt::LeftButton, Qt::ShiftModifier);
					answered = true;
					return true;
				}
			qFatal("copy-open: no accept button in the copy dialog");
		}
		// The plain path must NOT carry Shift: any residue of an earlier
		// shift-click would falsify the negative half of the proof.
		QTest::keyClick(&dialog, Qt::Key_A, Qt::NoModifier);
		QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
		answered = true;
		return true;
	});
	command(window, commandId);
	for (int spin = 0; spin < 200 && !answered; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(answered, "the save dialog was driven");
	if (used)
		*used = answered;
	xdo({"windowfocus", "--sync", QString::number(window.winId())});
}

void chooseCopy(QMainWindow &window, const QString &name, bool shift, bool *used = nullptr)
{
	chooseTarget(IDM_FILE_SAVECOPYAS, window, name, shift, used);
}

void cancelCopy(QMainWindow &window)
{
	bool answered = false;
	driveFileDialog({}, true, "copy-cancel chooser", [&](QFileDialog &dialog, QLineEdit &) {
		QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
		answered = true;
		return true;
	});
	command(window, IDM_FILE_SAVECOPYAS);
	for (int spin = 0; spin < 200 && !answered; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(answered, "the cancelled copy dialog was driven");
	xdo({"windowfocus", "--sync", QString::number(window.winId())});
}

void copyOpen(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	CopyDialogAnswers answers;
	answers.arm();
	const auto base = contents(pageAt(main, indexOf(main, shared)));
	auto &origin = pageAt(main, indexOf(main, shared));
	// Cross-pane collision target: keeper cloned into the SECOND pane, so the
	// open document sits behind the other view exactly like the original's
	// two-pane collision protection covers.
	select(main, keeper);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	check(indexOf(sub, keeper) >= 0, "keeper cloned into the sub pane");
	select(main, shared);

	// --- Phase 1: plain copy without Shift — the original never redirects.
	append(origin, " edit1");
	const QByteArray edited1 = contents(origin);
	origin.send(SCI_SETSEL, 2, 6);
	const int tabsBefore = main.count() + sub.count();
	chooseCopy(window, QStringLiteral("copy1.txt"), false);
	for (int spin = 0; spin < 200 && !QFile::exists(QStringLiteral("copy1.txt")); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(disk(QStringLiteral("copy1.txt")) == edited1, "plain copy bytes exact");
	check(main.count() + sub.count() == tabsBefore, "plain copy opens no tab");
	check(window.windowFilePath() == QDir::current().absoluteFilePath(shared), "plain copy keeps the document path");
	check(origin.send(SCI_GETMODIFY), "plain copy never clears the dirty source");
	check(origin.send(SCI_SELECTIONISRECTANGLE) == 0, "selection state untouched");
	origin.send(SCI_UNDO);
	check(contents(origin) == base, "undo of the source survives the plain copy");
	append(origin, " edit1");
	check(contents(origin) == edited1, "redo state restored for the next phase");

	// --- Phase 2: Shift at the confirming click opens and activates the copy.
	append(origin, " edit2");
	const QByteArray edited2 = contents(origin);
	chooseCopy(window, QStringLiteral("copy2.txt"), true);
	for (int spin = 0; spin < 200 && !QFile::exists(QStringLiteral("copy2.txt")); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(disk(QStringLiteral("copy2.txt")) == edited2, "shift copy bytes exact");
	check(main.count() + sub.count() == tabsBefore + 1, "shift copy opens exactly one new tab");
	bool copyActive = false;
	for (int i = 0; i < main.count(); ++i)
		if (name(main, i) == QStringLiteral("copy2.txt") && main.currentIndex() == i)
			copyActive = true;
	for (int i = 0; i < sub.count(); ++i)
		if (name(sub, i) == QStringLiteral("copy2.txt"))
			check(false, "the opened copy must land in the invoking pane, not the other one");
	check(copyActive, "the written copy is open and activated");
	auto &copyPage = pageAt(main, main.currentIndex());
	check(!copyPage.send(SCI_GETMODIFY), "the opened copy is clean");
	check(contents(copyPage) == edited2, "the opened copy carries the written bytes");
	// The source document is untouched by the opening: edits, dirty, undo.
	main.setCurrentIndex(indexOf(main, shared));
	origin.setFocus();
	QCoreApplication::processEvents();
	check(origin.send(SCI_GETMODIFY), "source stays dirty after the shift copy");
	origin.send(SCI_UNDO);
	check(contents(origin) != edited2, "source undo history intact after the shift copy");
	origin.send(SCI_REDO);
	check(contents(origin) == edited2, "source redo restored");

	// --- Phase 3: cancel writes nothing and opens nothing.
	const int tabsNow = main.count() + sub.count();
	cancelCopy(window);
	check(!QFile::exists(QStringLiteral("copy-cancel.txt")), "cancel writes nothing");
	check(main.count() + sub.count() == tabsNow, "cancel opens nothing");

	// --- Phase 4: collision with a document open in the OTHER pane — refusal,
	// no write, and the already-open document is activated instead.
	const QByteArray keeperBytes = disk(keeper);
	chooseCopy(window, keeper, true); // even WITH shift — must not open, must not write
	for (int spin = 0; spin < 200 && answers.messageTexts.isEmpty(); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(!answers.messageTexts.isEmpty(), "collision shows the already-open refusal");
	check(disk(keeper) == keeperBytes, "collision never writes the open document bytes");
	check(main.count() + sub.count() == tabsNow, "collision opens no copy even with Shift");
	check(focused(pageAt(sub, indexOf(sub, keeper))) || window.windowFilePath() == QDir::current().absoluteFilePath(keeper),
		"collision activates the already-open document");
	main.setCurrentIndex(indexOf(main, shared));
	origin.setFocus();
	QCoreApplication::processEvents();

	// --- Phase 5: copying over a pre-existing on-disk file — exactly one
	// overwrite confirmation, then the bytes land.
	QFile seed(QStringLiteral("copydup.txt"));
	check(seed.open(QIODevice::WriteOnly) && seed.write("OLD\n") == 4, "seed pre-existing copy target");
	seed.close();
	const int before5 = answers.overwriteCount;
	chooseCopy(window, QStringLiteral("copydup.txt"), false);
	for (int spin = 0; spin < 300 && disk(QStringLiteral("copydup.txt")) == QByteArray("OLD\n"); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(answers.overwriteCount - before5 == 1, "exactly one overwrite confirmation for the copy");
	check(disk(QStringLiteral("copydup.txt")) == edited2, "confirmed overwrite writes the exact copy bytes");

	// --- Phase 6: a failed write never opens anything even with Shift.
	const int tabsBefore6 = main.count() + sub.count();
	const int messagesBefore6 = answers.messageTexts.size();
	// A read-only pre-existing target: the overwrite confirmation is granted,
	// then the write itself fails — exactly the order of the original.
	QFile failing(QStringLiteral("copyfail.txt"));
	check(failing.open(QIODevice::WriteOnly) && failing.write("LOCKED\n") == 7, "seed failing copy target");
	failing.close();
	check(QFile::setPermissions(QStringLiteral("copyfail.txt"), QFileDevice::ReadOwner), "copy target turned read-only");
	chooseCopy(window, QStringLiteral("copyfail.txt"), true);
	for (int spin = 0; spin < 300 && answers.messageTexts.size() == messagesBefore6; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(answers.messageTexts.size() > messagesBefore6, "failed write reports the error");
	check(main.count() + sub.count() == tabsBefore6, "failed write opens nothing even with Shift");
	check(disk(QStringLiteral("copyfail.txt")) == QByteArray("LOCKED\n"), "failed write never alters the target bytes");
	check(QFile::setPermissions(QStringLiteral("copyfail.txt"), QFileDevice::ReadOwner | QFileDevice::WriteOwner), "copy target restorable");
	check(window.windowFilePath() == QDir::current().absoluteFilePath(shared), "failed write never redirects the source");

	// Leave every document clean so the fixture's plain window close stands.
	main.setCurrentIndex(indexOf(main, shared));
	origin.setFocus();
	QCoreApplication::processEvents();
	for (int guard = 0; guard < 40 && origin.send(SCI_GETMODIFY); ++guard)
		origin.send(SCI_UNDO);
	check(!origin.send(SCI_GETMODIFY), "source returned clean for the fixture close");

	std::puts("PASS copy-open: plain/shift/cancel/copy collision/one overwrite/write failure, dirty source, selection and undo preserved");
	std::fflush(stdout);
}


// ---------- Stage 141a: the overwrite race loses foreign bytes no more ----------
// Drives the one overwrite control of the final path: approves, declines or
// swaps the target through QSaveFile WHILE the question is displayed — the
// exact interleaving of the owner report — before answering it.
struct OverwriteDriver : QObject
{
	enum class Mode { Approve, SwapApprove, Decline };
	Mode mode = Mode::Approve;
	QString swapTarget;
	QByteArray swapBytes{"CHANGED-RACE\n"};
	QStringList errors;
	int confirms = 0;
	int swaps = 0;
	QSet<const QMessageBox *> seen;
	void arm()
	{
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] {
			for (auto *widget : QApplication::topLevelWidgets())
			{
				auto *box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible() || seen.contains(box))
					continue;
				seen.insert(box);
				// Same ABA protection as the copy-open arm: the allocator reuses
				// destroyed box addresses.
				connect(box, &QObject::destroyed, this, [this, box] { seen.remove(box); });
				if (box->objectName() == QStringLiteral("sessionOverwriteConfirm"))
				{
					++confirms;
					if (mode == Mode::SwapApprove && !swapTarget.isEmpty())
					{
						QSaveFile swap(swapTarget);
						if (swap.open(QIODevice::WriteOnly) && swap.write(swapBytes) == swapBytes.size() && swap.commit())
							++swaps;
					}
					const auto role = mode == Mode::Decline ? QMessageBox::RejectRole : QMessageBox::AcceptRole;
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && box->buttonRole(button) == role)
						{
							button->click();
							break;
						}
					continue;
				}
				const auto text = box->text() + QLatin1Char(' ') + box->informativeText();
				errors.append(text.left(200));
				for (auto *button : box->findChildren<QPushButton *>())
					if (button->isVisible() && (box->buttonRole(button) == QMessageBox::AcceptRole
						|| box->buttonRole(button) == QMessageBox::YesRole))
					{
						button->click();
						break;
					}
			}
		});
		timer->start(40);
	}
};


// Stage 141b — explicit Save As onto the document's own file: exactly one
// overwrite question is owed by writeFile now that the picker confirmation
// is suppressed; the plain control and the changed-on-disk warning are
// distinguished because an externally changed target must surface the
// warning instead of the plain question — never both for one overwrite.
struct SelfSaveDriver : QObject
{
	enum class Mode { Approve, SwapApprove, Decline };
	Mode mode = Mode::Approve;
	QString swapTarget;
	QByteArray swapBytes{"SELF-CHANGED\n"};
	bool swapOnBackup = false;
	QStringList errors;
	int confirms = 0;    // plain overwrite control
	int warnings = 0;    // changed-on-disk warning question
	int backupQuestions = 0;
	int swaps = 0;
	QSet<const QMessageBox *> seen;
	void arm()
	{
		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, this, [this] {
			for (auto *widget : QApplication::topLevelWidgets())
			{
				auto *box = qobject_cast<QMessageBox *>(widget);
				if (!box || !box->isVisible() || seen.contains(box))
					continue;
				seen.insert(box);
				connect(box, &QObject::destroyed, this, [this, box] { seen.remove(box); });
				const bool plain = box->objectName() == QStringLiteral("sessionOverwriteConfirm");
				bool yes = false, no = false;
				for (auto *button : box->findChildren<QPushButton *>())
				{
					const auto role = box->buttonRole(button);
					if (role == QMessageBox::YesRole || role == QMessageBox::AcceptRole)
						yes = true;
					if (role == QMessageBox::NoRole || role == QMessageBox::RejectRole)
						no = true;
				}
				if (plain)
					++confirms;
				else if (yes && no && (box->text().contains(QStringLiteral("обновить"))
					|| box->text().contains(QStringLiteral("updated")) || box->windowTitle().contains(QStringLiteral("Обновление"))))
				{
					// The file-change detection of the editor itself notices
					// the swapped bytes of the OPEN target once the overwrite
					// question unwinds — that reload prompt is noise for this
					// stage, not a save question: refuse the reload so the
					// dirty document, its edits and its undo history survive.
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && (box->buttonRole(button) == QMessageBox::NoRole
							|| box->buttonRole(button) == QMessageBox::RejectRole))
						{
							button->click();
							break;
						}
					continue;
				}
				else if (yes && no && (box->text().contains(QStringLiteral("резервного копирования"))
					|| box->text().contains(QStringLiteral("backup"))))
				{
					// FileBackupFailed of the original: the user may save
					// anyway — upstream writes unconditionally here, while the
					// port keeps the atomic revision check of commit_bytes as
					// the final guard. The substitution during THIS question
					// is the 141c regression: approving must refuse without
					// losing the foreign bytes.
					++backupQuestions;
					if (swapOnBackup && !swapTarget.isEmpty())
					{
						QSaveFile swap(swapTarget);
						if (swap.open(QIODevice::WriteOnly) && swap.write(swapBytes) == swapBytes.size() && swap.commit())
							++swaps;
					}
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && box->buttonRole(button) == QMessageBox::YesRole)
						{
							button->click();
							break;
						}
					continue;
				}
				else if (yes && no)
					++warnings;
				else
				{
					errors.append((box->text() + QLatin1Char(' ') + box->informativeText()).left(200));
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && box->buttonRole(button) == QMessageBox::AcceptRole)
						{
							button->click();
							break;
						}
					continue;
				}
				if (mode == Mode::SwapApprove && !swapTarget.isEmpty())
				{
					QSaveFile swap(swapTarget);
					if (swap.open(QIODevice::WriteOnly) && swap.write(swapBytes) == swapBytes.size() && swap.commit())
						++swaps;
				}
				const auto role = mode == Mode::Decline ? QMessageBox::RejectRole : QMessageBox::AcceptRole;
				for (auto *button : box->findChildren<QPushButton *>())
					if (button->isVisible() && (box->buttonRole(button) == role
						|| (mode != Mode::Decline && box->buttonRole(button) == QMessageBox::YesRole)))
					{
						button->click();
						break;
					}
			}
		});
		timer->start(40);
	}
};

void saveasSelf(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	SelfSaveDriver driver;
	driver.arm();
	const QString self = QStringLiteral("original.txt");
	const auto abs = [](const QString &n) { return QDir::current().absoluteFilePath(n); };
	const auto spin = [](int ms) {
		for (int t = 0; t < ms / 15; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	};
	// The fixture launches with original.txt as its argument, already seeded
	// by the profile — rewriting it here would BE an external modification.
	check(disk(self) == QByteArray("SELF-ORIG\n"), "the seeded file is on disk untouched");
	bool opened = false;
	for (int i = 0; i < main.count(); ++i)
		if (name(main, i) == self)
			opened = true;
	check(opened, "the seeded file is open");
	// The only tab is already current; native focus on bare Xvfb settles
	// through the same explicit activation the keyboard helper uses.
	xdo({"windowfocus", "--sync", QString::number(window.winId())});
	auto &page = pageAt(main, indexOf(main, self));
	append(page, " editA");
	check(page.send(SCI_GETMODIFY), "the source is dirty before Save As");
	const int tabs0 = main.count() + sub.count();

	// --- Phase A: confirm — exactly one plain question, bytes written, the
	// verbose backup of the overwritten bytes lands in nppBackup.
	driver.mode = SelfSaveDriver::Mode::Approve;
	chooseTarget(IDM_FILE_SAVEAS, window, self, false);
	for (int t = 0; t < 300 && page.send(SCI_GETMODIFY); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(!page.send(SCI_GETMODIFY), "confirmed same-path Save As writes and cleans the document");
	check(driver.errors.isEmpty(), "the clean same-path overwrite reports no errors");
	check(driver.confirms == 1 && driver.warnings == 0, "exactly one plain overwrite question for the same path");
	check(disk(self).endsWith(" editA"), "confirmed same-path Save As writes the edited bytes");
	{
		QDir backupDir(abs(QStringLiteral("nppBackup")));
		bool backupFound = false;
		if (backupDir.exists())
			for (const auto &entry : backupDir.entryList(QDir::Files))
			{
				QFile probe(backupDir.absoluteFilePath(entry));
				if (probe.open(QIODevice::ReadOnly) && probe.readAll() == QByteArray("SELF-ORIG\n"))
					backupFound = true;
			}
		check(backupFound, "the usual verbose backup keeps the overwritten bytes");
	}
	check(main.count() + sub.count() == tabs0, "the confirmed same-path Save As opens nothing");
	check(window.windowFilePath() == abs(self), "the document keeps its own path");

	// --- Phase B: decline — disk bytes, dirty flag and undo survive; the
	// repick picker is cancelled without writing anything.
	append(page, " editB");
	driver.mode = SelfSaveDriver::Mode::Decline;
	const QByteArray bytesA = disk(self);
	const int confirmsBeforeDecline = driver.confirms;
	bool cancelled = false;
	driveFileDialog({}, true, "self-decline repick", [&](QFileDialog &dialog, QLineEdit &) {
		if (driver.confirms == confirmsBeforeDecline)
			return false;
		QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
		cancelled = true;
		return true;
	});
	chooseTarget(IDM_FILE_SAVEAS, window, self, false);
	for (int t = 0; t < 300 && !cancelled; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(cancelled, "declining the same-path overwrite returns to the picker");
	spin(300);
	check(disk(self) == bytesA, "the declined same-path overwrite writes nothing");
	check(page.send(SCI_GETMODIFY), "the declined same-path overwrite keeps the document dirty");
	check(page.send(SCI_CANUNDO), "the declined same-path overwrite keeps the undo history");
	driver.mode = SelfSaveDriver::Mode::Approve;

	// --- Phase C: substitution during the question — approval refuses
	// without touching the foreign bytes, the document or the tabs.
	append(page, " editC");
	driver.mode = SelfSaveDriver::Mode::SwapApprove;
	driver.swapTarget = abs(self);
	const int errorsBefore = driver.errors.size();
	chooseTarget(IDM_FILE_SAVEAS, window, self, false);
	for (int t = 0; t < 300 && driver.errors.size() == errorsBefore; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(driver.errors.size() > errorsBefore, "the swapped same-path overwrite reports the changed target");
	check(driver.swaps >= 1, "the same-path target was swapped during the question");
	check(disk(self) == QByteArray("SELF-CHANGED\n"), "same-path race: foreign bytes survive untouched");
	check(page.send(SCI_GETMODIFY), "same-path race keeps the document dirty");
	check(window.windowFilePath() == abs(self), "same-path race never rebinds the document");
	check(main.count() + sub.count() == tabs0, "same-path race opens and closes no tab");
	driver.mode = SelfSaveDriver::Mode::Approve;
	driver.swapTarget.clear();

	// --- Phase D: the target already changed externally — the single
	// question is the changed-on-disk warning, never hidden and never
	// followed by a second question about the same overwrite.
	append(page, " editD");
	const int confirmsBeforeD = driver.confirms;
	const int warningsBeforeD = driver.warnings;
	chooseTarget(IDM_FILE_SAVEAS, window, self, false);
	for (int t = 0; t < 300 && page.send(SCI_GETMODIFY); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(!page.send(SCI_GETMODIFY), "the warning-confirmed same-path Save As writes");
	check(driver.warnings == warningsBeforeD + 1, "the externally changed target surfaces the warning");
	check(driver.confirms == confirmsBeforeD, "no second plain question about the same overwrite");
	check(disk(self).endsWith(" editD"), "the warning-confirmed write carries the edited bytes");

	// --- Phase E: backup impossible + substitution during FileBackupFailed
	// answered with Yes — upstream writes unconditionally there, the port
	// keeps the atomic revision check of commit_bytes instead: the write is
	// refused without losing the foreign bytes, no extra question or cycle.
	append(page, " editE");
	{
		// The phase-A backup evidence is moved aside, not destroyed: the
		// harness verifies the preserved bytes after the process exits.
		if (QFile::exists(abs(QStringLiteral("nppBackup"))))
			check(QFile::rename(abs(QStringLiteral("nppBackup")), abs(QStringLiteral("nppBackup-saved"))),
				"the existing backup directory is moved aside");
		QFile blocker(abs(QStringLiteral("nppBackup")));
		check(blocker.open(QIODevice::WriteOnly) && blocker.write("x") == 1, "the backup path is blocked by a plain file");
	}
	driver.swapOnBackup = true;
	driver.swapTarget = abs(self);
	driver.swapBytes = QByteArray("SELF-FOREIGN\n");
	const int errorsE = driver.errors.size();
	const int backupsE = driver.backupQuestions;
	const int swapsE = driver.swaps;
	const int confirmsE = driver.confirms;
	const int warningsE = driver.warnings;
	chooseTarget(IDM_FILE_SAVEAS, window, self, false);
	for (int t = 0; t < 300 && driver.errors.size() == errorsE; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(driver.backupQuestions == backupsE + 1, "the impossible backup asks FileBackupFailed exactly once");
	check(driver.swaps > swapsE, "the target was swapped during the backup question");
	check(driver.errors.size() > errorsE, "the write after the swapped backup question is refused");
	// The order of the port is the order of the original: the plain same-path
	// overwrite question is answered BEFORE the backup is even attempted —
	// exactly one confirm precedes the backup failure, and no changed-on-disk
	// warning belongs to this phase at all.
	check(driver.confirms == confirmsE + 1, "exactly one plain same-path question precedes the backup failure");
	check(driver.warnings == warningsE, "no changed-on-disk warning accompanies the backup failure");
	check(disk(self) == QByteArray("SELF-FOREIGN\n"), "backup race: the foreign bytes written during FileBackupFailed survive untouched");
	check(page.send(SCI_GETMODIFY), "backup race keeps the document dirty");
	check(window.windowFilePath() == abs(self), "backup race never rebinds the document");
	check(main.count() + sub.count() == tabs0, "backup race opens and closes no tab");
	driver.swapOnBackup = false;

	// Leave the document clean for the fixture close.
	for (int guard = 0; guard < 60 && page.send(SCI_GETMODIFY); ++guard)
		page.send(SCI_UNDO);
	check(!page.send(SCI_GETMODIFY), "the document is restored clean");

	std::puts("PASS saveas-self: same-path Save As asks exactly once, confirm writes with backup, decline keeps bytes/dirty/undo, race refused, external change surfaces the warning, backup-failure substitution refused atomically");
}

void overwriteRace(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	OverwriteDriver driver;
	driver.arm();
	const auto seed = [](const QString &name, const QByteArray &bytes) {
		QFile file(name);
		check(file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size(), "race target seeded");
	};
	const auto abs = [](const QString &name) { return QDir::current().absoluteFilePath(name); };
	const auto tabTotal = [&] { return main.count() + sub.count(); };
	const auto errorsAfter = [&driver](int before, const char *what) {
		for (int spin = 0; spin < 300 && driver.errors.size() == before; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(driver.errors.size() > before, what);
	};

	// --- Phase A: copy race — substitution during the overwrite question.
	seed(QStringLiteral("copyrace.txt"), "KEEP\n");
	select(main, shared);
	auto &origin = pageAt(main, indexOf(main, shared));
	append(origin, " raceA");
	const int tabsA = tabTotal();
	const int errorsA = driver.errors.size();
	driver.mode = OverwriteDriver::Mode::SwapApprove;
	driver.swapTarget = abs(QStringLiteral("copyrace.txt"));
	chooseTarget(IDM_FILE_SAVECOPYAS, window, QStringLiteral("copyrace.txt"), false);
	errorsAfter(errorsA, "copy race reports the changed target");
	check(driver.swaps == 1, "the target was swapped during the question");
	check(disk(QStringLiteral("copyrace.txt")) == QByteArray("CHANGED-RACE\n"),
		"copy race: foreign bytes written during the question survive untouched");
	check(tabTotal() == tabsA, "copy race opens no tab");
	check(window.windowFilePath() == abs(shared), "copy race never rebinds the source");
	check(origin.send(SCI_GETMODIFY), "copy race leaves the source dirty");

	// --- Phase B: shift latch — confirmed after releasing Shift still opens.
	seed(QStringLiteral("copylatch.txt"), "LATCH\n");
	driver.mode = OverwriteDriver::Mode::Approve;
	driver.swapTarget.clear();
	const int tabsB = tabTotal();
	chooseTarget(IDM_FILE_SAVECOPYAS, window, QStringLiteral("copylatch.txt"), true);
	for (int spin = 0; spin < 300 && tabTotal() == tabsB; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(disk(QStringLiteral("copylatch.txt")) != QByteArray("LATCH\n"), "shift latch writes the copy bytes");
	check(tabTotal() == tabsB + 1, "shift latched at the Save action opens the copy even though the overwrite click carried no Shift");
	bool latchActive = false;
	for (int i = 0; i < main.count(); ++i)
		if (name(main, i) == QStringLiteral("copylatch.txt") && main.currentIndex() == i)
			latchActive = true;
	check(latchActive, "the latch-opened copy is activated");

	// --- Phase C: declined overwrite reopens the picker; the final cancel
	// writes nothing and opens nothing even though Shift was held at Save.
	seed(QStringLiteral("copydecl.txt"), "DECL\n");
	driver.mode = OverwriteDriver::Mode::Decline;
	const int tabsC = tabTotal();
	// The decline returns to the picker exactly like the Windows common
	// dialog — cancel that final appearance. The watcher MUST be armed
	// before the first picker even opens: the overwrite question, its
	// decline and the re-exec of the picker all nest synchronously inside
	// the very click that accepted the first picker, so a watcher armed
	// after chooseTarget returns would come far too late — the reopened
	// picker would wait forever with nobody left to dismiss it. The gate
	// on the confirm count keeps the first picker for chooseTarget itself.
	const int confirmsBeforeDecline = driver.confirms;
	bool cancelled = false;
	driveFileDialog({}, true, "copy-decline repick", [&](QFileDialog &dialog, QLineEdit &) {
		if (driver.confirms == confirmsBeforeDecline)
			return false;
		QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
		cancelled = true;
		return true;
	});
	chooseTarget(IDM_FILE_SAVECOPYAS, window, QStringLiteral("copydecl.txt"), true);
	for (int spin = 0; spin < 300 && !cancelled; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(cancelled, "declining the overwrite returns to the picker");
	for (int spin = 0; spin < 100; ++spin) { QCoreApplication::processEvents(); QTest::qWait(10); }
	check(disk(QStringLiteral("copydecl.txt")) == QByteArray("DECL\n"), "final cancel writes nothing");
	check(tabTotal() == tabsC, "final cancel opens nothing even with Shift held at Save");
	driver.mode = OverwriteDriver::Mode::Approve;

	// --- Phase D: Save As race — same protection, document never rebinds.
	seed(QStringLiteral("sarace.txt"), "KEEP\n");
	select(main, keeper);
	auto &keeperPage = pageAt(main, indexOf(main, keeper));
	append(keeperPage, " sark");
	const QByteArray keeperBefore = contents(keeperPage);
	const int errorsD = driver.errors.size();
	driver.mode = OverwriteDriver::Mode::SwapApprove;
	driver.swapTarget = abs(QStringLiteral("sarace.txt"));
	chooseTarget(IDM_FILE_SAVEAS, window, QStringLiteral("sarace.txt"), false);
	errorsAfter(errorsD, "save-as race reports the changed target");
	check(disk(QStringLiteral("sarace.txt")) == QByteArray("CHANGED-RACE\n"),
		"save-as race: foreign bytes survive untouched");
	check(window.windowFilePath() == abs(keeper), "save-as race never rebinds the document");
	check(contents(keeperPage) == keeperBefore, "save-as race keeps the document bytes");
	driver.mode = OverwriteDriver::Mode::Approve;
	driver.swapTarget.clear();
	for (int guard = 0; guard < 20 && keeperPage.send(SCI_GETMODIFY); ++guard)
		keeperPage.send(SCI_UNDO);
	check(!keeperPage.send(SCI_GETMODIFY), "keeper restored clean");

	// --- Phase E: saving a NEW document over a swapped target — refusal.
	key(window, "ctrl+n");
	QCoreApplication::processEvents();
	auto &untitled = pageAt(main, main.currentIndex());
	append(untitled, "fresh bytes");
	seed(QStringLiteral("newrace.txt"), "KEEP\n");
	const int errorsE = driver.errors.size();
	driver.mode = OverwriteDriver::Mode::SwapApprove;
	driver.swapTarget = abs(QStringLiteral("newrace.txt"));
	chooseTarget(IDM_FILE_SAVE, window, QStringLiteral("newrace.txt"), false);
	errorsAfter(errorsE, "new-document save race reports the changed target");
	check(disk(QStringLiteral("newrace.txt")) == QByteArray("CHANGED-RACE\n"),
		"new-document race: foreign bytes survive untouched");
	check(window.windowFilePath().isEmpty() || !window.windowFilePath().endsWith("/newrace.txt"),
		"new-document race never rebinds the untitled document");
	for (int guard = 0; guard < 20 && untitled.send(SCI_GETMODIFY); ++guard)
		untitled.send(SCI_UNDO);
	driver.mode = OverwriteDriver::Mode::Approve;
	driver.swapTarget.clear();

	// --- Phase F: exactly one overwrite question for a normal confirmed copy.
	seed(QStringLiteral("copyonce.txt"), "ONCE\n");
	select(main, shared);
	const int confirmsBefore = driver.confirms;
	chooseTarget(IDM_FILE_SAVECOPYAS, window, QStringLiteral("copyonce.txt"), false);
	for (int spin = 0; spin < 300 && disk(QStringLiteral("copyonce.txt")) == QByteArray("ONCE\n"); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(driver.confirms - confirmsBefore == 1, "exactly one overwrite question for the final path");
	check(disk(QStringLiteral("copyonce.txt")) != QByteArray("ONCE\n"), "the confirmed copy is written");

	// --- Phase G: the repick recreation carries the user's filter pick —
	// the wildcard included — instead of resetting to the language
	// preselection of the document.
	seed(QStringLiteral("carryfilt.txt"), "CARRYKEEP\n");
	driver.mode = OverwriteDriver::Mode::Decline;
	const int confirmsBeforeCarry = driver.confirms;
	int carryPhase = 0;
	int carryPolls = 0;
	bool carryFilterHeld = false;
	bool carryDone = false;
	QString carryPicked;
	driveFileDialog({}, true, "carry-filter repick", [&](QFileDialog &dialog, QLineEdit &) {
		auto *field = dialog.findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!field)
			return false;
		if (carryPhase == 0)
		{
			if (driver.confirms != confirmsBeforeCarry)
				return false;   // the question is already up — the first dialog is gone
			if (dialog.nameFilters().isEmpty())
				return false;
			const QString wildcard = dialog.nameFilters().constFirst();
			// The deferred language preselection must have landed before the
			// switch, exactly like a user picking the filter after the dialog
			// has formed.
			if (dialog.selectedNameFilter() == wildcard)
				return false;
			dialog.selectNameFilter(wildcard);
			typeFileNameKeys(field, QStringLiteral("carryfilt.txt"));
			if (field->text() != QStringLiteral("carryfilt.txt"))
				return false;
			carryPicked = wildcard;
			carryPhase = 1;
			QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
			return false;   // the driver must stay armed for the repick dialog
		}
		if (driver.confirms == confirmsBeforeCarry)
			return false;   // the overwrite question is not through yet
		// The repick dialog: judge only after the deferred filter application
		// of the fresh dialog had its ticks — exactly the moment a user would
		// read the combo.
		if (++carryPolls < 8)
			return false;
		carryFilterHeld = dialog.selectedNameFilter() == carryPicked;
		QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
		carryDone = true;
		return true;
	});
	command(window, IDM_FILE_SAVECOPYAS);
	for (int spin = 0; spin < 300 && !carryDone; ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(carryDone, "the filter-carry repick dialog was driven");
	check(carryFilterHeld, "the repick recreation keeps the user-picked wildcard filter");
	check(disk(QStringLiteral("carryfilt.txt")) == QByteArray("CARRYKEEP\n"), "the declined carry-filter overwrite writes nothing");
	driver.mode = OverwriteDriver::Mode::Approve;

	// Leave every document clean for the fixture close.
	for (int guard = 0; guard < 40 && origin.send(SCI_GETMODIFY); ++guard)
		origin.send(SCI_UNDO);
	check(!origin.send(SCI_GETMODIFY), "origin restored clean");

	std::puts("PASS overwrite-race: copy/save-as/new-document substitution refused without data loss, shift latch, decline+final cancel, exactly one question");
	std::fflush(stdout);
}

void copyDraft(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	OverwriteDriver driver;
	driver.arm();
	check(main.count() == 1, "the draft fixture starts with exactly one untitled tab");
	auto &draft = pageAt(main, 0);
	// Build an empty draft WITH redo history: type, then undo everything.
	append(draft, "recoverable draft bytes");
	for (int guard = 0; guard < 20 && draft.send(SCI_GETMODIFY); ++guard)
		draft.send(SCI_UNDO);
	check(draft.send(SCI_GETLENGTH) == 0, "the draft is empty again");
	check(draft.send(SCI_CANREDO), "the draft carries redo history");
	// Copy-save the empty draft with Shift: the written empty copy opens, but
	// the invoking draft is never consumed as the replaceable single empty
	// draft — its tab and its redo history survive.
	const int tabsBefore = main.count() + sub.count();
	chooseTarget(IDM_FILE_SAVECOPYAS, window, QStringLiteral("draftcopy.txt"), true);
	for (int spin = 0; spin < 300 && !QFile::exists(QStringLiteral("draftcopy.txt")); ++spin) { QCoreApplication::processEvents(); QTest::qWait(15); }
	check(QFile::exists(QStringLiteral("draftcopy.txt")), "the empty copy is written");
	check(main.count() + sub.count() == tabsBefore + 1, "the shift-confirmed copy opens beside the surviving draft");
	bool draftAlive = false;
	for (int i = 0; i < main.count(); ++i)
		if (&pageAt(main, i) == &draft)
			draftAlive = true;
	for (int i = 0; i < sub.count(); ++i)
		if (&pageAt(sub, i) == &draft)
			draftAlive = true;
	check(draftAlive, "the empty source draft survives the opening of its copy");
	check(draft.send(SCI_CANREDO), "the surviving draft keeps its redo history");
	draft.send(SCI_REDO);
	check(contents(draft) == QByteArray("recoverable draft bytes"), "redo in the surviving draft restores the bytes");
	for (int guard = 0; guard < 20 && draft.send(SCI_GETMODIFY); ++guard)
		draft.send(SCI_UNDO);

	std::puts("PASS copy-draft: shift-opened copy never consumes the empty source draft, redo history survives");
	std::fflush(stdout);
}

void fileOperations(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	const auto original = disk(shared);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &a = pageAt(main, indexOf(main, shared));
	auto &b = pageAt(sub, indexOf(sub, shared));
	pinSelectedClone(window, main, sub);
	command(window, IDM_EDIT_TOGGLEREADONLY);
	check(a.send(SCI_GETREADONLY) && b.send(SCI_GETREADONLY), "read-only in either pane protects the shared document");
	key(window, "F8");
	check(focused(a) && action(window, IDM_EDIT_TOGGLEREADONLY).isChecked(), "read-only state in the other pane menu");
	key(window, "x");
	check(contents(a) == original && contents(b) == original, "typing in a read-only clone leaves both copies unchanged");
	command(window, IDM_EDIT_TOGGLEREADONLY);
	check(!a.send(SCI_GETREADONLY) && !b.send(SCI_GETREADONLY), "clearing read-only from the other pane");
	key(window, "F8");
	const auto initialZoom = a.send(SCI_GETZOOM);
	command(window, IDM_VIEW_ZOOMIN);
	check(b.send(SCI_GETZOOM) == initialZoom + 1 && a.send(SCI_GETZOOM) == initialZoom,
		"zoom is independent between panes by default");
	command(window, IDM_VIEW_ZOOM_SYNC);
	check(a.send(SCI_GETZOOM) == b.send(SCI_GETZOOM), "enabling zoom synchronization copies the active zoom");
	command(window, IDM_VIEW_ZOOMIN);
	check(a.send(SCI_GETZOOM) == initialZoom + 2 && b.send(SCI_GETZOOM) == initialZoom + 2,
		"changing zoom in one pane updates both while synchronized");
	command(window, IDM_VIEW_ZOOM_SYNC);
	command(window, IDM_VIEW_ZOOMRESTORE);
	check(a.send(SCI_GETZOOM) == initialZoom + 2 && b.send(SCI_GETZOOM) == 0, "disabling sync restores independent zoom");
	command(window, IDM_LANG_PYTHON);
	check(action(window, IDM_LANG_PYTHON).isChecked(), "selected a manual lexer");
	append(b, " edit");
	choose(window, IDM_FILE_SAVEAS, renamed);
	check(main.tabToolTip(main.indexOf(&a)) == QDir::current().absoluteFilePath(renamed)
		&& sub.tabToolTip(sub.indexOf(&b)) == main.tabToolTip(main.indexOf(&a))
		&& main.tabText(main.indexOf(&a)) == renamed && sub.tabText(sub.indexOf(&b)) == renamed,
		"Save As updates the physical path and caption on both tabs");
	activeCopies(main, sub, false);
	check(disk(shared) == original && disk(renamed) == original + " edit", "Save As keeps the initial file");
	key(window, "F8");
	check(focused(a) && action(window, IDM_LANG_PYTHON).isChecked() && a.send(SCI_GETLEXER) == b.send(SCI_GETLEXER)
		&& window.windowFilePath() == QDir::current().absoluteFilePath(renamed),
		"the other pane has the same lexer and the new window path");
	append(a, " saved");
	key(window, "ctrl+s");
	check(disk(renamed) == original + " edit saved", "Ctrl+S from the other pane writes the renamed path");
	activeCopies(main, sub, false);
	QFile external(renamed);
	const QByteArray changed("externally replaced text\n");
	check(external.open(QIODevice::Truncate | QIODevice::WriteOnly) && external.write(changed) == changed.size(),
		"independent disk writer changes the named file");
	external.close();
	append(a, " discard on reload");
	answer(QMessageBox::NoRole, [&] { command(window, IDM_FILE_RELOAD); });
	check(contents(a).endsWith(" discard on reload") && contents(a) == contents(b), "declining reload keeps both views");
	answer(QMessageBox::YesRole, [&] { command(window, IDM_FILE_RELOAD); });
	check(contents(a) == changed && contents(b) == changed && disk(shared) == original, "reload updates both panels");
	activeCopies(main, sub, false);
}

QDialog &findDialog(QMainWindow &window, int id)
{
	command(window, id);
	const auto title = id == IDM_SEARCH_FIND ? QStringLiteral("Найти") : QStringLiteral("Замена");
	for (auto *widget : QApplication::topLevelWidgets())
		if (widget->isVisible() && widget->windowTitle() == title)
			if (auto *dialog = qobject_cast<QDialog *>(widget))
				return *dialog;
	qFatal("Missing search dialog %s", qPrintable(title));
}

void field(QDialog &dialog, const QString &name, const QString &value)
{
	for (auto *field : dialog.findChildren<QComboBox *>())
		if (field->accessibleName() == name)
		{
			field->setEditText(value);
			return;
		}
	qFatal("Missing search field %s", qPrintable(name));
}

QPushButton &button(QDialog &dialog, const QString &label)
{
	for (auto *button : dialog.findChildren<QPushButton *>())
		if (button->isVisible() && button->isEnabled() && button->text().remove('&').replace('\n', ' ') == label)
			return *button;
	qFatal("Missing search button %s", qPrintable(label));
}

QTreeView &findAll(QMainWindow &window, const QString &term, int fileCount)
{
	auto &dialog = findDialog(window, IDM_SEARCH_FIND);
	field(dialog, QStringLiteral("Найти"), term);
	button(dialog, QStringLiteral("Найти все во Всех Открытых Документах")).click();
	dialog.close();
	auto *dock = window.findChild<QDockWidget *>("searchResults");
	check(dock && dock->isVisible(), "Find All results are visible");
	auto *tree = dock->findChild<QTreeView *>();
	check(tree && tree->model(), "results have a navigable tree");
	const auto *model = tree->model();
	const auto group = model->index(0, 0);
	check(group.isValid() && model->rowCount(group) == fileCount, "one result group per matching document");
	for (int i = 0; i < fileCount; ++i)
		check(model->rowCount(model->index(i, 0, group)) == 1, "one hit per matching document across cloned tabs");
	return *tree;
}

void draftResult(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	select(main, keeper);
	command(window, IDM_FILE_NEW);
	auto &draft = pageAt(main, main.currentIndex());
	const auto title = name(main, main.currentIndex());
	const QByteArray term("jump-to-draft");
	append(draft, "prefix " + term + " suffix");
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &clone = pageAt(sub, indexOf(sub, title));
	auto &tree = findAll(window, QString::fromLatin1(term), 1);
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	check(focused(draft) || focused(clone), "result opens the matching untitled document");
	QPointer<ScintillaEditBase> first = focused(draft) ? &draft : &clone;
	auto &survivor = first == &draft ? clone : draft;
	key(window, "ctrl+w");
	QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
	check(first.isNull(), "the original result editor has been closed");
	select(main, keeper);
	tree.setCurrentIndex(tree.model()->index(0, 0));
	command(window, IDM_SEARCH_GOTONEXTFOUND);
	const auto start = survivor.send(SCI_GETSELECTIONSTART);
	const auto length = survivor.send(SCI_GETSELECTIONEND) - start;
	check(focused(survivor) && contents(survivor).mid(start, length) == term,
		"the result jumps to the surviving untitled clone and selects the matched text");
	answer(QMessageBox::DestructiveRole, [&] { command(window, IDM_FILE_CLOSE); });
}

void saveSingleClone(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	const auto filename = QStringLiteral("одна запись.txt");
	const QByteArray data("one save for both views");
	select(main, keeper);
	command(window, IDM_FILE_NEW);
	const auto draft = name(main, main.currentIndex());
	append(pageAt(main, main.currentIndex()), data);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	for (auto *tabs : {&main, &sub})
	{
		select(*tabs, draft);
		answer(QMessageBox::NoRole, [&] { command(window, IDM_FILE_SAVEALL); });
		activeCopies(main, sub, true);
		check(!QFile::exists(filename), "declining Save All from either clone leaves the unnamed file untouched");
	}

	// One shared dirty buffer displayed twice prompts for confirmation, then asks for its filename once.
	int confirmations = 0, choices = 0;
	QTimer responder;
	QObject::connect(&responder, &QTimer::timeout, [&] {
		auto *modal = QApplication::activeModalWidget();
		if (auto *confirm = qobject_cast<QMessageBox *>(modal))
		{
			check(++confirmations == 1 && choices == 0, "one confirmation before saving the shared buffer");
			for (auto *button : confirm->buttons())
				if (confirm->buttonRole(button) == QMessageBox::YesRole)
				{
					button->click();
					return;
				}
			qFatal("Save All confirmation has no affirmative answer");
		}
		if (auto *dialog = qobject_cast<QFileDialog *>(modal))
		{
			if (enterFilename(*dialog, filename, true))
			{
				++choices;
				check(confirmations == 1 && choices == 1, "exactly one filename prompt for the untitled clone");
			}
		}
	});
	responder.start(10);
	command(window, IDM_FILE_SAVEALL);
	responder.stop();
	check(confirmations == 1 && choices == 1 && disk(filename) == data
		&& name(main, main.currentIndex()) == filename && name(sub, sub.currentIndex()) == filename,
		"Saving both representations produces one file and gives its path to both tabs");
	activeCopies(main, sub, false);
}

void batch(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &a = pageAt(main, indexOf(main, shared));
	auto &b = pageAt(sub, indexOf(sub, shared));
	auto &other = pageAt(main, indexOf(main, keeper));
	findAll(window, QStringLiteral("needle"), 2);
	auto &find = findDialog(window, IDM_SEARCH_REPLACE);
	field(find, QStringLiteral("Найти"), QStringLiteral("needle"));
	field(find, QStringLiteral("Заменить на"), QStringLiteral("needle!"));
	answer(QMessageBox::AcceptRole, [&] { button(find, QStringLiteral("Заменить все во Всех Открытых Документах")).click(); });
	find.close();
	QCoreApplication::processEvents();
	// The replacement contains the search term: a second pass over a clone would leave two exclamation marks.
	check(contents(a) == "needle! shared\n" && contents(b) == contents(a) && contents(other) == "needle! left\n",
		"Replace All visits each distinct buffer exactly once");
	select(sub, shared);
	key(window, "ctrl+z");
	check(contents(a) == disk(shared) && contents(b) == disk(shared) && contents(other) == "needle! left\n",
		"one Undo reverses a shared replacement and leaves the other file modified");
	key(window, "ctrl+y");
	answer(QMessageBox::YesRole, [&] { command(window, IDM_FILE_SAVEALL); });
	check(disk(keeper) == contents(other) && disk(shared) == contents(a) && !other.send(SCI_GETMODIFY),
		"Save All writes the independent file and the shared file");
	check(window.statusBar()->currentMessage() == QStringLiteral("Сохранено 2 из 2"),
		"Save All reports two distinct files for three open tabs");
	activeCopies(main, sub, false);
	draftResult(window, main, sub);
	saveSingleClone(window, main, sub);
}

void prepareSession(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &b = select(sub, shared);
	append(b, namedEdit);
	b.send(SCI_SETSEL, 7, 24);
	b.send(SCI_SETFIRSTVISIBLELINE, 96);
	auto &a = select(main, shared);
	a.send(SCI_SETSEL, 26, 4);
	a.send(SCI_SETFIRSTVISIBLELINE, 43);
	select(sub, shared);
	command(window, IDM_FILE_NEW);
	auto &draftRight = pageAt(sub, sub.currentIndex());
	const auto draftName = name(sub, sub.currentIndex());
	append(draftRight, draftBytes);
	command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	auto &draftLeft = select(main, draftName);
	draftLeft.send(SCI_SETSEL, 3, 9);
	draftRight.send(SCI_SETSEL, 11, 2);
	check(contents(draftLeft) == draftBytes && contents(draftRight) == draftBytes, "a new document can be cloned");
	select(main, shared);
	select(sub, draftName);
	choose(window, IDM_FILE_SAVESESSION, manual);
}

// An exported XML contains existing paths. On import, the same physical path must resolve to
// the already-edited document if present or to a single freshly loaded document otherwise.
void manualSession(QMainWindow &window, QTabWidget &main, QTabWidget &sub, bool restored)
{
	QByteArray expected;
	if (restored)
	{
		check(main.count() == 3 && sub.count() == 2
			&& name(main, main.currentIndex()) == shared && focused(pageAt(sub, sub.currentIndex())),
			"restored the active tab in each pane and focus in the secondary pane");
		const auto draftName = name(sub, sub.currentIndex());
		auto &draftLeft = pageAt(main, indexOf(main, draftName));
		auto &draftRight = pageAt(sub, sub.currentIndex());
		selection(draftLeft, 3, 9);
		selection(draftRight, 11, 2);
		check(contents(draftLeft) == draftBytes && contents(draftRight) == draftBytes
			&& draftLeft.send(SCI_GETDOCPOINTER) == draftRight.send(SCI_GETDOCPOINTER),
			"both untitled copies restored the one dirty backup");
		auto &namedLeft = pageAt(main, indexOf(main, shared));
		auto &namedRight = pageAt(sub, indexOf(sub, shared));
		expected = disk(shared) + namedEdit;
		check(contents(namedLeft) == expected && contents(namedRight) == expected && namedLeft.send(SCI_GETMODIFY)
			&& namedLeft.send(SCI_GETDOCPOINTER) == namedRight.send(SCI_GETDOCPOINTER),
			"restored both named views from one unsaved buffer");
		selection(namedLeft, 26, 4);
		selection(namedRight, 7, 24);
		check(namedLeft.send(SCI_GETFIRSTVISIBLELINE) == 43 && namedRight.send(SCI_GETFIRSTVISIBLELINE) == 96,
			"automatic recovery retains both independent views of the named file");
		append(namedLeft, " merged");
		expected += " merged";
		choose(window, IDM_FILE_LOADSESSION, manual);
		check(main.count() == 3 && sub.count() == 2, "manual import preserves existing drafts and reuses each named tab");
	}
	else
	{
		choose(window, IDM_FILE_LOADSESSION, qEnvironmentVariable("NPP_MANUAL_SESSION"));
		check(main.count() == 2 && sub.count() == 1, "a fresh manual import restores only existing files in two panes");
		expected = disk(main.tabToolTip(indexOf(main, shared)));
	}
	auto &a = pageAt(main, indexOf(main, shared));
	auto &b = pageAt(sub, indexOf(sub, shared));
	check(contents(a) == expected && contents(b) == expected && a.send(SCI_GETDOCPOINTER) == b.send(SCI_GETDOCPOINTER),
		"manual import opens each view onto the same document");
	selection(a, 26, 4);
	selection(b, 7, 24);
	check(a.send(SCI_GETFIRSTVISIBLELINE) == 43 && b.send(SCI_GETFIRSTVISIBLELINE) == 96,
		"manual import positions both viewports independently");
	check(name(main, main.currentIndex()) == shared && name(sub, sub.currentIndex()) == shared && focused(b),
		"manual session restores both active named tabs and focuses the secondary pane");
	if (!restored)
	{
		append(b, "+");
		activeCopies(main, sub, true);
		select(main, shared);
		key(window, "ctrl+z");
		activeCopies(main, sub, false);
	}
}


namespace {

// findChild helper for the type combo of the widget save dialog: the one
// listing the All types entry of the model.
QComboBox *typeCombo(QFileDialog &dialog)
{
	for (auto *combo : dialog.findChildren<QComboBox *>())
		for (int i = 0; i < combo->count(); ++i)
			if (combo->itemText(i).startsWith(QStringLiteral("All types")))
				return combo;
	return nullptr;
}

// user-like activation of a filter row: the combo activated signal is what
// the dialog machinery listens to, and programmatic setCurrentIndex does not
// emit it.
bool activateFilter(QFileDialog &dialog, const QString &needle)
{
	auto *combo = typeCombo(dialog);
	if (!combo)
		return false;
	for (int i = 0; i < combo->count(); ++i)
		if (combo->itemText(i).contains(needle))
		{
			combo->setCurrentIndex(i);
			int index = i;
			QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, index));
			QApplication::processEvents();
			return true;
		}
	return false;
}

void typeKeys(QLineEdit *field, const QString &name)
{
	field->selectAll();
	QTest::keyClick(field, Qt::Key_Backspace);
	for (const QChar ch : name)
	{
		QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, QString(ch));
		QApplication::sendEvent(field, &press);
		QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, QString(ch));
		QApplication::sendEvent(field, &release);
	}
	QApplication::processEvents();
}

// Drives one save dialog of the save-filters stage through a step list: each
// step runs once per timer tick until it reports completion. totalSteps is
// the number of steps after which the driver disarms itself — vital because
// the phases chain dialogs and a stale driver would grab the next one. The
// steps after a repick simply never fire when the flow ends terminally, so
// the driver must ALSO disarm once the dialog is gone for good: repick-less
// endings count steps completed before the close only.
void driveSaveDialog(const char *what, int totalSteps, const std::function<bool(QFileDialog &, QLineEdit &, int)> &stepper)
{
	auto *state = new int(0);
	auto *steps = new int(0);
	auto *timer = new QTimer(qApp);
	auto *done = new bool(false);
	QObject::connect(timer, &QTimer::timeout, qApp, [timer, state, steps, done, what, totalSteps, stepper] {
		if (*done)
			return;
		const int ticks = ++(*state);
		if (ticks >= 400)
			qFatal("save-filters driver: %s", what);
		if (*steps >= totalSteps)
		{
			*done = true;
			timer->stop();
			timer->deleteLater();
			delete state;
			delete steps;
			delete done;
			return;
		}
		auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		if (!dialog || !dialog->isVisible())
			return;
		auto *edit = dialog->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		if (!edit || edit->text().isEmpty())
			return;
		if (ticks < 8)
			return;
		if (stepper(*dialog, *edit, *steps))
			++(*steps);
		QApplication::processEvents();
	});
	timer->start(30);
}

} // namespace

void saveFilters(QMainWindow &window, QTabWidget &main, QTabWidget &sub)
{
	SelfSaveDriver driver;
	driver.arm();
	driver.mode = SelfSaveDriver::Mode::Approve;
	const auto abs = [](const QString &n) { return QDir::current().absoluteFilePath(n); };
	const auto spin = [](int ms) {
		for (int t = 0; t < ms / 15; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
	};
	const auto written = [](const QString &name) {
		for (int t = 0; t < 200 && !QFile::exists(name); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		return QFile::exists(name);
	};

	// The fixture starts on one empty untitled draft with the Normal text
	// language.
	check(main.count() == 1 && sub.count() == 0, "save-filters fixture starts on a single draft");

	// --- Phase A: bare typed name, append on — the first extension of the
	// preselected language filter completes the final path. The widget dialog
	// exposes the localized append checkbox (checked), the All types entry
	// first and the document language preselected.
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			check(box, "the append checkbox rides the widget save dialog");
			if (step == 0)
			{
				check(box->isChecked(), "the append checkbox starts checked on the stock preference");
				auto *combo = typeCombo(dialog);
				check(combo, "the type combo lists the model filters");
				check(combo->itemText(0).startsWith(QStringLiteral("All types")), "All types is the first filter");
				bool cpp = false;
				for (int i = 0; i < combo->count(); ++i)
					if (combo->itemText(i).contains(QStringLiteral("C++ source file")) && combo->itemText(i).contains(QStringLiteral("*.cpp")))
						cpp = true;
				check(cpp, "the real language types of the original fill the combo");
				check(dialog.selectedNameFilter().contains(QStringLiteral("Normal text file")), "the document language filter is preselected");
				check(edit.text().endsWith(QStringLiteral(".txt")), "the untitled suggestion carries the language extension");
				typeKeys(&edit, QStringLiteral("barename"));
				return true;
			}
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("barename"))
					return false;
				check(dialog.selectedNameFilter().contains(QStringLiteral("Normal text file")), "the filter survives typing");
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase A", 2, probe);
		auto &draft = pageAt(main, 0);
		append(draft, " bodyA");
		xdo({"windowfocus", "--sync", QString::number(window.winId())});
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QStringLiteral("barename.txt"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QStringLiteral("barename.txt"))), "append on: the bare typed name gains the language extension");
		check(!QFile::exists(abs(QStringLiteral("barename"))), "no extension-less duplicate is written");
		check(disk(abs(QStringLiteral("barename.txt"))).endsWith(" bodyA"), "the appended save carries the document bytes");
		check(driver.confirms == 0 && driver.errors.isEmpty(), "a fresh target asks no overwrite question");
	}

	// --- Phase B: a manual extension is never duplicated or replaced.
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QStringLiteral("manual.xyz")); return true; }
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("manual.xyz"))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase B", 2, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QStringLiteral("manual.xyz"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QStringLiteral("manual.xyz"))), "a manual extension survives verbatim");
		check(!QFile::exists(abs(QStringLiteral("manual.xyz.txt"))), "no second extension is appended to a manual one");
	}

	// --- Phase C: append unchecked — the bare name stays extension-less.
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			if (step == 0)
			{
				box->setChecked(false);
				typeKeys(&edit, QStringLiteral("noext"));
				return true;
			}
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("noext") || box->isChecked())
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase C", 2, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QStringLiteral("noext"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QStringLiteral("noext"))), "append off: the bare name is written verbatim");
		check(!QFile::exists(abs(QStringLiteral("noext.txt"))), "append off writes no extension");
	}

	// --- Phase D: the unchecked state persists into the next dialog with the
	// All types filter forced — and switching back to the language filter
	// re-checks the box like OnTypeChange of the original.
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			if (step == 0)
			{
				check(!box->isChecked(), "the append checkbox remembers the unchecked state");
				check(dialog.selectedNameFilter().startsWith(QStringLiteral("All types")), "the unchecked preference forces the All types filter");
				if (!activateFilter(dialog, QStringLiteral("Normal text file")))
					return false;
				return true;
			}
			if (step == 1)
			{
				check(box->isChecked(), "switching to a concrete filter re-checks the append box like the original");
				typeKeys(&edit, QStringLiteral("reext"));
				return true;
			}
			if (step == 2)
			{
				if (edit.text() != QStringLiteral("reext"))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase D", 3, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QStringLiteral("reext.txt"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QStringLiteral("reext.txt"))), "the re-checked state appends again");
	}

	// --- Phase E: switching the filter replaces the typed extension in the
	// name exactly like OnTypeChange of the original.
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QStringLiteral("prog.txt")); return true; }
			if (step == 1)
			{
				if (!activateFilter(dialog, QStringLiteral("C++ source file")))
					return false;
				return true;
			}
			if (step == 2)
			{
				if (edit.text() != QStringLiteral("prog.cpp"))
					return false;
				check(edit.text() == QStringLiteral("prog.cpp"), "the filter switch replaces the extension of the typed name");
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase E", 3, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QStringLiteral("prog.cpp"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QStringLiteral("prog.cpp"))), "the replaced extension is the written path");
		check(!QFile::exists(abs(QStringLiteral("prog.txt"))), "the replaced-away extension is never written");
	}

	// --- Phase F: unicode names and dotted names — a dot after the last
	// separator is a real extension, unicode appends cleanly.
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QString::fromUtf8("файл.tar.gz")); return true; }
			if (step == 1)
			{
				if (!edit.text().contains(QStringLiteral("tar.gz")))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase F1", 2, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QString::fromUtf8("файл.tar.gz"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QString::fromUtf8("файл.tar.gz"))), "a dotted unicode name is never extended");
	}
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QString::fromUtf8("файлбез")); return true; }
			if (step == 1)
			{
				if (edit.text() != QString::fromUtf8("файлбез"))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase F2", 2, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 300 && !QFile::exists(abs(QString::fromUtf8("файлбез.txt"))); ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(written(abs(QString::fromUtf8("файлбез.txt"))), "a bare unicode name gains the extension");
	}

	// --- Phase F3 (этап 142a): the initial filter preselection never touches
	// the seeded extension — a manual one (.md has no language here at all)
	// and secondary language extensions (.htm of html, .hh of C++) all reach
	// the dialog verbatim; and the append checkbox toggle forces the wildcard
	// filter off / restores the concrete language filter back like
	// OnCheckButtonToggled of the original CustomFileDialog.cpp:341-363.
	for (const auto &seeding : {QStringLiteral("prefill.md"), QStringLiteral("prefill.htm"), QStringLiteral("prefill.hh")})
	{
		QFile seed(abs(seeding));
		check(seed.open(QIODevice::WriteOnly) && seed.write("x\n") == 2, "prefill seeds");
	}
	for (const auto &name : {QStringLiteral("prefill.md"), QStringLiteral("prefill.htm"), QStringLiteral("prefill.hh")})
	{
		choose(window, IDM_FILE_OPEN, name);
		spin(300);
		auto probe = [name](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0)
			{
				if (edit.text() != name)
					std::fprintf(stderr, "FACT prefill edit='%s' want='%s'\n", qPrintable(edit.text()), qPrintable(name));
				check(edit.text() == name, "the initial preselection rewrites the seeded extension");
				QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase F3 prefill", 1, probe);
		command(window, IDM_FILE_SAVEAS);
		spin(600);
		command(window, IDM_FILE_CLOSE);
		spin(300);
	}
	// The checkbox toggle forces All types when cleared and restores the
	// concrete language filter when set again — upstream OnCheckButtonToggled.
	{
		// Re-checking must persist first: the earlier phases left the
		// preference checked, so this dialog starts checked on the language.
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			if (step == 0)
			{
				check(box->isChecked(), "the toggle phase starts checked");
				check(dialog.selectedNameFilter().contains(QStringLiteral("Normal text file")), "the toggle phase starts on the language filter");
				box->setChecked(false);
				return true;
			}
			if (step == 1)
			{
				if (!dialog.selectedNameFilter().startsWith(QStringLiteral("All types")))
					return false;
				check(true, "unchecking the append box forces the All types filter");
				box->setChecked(true);
				return true;
			}
			if (step == 2)
			{
				if (!dialog.selectedNameFilter().contains(QStringLiteral("Normal text file")))
					return false;
				check(true, "re-checking restores the concrete language filter");
				check(box->isChecked(), "the restored filter leaves the box checked");
				QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase F3 toggle", 3, probe);
		command(window, IDM_FILE_SAVEAS);
		spin(600);
	}

	// --- Phase G: exactly one overwrite question for the appended final
	// path — decline keeps the bytes and reopens the picker, cancelled.
	{
		QFile seed(abs(QStringLiteral("exists.txt")));
		check(seed.open(QIODevice::WriteOnly) && seed.write("SEED\n") == 5, "overwrite target seeded");
	}
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		const int confirmsBefore = driver.confirms;
		driver.mode = SelfSaveDriver::Mode::Decline;
		bool cancelled = false;
		auto probe = [&](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QStringLiteral("exists")); return true; }
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("exists"))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			// The repick after the decline: cancel it.
			if (step == 2)
			{
				if (driver.confirms == confirmsBefore)
					return false;
				check(driver.confirms == confirmsBefore + 1, "exactly one overwrite question for the appended target");
				QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
				cancelled = true;
				return true;
			}
			return false;
		};
		driveSaveDialog("phase G", 3, probe);
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 400 && !cancelled; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(cancelled, "the declined overwrite of the appended path returns to the picker");
		spin(300);
		check(disk(abs(QStringLiteral("exists.txt"))) == QByteArray("SEED\n"), "the declined appended overwrite writes nothing");
		driver.mode = SelfSaveDriver::Mode::Approve;
	}

	// --- Phase H: substitution during the overwrite question of the appended
	// path — approval refuses without touching the foreign bytes.
	{
		QFile seed(abs(QStringLiteral("racext.txt")));
		check(seed.open(QIODevice::WriteOnly) && seed.write("RACE-KEEP\n") == 10, "race target seeded");
	}
	command(window, IDM_FILE_NEW);
	spin(300);
	{
		driver.mode = SelfSaveDriver::Mode::SwapApprove;
		driver.swapTarget = abs(QStringLiteral("racext.txt"));
		driver.swapBytes = QByteArray("RACE-FOREIGN\n");
		const int errorsBefore = driver.errors.size();
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QStringLiteral("racext")); return true; }
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("racext"))
					return false;
				QMetaObject::invokeMethod(&dialog, "accept", Qt::DirectConnection);
				return true;
			}
			if (step == 2)
			{
				QMetaObject::invokeMethod(&dialog, "reject", Qt::DirectConnection);
				return true;
			}
			return false;
		};
		driveSaveDialog("phase H", 2, probe);
		auto &draft = pageAt(main, main.count() - 1);
		append(draft, " bodyH");
		command(window, IDM_FILE_SAVEAS);
		for (int t = 0; t < 400 && driver.errors.size() == errorsBefore; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(driver.errors.size() > errorsBefore, "the substituted appended target is reported");
		check(driver.swaps >= 1, "the substitution happened during the question");
		check(disk(abs(QStringLiteral("racext.txt"))) == QByteArray("RACE-FOREIGN\n"), "the foreign bytes of the appended race survive");
		driver.mode = SelfSaveDriver::Mode::Approve;
		driver.swapTarget.clear();
		// The repick was cancelled in step 2; nothing else may happen.
		spin(300);
		check(disk(abs(QStringLiteral("racext.txt"))) == QByteArray("RACE-FOREIGN\n"), "the cancelled repick writes nothing");
		(void)draft;
	}

	// --- Phase I: Save a Copy As with Shift — the appended copy is written
	// and opened, the source document untouched.
	{
		const int tabsBefore = main.count() + sub.count();
		auto probe = [](QFileDialog &dialog, QLineEdit &edit, int step) {
			if (step == 0) { typeKeys(&edit, QStringLiteral("copyext")); return true; }
			if (step == 1)
			{
				if (edit.text() != QStringLiteral("copyext"))
					return false;
				auto *box = dialog.findChild<QDialogButtonBox *>();
				for (auto *button : box->buttons())
					if (box->buttonRole(button) == QDialogButtonBox::AcceptRole)
					{
						QTest::mouseClick(button, Qt::LeftButton, Qt::ShiftModifier);
						return true;
					}
				return false;
			}
			return false;
		};
		driveSaveDialog("phase I", 2, probe);
		command(window, IDM_FILE_SAVECOPYAS);
		for (int t = 0; t < 400 && main.count() + sub.count() == tabsBefore; ++t) { QCoreApplication::processEvents(); QTest::qWait(15); }
		check(main.count() + sub.count() == tabsBefore + 1, "the shift-confirmed copy opens");
		check(written(abs(QStringLiteral("copyext.txt"))), "the copy gains the extension");
		check(name(main, main.count() - 1) == QStringLiteral("copyext.txt") || name(sub, sub.count() - 1) == QStringLiteral("copyext.txt"),
			"the opened copy is the appended path");
	}

	// Clean up dirty documents for the fixture close: every written document
	// is clean, the remaining drafts are empty.
	for (int i = main.count() - 1; i >= 0; --i)
	{
		auto &page = pageAt(main, i);
		for (int guard = 0; guard < 60 && page.send(SCI_GETMODIFY); ++guard)
			page.send(SCI_UNDO);
	}

	std::puts("PASS save-filters: real type filters with All types and the document language, append extension checkbox persisted inverted, manual/dotted/unicode names, filter-switch replacement, exactly one overwrite of the appended path, decline/race guards, shift copy opens");
}

void verify()
{
	QMainWindow *window = nullptr;
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *candidate = qobject_cast<QMainWindow *>(widget))
			window = candidate;
	check(window, "real application window was created");
	auto *main = window->findChild<QTabWidget *>("mainDocumentTabs");
	auto *sub = window->findChild<QTabWidget *>("subDocumentTabs");
	check(main && sub, "the window contains the two document panes");
	xdo({"windowfocus", "--sync", QString::number(window->winId())});
	const auto stage = qgetenv("NPP_SESSION_TEST_STAGE");
	if (stage == "transfer")
		transfer(*window, *main, *sub);
	else if (stage == "file-io")
		fileOperations(*window, *main, *sub);
	else if (stage == "copy-open")
		copyOpen(*window, *main, *sub);
	else if (stage == "overwrite-race")
		overwriteRace(*window, *main, *sub);
	else if (stage == "saveas-self")
		saveasSelf(*window, *main, *sub);
	else if (stage == "save-filters")
		saveFilters(*window, *main, *sub);
	else if (stage == "copy-draft")
		copyDraft(*window, *main, *sub);
	else if (stage == "batch")
		batch(*window, *main, *sub);
	else if (stage == "session-prepare")
		prepareSession(*window, *main, *sub);
	else if (stage == "session-restore" || stage == "session-import")
		manualSession(*window, *main, *sub, stage == "session-restore");
	else
		qFatal("Unknown fixture stage");
	check(window->close(), "normal window close accepted");
}

void schedule()
{
	QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QTimer::singleShot(100, verify);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
