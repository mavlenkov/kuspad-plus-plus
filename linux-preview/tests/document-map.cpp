#include "ScintillaEditBase.h"
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QListWidget>
#include <QDockWidget>
#include <QMainWindow>
#include <QScrollBar>
#include <QSettings>
#include <QStyleOption>
#include <QMenuBar>
#include <QMimeData>
#include <QTemporaryDir>
#include <QTabWidget>
#include <QTest>
#include <QTimer>
#include <cstdio>

namespace {
void check(bool condition, const char *message)
{
	if (!condition)
		qFatal("Document Map: %s", message);
}

void settle(int ms = 120)
{
	QTest::qWait(ms);
}

// Wrapped display-line geometry converges asynchronously in Scintilla after
// a width or wrap change: line layouts are computed on demand, so pixel
// positions of deep positions shift while the reflow is in flight. Poll a
// deep position until two consecutive reads agree — convergence proof, not a
// fixed delay.
void stableLayout(ScintillaEditBase *page)
{
	const sptr_t end = page->send(SCI_GETLENGTH);
	sptr_t previous = -1;
	sptr_t now = -1;
	for (int round = 0; round < 60; ++round)
	{
		QTest::qWait(30);
		now = page->send(SCI_POINTYFROMPOSITION, 0, end);
		if (now == previous && round > 1)
			return;
		previous = now;
	}
	// A silent return here would let every downstream geometry check measure
	// against a still-moving layout and pass or fail by timing luck.
	qFatal("Document Map: layout did not stabilize within 60 probes — end position %lld, last probe reads %lld then %lld",
		static_cast<long long>(end), static_cast<long long>(previous), static_cast<long long>(now));
}


// A click onto the miniature is only meaningful when the map genuinely
// renders the intended document: after a tab switch or a resize the shared
// document pointer is reattached and the small-font layout is recomputed
// asynchronously, so a fixed delay can probe a stale or half-laid-out view
// (or, in the clone configuration, even the wrong document). Wait until the
// map shares the editor's document pointer AND at least one candidate scan
// line hits real document text, then report that point. Returns the elapsed
// milliseconds, or -1 when the bounded wait expires — the caller fails the
// test in that case instead of probing a fictitious point.
long probeMapClickPoint(ScintillaEditBase *map, ScintillaEditBase *editor, int &xv, int &yv, sptr_t &pos, int timeout = 5000)
{
	QElapsedTimer timer;
	timer.start();
	xv = map->viewport()->width() / 2;
	yv = -1;
	pos = -1;
	const auto length = editor->send(SCI_GETLENGTH);
	const auto document = editor->send(SCI_GETDOCPOINTER);
	while (timer.elapsed() < timeout)
	{
		if (map->send(SCI_GETDOCPOINTER) == document)
		{
			for (const int pct : {80, 60, 45, 30, 15})
			{
				const int cand = map->viewport()->height() * pct / 100;
				const sptr_t probePos = map->send(SCI_POSITIONFROMPOINT, xv, cand);
				if (probePos >= 0 && probePos < length)
				{
					yv = cand;
					pos = probePos;
					return long(timer.elapsed());
				}
			}
		}
		QTest::qWait(25);
	}
	return -1;
}

QByteArray content(ScintillaEditBase *page)
{
	return {reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER)), qsizetype(page->send(SCI_GETLENGTH))};
}

QAction *command(QMainWindow &window, int id)
{
	for (auto *action : window.findChildren<QAction *>())
		if (action->data().toInt() == id)
			return action;
	return nullptr;
}

QAction &action(QMainWindow &window, int id)
{
	auto *found = command(window, id);
	check(found != nullptr, "menu command exists");
	return *found;
}

void run(QAction &item)
{
	check(item.isEnabled(), ("expected available command " + item.text()).toUtf8().constData());
	item.trigger();
	QApplication::processEvents();
}

