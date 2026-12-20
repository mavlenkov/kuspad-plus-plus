// Behavioural probe of "Mute all sounds" — IDC_CHECK_MUTE_SOUNDS (6360) of
// the MISC preference page, NppGUI::_muteSounds of the original. The real
// sound entry point QApplication::beep is interposed by this preloaded
// object: the counter below proves exactly when the application would ring,
// without touching any audio session of the user.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QListWidget>
#include <QMainWindow>
#include <QSettings>
#include <QTabWidget>
#include <QTest>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTimer>
#include <QTreeWidget>
#include <cstdio>

namespace {
int beeps = 0;
}
// The interposition definition: LD_PRELOAD places this object ahead of
// libQt6Widgets in the global symbol scope, so the application-side calls
// resolve here. A versioned reference accepts an unversioned definition.
void QApplication::beep()
{
	++beeps;
}

namespace {
void check(bool passed, const char *message)
{
	if (!passed)
		qFatal("Mute sounds: %s", message);
}

QAction &action(QObject &scope, int id)
{
	for (auto *a : scope.findChildren<QAction *>())
		if (a->data().toInt() == id)
			return *a;
	qFatal("Mute sounds: missing command %d", id);
}

void command(QMainWindow &window, int id)
{
	action(window, id).trigger();
	QCoreApplication::processEvents();
}

struct Store : QSettings
{
	Store() : QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus")) { sync(); }
};

ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "a current editor exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

// The typeahead helper shared by every Windows dialog pass: types one letter
// into the row list and reports the beep count delta plus whether the
// selection moved. The modal exec of the dialog pumps the timer inside.
void typeaheadPass(QMainWindow &window, bool matchLetter, int *beepsOut, bool *movedOut)
{
	QTimer::singleShot(0, [&window, matchLetter, beepsOut, movedOut] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Windows dialog opens");
		auto *list = dialog->findChild<QTreeWidget *>();
		check(list && list->topLevelItemCount() > 0, "the dialog lists the open documents");
		QString initials;
		for (int i = 0; i < list->topLevelItemCount(); ++i)
			initials += list->topLevelItem(i)->text(0).front().toLower();
		QChar letter;
		if (matchLetter)
		{
			// The first letter of a row that is not selected now — the
			// typeahead then provably moves the selection onto a match.
			bool found = false;
			for (int i = 0; i < list->topLevelItemCount() && !found; ++i)
				if (!list->topLevelItem(i)->isSelected())
				{
					letter = list->topLevelItem(i)->text(0).front().toLower();
					found = true;
				}
			check(found, "an unselected row exists for the matching typeahead");
		}
		else
		{
			letter = QLatin1Char('z');
			for (const QChar candidate : QStringLiteral("zqxjkvw"))
				if (!initials.contains(candidate))
				{
					letter = candidate;
					break;
				}
			check(!initials.contains(letter), "a non-matching typeahead letter exists");
		}
		auto *before = list->currentItem();
		list->setFocus();
		QCoreApplication::processEvents();
		const int ring = beeps;
		QTest::keyClick(list, letter.toLatin1());
		QCoreApplication::processEvents();
		*beepsOut = beeps - ring;
		*movedOut = list->currentItem() != before;
		dialog->accept();
	});
	command(window, IDM_WINDOW_WINDOWS);
	QCoreApplication::processEvents();
}

// Trigger every audible path once, filling deltas in the order: text
// direction no-op, change-history navigation miss (both directions at once),
// Windows dialog typeahead miss.
void probeAllPaths(QMainWindow &window, int deltas[3])
{
	// NppCommands.cpp IDM_EDIT_RTL of the original: re-selecting the ACTIVE
	// direction is a no-op with an audible hint — the first trigger only
	// switches, so the pair rings exactly once. Start from a known LTR
	// state: an unconditional LTR trigger either switches back (silent) or
	// is itself a no-op — either way outside the measured window.
	command(window, IDM_EDIT_LTR);
	const int ringBefore = beeps;
	command(window, IDM_EDIT_RTL);
	command(window, IDM_EDIT_RTL);
	QCoreApplication::processEvents();
	deltas[0] = beeps - ringBefore;
	// Notepad_plus.cpp changedHistoryGoTo: a document without any changed
	// line has nowhere to jump — the original beeps MB_ICONEXCLAMATION.
	check(action(window, IDM_SEARCH_CHANGED_NEXT).isEnabled(), "change-history navigation is live in the default margins state");
	const int navBefore = beeps;
	command(window, IDM_SEARCH_CHANGED_NEXT);
	command(window, IDM_SEARCH_CHANGED_PREV);
	QCoreApplication::processEvents();
	deltas[1] = beeps - navBefore;
	bool moved = false;
	typeaheadPass(window, false, &deltas[2], &moved);
	check(!moved, "a missing typeahead letter never moves the selection");
}

