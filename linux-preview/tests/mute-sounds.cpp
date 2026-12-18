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
	if (stage == "ui")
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