void exercise(QMainWindow &window)
{
	QElapsedTimer exerciseClock;
	exerciseClock.start();
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	auto *toggle = command(window, IDM_VIEW_DOC_MAP);
	check(toggle && toggle->isEnabled() && toggle->isCheckable(), "localized View menu command");
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	const auto title = russian ? QStringLiteral("Карта Документа") : QStringLiteral("Document Map");
	check(toggle->text().remove('&').section('\t', 0, 0) == title, "menu caption matches the native language resource");
	auto findDock = [&]() -> QDockWidget * {
		for (auto *dock : window.findChildren<QDockWidget *>())
			if (dock->isVisible() && dock->windowTitle().remove('&') == title)
				return dock;
		return nullptr;
	};

	// Layout stages of the original docking boundary: an ordinary session
	// saves and restores the visible panel, a -nosession window hides it by
	// default unless its keep-state is on — and never rewrites the stored
	// layout either way, except that the first-ever run of a fresh profile
	// records what the temporary window itself had.
	const QByteArray stage = qgetenv("PREVIEW_MAP_STAGE");
	if (stage != "operate")
	{
		const bool expectVisible = stage == "layoutverify" || stage == "tempon";
		check((findDock() != nullptr) == expectVisible && toggle->isChecked() == expectVisible,
			stage == "tempoff" ? "temporary window hides the stored-visible map with keep off"
				: stage == "tempon" ? "temporary window shows the stored-visible map with keep on"
				: stage == "layoutopen" || stage == "freshtemp" ? "map hidden before the user opens it"
				: "visible map dock restored in the ordinary session");
		if (stage == "layoutopen" || stage == "freshtemp")
		{
			toggle->trigger();
			settle(90);
			check(findDock() && toggle->isChecked(), "map opened by the user");
		}
		if (stage == "layoutverify" && qEnvironmentVariableIsSet("PREVIEW_MAP_SET_KEEP"))
		{
			// Turn the keep-state on through the real Preferences page — this
			// also proves the localized Document Map checkbox of the original
			// Multi-Instance & Date section exists in both languages.
			const auto category = russian ? QStringLiteral("Режим Откр. и Дата") : QStringLiteral("Multi-Instance & Date");
			QTimer::singleShot(0, [category, title] {
				auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				auto *list = dialog ? dialog->findChild<QListWidget *>() : nullptr;
				check(list, "Preferences opened for the keep-state checkbox");
				const auto entries = list->findItems(category, Qt::MatchExactly);
				check(entries.size() == 1, "localized Multi-Instance category");
				list->setCurrentItem(entries.first());
				for (auto *option : dialog->findChildren<QCheckBox *>())
					if (option->isVisible() && option->text() == title)
					{
						check(!option->isChecked(), "Document Map keep-state starts off");
						option->click();
						dialog->accept();
						return;
					}
				qFatal("Document Map: missing localized keep-state checkbox 6188");
			});
			run(action(window, IDM_SETTING_PREFERENCE));
			settle(90);
			QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
			check(prefs.value("Panels/KeepDocumentMap", false).toBool(), "keep-state persisted through the Preferences dialog");
		}
		check(window.close(), "normal close of the layout stage");
		std::printf("PASS document map %s %s\n", stage.constData(), russian ? "russian" : "english");
		return;
	}
	check(tabs && tabs->count() == 9, "two plain documents, one C++ source, three wrap fixtures and three pristine caret-watch copies");

	// Drag-and-drop boundary of the shared document, routed through the real
	// window exactly like an OS drag: the map shares the document pointer with
	// the active editor, so a text drop reaching its Scintilla would insert
	// into the user's document — bytes, undo history and the savepoint of the
	// active document must stay exactly as they were, and the move variant
	// must not remove the source text either. A dropped local file follows
	// the main window behaviour instead: it opens as its own document.
	{
		tabs->setCurrentIndex(0);
		settle(120);
		auto *dropPage = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
		check(dropPage, "first document active for the drop boundary");
		const bool mapInitiallyHidden = !toggle->isChecked();
		if (mapInitiallyHidden)
			toggle->trigger();
		settle(160);
		check(findDock(), "map visible for the drop boundary");
		auto *dropMap = window.findChild<ScintillaEditBase *>("documentMapView");
		check(dropMap && dropMap->send(SCI_GETDOCPOINTER) == dropPage->send(SCI_GETDOCPOINTER),
			"the map shares the active document before the drop boundary");
		const auto bytesOf = [](ScintillaEditBase *view) {
			return QByteArray(reinterpret_cast<const char *>(view->send(SCI_GETCHARACTERPOINTER)), view->send(SCI_GETLENGTH));
		};
		const QByteArray initialBytes = bytesOf(dropPage);
		auto *handle = window.windowHandle();
		check(handle, "native window for real drop routing");
		struct DropPhases {
			bool enter = false, move = false, drop = false;
			Qt::DropAction action = Qt::IgnoreAction;
		};
		// Sends exactly what a real drag sends: the later phases only happen
		// when the earlier ones were accepted — never a synthetic drop after a
		// refused enter.
		auto dropGesture = [&](QWidget *surface, QMimeData &mime, Qt::DropActions action) {
			DropPhases phases;
			const QPoint pos = surface->mapTo(&window, QPoint(surface->width() / 3, 55));
			QDragEnterEvent enter(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &enter);
			phases.enter = enter.isAccepted();
			if (!phases.enter)
				return phases;
			QDragMoveEvent move(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &move);
			phases.move = move.isAccepted();
			if (!phases.move)
				return phases;
			QDropEvent drop(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &drop);
			phases.drop = drop.isAccepted();
			phases.action = drop.dropAction();
			return phases;
		};
		auto dropGestureAt = [&](const QPoint &pos, QMimeData &mime, Qt::DropActions action) {
			DropPhases phases;
			QDragEnterEvent enter(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &enter);
			phases.enter = enter.isAccepted();
			if (!phases.enter)
				return phases;
			QDragMoveEvent move(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &move);
			phases.move = move.isAccepted();
			if (!phases.move)
				return phases;
			QDropEvent drop(pos, action, &mime, Qt::LeftButton, Qt::NoModifier);
			QCoreApplication::sendEvent(handle, &drop);
			phases.drop = drop.isAccepted();
			phases.action = drop.dropAction();
			return phases;
		};
		// Control first: the very same gesture is ordinary editing when it
		// lands on the editor itself.
		QMimeData controlMime;
		controlMime.setText("X_DROP_MARK");
		const auto control = dropGesture(dropPage->viewport(), controlMime, Qt::CopyAction);
		check(control.drop && bytesOf(dropPage).contains("X_DROP_MARK"), "control editor drop inserts the text");
		const QByteArray afterControlBytes = bytesOf(dropPage);
		dropPage->send(SCI_UNDO);
		check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY) && !dropPage->send(SCI_CANUNDO) && dropPage->send(SCI_CANREDO),
			"control undo restores the exact baseline");
		// Copy of selected text onto the map: rejected, nothing changes.
		dropPage->send(SCI_SETSEL, 4, 10);
		QMimeData copyMime;
		copyMime.setText("X_DROP_MARK");
		const auto copyDrop = dropGesture(dropMap->viewport(), copyMime, Qt::CopyAction);
		check(!copyDrop.enter && !copyDrop.drop, "text copy dropped on the map is rejected");
		check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY) && !dropPage->send(SCI_CANUNDO) && dropPage->send(SCI_CANREDO),
			"copy on the map leaves bytes, undo and savepoint untouched");
		// Move onto the map: rejected as well, the source text stays.
		QMimeData moveMime;
		moveMime.setText("X_DROP_MARK");
		const auto moveDrop = dropGesture(dropMap->viewport(), moveMime, Qt::MoveAction);
		check(!moveDrop.enter && !moveDrop.drop, "text move dropped on the map is rejected");
		check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY) && !dropPage->send(SCI_CANUNDO),
			"move on the map neither inserts nor removes anything");
		check(dropPage->send(SCI_GETSELECTIONSTART) == 4 && dropPage->send(SCI_GETSELECTIONEND) == 10,
			"the source selection survives the rejected move");
		dropPage->send(SCI_REDO);
		check(bytesOf(dropPage) == afterControlBytes, "redo depth intact after the map drops");
		dropPage->send(SCI_UNDO);
		check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY), "baseline clean again");
		// A local file dropped on the map opens as its own document, exactly
		// like the same drop over the main window.
		const QByteArray fixtureBytes = "drop fixture bytes\n";
		QString fixturePath;
		QString fixtureDirPath;
		{
			QTemporaryDir fixtureDir;
			check(fixtureDir.isValid(), "unique temporary drop directory");
			fixtureDir.setAutoRemove(false);
			fixtureDirPath = fixtureDir.path();
			fixturePath = fixtureDir.filePath("drop-fixture.txt");
			QFile fixture(fixturePath);
			check(fixture.open(QIODevice::WriteOnly), "temporary drop fixture writable");
			check(fixture.write(fixtureBytes) == fixtureBytes.size(), "drop fixture bytes fully written");
			fixture.close();
			check(QFileInfo(fixturePath).size() == fixtureBytes.size(), "drop fixture verified on disk");
		}
		const int tabsBefore = tabs->count();
		QMimeData fileMime;
		fileMime.setUrls({QUrl::fromLocalFile(fixturePath)});
		const auto fileDrop = dropGesture(dropMap->viewport(), fileMime, Qt::CopyAction);
		check(fileDrop.enter && fileDrop.move && fileDrop.drop && fileDrop.action == Qt::CopyAction, "file dropped on the map is accepted as a copy in every phase");
		bool fileOpened = QTest::qWaitFor([&] { return tabs->count() == tabsBefore + 1; }, 3000);
		check(fileOpened, "the dropped file opens as its own document");
		auto *opened = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
		check(opened && bytesOf(opened) == fixtureBytes, "the dropped file content opens intact");
		auto *closeCmd = command(window, IDM_FILE_CLOSE);
		check(closeCmd, "close command for the dropped file tab");
		closeCmd->trigger();
		settle(120);
		check(tabs->count() == tabsBefore, "drop boundary restores the tab count");
		tabs->setCurrentIndex(0);
		settle(90);
		check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY), "active document still clean after the file drop");
		// A drag that never offers copy must never become a file move: the
		// source application completes a move by deleting the original, so
		// the file is strictly refused on the map, in the editor and over the
		// main window — no tab, no fallback acceptance anywhere.
		for (const auto &target : {std::pair<const char *, QWidget *>{"map", dropMap->viewport()},
			std::pair<const char *, QWidget *>{"editor", dropPage->viewport()}})
		{
			QMimeData moveOnlyMime;
			moveOnlyMime.setUrls({QUrl::fromLocalFile(fixturePath)});
			const auto moveOnly = dropGesture(target.second, moveOnlyMime, Qt::MoveAction);
			check(!moveOnly.enter, (QByteArray("move-only file refused on the ") + target.first + " already at drag enter").constData());
			check(!moveOnly.drop, (QByteArray("move-only file never dropped on the ") + target.first).constData());
			QTest::qWait(150);
			check(tabs->count() == tabsBefore, (QByteArray("move-only file opens no tab via the ") + target.first).constData());
		}
		// The main window itself shares the same acceptance path: aim at the
		// menu bar, which never accepts drops, so the drag lands on the window.
		if (auto *menuBar = window.menuBar())
		{
			const QPoint pos = menuBar->mapTo(&window, QPoint(menuBar->width() / 2, menuBar->height() / 2));
			// Positive control first: a copy-offering file drag over the main
			// window is accepted in every phase and opens the document.
			QMimeData windowCopyMime;
			windowCopyMime.setUrls({QUrl::fromLocalFile(fixturePath)});
			const auto windowCopy = dropGestureAt(pos, windowCopyMime, Qt::CopyAction | Qt::MoveAction);
			check(windowCopy.enter && windowCopy.move && windowCopy.drop && windowCopy.action == Qt::CopyAction,
				"file copy over the main window accepted in every phase");
			bool windowOpened = QTest::qWaitFor([&] { return tabs->count() == tabsBefore + 1; }, 3000);
			check(windowOpened, "the main window file copy opens the document");
			closeCmd->trigger();
			settle(120);
			check(tabs->count() == tabsBefore, "main window control tab closed");
			tabs->setCurrentIndex(0);
			settle(90);
			QMimeData moveOnlyMime;
			moveOnlyMime.setUrls({QUrl::fromLocalFile(fixturePath)});
			const auto windowMove = dropGestureAt(pos, moveOnlyMime, Qt::MoveAction);
			check(!windowMove.enter, "move-only file refused over the main window already at drag enter");
			check(!windowMove.drop, "move-only file never dropped over the main window");
			QTest::qWait(150);
			check(tabs->count() == tabsBefore, "move-only file opens no tab via the main window");
		}
		// Link without copy is refused too; copy inside the mask keeps the
		// accepted copy semantics.
		{
			QMimeData linkMime;
			linkMime.setUrls({QUrl::fromLocalFile(fixturePath)});
			const auto linkOnly = dropGesture(dropMap->viewport(), linkMime, Qt::LinkAction);
			check(!linkOnly.enter && !linkOnly.drop, "link-only file refused on the map");
			QTest::qWait(120);
			check(tabs->count() == tabsBefore, "link-only file opens no tab");
		}
		// A mixed payload of text plus a local file opens the file strictly
		// as a copy and never inserts the text into the shared document.
		{
			QMimeData mixedMime;
			mixedMime.setText("X_DROP_MARK");
			mixedMime.setUrls({QUrl::fromLocalFile(fixturePath)});
			const auto mixed = dropGesture(dropMap->viewport(), mixedMime, Qt::CopyAction | Qt::MoveAction);
			check(mixed.drop && mixed.action == Qt::CopyAction, "mixed payload accepted strictly as copy");
			bool mixedOpened = QTest::qWaitFor([&] { return tabs->count() == tabsBefore + 1; }, 3000);
			check(mixedOpened, "the file part of the mixed payload opens");
			check(bytesOf(dropPage) == initialBytes && !dropPage->send(SCI_GETMODIFY),
				"the text part of the mixed payload never touches the shared document");
			auto *mixedTab = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
			check(mixedTab && bytesOf(mixedTab) == fixtureBytes, "mixed payload file content intact");
			closeCmd->trigger();
			settle(120);
			check(tabs->count() == tabsBefore, "mixed payload tab closed");
			tabs->setCurrentIndex(0);
			settle(90);
		}
		// A non-local URL is meaningless upstream and is refused outright.
		{
			QMimeData remoteMime;
			remoteMime.setUrls({QUrl("https://example.com/notepad.txt")});
			const auto remote = dropGesture(dropMap->viewport(), remoteMime, Qt::CopyAction);
			check(!remote.enter && !remote.drop, "non-local URL refused on the map");
			QTest::qWait(120);
			check(tabs->count() == tabsBefore && bytesOf(dropPage) == initialBytes,
				"non-local URL opens nothing and inserts nothing");
		}
		check(QFile(fixturePath).remove() && QDir().rmdir(fixtureDirPath), "drop fixture directory removed");
		if (mapInitiallyHidden && toggle->isChecked())
		{
			toggle->trigger();
			settle(120);
			check(!findDock(), "map visibility restored after the drop boundary");
		}
	}

	tabs->setCurrentIndex(0);
	auto *source = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	auto *other = qobject_cast<ScintillaEditBase *>(tabs->widget(1));
	check(source && other && !source->send(SCI_GETMODIFY) && !other->send(SCI_GETMODIFY), "both editors clean initially");
	const auto original = content(source), untouched = content(other);
	window.activateWindow();
	source->setFocus();
	source->send(SCI_SETSEL, 3, 9);
	check(!findDock() && !toggle->isChecked(), "map hidden at startup");
	toggle->trigger();
	settle(200);
	auto *dock = findDock();
	check(dock && toggle->isChecked(), "open dock and checked command");
	check(dock->widget()->findChild<ScintillaEditBase *>() != nullptr, "map hosts its own Scintilla widget");

	auto clickMap = [&](int fraction) {
		auto *body = dock->widget();
		const QPoint local(body->width() / 2, body->height() * fraction / 100);
		auto *target = body->childAt(local);
		if (!target)
			target = body;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFromGlobal(body->mapToGlobal(local)));
		settle(110);
	};
	const auto first = source->send(SCI_GETFIRSTVISIBLELINE);
	clickMap(78);
	check(source->send(SCI_GETFIRSTVISIBLELINE) > first + 2, "click on map scrolled active editor down");
	check(source->send(SCI_GETANCHOR) == 3 && source->send(SCI_GETCURRENTPOS) == 9
		&& !source->send(SCI_GETMODIFY) && content(source) == original, "navigation kept selection and data intact");

	// A drag across the map keeps scrolling the editor.
	const auto beforeDrag = source->send(SCI_GETFIRSTVISIBLELINE);
	{
		auto *body = dock->widget();
		const QPoint from(body->width() / 2, body->height() * 78 / 100);
		const QPoint to(body->width() / 2, body->height() * 20 / 100);
		auto *target = body->childAt(from);
		if (!target)
			target = body;
		QTest::mousePress(target, Qt::LeftButton, Qt::NoModifier, target->mapFromGlobal(body->mapToGlobal(from)));
		for (int step = 1; step <= 6; ++step)
		{
			QPoint at = from + (to - from) * step / 6;
			QMouseEvent move(QEvent::MouseMove, target->mapFromGlobal(body->mapToGlobal(at)), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(target, &move);
			QApplication::processEvents();
		}
		QTest::mouseRelease(target, Qt::LeftButton, Qt::NoModifier, target->mapFromGlobal(body->mapToGlobal(to)));
		settle(110);
	}
	check(source->send(SCI_GETFIRSTVISIBLELINE) < beforeDrag, "drag upwards scrolls the editor back");

	// A physical editor navigation repaints the visible part of the map.
	const auto before = dock->widget()->grab().toImage();
	source->setFocus();
	QTest::keyClick(source, Qt::Key_End, Qt::ControlModifier);
	settle(140);
	const auto after = dock->widget()->grab().toImage();
	check(!before.isNull() && !after.isNull() && before != after, "map visually follows editor navigation");

	const bool clone = qgetenv("PREVIEW_MAP_CLONE") == "yes";
	ScintillaEditBase *active = nullptr;
	if (clone)
	{
		auto *create = command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
		check(create && create->isEnabled(), "clone entry");
		create->trigger();
		settle(130);
		auto *sub = window.findChild<QTabWidget *>("subDocumentTabs");
		active = sub ? qobject_cast<ScintillaEditBase *>(sub->currentWidget()) : nullptr;
		check(active && active != source && active->send(SCI_GETDOCPOINTER) == source->send(SCI_GETDOCPOINTER), "shared document in second view");
	}
	else
	{
		tabs->setCurrentIndex(1);
		settle(100);
		active = other;
	}
	active->setFocus();
	QTest::keyClick(active, Qt::Key_Home, Qt::ControlModifier);
	settle(120);
	const auto ownText = content(active);
	QTest::keyClicks(active, "Z");
	settle(80);
	check(active->send(SCI_GETMODIFY) && content(active) == "Z" + ownText, "one user edit before map navigation");
	clickMap(73);
	check(active->send(SCI_GETFIRSTVISIBLELINE) > 1 && active->send(SCI_GETMODIFY)
		&& content(active) == "Z" + ownText, "map follows the newly focused document or clone without modifying it");
	active->setFocus();
	QTest::keyClick(active, Qt::Key_Z, Qt::ControlModifier);
	settle(100);
	check(content(source) == original && content(other) == untouched && !active->send(SCI_GETMODIFY), "one Undo removed exactly the user edit");

	// Hidden lines of the shared contraction state show up in the map: folding
	// the editor reflows the miniature without any document edit.
	if (!clone)
	{
		tabs->setCurrentIndex(0);
		source->setFocus();
		source->send(SCI_GOTOLINE, 0);
		settle(80);
		check(!source->send(SCI_GETMODIFY), "still no modification after map navigation");
	}

	// Fold state and syntax styling of the active document must be mirrored:
	// both live in the view, not in the shared document. Drive the real menu
	// commands on the C++ source and compare the two views line by line.
	tabs->setCurrentIndex(2);
	auto *code = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(code && dock->widget()->findChild<ScintillaEditBase *>(), "C++ tab active with the map open");
	auto *mapView = dock->widget()->findChild<ScintillaEditBase *>();
	code->setFocus();
	settle(150);
	const QByteArray listing = content(code);
	auto lineOf = [&](const QByteArray &needle) {
		const int at = listing.indexOf(needle);
		check(at >= 0, "fixture token present");
		return static_cast<sptr_t>(code->send(SCI_LINEFROMPOSITION, at));
	};
	const sptr_t innerLine = lineOf("\xD0\xBF\xD0\xBE\xD0\xBB\xD0\xB5 = 7");  // поле = 7
	const sptr_t nestedLine = lineOf("class ");
	auto foldCmd = command(window, IDM_VIEW_FOLDALL);
	check(foldCmd && foldCmd->isEnabled(), "Fold All command");
	foldCmd->trigger();
	settle(160);
	check(code->send(SCI_GETLINEVISIBLE, innerLine) == 0, "editor really hides the folded class body");
	check(mapView->send(SCI_GETLINEVISIBLE, innerLine) == 0, "map mirrors the contracted fold state");
	check(mapView->send(SCI_GETLINEVISIBLE, nestedLine) == 1, "fold header itself stays visible in the map");
	auto unfoldCmd = command(window, IDM_VIEW_UNFOLDALL);
	check(unfoldCmd && unfoldCmd->isEnabled(), "Unfold All command");
	unfoldCmd->trigger();
	settle(160);
	check(code->send(SCI_GETLINEVISIBLE, innerLine) == 1 && mapView->send(SCI_GETLINEVISIBLE, innerLine) == 1,
		"expanding in the editor expands the map without touching the document");
	check(!code->send(SCI_GETMODIFY), "fold synchronisation never modifies the document");

	// Style ids and colours: comment, keyword, number and string must carry
	// the editor's real colours into the miniature.
	struct { const char *token; const char *what; } tokens[] = {
		{"// ", "comment"}, {"class", "keyword"}, {"42", "number"}, {"\"\xD1\x81\xD1\x82\xD1\x80\xD0\xBE\xD0\xBA\xD0\xB0\"", "string"},
	};
	int fores[4] = {};
	int index = 0;
	for (const auto &probe : tokens)
	{
		const int found = listing.indexOf(probe.token);
		check(found >= 0, "token present for styling");
		const int at = found + (probe.token[0] == '\"' ? 1 : 0);
		const auto styleE = code->send(SCI_GETSTYLEAT, at);
		const auto styleM = mapView->send(SCI_GETSTYLEAT, at);
		check(styleE == styleM, "same style index in both views");
		const auto foreE = code->send(SCI_STYLEGETFORE, styleE);
		const auto foreM = mapView->send(SCI_STYLEGETFORE, styleM);
		check(foreE != 0 && foreE == foreM, "map carries the editor's syntax colours");
		fores[index++] = static_cast<int>(foreE);
	}
	check(fores[0] != fores[1] && fores[1] != fores[2] && fores[2] != fores[3], "distinct token colours are distinct");

	// Switching the document language restyles the miniature to match.
	auto *text = command(window, IDM_LANG_TEXT);
	check(text && text->isEnabled(), "Normal Text language command");
	text->trigger();
	settle(180);
	{
		const int at = listing.indexOf("class");
		const auto styleE = code->send(SCI_GETSTYLEAT, at);
		const auto styleM = mapView->send(SCI_GETSTYLEAT, at);
		check(styleE == styleM && code->send(SCI_STYLEGETFORE, styleE) == mapView->send(SCI_STYLEGETFORE, styleM),
			"map follows the new active language");
	}
	check(!code->send(SCI_GETMODIFY) && content(code) == listing, "language restyling keeps bytes and savepoint");

	// Word-wrap navigation: the miniature and the editor share the document
	// but never the width, so the same logical line wraps into different
	// subline counts in the two views. The clicked fragment must still land in
	// the visible area of the editor — verified through the exact document
	// position under the cursor, never through logical-line arithmetic.
	tabs->setCurrentIndex(3);
	settle(150);
	auto *wrapped = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(wrapped && content(wrapped).contains("line-0200"), "wrap fixture active");
	auto *wrapCmd = command(window, IDM_VIEW_WRAP);
	check(wrapCmd && wrapCmd->isEnabled(), "word wrap command");
	check(wrapped->send(SCI_GETWRAPMODE) == SC_WRAP_NONE && mapView->send(SCI_GETWRAPMODE) == SC_WRAP_NONE,
		"both views start unwrapped");
	wrapped->setFocus();
	wrapCmd->trigger();
	settle(180);
	check(wrapped->send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "editor wraps after the live menu command");
	check(mapView->send(SCI_GETWRAPMODE) == wrapped->send(SCI_GETWRAPMODE),
		"open map mirrors the live wrap toggle");
	check(content(wrapped).contains("line-0200") && !wrapped->send(SCI_GETMODIFY), "wrap toggle kept bytes and savepoint");
	// The fixture really wraps in the editor — more display than logical lines.
	check(wrapped->send(SCI_WRAPCOUNT, 5) > 1, "fixture lines really wrap in the editor");

	// Clicks at two depths of the miniature, each verified in the editor's own
	// layout: the exact document position that was under the cursor must end
	// up inside the editor viewport — for every width combination.
	auto clickWrap = [&](int xpct, int ypct, const char *what) {
		// Independent case: the editor starts at the document top, so the
		// pre-check proves the click targets a genuinely distant fragment.
		wrapped->send(SCI_LINESCROLL, 0, -wrapped->send(SCI_GETFIRSTVISIBLELINE));
		stableLayout(wrapped);
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() * xpct / 100;
		const int yv = viewport->height() * ypct / 100;
		const sptr_t clicked = mapView->send(SCI_POSITIONFROMPOINT, xv, yv);
		const sptr_t beforeY = wrapped->send(SCI_POINTYFROMPOSITION, 0, clicked);
		check(beforeY < 0 || beforeY >= wrapped->height(), "wrap click targets a fragment outside the initial viewport");
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		const QPoint inTarget = target->mapFrom(viewport, QPoint(xv, yv));
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, inTarget);
		settle(140);
		const sptr_t visY = wrapped->send(SCI_POINTYFROMPOSITION, 0, clicked);
		if (visY < 0 || visY >= wrapped->height())
			qFatal("Document Map: %s — clicked position %lld at viewport y %lld of %d",
				what, static_cast<long long>(clicked), static_cast<long long>(visY), wrapped->height());
		check(visY >= 0 && visY < wrapped->height(), what);
		check(!wrapped->send(SCI_GETMODIFY) && content(wrapped).contains("line-0200"), "wrap navigation keeps bytes and savepoint");
	};
	clickWrap(50, 78, "wrapped click lands the clicked fragment in the editor viewport");
	clickWrap(50, 55, "second wrapped click lands its fragment in the viewport");
	// A wider editor wraps the fixture into fewer sublines: the conversion
	// must still be exact because it is position-based, not width-based.
	const QSize before_resize = window.size();
	window.resize(window.width() + 420, window.height());
	stableLayout(wrapped);
	clickWrap(50, 80, "wider-editor wrapped click lands the fragment in the viewport");
	window.resize(before_resize);
	stableLayout(wrapped);

	// Deferred intent of the independent review: a click landing inside the
	// reflow window right after a resize is computed against a layout that is
	// still shifting, and the correction must catch up once Scintilla finishes
	// — with ONE click and no waiting before it. The verification polls the
	// outcome instead of sleeping blindly.
	wrapped->send(SCI_LINESCROLL, 0, -wrapped->send(SCI_GETFIRSTVISIBLELINE));
	stableLayout(wrapped);
	window.resize(qMax(window.width() - 260, 480), window.height());
	sptr_t intentClicked = -1;
	{
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() / 2;
		const int yv = viewport->height() * 80 / 100;
		intentClicked = mapView->send(SCI_POSITIONFROMPOINT, xv, yv);
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		// The click follows the resize immediately — the reflow is in flight.
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
	}
	bool delivered = false;
	for (int round = 0; round < 50 && !delivered; ++round)
	{
		QTest::qWait(100);
		const sptr_t visY = wrapped->send(SCI_POINTYFROMPOSITION, 0, intentClicked);
		delivered = visY >= 0 && visY < wrapped->height();
	}
	if (!delivered)
		qFatal("Document Map: single post-resize click never delivered its fragment — position %lld at viewport y %lld of %d",
			static_cast<long long>(intentClicked), static_cast<long long>(wrapped->send(SCI_POINTYFROMPOSITION, 0, intentClicked)), wrapped->height());
	check(delivered, "single post-resize click delivers its fragment once the layout settles");
	check(!wrapped->send(SCI_GETMODIFY), "deferred correction never modifies the document");
	window.resize(before_resize);
	stableLayout(wrapped);

	// Explicit user navigation wins over the pending intent: scroll to the end
	// right after the click — the deferred correction must not yank the view
	// back to the clicked fragment.
	wrapped->send(SCI_LINESCROLL, 0, -wrapped->send(SCI_GETFIRSTVISIBLELINE));
	stableLayout(wrapped);
	sptr_t overrideClicked = -1;
	{
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() / 2;
		const int yv = viewport->height() * 80 / 100;
		overrideClicked = mapView->send(SCI_POSITIONFROMPOINT, xv, yv);
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
	}
	wrapped->setFocus();
	QTest::keyClick(wrapped, Qt::Key_End, Qt::ControlModifier);
	for (int round = 0; round < 8; ++round)
		QTest::qWait(100); // several intent ticks pass
	{
		const sptr_t visY = wrapped->send(SCI_POINTYFROMPOSITION, 0, overrideClicked);
		check(visY < 0 || visY >= wrapped->height(), "manual navigation after the click is not overridden by the intent");
		check(wrapped->send(SCI_GETCURRENTPOS) == wrapped->send(SCI_GETLENGTH), "the user caret move itself is intact");
	}

	// Ctrl+End racing the reflow after a map click: the click intent is
	// cancelled by the navigation, but the wrap heights keep re-anchoring
	// afterwards and must not strand the caret below the viewport. The
	// fixture is heavy enough for the initial reflow to still be in flight
	// when the key lands — the exact acceptance sequence, and the in-flight
	// reflow itself is proven below rather than assumed.
	tabs->setCurrentIndex(5);
	settle(150);
	auto *heavy = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(heavy && heavy->send(SCI_GETLENGTH) > 590000, "heavy acceptance fixture active");
	auto *dockPanel = window.findChild<QDockWidget *>("documentMap");
	check(dockPanel, "document map dock");
	window.resize(1060, 660);
	if (heavy->send(SCI_GETWRAPMODE) != SC_WRAP_NONE)
	{
		wrapCmd->trigger();
		settle(180);
		check(heavy->send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "wrap disabled for a fresh enable");
	}
	wrapCmd->trigger();
	settle(180);
	window.resizeDocks({dockPanel}, {190}, Qt::Horizontal);
	heavy->setFocus();
	QTest::keyClick(heavy, Qt::Key_Home, Qt::ControlModifier);
	QTest::qWait(100);
	const auto raceProbe = [&] {
		return heavy->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(heavy->send(SCI_GETLINECOUNT) - 1, 0));
	};
	sptr_t raceClicked = -1;
	{
		auto *surface = mapView->viewport();
		const QPoint mid(qMin(50, surface->width() / 3), surface->height() * 3 / 4);
		raceClicked = mapView->send(SCI_POSITIONFROMPOINT, mid.x(), mid.y());
		check(raceClicked >= 0 && raceClicked < heavy->send(SCI_GETLENGTH), "real text at the race click point");
		QWidget *receiver = surface->childAt(mid);
		check(receiver, "visible receiving surface for the race click");
		QTest::mouseClick(receiver, Qt::LeftButton, Qt::NoModifier, receiver->mapFrom(surface, mid));
	}
	heavy->setFocus();
	const sptr_t probeAtKey = raceProbe();
	QTest::keyClick(heavy, Qt::Key_End, Qt::ControlModifier);
	check(heavy->send(SCI_GETCURRENTPOS) == heavy->send(SCI_GETLENGTH), "Ctrl+End reached the document end");
	// The scenario is vacuous unless the wrap reflow was genuinely in flight
	// when the key landed: the end-of-document probe must still move during
	// the bounded window after the keypress.
	bool reflowInFlight = false;
	for (int round = 0; round < 12 && !reflowInFlight; ++round)
	{
		QTest::qWait(100);
		reflowInFlight = raceProbe() != probeAtKey;
	}
	check(reflowInFlight, "the wrap reflow is still in flight after Ctrl+End — the race is real");
	const bool endVisible = QTest::qWaitFor([&] {
		const sptr_t y = heavy->send(SCI_POINTYFROMPOSITION, 0, heavy->send(SCI_GETLENGTH));
		return y >= 0 && y < heavy->viewport()->height();
	}, 4000);
	const sptr_t endY = heavy->send(SCI_POINTYFROMPOSITION, 0, heavy->send(SCI_GETLENGTH));
	check(endVisible, "document end caret visible in the viewport after the reflow settles");
	qInfo() << "Ctrl+End during the click reflow: caret y" << endY << "of" << heavy->viewport()->height();
	// The acceptance measurement point: about 1150 ms after the keypress the
	// caret is already inside the viewport — and further settling ticks do
	// not push it back out.
	QTest::qWait(400);
	const sptr_t lateY = heavy->send(SCI_POINTYFROMPOSITION, 0, heavy->send(SCI_GETLENGTH));
	check(lateY >= 0 && lateY < heavy->viewport()->height(), "document end caret stays visible as the reflow finishes");
	check(!heavy->send(SCI_GETMODIFY), "the race navigation kept the heavy fixture clean");

	// Negative controls of the caret watch itself, each on a fresh race:
	// (a) a second map click while the watch is alive re-arms the ordinary
	// intent — the clicked fragment is delivered into the viewport once the
	// layout settles; (b) dragging the editor scrollbar slider while the
	// watch is alive is never pulled back to the caret; (c) switching the tab while
	// the watch is alive leaves the other tab's scroll untouched.
	ScintillaEditBase *raceEditor = nullptr;
	auto raceAgain = [&] (int pristineTab) {
		// A re-measured document rewraps faster than the race window — even
		// a width change leaves the end probe frozen before the keypress —
		// so each control race runs on its own pristine heavy copy whose
		// first wrap computation provably takes seconds, exactly like the
		// document of the first race.
		tabs->setCurrentIndex(pristineTab);
		settle(150);
		raceEditor = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
		check(raceEditor && raceEditor != heavy, "pristine heavy copy for the control race");
		if (raceEditor->send(SCI_GETWRAPMODE) == SC_WRAP_NONE)
		{
			raceEditor->setFocus();
			wrapCmd->trigger();
			settle(120);
		}
		check(raceEditor->send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "wrap enabled on the pristine race copy");
		raceEditor->setFocus();
		QTest::keyClick(raceEditor, Qt::Key_Home, Qt::ControlModifier);
		// The click must provably land on real text of the race document:
		// wait for the miniature to reattach and relayout with a bounded
		// probe, and fail outright when no genuine click target appears —
		// a silently skipped click would pass both dependent branches
		// vacuously.
		auto *surface = mapView->viewport();
		int xv = 0;
		int yv = -1;
		sptr_t pos = -1;
		const long readyMs = probeMapClickPoint(mapView, raceEditor, xv, yv, pos);
		qInfo() << "race-again map probe ready after" << readyMs << "ms";
		check(readyMs >= 0 && yv > 0 && pos >= 0 && pos < raceEditor->send(SCI_GETLENGTH),
			"real text of the race document at the race-again click point");
		QWidget *receiver = surface->childAt(QPoint(xv, yv));
		check(receiver, "visible receiving surface for the race-again click");
		QTest::mouseClick(receiver, Qt::LeftButton, Qt::NoModifier, receiver->mapFrom(surface, QPoint(xv, yv)));
		// Force a fresh full rewrap a few dozen milliseconds before the
		// keypress: the accelerated engine measures this fixture in only a few
		// hundred milliseconds, so any earlier restart — even right after the
		// activation — converges before Ctrl+End and the probe freezes for
		// reasons that have nothing to do with the race. Disabling wrap flattens
		// every measured height synchronously (WrapLines resets the document),
		// and re-enabling it starts a genuine full-document re-measurement of
		// the pristine copy. No settling after the re-enable: the keypress must
		// land while the measurement has barely begun — the in-flight proof
		// below verifies exactly that, and the first race passes with the same
		// shape (probe near the flat minimum at the keypress, moving right
		// after). A width change cannot substitute this: resizeDocks on this
		// dock does not reliably resize the editor, and re-measuring into
		// nearly identical heights freezes the probe even while a reflow runs.
		raceEditor->setFocus();
		wrapCmd->trigger();
		settle(60);
		check(raceEditor->send(SCI_GETWRAPMODE) == SC_WRAP_NONE, "wrap disabled for the fresh race rewrap");
		raceEditor->setFocus();
		wrapCmd->trigger();
		QCoreApplication::processEvents();
		check(raceEditor->send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "wrap re-enabled for the fresh race rewrap");
		raceEditor->setFocus();
		// The race must stay real in both dependent branches: the reflow must
		// be genuinely unfinished when the keypress lands. The probe is captured
		// BEFORE Ctrl+End — exactly like the first race does — because on the
		// accelerated engine essentially all measuring happens inside the
		// synchronous burst of the scroll-to-end itself: the idle wrapper does
		// not advance deep lines while the harness pumps events, and the burst
		// completes within the keypress no matter how large the fixture is.
		// Capturing after the keypress would therefore always see the converged
		// value and could never prove anything. Capturing before it proves the
		// race condition itself: heights are freshly reset by the wrap toggle
		// above (the probe sits near the flat minimum of an unmeasured
		// document), and the movement after the keypress is the reflow that the
		// Ctrl+End genuinely landed in the middle of.
		const sptr_t probeAtKey = raceEditor->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(raceEditor->send(SCI_GETLINECOUNT) - 1, 0));
		QTest::keyClick(raceEditor, Qt::Key_End, Qt::ControlModifier);
		check(raceEditor->send(SCI_GETCURRENTPOS) == raceEditor->send(SCI_GETLENGTH), "race-again Ctrl+End reached the document end");
		bool inFlight = false;
		for (int round = 0; round < 12 && !inFlight; ++round)
		{
			QTest::qWait(100);
			inFlight = raceEditor->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(raceEditor->send(SCI_GETLINECOUNT) - 1, 0)) != probeAtKey;
		}
		check(inFlight, "the wrap reflow is still in flight after the race-again Ctrl+End — the race is real");
		return pos;
	};
	// (a) second click during the live watch: the fragment must be delivered.
	// The click aims at the very top of the synchronised map zone — the
	// farthest position from the document end the zone offers — and the
	// verification is twofold so the control cannot pass vacuously: the
	// clicked fragment must become visible while the end caret must leave
	// the viewport. A live caret watch would keep pulling the end caret back
	// into view instead, so only a genuinely re-armed click intent delivers.
	{
		raceAgain(6);
		QTest::qWait(120); // the watch is now armed and ticking
		auto *surface = mapView->viewport();
		const QPoint top(qMin(50, surface->width() / 3), 3);
		const sptr_t secondPos = mapView->send(SCI_POSITIONFROMPOINT, top.x(), top.y());
		check(secondPos >= 0 && secondPos < raceEditor->send(SCI_GETLENGTH), "real text at the second click point");
		const sptr_t endPos = raceEditor->send(SCI_GETLENGTH);
		check(secondPos < endPos - 4000, "the second click target sits well before the document end");
		QWidget *receiver = surface->childAt(top);
		check(receiver, "visible receiving surface for the second click");
		QTest::mouseClick(receiver, Qt::LeftButton, Qt::NoModifier, receiver->mapFrom(surface, top));
		const bool delivered = QTest::qWaitFor([&] {
			const sptr_t y = raceEditor->send(SCI_POINTYFROMPOSITION, 0, secondPos);
			const sptr_t endY = raceEditor->send(SCI_POINTYFROMPOSITION, 0, endPos);
			return y >= 0 && y < raceEditor->viewport()->height() && (endY < 0 || endY >= raceEditor->viewport()->height());
		}, 4500);
		check(delivered, "a second map click during the caret watch still delivers its fragment");
		check(!raceEditor->send(SCI_GETMODIFY), "the pristine copy of the second-click race stayed clean");
	}
	// (b) dragging the editor scrollbar slider during the live watch: the
	// user's hand takes over and the view is never pulled back to the caret.
	// Synthetic wheel input proved unreliable in this harness (it is a no-op
	// while the caret sits at the scroll end), so this control uses a real
	// press-drag-release on the vertical scrollbar slider instead. The drag
	// must land while the reflow is genuinely in flight — a light fixture
	// settles before the drag and the control would pass vacuously — so the
	// race runs on its own pristine heavy copy like the other controls.
	{
		raceAgain(8);
		QTest::qWait(120); // the watch is now armed and ticking
		auto *bar = raceEditor->verticalScrollBar();
		check(bar && bar->isVisible(), "editor vertical scrollbar present");
		QStyleOptionSlider opt;
		opt.initFrom(bar);
		opt.orientation = bar->orientation();
		opt.minimum = bar->minimum();
		opt.maximum = bar->maximum();
		opt.sliderPosition = bar->sliderPosition();
		opt.sliderValue = bar->value();
		opt.singleStep = bar->singleStep();
		opt.pageStep = bar->pageStep();
		opt.upsideDown = false;
		const QRect slider = bar->style()->subControlRect(QStyle::CC_ScrollBar, &opt, QStyle::SC_ScrollBarSlider, bar);
		check(slider.isValid() && slider.height() > 4, "scrollbar slider has a draggable extent");
		const QPoint grab = slider.center();
		const int sbBefore = bar->value();
		QTest::mousePress(bar, Qt::LeftButton, Qt::NoModifier, grab);
		for (int step = 1; step <= 12; ++step)
		{
			const QPoint pos(grab.x(), qMax(2, grab.y() - step * slider.height()));
			QMouseEvent move(QEvent::MouseMove, pos, bar->mapToGlobal(pos), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(bar, &move);
			QTest::qWait(15);
		}
		const QPoint releasePos(grab.x(), qMax(2, grab.y() - 12 * slider.height()));
		QTest::mouseRelease(bar, Qt::LeftButton, Qt::NoModifier, releasePos);
		check(bar->value() < sbBefore, "the slider drag genuinely scrolled away from the document end");
		sptr_t dragProbeSeen = -1;
		int dragProbeCalm = 0;
		bool dragSettled = QTest::qWaitFor([&] {
			const sptr_t probe = raceEditor->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(raceEditor->send(SCI_GETLINECOUNT) - 1, 0));
			dragProbeCalm = probe == dragProbeSeen ? dragProbeCalm + 1 : 0;
			dragProbeSeen = probe;
			return dragProbeCalm >= 4;
		}, 9000);
		check(dragSettled, "the heavy-fixture reflow settles within the bounded wait after the slider drag");
		QTest::qWait(400); // a few more ticks: enough for a live watch to pull back
		const sptr_t endAfterDrag = raceEditor->send(SCI_POINTYFROMPOSITION, 0, raceEditor->send(SCI_GETLENGTH));
		check(endAfterDrag < 0 || endAfterDrag >= raceEditor->viewport()->height(),
			"scrollbar dragging during the caret watch is never pulled back to the caret");
		tabs->setCurrentIndex(5);
		settle(120);
	}
	// (c) tab switch during the live watch: the other tab never scrolls.
	{
		raceAgain(7);
		QTest::qWait(120);
		tabs->setCurrentIndex(0);
		settle(150);
		auto *plain = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
		check(plain && plain != heavy && plain != raceEditor, "switched to the plain tab during the watch");
		const sptr_t plainTop = plain->send(SCI_GETFIRSTVISIBLELINE);
		for (int round = 0; round < 8; ++round)
			QTest::qWait(100);
		check(plain->send(SCI_GETFIRSTVISIBLELINE) == plainTop, "the caret watch of the old tab never scrolls the new one");
		check(!plain->send(SCI_GETMODIFY) && !heavy->send(SCI_GETMODIFY), "both documents stayed clean through the watch scenarios");
		tabs->setCurrentIndex(5);
		settle(120);
	}
	tabs->setCurrentIndex(3);
	settle(150);

	// The editor's own scrollbar is user input too: a page step right after
	// the map click must retire the pending intent mid-reflow — the deferred
	// correction may never yank the view back to the clicked fragment. The
	// click goes onto the real vertical scrollbar widget below the slider.
	wrapped->send(SCI_LINESCROLL, 0, -wrapped->send(SCI_GETFIRSTVISIBLELINE));
	stableLayout(wrapped);
	window.resize(qMax(window.width() - 260, 480), window.height());
	sptr_t barClicked = -1;
	{
		auto *viewport = mapView->viewport();
		int xv = 0;
		int yv = -1;
		const long readyMs = probeMapClickPoint(mapView, wrapped, xv, yv, barClicked);
		qInfo() << "scrollbar-override map probe ready after" << readyMs << "ms";
		check(readyMs >= 0 && yv > 0 && barClicked >= 0 && barClicked < wrapped->send(SCI_GETLENGTH), "real text at the scrollbar-override click point");
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
	}
	auto *vbar = wrapped->verticalScrollBar();
	check(vbar && vbar->isVisible(), "the editor shows a real vertical scrollbar");
	{
		const sptr_t beforeScroll = wrapped->send(SCI_GETFIRSTVISIBLELINE);
		QTest::mouseClick(vbar, Qt::LeftButton, Qt::NoModifier, QPoint(vbar->width() / 2, vbar->height() - 3));
		settle(120);
		check(wrapped->send(SCI_GETFIRSTVISIBLELINE) != beforeScroll, "the real scrollbar click paged the editor");
	}
	// The strict proof that the deferred correction never fires after the
	// user's scrollbar input: the scroll position the page step left behind
	// stays exactly frozen through several intent ticks. Visibility of the
	// clicked fragment is NOT a valid proxy here — the synchronous click jump
	// is computed against the in-flight reflow, so the fragment can sit
	// anywhere, and one page step can legitimately bring it into view without
	// any correction firing. The non-reset criterion is stronger instead:
	// any fired correction moves the first visible line towards the fragment,
	// so a frozen scroll position proves the intent was retired — while a
	// yank-back can never slip through unnoticed, which pure visibility could
	// not even guarantee. The positive control that intents do fire within
	// this exact resize-reflow setup is the delivery scenario above.
	// The scroll position is watched across the wrap stabilization itself and
	// several ticks beyond it: the end-of-document display-line probe must
	// stop moving within the bounded wait — measured against a still-moving
	// layout the immobility would prove nothing, so the absence of
	// stabilization fails the test instead of passing silently.
	const sptr_t afterPaging = wrapped->send(SCI_GETFIRSTVISIBLELINE);
	const sptr_t lastDocLine = qMax<sptr_t>(wrapped->send(SCI_GETLINECOUNT) - 1, 0);
	sptr_t probeBefore = -1;
	int probeCalm = 0;
	bool stabilized = false;
	for (int round = 0; round < 40; ++round)
	{
		QTest::qWait(100);
		const sptr_t now = wrapped->send(SCI_GETFIRSTVISIBLELINE);
		if (now != afterPaging)
			qFatal("Document Map: scrollbar override ignored — intent yanked the scroll from %lld to %lld",
				static_cast<long long>(afterPaging), static_cast<long long>(now));
		const sptr_t probeNow = wrapped->send(SCI_VISIBLEFROMDOCLINE, lastDocLine);
		probeCalm = probeNow == probeBefore ? probeCalm + 1 : 0;
		probeBefore = probeNow;
		if (probeCalm >= 3)
		{
			stabilized = true;
			break;
		}
	}
	check(stabilized, "the wrap reflow stabilizes within the bounded wait");
	for (int round = 0; round < 4; ++round)
	{
		QTest::qWait(100); // several intent ticks pass on the settled layout
		const sptr_t now = wrapped->send(SCI_GETFIRSTVISIBLELINE);
		if (now != afterPaging)
			qFatal("Document Map: scrollbar override ignored after stabilization — intent yanked the scroll from %lld to %lld",
				static_cast<long long>(afterPaging), static_cast<long long>(now));
	}
	check(wrapped->send(SCI_GETFIRSTVISIBLELINE) == afterPaging, "scrollbar paging after the click is never reset by the intent");
	window.resize(before_resize);
	stableLayout(wrapped);

	// A pending intent must not reach into another tab: arm it, switch away
	// and prove the other editor's scroll position is untouched.
	wrapped->send(SCI_LINESCROLL, 0, -wrapped->send(SCI_GETFIRSTVISIBLELINE));
	stableLayout(wrapped);
	{
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() / 2;
		const int yv = viewport->height() * 80 / 100;
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
	}
	tabs->setCurrentIndex(0);
	settle(120);
	auto *plainTab = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(plainTab && plainTab != wrapped, "switched to the other tab with a pending intent");
	const sptr_t otherFirst = plainTab->send(SCI_GETFIRSTVISIBLELINE);
	for (int round = 0; round < 6; ++round)
		QTest::qWait(100);
	check(plainTab->send(SCI_GETFIRSTVISIBLELINE) == otherFirst, "pending intent never scrolls another tab");
	tabs->setCurrentIndex(3);
	settle(150);

	// The single huge logical line: logical-line arithmetic is vacuous here —
	// the line number is zero everywhere — so only the exact position verifies
	// anything. Positions deep inside the wrapped mass must become visible.
	tabs->setCurrentIndex(4);
	settle(150);
	auto *single = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
	check(single && single->send(SCI_GETLINECOUNT) == 1, "single-line fixture is one logical line");
	// Wrap is per editor widget in this port: the toggle of the wrap fixture
	// tab does not reach this one, so drive the live menu command again.
	single->setFocus();
	wrapCmd->trigger();
	stableLayout(single);
	check(single->send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "single-line editor wraps after the live command");
	check(mapView->send(SCI_GETWRAPMODE) != SC_WRAP_NONE, "map mirrors the single-line wrap");
	if (single->send(SCI_WRAPCOUNT, 0) <= 20)
		qFatal("Document Map: single line spans only %lld sublines", static_cast<long long>(single->send(SCI_WRAPCOUNT, 0)));
	check(single->send(SCI_WRAPCOUNT, 0) > 20, "the single line spans many sublines in the editor");
	single->setFocus();
	single->send(SCI_LINESCROLL, 0, -single->send(SCI_GETFIRSTVISIBLELINE));
	stableLayout(single);
	{
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() / 2;
		const int yv = viewport->height() * 70 / 100;
		const sptr_t clicked = mapView->send(SCI_POSITIONFROMPOINT, xv, yv);
		check(clicked > 1000, "single-line click lands deep inside the huge line");
		const sptr_t beforeY = single->send(SCI_POINTYFROMPOSITION, 0, clicked);
		check(beforeY < 0 || beforeY >= single->height(), "deep fragment outside the initial viewport");
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
		settle(140);
		const sptr_t visY = single->send(SCI_POINTYFROMPOSITION, 0, clicked);
		if (visY < 0 || visY >= single->height())
			qFatal("Document Map: single-line fragment invisible — position %lld viewport y %lld of %d",
				static_cast<long long>(clicked), static_cast<long long>(visY), single->height());
		check(visY >= 0 && visY < single->height(), "single-line clicked fragment lands in the editor viewport");
		check(!single->send(SCI_GETMODIFY), "single-line navigation never modifies");
	}

	// Toggling wrap back off is mirrored live as well.
	wrapCmd->trigger();
	settle(180);
	check(single->send(SCI_GETWRAPMODE) == SC_WRAP_NONE && mapView->send(SCI_GETWRAPMODE) == SC_WRAP_NONE,
		"open map mirrors the live unwrap");

	tabs->setCurrentIndex(0);
	settle(120);

	// Lifetime of the deferred binding: arm an intent on the wrap fixture and
	// close that very tab while the intent is still pending. The widget dies
	// through deleteLater — the intent must die with it instead of dereferencing
	// a stale pointer, and a fresh unsaved tab must accept input unaffected.
	tabs->setCurrentIndex(3);
	settle(150);
	{
		auto *viewport = mapView->viewport();
		const int xv = viewport->width() / 2;
		const int yv = viewport->height() * 80 / 100;
		QWidget *target = viewport->childAt(xv, yv);
		if (!target)
			target = viewport;
		QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(viewport, QPoint(xv, yv)));
	}
	{
		auto *closeCmd = command(window, IDM_FILE_CLOSE);
		check(closeCmd, "close command available");
		closeCmd->trigger();
	}
	for (int round = 0; round < 8; ++round)
		QTest::qWait(100); // deleteLater runs, several intent ticks pass — survival is the proof
	check(tabs->count() == 8, "the wrap fixture tab is closed");
	{
		auto *newCmd = command(window, IDM_FILE_NEW);
		check(newCmd, "new command available");
		newCmd->trigger();
		settle(150);
		auto *fresh = qobject_cast<ScintillaEditBase *>(tabs->currentWidget());
		check(fresh, "a fresh unsaved tab is active");
		fresh->setFocus();
		QTest::keyClick(fresh, Qt::Key_X);
		settle(80);
		check(fresh->send(SCI_GETMODIFY) && fresh->send(SCI_GETLENGTH) == 1, "the fresh unsaved tab accepts input after the armed editor died");
		fresh->send(SCI_UNDO); // the scratch edit reverts to the savepoint: the draft is clean and closes silently
		settle(60);
		check(!fresh->send(SCI_GETMODIFY) && fresh->send(SCI_GETLENGTH) == 0, "the undone scratch tab is clean again");
		auto *closeCmd = command(window, IDM_FILE_CLOSE);
		closeCmd->trigger();
		settle(150);
		check(tabs->count() == 8, "the scratch tab is dismissed");
	}

	dock->close();
	settle(80);
	check(!findDock() && !toggle->isChecked(), "closing the dock resets the menu checkbox");
	toggle->trigger();
	settle(90);
	check(findDock() && toggle->isChecked(), "reopened before shutdown");
	check(window.close(), "normal editor shutdown");
	std::printf("PASS document map %s %s\n", clone ? "clone" : "tabs", russian ? "russian" : "english");
}

void schedule()
{
	QTimer::singleShot(700, [] {
		for (auto *w : QApplication::topLevelWidgets())
			if (w->isVisible())
				if (auto *window = qobject_cast<QMainWindow *>(w))
				{
					exercise(*window);
					qApp->quit();
					return;
				}
		qFatal("Document Map: main window not found");
	});
	QTimer::singleShot(38000, [] {
		for (auto *w : QApplication::topLevelWidgets())
			if (w->isVisible())
				std::fprintf(stderr, "TIMEOUT-VISIBLE %s modal=%d title=%s\n", w->metaObject()->className(),
					int(w->isModal()), qobject_cast<QWidget*>(w)->windowTitle().toUtf8().constData());
		qFatal("Document Map: timeout");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