void pass(const char *message)
{
	std::printf("PASS %s\n", message);
	std::fflush(stdout);
	std::exit(0);
}

// The MISC page checkbox: exact captions of the original catalog, position
// above the encoding autodetection box of preference.rc, factory default
// unchecked, immediate persistence both ways.
void stageUi(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	QTimer::singleShot(0, [russian] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *mute = dialog->findChild<QCheckBox *>("muteSounds");
		auto *detect = dialog->findChild<QCheckBox *>("detectEncoding");
		check(mute && detect, "the mute checkbox sits on the MISC page next to the encoding detection");
		check(mute->text() == (russian ? QStringLiteral("Отключить все звуки") : QStringLiteral("Mute all sounds")),
			"checkbox caption matches the original catalog");
		check(mute->y() < detect->y(), "the box sits above Autodetect character encoding like preference.rc");
		check(!mute->isChecked(), "factory default is unchecked like NppGUI::_muteSounds");
		mute->setChecked(true);
		check(Store().value(QStringLiteral("MuteSounds")).toBool(), "checking persists immediately");
		mute->setChecked(false);
		check(!Store().value(QStringLiteral("MuteSounds")).toBool(), "unchecking persists immediately");
		dialog->accept();
		pass(russian ? "RU подпись MISC, позиция, дефолт, немедленная персистентность" :
			"EN MISC checkbox caption, position, factory default, immediate persistence both ways");
	});
	command(window, IDM_SETTING_PREFERENCE);
}

void toggleMute(QMainWindow &window, bool on)
{
	QTimer::singleShot(0, [on] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens for the live toggle");
		auto *categories = dialog->findChild<QListWidget *>();
		categories->setCurrentRow(categories->count() - 1);
		QCoreApplication::processEvents();
		auto *mute = dialog->findChild<QCheckBox *>("muteSounds");
		check(mute, "the mute checkbox exists");
		mute->setChecked(on);
		dialog->accept();
	});
	command(window, IDM_SETTING_PREFERENCE);
	QCoreApplication::processEvents();
	check(Store().value(QStringLiteral("MuteSounds")).toBool() == on, "the live toggle persisted");
}

// --- FSNotFound of the find dialog -----------------------------------------
// FindReplaceDlg.cpp of the original: an interactive find/replace missing
// the text, an invalid regular expression in any interactive operation or a
// read-only replace target is the FSNotFound status — exactly one beep,
// unless muted, plus a window flash that stays visual even while muted.
// Successful wraps, the bulk counts, Find All, Mark All, a replace that did
// find and the incremental passes never ring.

void resetEditor(ScintillaEditBase &page, const QByteArray &bytes)
{
	page.send(SCI_SETUNDOCOLLECTION, 0);
	page.send(SCI_CLEARALL);
	if (!bytes.isEmpty())
		page.sends(SCI_ADDTEXT, bytes.size(), bytes.constData());
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.send(SCI_SETUNDOCOLLECTION, 1);
	page.send(SCI_SETSEL, 0, 0);
	QCoreApplication::processEvents();
}

void settle(int ms = 100)
{
	QTest::qWait(ms);
	QCoreApplication::processEvents();
}

QDialog *findDialogOf(QMainWindow &window)
{
	return window.findChild<QDialog *>(QStringLiteral("findDialog"));
}

void openFind(QMainWindow &window)
{
	if (auto *existing = findDialogOf(window); existing && existing->isVisible())
		return;
	command(window, IDM_SEARCH_FIND);
	settle();
	check(findDialogOf(window) && findDialogOf(window)->isVisible(), "the find dialog opens");
}

void closeFind(QMainWindow &window)
{
	if (auto *dialog = findDialogOf(window); dialog && dialog->isVisible())
	{
		dialog->close();
		settle();
	}
}

template <typename T>
T &findControl(QWidget &root, const char *name)
{
	auto *item = root.findChild<T *>(name);
	check(item, qPrintable(QStringLiteral("find control %1 exists").arg(name)));
	return *item;
}

// Types the pattern into the find field, clicks the dialog button and
// returns the exact number of application beeps the operation produced.
int clickSearch(QDialog &dialog, const QString &pattern, const char *button)
{
	findControl<QComboBox>(dialog, "findWhat").setEditText(pattern);
	QCoreApplication::processEvents();
	const int ring = beeps;
	findControl<QPushButton>(dialog, button).click();
	settle();
	return beeps - ring;
}

QString findStatusText(QDialog &dialog)
{
	return findControl<QLabel>(dialog, "findStatus").text();
}

QByteArray docContents(ScintillaEditBase &page)
{
	return {reinterpret_cast<const char *>(page.send(SCI_GETCHARACTERPOINTER)), page.send(SCI_GETLENGTH)};
}

// F3 of the original without the dialog: the last interactive pattern is
// repeated in either direction — a miss rings exactly once.
int repeatMiss(QMainWindow &window, int id)
{
	const int ring = beeps;
	command(window, id);
	settle();
	return beeps - ring;
}

void stageFind(QMainWindow &window)
{
	auto &page = editor(window);
	resetEditor(page, "alpha beta gamma\nalpha beta delta\n");

	// The Ctrl+F path of the acceptance: absent text, Find Next — exactly one
	// beep unmuted, the visible cannot-find status appears, nothing changes.
	openFind(window);
	auto *dialog = findDialogOf(window);
	auto *focusBefore = QApplication::focusWidget();
	check(clickSearch(*dialog, QStringLiteral("absent123"), "findNext") == 1, "unmuted: a missed Find Next rings exactly once");
	check(!findStatusText(*dialog).isEmpty(), "the visible cannot-find status is shown");
	check(!page.send(SCI_GETMODIFY), "the missed search never modifies the document");
	check(QApplication::focusWidget() == focusBefore, "the FSNotFound attention request never steals the focus");

	// Count, Find All and Mark All are FSMessage-class bulk operations of the
	// original — even zero matches produce only their counted status.
	check(clickSearch(*dialog, QStringLiteral("absent123"), "countAll") == 0, "count of zero matches never rings");
	check(!findStatusText(*dialog).isEmpty(), "count still shows its zero-matches status");
	check(clickSearch(*dialog, QStringLiteral("absent123"), "findAllCurrent") == 0, "Find All without matches never rings");
	check(clickSearch(*dialog, QStringLiteral("absent123"), "markAll") == 0, "Mark All without matches never rings");

	// An invalid regular expression is FSNotFound in every interactive
	// operation of the original — it rings once per operation.
	findControl<QRadioButton>(*dialog, "searchModeRegex").setChecked(true);
	check(clickSearch(*dialog, QStringLiteral("["), "findNext") == 1, "unmuted: an invalid regex rings once on Find Next");
	check(clickSearch(*dialog, QStringLiteral("["), "countAll") == 1, "unmuted: an invalid regex rings once on Count too");
	// Notepad_plus.cpp:2480/2554 of the original: both Find All commands check
	// the invalid expression after the scan — exactly one ring per operation.
	check(clickSearch(*dialog, QStringLiteral("["), "findAllCurrent") == 1, "unmuted: an invalid regex rings once on Find All in the current document");
	check(clickSearch(*dialog, QStringLiteral("["), "findAllOpened") == 1, "unmuted: an invalid regex rings once on Find All in the opened documents");
	check(!findStatusText(*dialog).isEmpty(), "the invalid-regex status of Find All is visible");
	// Notepad_plus.cpp:2386-2389/2174-2179 of the original: the file scans report
	// the invalid expression through the very same setStatusbarMessageWithRegExprErr
	// — exactly one ring per operation, never one per file.
	findControl<QComboBox>(*dialog, "findDirectory").setEditText(QStringLiteral("."));
	findControl<QComboBox>(*dialog, "findFilters").setEditText(QStringLiteral("*.txt"));
	QCoreApplication::processEvents();
	check(clickSearch(*dialog, QStringLiteral("["), "findFilesAll") == 1, "unmuted: an invalid regex rings once on Find in Files");
	QTimer confirm;
	confirm.setInterval(60);
	QObject::connect(&confirm, &QTimer::timeout, [&confirm] {
		if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
			if (box->objectName() == QLatin1String("replaceInFilesConfirm"))
			{
				box->button(QMessageBox::Ok)->click();
				confirm.stop();
			}
	});
	confirm.start();
	const int replaceRing = clickSearch(*dialog, QStringLiteral("["), "replaceInFiles");
	confirm.stop();
	check(replaceRing == 1, "unmuted: an invalid regex rings once on Replace in Files");
	findControl<QRadioButton>(*dialog, "searchModeNormal").setChecked(true);

	// A replace missing its text rings once; a replace that did replace but
	// finds no next occurrence is the FSMessage class of the original.
	check(clickSearch(*dialog, QStringLiteral("absent123"), "replaceOne") == 1, "unmuted: a missed replace rings exactly once");
	resetEditor(page, "betaone x");
	page.send(SCI_SETSEL, 0, 7);
	findControl<QComboBox>(*dialog, "replaceWith").setEditText(QStringLiteral("zzz"));
	const int ring = beeps;
	findControl<QComboBox>(*dialog, "findWhat").setEditText(QStringLiteral("betaone"));
	QCoreApplication::processEvents();
	findControl<QPushButton>(*dialog, "replaceOne").click();
	settle();
	check(beeps - ring == 0, "replaced-but-no-next is the FSMessage class — silent");
	check(docContents(page) == "zzz x", "the replacement itself happened");
	check(!findStatusText(*dialog).isEmpty(), "the replace status is still shown");
	page.send(SCI_UNDO);
	QCoreApplication::processEvents();
	check(docContents(page) == "betaone x", "undo restores the replaced bytes exactly");

	// A successful wrap is FSEndReached of the original — it finds, it shows
	// its wrap status, but it never rings.
	resetEditor(page, "alpha beta\nalpha end\n");
	page.send(SCI_SETSEL, 15, 15);
	auto &wrap = findControl<QCheckBox>(*dialog, "wrapAround");
	if (!wrap.isChecked())
		wrap.setChecked(true);
	check(clickSearch(*dialog, QStringLiteral("alpha"), "findNext") == 0, "a successful wrap never rings");
	check(page.send(SCI_GETSELECTIONSTART) == 0, "the wrapped search really found the first occurrence");
	check(!findStatusText(*dialog).isEmpty(), "the wrap status is shown");

	// F3/Shift+F3 with the dialog closed: the last interactive pattern is
	// repeated in either direction — a miss rings exactly once. Seed the
	// missing pattern through the real dialog field first.
	resetEditor(page, "alpha beta\nalpha end\n");
	check(clickSearch(*dialog, QStringLiteral("zzabsent"), "findNext") == 1, "seeding the missing F3 pattern rings once");
	closeFind(window);
	check(repeatMiss(window, IDM_SEARCH_FINDNEXT) == 1, "dialog closed: F3 repeating the absent pattern rings once");
	check(repeatMiss(window, IDM_SEARCH_FINDPREV) == 1, "dialog closed: Shift+F3 backward miss rings once");
	// A pattern that exists: the wrap then finds instead of ringing.
	openFind(window);
	dialog = findDialogOf(window);
	clickSearch(*dialog, QStringLiteral("alpha"), "findNext");
	closeFind(window);
	resetEditor(page, "alpha beta gamma\nalpha beta delta\n");
	page.send(SCI_SETSEL, 30, 30);
	const int wrapRing = beeps;
	command(window, IDM_SEARCH_FINDNEXT);
	settle();
	// alpha is absent from position 30 forward, so this either wraps and
	// finds — silent — or misses, which must not happen with wrap enabled.
	check(beeps - wrapRing == 0, "a successful wrapped F3 never rings");
	check(page.send(SCI_GETSELECTIONSTART) == 0, "the wrapped F3 found the first occurrence");

	// The incremental bar of the original never triggers messages at all —
	// typing a missing text letter by letter stays completely silent.
	resetEditor(page, "alpha beta gamma\n");
	command(window, IDM_SEARCH_FINDINCREMENT);
	settle();
	auto *field = qobject_cast<QLineEdit *>(QApplication::focusWidget());
	check(field, "the incremental bar field takes the focus");
	const int incRing = beeps;
	QTest::keyClicks(field, QStringLiteral("zzabsent"));
	settle();
	check(beeps - incRing == 0, "incremental typing of a missing text never rings");
	QTest::keyClick(field, Qt::Key_Escape);
	settle();

	// Macro playback of the original replays the saved find through the same
	// dialog commands — an FSNotFound outcome rings there exactly like the
	// interactive operation it replays. Record one F3 miss, then measure the
	// playback alone.
	resetEditor(page, "alpha beta gamma\n");
	// Record through the real dialog button: exactly this path writes the
	// type-3 parameter sequence of saveInMacro — its playback executes the
	// search step and rings once, like the original.
	openFind(window);
	command(window, IDM_MACRO_STARTRECORDINGMACRO);
	settle(60);
	check(clickSearch(*findDialogOf(window), QStringLiteral("zzmacromiss"), "findNext") == 1, "recording: the interactive miss rings once");
	closeFind(window);
	command(window, IDM_MACRO_STOPRECORDINGMACRO);
	settle(60);
	const int playbackRing = beeps;
	std::printf("FACT playback enabled=%d\n", int(action(window, IDM_MACRO_PLAYBACKRECORDEDMACRO).isEnabled()));
	std::fflush(stdout);
	command(window, IDM_MACRO_PLAYBACKRECORDEDMACRO);
	settle();
	std::printf("FACT playback delta=%d\n", beeps - playbackRing);
	std::fflush(stdout);
	check(beeps - playbackRing == 1, "macro playback of a missing find rings exactly once like the original");

	// Live-mute: the same paths go silent at once while the statuses and the
	// operations themselves keep working exactly.
	toggleMute(window, true);
	openFind(window);
	dialog = findDialogOf(window);
	check(clickSearch(*dialog, QStringLiteral("absent123"), "findNext") == 0, "muted: the missed Find Next is silent");
	check(!findStatusText(*dialog).isEmpty(), "muted: the visible status is NOT suppressed with the sound");
	findControl<QRadioButton>(*dialog, "searchModeRegex").setChecked(true);
	check(clickSearch(*dialog, QStringLiteral("["), "findNext") == 0, "muted: the invalid regex is silent");
	check(clickSearch(*dialog, QStringLiteral("["), "findAllCurrent") == 0, "muted: the Find All invalid regex is silent");
	// The directory and filter survive the dialog reuse — re-seeded explicitly so
	// the scan really reaches a non-empty file and the silence means muting.
	findControl<QComboBox>(*dialog, "findDirectory").setEditText(QStringLiteral("."));
	findControl<QComboBox>(*dialog, "findFilters").setEditText(QStringLiteral("*.txt"));
	QCoreApplication::processEvents();
	check(clickSearch(*dialog, QStringLiteral("["), "findFilesAll") == 0, "muted: the Find in Files invalid regex is silent");
	check(!findStatusText(*dialog).isEmpty(), "muted: the Find All invalid-regex status is still visible");
	findControl<QRadioButton>(*dialog, "searchModeNormal").setChecked(true);
	clickSearch(*dialog, QStringLiteral("zzabsent"), "findNext");
	closeFind(window);
	check(repeatMiss(window, IDM_SEARCH_FINDNEXT) == 0, "muted: the F3 miss is silent");
	openFind(window);
	clickSearch(*findDialogOf(window), QStringLiteral("alpha"), "findNext");
	closeFind(window);
	resetEditor(page, "alpha beta gamma\n");
	page.send(SCI_SETSEL, 13, 13);
	const int mutedWrap = beeps;
	command(window, IDM_SEARCH_FINDNEXT);
	settle();
	check(beeps - mutedWrap == 0, "muted: the successful wrap stays silent");
	check(page.send(SCI_GETSELECTIONSTART) == 0, "muted: the wrap still finds — the operation is not suppressed");
	toggleMute(window, false);

	pass("FSNotFound rings exactly once per miss/invalid-regex, wraps and bulk operations never ring, incremental silent, live mute silences all while statuses and operations survive");
}

// Factory-default profile: every audible path rings; the live toggle through
// the real preferences checkbox silences them all at once and unmuting
// returns the sound — while every operation itself keeps working exactly.
void stageBehave(QMainWindow &window)
{
	auto &page = editor(window);
	int deltas[3] = {0, 0, 0};
	probeAllPaths(window, deltas);
	check(deltas[0] == 1, "unmuted by default: the direction no-op rings exactly once");
	check(deltas[1] == 2, "unmuted by default: both navigation misses ring");
	check(deltas[2] == 1, "unmuted by default: the typeahead miss rings exactly once");
	check(!page.send(SCI_GETMODIFY), "the probing never modified the document");

	toggleMute(window, true);
	int muted[3] = {0, 0, 0};
	probeAllPaths(window, muted);
	std::printf("FACT muted deltas dir=%d nav=%d typeahead=%d\n", muted[0], muted[1], muted[2]);
	std::fflush(stdout);
	check(muted[0] == 0 && muted[1] == 0 && muted[2] == 0,
		"live-muted: none of the paths rings any more");
	// The silenced operations still run: typeahead matching a row moves the
	// selection exactly like unmuted — only the bell is gone.
	int ring = -1;
	bool moved = false;
	typeaheadPass(window, true, &ring, &moved);
	check(ring == 0, "a matching typeahead stays silent while muted");
	check(moved, "a matching typeahead still moves the selection while muted — the operation is not suppressed");
	check(action(window, IDM_EDIT_RTL).isEnabled(), "the direction command stays available while muted");

	toggleMute(window, false);
	int unmuted[3] = {0, 0, 0};
	probeAllPaths(window, unmuted);
	std::printf("FACT unmuted deltas dir=%d nav=%d typeahead=%d total=%d\n", unmuted[0], unmuted[1], unmuted[2], beeps);
	std::fflush(stdout);
	check(unmuted[0] == 1, "unmuted again: the direction no-op rings");
	check(unmuted[1] == 2, "unmuted again: the navigation misses ring");
	check(unmuted[2] == 1, "unmuted again: the typeahead miss rings");
	check(!page.send(SCI_GETMODIFY), "the document is still unmodified after the whole cycle");
	pass("default rings, live muting silences every path, matching typeahead unaffected, unmuting returns the sound");
}

// MuteSounds=true seeded into the profile before launch: silence from the
// very start without any interaction — persistence across a restart.
void stageRestart(QMainWindow &window)
{
	check(Store().value(QStringLiteral("MuteSounds")).toBool(), "the seeded profile reads muted");
	int deltas[3] = {0, 0, 0};
	probeAllPaths(window, deltas);
	check(deltas[0] == 0 && deltas[1] == 0 && deltas[2] == 0, "the seeded muted profile is silent on every path");
	pass("restart persistence: seeded mute silences all paths without interaction");
}

// Corrupted content falls back to the factory default — unmuted — exactly
// like getBoolAttribute of the original refusing anything but a clean yes/no.
void stageCorrupt(QMainWindow &window)
{
	check(Store().value(QStringLiteral("MuteSounds")).toString() == QStringLiteral("garbage"), "the corrupted seed is really in the profile");
	int deltas[3] = {0, 0, 0};
	probeAllPaths(window, deltas);
	check(deltas[0] == 1 && deltas[1] == 2 && deltas[2] == 1,
		"corrupted value: the application does not guess — every path rings like the unmuted default");
	pass("corrupted ini content falls back to unmuted without a crash");
}

void verify()
{
	QMainWindow *w = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			w = main;
	check(w, "application window exists");
	auto *tabs = w->findChild<QTabWidget *>("mainDocumentTabs");
	check(tabs && tabs->currentWidget(), "a document is open");
	const auto stage = qEnvironmentVariable("PREVIEW_MUTE_STAGE");
	if (stage == "find")
		stageFind(*w);
	else if (stage == "ui")
		stageUi(*w);
	else if (stage == "behave")
		stageBehave(*w);
	else if (stage == "restart")
		stageRestart(*w);
	else if (stage == "corrupt")
		stageCorrupt(*w);
	else
		qFatal("Mute sounds: unknown stage");
}
void schedule() { QTimer::singleShot(0, verify); }
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
