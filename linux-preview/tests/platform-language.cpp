#include "../ui-language.h"
#include <unistd.h>
#include "menuCmdID.h"
#include "ScintillaEditBase.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QListWidget>
#include <QJsonArray>
#include <QKeyEvent>
#include <QLibraryInfo>
#include <QMainWindow>
#include <QMenuBar>
#include <QCheckBox>
#include <QMessageBox>
#include <QPluginLoader>
#include <QPointer>
#include <QPushButton>
#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QAbstractItemView>
#include <QTabWidget>
#include <QTimer>
#include <QTest>
#include <QLineEdit>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <cstdio>

namespace {
bool hasKdeTranslations()
{
	const QDir plugins(QLibraryInfo::path(QLibraryInfo::PluginsPath) + "/platformthemes");
	for (const auto &file : plugins.entryInfoList(QDir::Files))
	{
		const auto metadata = QPluginLoader(file.absoluteFilePath()).metaData().value("MetaData").toObject();
		if (metadata.value("Keys").toArray().contains("kde"))
			return !QStandardPaths::locate(QStandardPaths::GenericDataLocation, "locale/ru/LC_MESSAGES/kwidgetsaddons6_qt.qm").isEmpty()
				&& !QStandardPaths::locate(QStandardPaths::GenericDataLocation, "locale/ru/LC_MESSAGES/kio6.mo").isEmpty();
	}
	return false;
}

void verifyDirtyReload()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window || !window->windowFilePath().endsWith("/second.txt"))
		qFatal("The named file for the reload test is missing");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	const QByteArray edit("unsaved through Enter");
	page->sends(SCI_APPENDTEXT, edit.size(), edit.constData());
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_RELOAD && action->isEnabled())
		{
			QTimer::singleShot(30, [] {
				auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				QPointer<QWidget> focus = QApplication::focusWidget();
				if (!message || !focus || (focus != message && !message->isAncestorOf(focus)))
					qFatal("Keyboard focus did not reach the reload question");
				QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
				QApplication::sendEvent(focus, &press);
				QKeyEvent release(QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier);
				if (focus)
					QApplication::sendEvent(focus, &release);
			});
			action->trigger();
			const QByteArray text(reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER)), page->send(SCI_GETLENGTH));
			if (text != edit || !page->send(SCI_GETMODIFY) || !window->isWindowModified())
				qFatal("Enter in KDE's reload question discarded the unsaved edit");
			page->send(SCI_UNDO);
			return;
		}
	qFatal("File > Reload is unavailable");
}

QStringList kdeButtons()
{
	for (auto *top : QApplication::topLevelWidgets())
		if (top->isVisible())
			for (auto *part : top->findChildren<QWidget *>())
				if (part->inherits("KFileWidget"))
				{
					QStringList buttons;
					for (auto *button : top->findChildren<QPushButton *>())
						if (button->isVisible())
							buttons.append(NppUiLanguage::plainCaption(button->text()));
					return buttons;
				}
	return {};
}

// Live-switch investigation: the chooser is opened once in the startup
// language, closed, the interface language is switched through the real
// Preferences combo and a NEW chooser is opened — the buttons show whether
// KDE's in-process translation catalogs follow the process-language chain
// or were cached at first use.
void verifyLiveSwitch()
{
	const bool afterOpen = qgetenv("PREVIEW_PLATFORM_LIVE") == "after-open";
	if (afterOpen)
	{
		QFileDialog first;
		first.open();
		QApplication::processEvents();
		const QStringList before = kdeButtons();
		if (before.isEmpty())
			qFatal("The first native KDE chooser did not display a KFileWidget");
		if (!before.contains(QStringLiteral("Open")) || !before.contains(QStringLiteral("Cancel")))
			qFatal("The pre-switch native KDE chooser is not in the startup English: %s", qPrintable(before.join(", ")));
		first.reject();
		QApplication::processEvents();
	}

	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window)
		qFatal("Missing editor window for the live switch");
	QAction *preference = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_SETTING_PREFERENCE && action->isEnabled())
			preference = action;
	if (!preference)
		qFatal("Settings > Preferences unavailable");
	// The timer is armed before the trigger: the modal dialog does not return.
	QTimer::singleShot(100, [window] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		if (!dialog)
			qFatal("Preferences did not open for the live switch");
		dialog->findChild<QListWidget *>()->setCurrentRow(0);
		auto *combo = dialog->findChild<QComboBox *>("uiLanguage");
		if (!combo)
			qFatal("language selector missing");
		const int index = combo->findData(QStringLiteral("russian"));
		if (index < 0)
			qFatal("russian not selectable");
		// The probe runs share one HOME: an earlier run may have persisted the
		// target language already, and setCurrentIndex stays silent when the
		// value does not change. Switch away first, then to the target — the
		// rebuild replaces the combo, so it is re-fetched in between.
		if (combo->currentData().toString() == QStringLiteral("russian"))
		{
			const int english = combo->findData(QStringLiteral("english"));
			if (english < 0)
				qFatal("english not selectable for the pre-switch");
			combo->setCurrentIndex(english);
			QApplication::processEvents();
			combo = dialog->findChild<QComboBox *>("uiLanguage");
			if (!combo)
				qFatal("language selector missing after the rebuild");
		}
		combo->setCurrentIndex(combo->findData(QStringLiteral("russian")));
		QApplication::processEvents();
		if (window->menuBar()->actions().first()->text() != QStringLiteral("&Файл"))
			qFatal("live switch did not retranslate the menu bar: [%s] catalog [%s] combo-data [%s] idx %d",
				qPrintable(window->menuBar()->actions().first()->text()), qPrintable(NppUiLanguage::catalog().id),
				qPrintable(combo->currentData().toString()), combo->currentIndex());
		dialog->accept();
		QTimer::singleShot(150, [] {
			QFileDialog second;
			second.open();
			QApplication::processEvents();
			const QStringList after = kdeButtons();
			if (after.isEmpty())
				qFatal("The post-switch native KDE chooser did not display a KFileWidget");
			// The live switch must reach the KDE platform surface completely:
			// the kio file-widget strings and the kwidgetsaddons standard
			// buttons of the chooser, plus the standard buttons of a new
			// QMessageBox — all in Russian now.
			if (!after.contains(QStringLiteral("Открыть")))
				qFatal("The kio catalog did not follow the live switch: %s", qPrintable(after.join(", ")));
			if (!after.contains(QStringLiteral("Отмена")))
				qFatal("The KDE standard buttons did not follow the live switch: %s", qPrintable(after.join(", ")));
			QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel);
			if (NppUiLanguage::plainCaption(box.button(QMessageBox::Cancel)->text()) != QStringLiteral("Отмена"))
				qFatal("QMessageBox standard Cancel after EN->RU: %s", qPrintable(box.button(QMessageBox::Cancel)->text()));
			second.reject();
			QApplication::processEvents();
			std::printf("PASS live EN->RU switch on KDE: chooser and QMessageBox buttons in Russian (%s)\n", qPrintable(after.join(", ")));

			// The reverse RU->EN switch through the same Preferences path: no
			// Russian may shine through on either surface afterwards.
			QMainWindow *window = nullptr;
			for (auto *top : QApplication::topLevelWidgets())
				if (auto *main = qobject_cast<QMainWindow *>(top))
					window = main;
			QAction *preference = nullptr;
			for (auto *action : window->findChildren<QAction *>())
				if (action->data().toInt() == IDM_SETTING_PREFERENCE && action->isEnabled())
					preference = action;
			QTimer::singleShot(100, [window] {
				auto *back = qobject_cast<QDialog *>(QApplication::activeModalWidget());
				if (!back)
					qFatal("Preferences did not reopen for the reverse switch");
				back->findChild<QListWidget *>()->setCurrentRow(0);
				auto *combo = back->findChild<QComboBox *>("uiLanguage");
				if (!combo)
					qFatal("language selector missing for the reverse switch");
				const int english = combo->findData(QStringLiteral("english"));
				if (english < 0)
					qFatal("english not selectable for the reverse switch");
				combo->setCurrentIndex(english);
				QApplication::processEvents();
				if (window->menuBar()->actions().first()->text() != QStringLiteral("&File"))
					qFatal("reverse switch did not retranslate the menu bar: %s", qPrintable(window->menuBar()->actions().first()->text()));
				back->accept();
				QTimer::singleShot(150, [] {
					QFileDialog third;
					third.open();
					QApplication::processEvents();
					const QStringList reverted = kdeButtons();
					if (reverted.isEmpty())
						qFatal("The post-reverse native KDE chooser did not display a KFileWidget");
					if (!reverted.contains(QStringLiteral("Cancel")) || !reverted.contains(QStringLiteral("Open")))
						qFatal("Russian shines through after RU->EN in the chooser: %s", qPrintable(reverted.join(", ")));
					for (const auto &button : reverted)
						if (button.contains(QStringLiteral("Отмена")) || button.contains(QStringLiteral("Открыть")))
							qFatal("Russian button survives RU->EN: %s", qPrintable(reverted.join(", ")));
					QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel);
					if (NppUiLanguage::plainCaption(box.button(QMessageBox::Cancel)->text()) != QStringLiteral("Cancel"))
						qFatal("QMessageBox standard Cancel after RU->EN: %s", qPrintable(box.button(QMessageBox::Cancel)->text()));
					std::printf("PASS live RU->EN switch on KDE: chooser and QMessageBox buttons back in English (%s)\n", qPrintable(reverted.join(", ")));
					third.reject();
					qApp->quit();
				});
			});
			preference->trigger();
		});
	});
	preference->trigger();
}

// Stage 141 on the NATIVE KDE dialog: Shift at the confirming click of
// Save a Copy As opens and activates the written copy — the same gesture
// The one live-host picker of every scenario of this probe: KDE keeps the
// platform dialogs of earlier picks around — even VISIBLE ones — so a blind
// first-visible scan can land in a finished zombie whose buttons click into
// nothing. The dialog of the current pick is the active modal host first,
// the active window second, any visible host only last.
static QWidget *pickLiveKFileWidget()
{
	QWidget *visible = nullptr;
	QWidget *active = nullptr;
	QWidget *modal = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
	{
		if (!top->isVisible())
			continue;
		for (auto *part : top->findChildren<QWidget *>())
			if (part->inherits("KFileWidget") && part->isVisible())
			{
				if (!visible)
					visible = part;
				if (top->isActiveWindow() && !active)
					active = part;
				if (top == QApplication::activeModalWidget())
					modal = part;
			}
	}
	if (modal)
		return modal;
	if (active)
		return active;
	return visible;
}

// The one real-presentation readiness of a clickable dialog window: every
// proven silent-loss click landed while the window handle was not exposed
// yet and no active modal widget existed at all — the success state is an
// exposed window that is the active modal widget; the active-window flag
// itself is irrelevant. Offscreen knows no exposure at all.
static bool probeWindowReady(QWidget *w)
{
	if (!w)
		return false;
	if (qApp->platformName() == QStringLiteral("offscreen"))
		return true;
	auto *handle = w->windowHandle();
	if (!handle || !handle->isExposed())
		return false;
	return QApplication::activeModalWidget() == w;
}

// through the real KFileWidget, native dialogs stay enabled.
void verifyCopyOpen()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window || !window->windowFilePath().endsWith("/second.txt"))
		qFatal("copyopen: the named source file is missing");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	auto *page = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	const QByteArray edit("kde copy shift\n");
	page->sends(SCI_APPENDTEXT, edit.size(), edit.constData());
	QApplication::processEvents();
	const QByteArray modified(reinterpret_cast<const char *>(page->send(SCI_GETCHARACTERPOINTER)), page->send(SCI_GETLENGTH));

	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("copyopen: File > Save a Copy As unavailable");

	const bool ru = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	auto *state = new int(0);           // 0: race-negative armed, 1: positive armed, 2: done
	auto *confirms = new int(0);
	auto *errors = new QStringList();
	auto *tooltipSeen = new bool(false);
	auto *settle = new int(0);
	const QString raceTarget = QDir::current().absoluteFilePath(QStringLiteral("kderace.txt"));
	const QString copyTarget = QDir::current().absoluteFilePath(QStringLiteral("kde-copy.txt"));
	const QString appendBare = QStringLiteral("kdeappend");
	{
		QFile seed(raceTarget);
		if (!seed.open(QIODevice::WriteOnly) || seed.write("KEEP\n") != 5)
			qFatal("copyopen: cannot seed the race target");
	}
	{
		QFile seed(copyTarget);
		if (!seed.open(QIODevice::WriteOnly) || seed.write("KEEP2\n") != 6)
			qFatal("copyopen: cannot seed the copy target");
	}

	// One watcher for everything: drives the KFileWidget of each scenario,
	// answers the ONE overwrite question of the product — swapping the target
	// through QSaveFile before answering in the race scenario — and records
	// the refusal. The native dialog stays enabled throughout.
	auto *driver = new QTimer(qApp);
	QObject::connect(driver, &QTimer::timeout, [driver, state, confirms, errors, tooltipSeen, settle, raceTarget, copyTarget, appendBare, window, copyAs, ru] {
		static int tick = 0;
		++tick;
		bool anyKfile = false;
		for (auto *top2 : QApplication::topLevelWidgets())
			for (auto *part : top2->findChildren<QWidget *>())
				if (part->inherits("KFileWidget"))
					anyKfile = true;
		if (tick % 12 == 1)
		{
			int fdialogs = 0, fvisible = 0;
			for (auto *w : QApplication::topLevelWidgets())
				if (qobject_cast<QFileDialog *>(w))
				{
					++fdialogs;
					if (w->isVisible())
						++fvisible;
				}
			QStringList tops;
			for (auto *w : QApplication::topLevelWidgets())
				if (w->isVisible())
					tops.append(QString::number((quintptr)w, 16).right(6) + QLatin1Char('/') + QLatin1String(w->metaObject()->className()));
			std::fprintf(stderr, "FACT kde tick state=%d anyKfile=%d modal=%s fdialogs=%d fvisible=%d tops=[%s]\n", *state, (int)anyKfile,
				QApplication::activeModalWidget() ? QApplication::activeModalWidget()->metaObject()->className() : "none",
				fdialogs, fvisible, qPrintable(tops.join(QStringLiteral(" ")).left(150)));
		}
		for (auto *top : QApplication::topLevelWidgets())
		{
			if (!top->isVisible())
				continue;
			// The overwrite control of the product: one question, exactly.
			if (auto *box = qobject_cast<QMessageBox *>(top))
			{
				if (box->objectName() == QStringLiteral("sessionOverwriteConfirm"))
				{
					++*confirms;
					std::fprintf(stderr, "FACT kde confirm #%d state=%d\n", *confirms, *state);
					if (*state == 0)
					{
						// The owner interleaving: substitute the target while
						// the question is displayed, then confirm.
						QSaveFile swap(raceTarget);
						if (!swap.open(QIODevice::WriteOnly) || swap.write("CHANGED\n") != 8 || !swap.commit())
							qFatal("copyopen: the race swap failed");
						std::fprintf(stderr, "FACT kde swapped, bytes now '%s'\n", [raceTarget] {
							QFile probe(raceTarget);
							return probe.open(QIODevice::ReadOnly) ? QString::fromLatin1(probe.readAll().left(20)) : QStringLiteral("<unreadable>"); }().replace(QLatin1Char('\n'), QLatin1Char('|')).toLocal8Bit().constData());
					}
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && box->buttonRole(button) == QMessageBox::AcceptRole)
						{
							button->click();
							break;
						}
					return;
				}
				const auto text = box->text() + QLatin1Char(' ') + box->informativeText();
				if (!errors->contains(text.left(160)))
				{
					std::fprintf(stderr, "FACT kde error box: '%s'\n", qPrintable(text.left(120)));
					errors->append(text.left(160));
					for (auto *button : box->findChildren<QPushButton *>())
						if (button->isVisible() && (box->buttonRole(button) == QMessageBox::AcceptRole
							|| box->buttonRole(button) == QMessageBox::YesRole))
						{
							button->click();
							break;
						}
					return;
				}
				continue;
			}
			bool kfile = false;
			for (auto *part : top->findChildren<QWidget *>())
				if (part->inherits("KFileWidget"))
					kfile = true;
			if (!kfile)
				continue;
			// The filename edit is the visible field prefilled with the
			// suggested name of the invoking document; once typed it holds
			// the bare target instead. Matching BOTH is what lets the driver
			// reach the button scan on every tick — an early return after the
			// retype used to strand the probe before the click, and the
			// repetitive setText of the same name kept resetting the save
			// button tooltip of KFileWidget faster than the product could
			// annotate it.
			const QString target = *state == 0 ? raceTarget : (*state == 1 ? copyTarget
				: QDir::current().absoluteFilePath(appendBare));
			const QString bare = QFileInfo(target).fileName();
			const QString suggested = QFileInfo(window->windowFilePath()).fileName();
			QLineEdit *edit = nullptr;
			for (auto *le : top->findChildren<QLineEdit *>())
				if (le->isVisible() && (le->text() == suggested || le->text() == bare || le->text() == bare + QStringLiteral(".txt")))
					edit = le;
			if (!edit)
			{
				// The deferred filter preselection of the product lands within
				// the first milliseconds after the dialog appears — the real
				// user never types into a half-formed dialog, and KFileWidget
				// rewrites the name field when the filter selection arrives.
				// Typing is therefore gated on the filter combo carrying the
				// preselected language filter already.
			}
			if (edit)
			{
				bool filterSettled = false;
				for (auto *le : top->findChildren<QLineEdit *>())
					if (le->isVisible() && le->text().contains(QStringLiteral("Normal text")))
						filterSettled = true;
				if (!filterSettled)
				{
					static int dbgFilter = 0;
					if (++dbgFilter % 12 == 1)
						std::fprintf(stderr, "FACT kde wait-filter state=%d\n", *state);
					return;
				}
			}
			if (!edit)
			{
				static int dbgEdit = 0;
				if (++dbgEdit % 12 == 1)
				{
					QStringList seen;
					for (auto *le : top->findChildren<QLineEdit *>())
						seen.append((le->isVisible() ? QStringLiteral("V") : QStringLiteral("h")) + le->objectName() + QLatin1Char('/') + QLatin1String(le->metaObject()->className()) + QLatin1Char('=') + le->text().left(30));
					std::fprintf(stderr, "FACT kde no-edit state=%d suggested='%s' bare='%s' edits=[%s]\n",
						*state, qPrintable(suggested), qPrintable(bare), qPrintable(seen.join(QStringLiteral(" | "))));
				}
				return;
			}
			if (edit->text() != bare && !(edit->text() == bare + QStringLiteral(".txt") && *state == 2))
			{
				edit->setText(bare);
				QApplication::processEvents();
				*settle = 0;
				return;
			}
			// Let the native widget digest the typed name the way it would
			// for a user pausing before the click: KFileWidget synchronizes
			// its list selection and completion state asynchronously, and an
			// immediate programmatic click can resolve the stale highlighted
			// entry instead of the edit content.
			if (++*settle < 8)
				return;
			for (auto *button : top->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					// The type-localized hint of the original replaces the
					// stock KFileWidget "Save data" tooltip where identifiable.
					// Click only once it landed: the product applies it from a
					// short timer, and a user hovering the button would see it
					// long before deciding.
					const bool hinted = ru ? button->toolTip().contains(QStringLiteral("копи"))
						: button->toolTip().contains(QStringLiteral("copy"));
					if (!button->toolTip().contains(QStringLiteral("Shift")) || !hinted)
					{
						static int dbg = 0;
						if (++dbg % 10 == 1)
						{
							int fdialogs = 0, ftimers = 0, factive = 0;
							for (auto *w : QApplication::topLevelWidgets())
								if (qobject_cast<QFileDialog *>(w))
								{
									++fdialogs;
									for (auto *t : w->findChildren<QTimer *>())
									{
										++ftimers;
										if (t->isActive())
											++factive;
									}
								}
							// Replicate the exact product scan: a visible top
							// with a KFileWidget child and a visible save button.
							int scanTops = 0, scanButtons = 0;
							for (auto *t2 : QApplication::topLevelWidgets())
							{
								if (!t2->isVisible())
									continue;
								bool kf = false;
								for (auto *part : t2->findChildren<QWidget *>())
									if (part->inherits("KFileWidget"))
										kf = true;
								if (!kf)
									continue;
								++scanTops;
								for (auto *b : t2->findChildren<QPushButton *>())
									if (b->isVisible() && (b->toolTip() == QStringLiteral("Save data")
										|| b->text() == QStringLiteral("Save") || b->text() == QStringLiteral("&Save")))
									++scanButtons;
							}
							std::fprintf(stderr, "FACT kde wait-tip state=%d tip='%s' fdialogs=%d ftimers=%d factive=%d scanTops=%d scanButtons=%d\n",
								*state, qPrintable(button->toolTip()), fdialogs, ftimers, factive, scanTops, scanButtons);
						}
						return;
					}
					*tooltipSeen = true;
					std::fprintf(stderr, "FACT kde click state=%d edit='%s'\n", *state, qPrintable(edit->text()));
					QTest::mouseClick(button, Qt::LeftButton, *state == 2 ? Qt::NoModifier : Qt::ShiftModifier);
					return;
				}
			}
			qFatal("copyopen: no Save button in the native KDE dialog");
		}
	});
	driver->start(80);

	// Scenario 1 — the race negative: substitution during the question refuses.
	copyAs->trigger();
	for (int spin = 0; spin < 400 && errors->isEmpty(); ++spin)
	{
		QApplication::processEvents();
		QTest::qWait(20);
	}
	if (errors->isEmpty())
		qFatal("copyopen: the swapped overwrite was not refused through the native KDE dialog");
	{
		QFile written(raceTarget);
		if (!written.open(QIODevice::ReadOnly) || written.readAll() != QByteArray("CHANGED\n"))
			qFatal("copyopen: RACE DATA LOSS through the native KDE dialog — foreign bytes overwritten");
	}
	if (*confirms != 1)
		qFatal("copyopen: expected exactly one overwrite question on the native KDE dialog, got %d", *confirms);
	const int tabsAfterRace = tabs->count();
	if (!window->windowFilePath().endsWith("/second.txt"))
		qFatal("copyopen: the race rebound the source document");
	std::printf("PASS native KDE race: substitution during the overwrite question refused without data loss, exactly one question\n");

	// Scenario 2 — the positive latch: Shift at Save, the overwrite click
	// itself carries no Shift — the written copy still opens and activates.
	// The first scenario must be completely unwound first: triggering the
	// action while the refusal box is still inside its own modal exec would
	// nest the second picker inside it — the zero-delay tooltip timer of the
	// product then races the nested loops and the probe can starve.
	for (int spin = 0; spin < 200; ++spin)
	{
		bool anyBox = false;
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(top); box && box->isVisible())
				anyBox = true;
		if (!anyBox && !QApplication::activeModalWidget())
			break;
		QApplication::processEvents();
		QTest::qWait(15);
	}
	*state = 1;
	std::fprintf(stderr, "FACT kde triggering scenario 2\n");
	copyAs->trigger();
	for (int spin = 0; spin < 400; ++spin)
	{
		QApplication::processEvents();
		QTest::qWait(20);
		if (tabs->count() == tabsAfterRace + 1)
			break;
	}
	if (*confirms != 2)
		qFatal("copyopen: expected the second single overwrite question, got %d total", *confirms);
	{
		QFile written(copyTarget);
		if (!written.open(QIODevice::ReadOnly) || written.readAll() != modified)
			qFatal("copyopen: written copy bytes differ");
	}
	if (tabs->count() != tabsAfterRace + 1)
		qFatal("copyopen: shift latched at Save did not open the copy through the native KDE dialog");
	auto *opened = static_cast<ScintillaEditBase *>(tabs->currentWidget());
	if (!window->windowFilePath().endsWith("/kde-copy.txt"))
		qFatal("copyopen: the written copy is not the active document: %s", qPrintable(window->windowFilePath()));
	if (opened->send(SCI_GETMODIFY))
		qFatal("copyopen: the opened copy must be clean");
	if (!*tooltipSeen)
		qFatal("copyopen: the KDE save button did not carry the localized Shift hint");
	std::printf("PASS native KDE KFileWidget: Shift at confirm opens and activates the written copy, localized hint on the save button\n");

	// Scenario 3 — the bare typed name through the native dialog: whether the
	// KDE platform appends the filter extension itself or the finalization of
	// the product does, the written copy carries exactly one extension — no
	// bare file, no doubled extension, no second dialog.
	for (int spin = 0; spin < 200; ++spin)
	{
		bool anyBox = false;
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(top); box && box->isVisible())
				anyBox = true;
		if (!anyBox && !QApplication::activeModalWidget())
			break;
		QApplication::processEvents();
		QTest::qWait(15);
	}
	// The append target must not pre-exist: the write then needs no question.
	::unlink(QDir::current().absoluteFilePath(appendBare + QStringLiteral(".txt")).toLocal8Bit().constData());
	*state = 2;
	std::fprintf(stderr, "FACT kde triggering scenario 3\n");
	copyAs->trigger();
	const QString appended = QDir::current().absoluteFilePath(appendBare + QStringLiteral(".txt"));
	for (int spin = 0; spin < 400 && !QFile::exists(appended); ++spin)
	{
		QApplication::processEvents();
		QTest::qWait(20);
	}
	if (!QFile::exists(appended))
		qFatal("copyopen: the bare typed name did not gain exactly the language extension");
	if (QFile::exists(QDir::current().absoluteFilePath(appendBare)))
		qFatal("copyopen: an extension-less duplicate was written beside the appended copy");
	if (QFile::exists(QDir::current().absoluteFilePath(appendBare + QStringLiteral(".txt.txt"))))
		qFatal("copyopen: DOUBLE EXTENSION through the native KDE dialog");
	if (*confirms != 2)
		qFatal("copyopen: the fresh appended target must not ask any overwrite question, got %d total", *confirms);
	std::printf("PASS native KDE append extension: the bare typed name gains exactly one language extension, no second dialog\n");
	std::fflush(stdout);
	::_exit(0);
}

// Этап 142a — the exact steps of the installed failure report: through the
// REAL native KDE KFileWidget a manually typed extension must survive
// verbatim (no filter auto-switch mangling), a dotfile must not grow a
// spurious language extension, and the visible platform auto-extension
// checkbox is the authoritative append state — unchecked, a bare name keeps
// no extension. One dialog per case, plain Save click, file evidence only.
// The fast-retype rounds of the confirmed report, self-contained so they can
// run either inside the full mangling probe or as isolated single-round process
// starts (PREVIEW_FASTTYPE_ONLY). PREVIEW_FASTTYPE_SKIP drops rounds of the
// full run. rounds 0/1: the retype at the first visibility, Save after
// 100/1500 ms; round 2: the immediate Save without retyping — the overwrite
// question of the very same target is owed again and the approval writes it;
// round 3: the immediate Cancel — nothing is written at all.
static void runFasttypeRounds(QAction *copyAs, int onlyRound)
{
	const auto abs = [](const QString &n) { return QDir::current().absoluteFilePath(n); };
	const auto spinUntil = [](const std::function<bool()> &pred, int spins) {
		for (int t = 0; t < spins; ++t)
		{
			QApplication::processEvents();
			if (pred())
				return true;
			QThread::msleep(5);
		}
		return pred();
	};
	const QStringList skip = qEnvironmentVariable("PREVIEW_FASTTYPE_SKIP").split(',', Qt::SkipEmptyParts);

	// The fast retype of the confirmed report: at the FIRST visibility of the
	// repick field the user replaces the seed with a new name — the asynchronous
	// initialization of the platform must never erase it, however fast or late
	// the confirming click follows; no second overwrite question about the
	// declined target is owed.
	{
		QFile fastTxt(abs(QStringLiteral("fastcopy.txt")));
		if (!fastTxt.open(QIODevice::WriteOnly))
			qFatal("fasttype: cannot plant fastcopy.txt");
		fastTxt.write("KEEP-FAST");
		fastTxt.close();
	}
	for (int round = 0; round < 4; ++round)
	{
		if (onlyRound >= 0 && round != onlyRound)
			continue;
		if (skip.contains(QString::number(round)))
			continue;
		// rounds 0/1: the retype at the first visibility, Save after 100/1500 ms;
		// round 2: the immediate Save without retyping — the overwrite question
		// of the very same target is owed again and the approval writes it;
		// round 3: the immediate Cancel — nothing is written at all. No waiting
		// for any readiness anywhere: the first visible enabled field IS ready.
		const int saveDelay = round == 0 ? 1 : 15;
		const QString wanted = QStringLiteral("fastsecond.foo");
		auto *fphase = new int(0);
		auto *landed = new bool(false);
		auto *secondQuestion = new bool(false);
		auto *approved = new bool(false);
		auto *fscan = new int(0);
		auto *fdriver = new QTimer(qApp);
		QObject::connect(fdriver, &QTimer::timeout, [&, fphase, landed, secondQuestion, approved, fscan, wanted, saveDelay, round] {
			// The CURRENT dialog only: with the reused platform windows of the
			// earlier rounds still visible a blind pick can land in a finished
			// zombie dialog whose buttons click into nothing. The live dialog
			// is the active modal one — prefer it strictly.
			QWidget *kfile = pickLiveKFileWidget();
			const auto findEdit = [kfile]() -> QLineEdit * {
				if (!kfile)
					return nullptr;
				for (auto *le : kfile->findChildren<QLineEdit *>())
					if (le->isVisible() && le->parentWidget()
						&& le->parentWidget()->inherits("KUrlComboBox")
						&& !le->parentWidget()->inherits("KFileFilterCombo"))
						return le;
				return nullptr;
			};
			// The buttons of the platform dialog live on the WINDOW, not
			// necessarily inside the KFileWidget — Cancel among them.
			const auto windowReady = probeWindowReady;
			const auto clickButton = [kfile, windowReady](const QStringList &labels) -> bool {
				if (!windowReady(kfile->window()))
					return false;
				for (auto *button : kfile->window()->findChildren<QAbstractButton *>())
				{
					const auto label = NppUiLanguage::plainCaption(button->text());
					if (button->isVisible() && button->isEnabled() && labels.contains(label))
					{
						QTest::mouseClick(button, Qt::LeftButton);
						return true;
					}
				}
				return false;
			};
			const auto clickSave = [clickButton]() -> bool {
				return clickButton({QStringLiteral("Save"), QStringLiteral("Сохранить")});
			};
			const auto clickCancel = [clickButton]() -> bool {
				return clickButton({QStringLiteral("Cancel"), QStringLiteral("Отмена")});
			};
			if (*fphase == 0)
			{
				if (auto *edit = findEdit())
				{
					if (!windowReady(edit->window()))
						return;
					if (edit->text().isEmpty())
						return;
					edit->setFocus();
					edit->selectAll();
					QTest::keyClicks(edit, QStringLiteral("fastcopy"));
					*fphase = 1;
				}
				return;
			}
			if (*fphase == 1)
			{
				if (clickSave())
					*fphase = 2;
				return;
			}
			if (*fphase == 2)
			{
				for (auto *top : QApplication::topLevelWidgets())
					if (auto *box = qobject_cast<QMessageBox *>(top))
						if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
						{
							if (!box->text().contains(QStringLiteral("fastcopy.txt")))
								qFatal("fasttype: the first overwrite question is not about fastcopy.txt");
							for (auto *button : box->findChildren<QPushButton *>())
								if (box->buttonRole(button) == QMessageBox::RejectRole)
								{
									*fphase = 3;
									QTimer::singleShot(0, button, [button] { QTest::mouseClick(button, Qt::LeftButton); });
									return;
								}
						}
				return;
			}
			if (*fphase == 3)
			{
				// The FIRST visibility of the fresh field — no settle at all, no
				// readiness wait: the dialog is formed before its first input.
				if (auto *edit = findEdit())
				{
										if (round == 3)
					{
						// The immediate Cancel of the report.
						if (clickCancel())
							*fphase = 8;
						return;
					}
					if (round == 2)
					{
						// The immediate Save without retyping of the report.
						if (clickSave())
							*fphase = 6;
						return;
					}
					if (!*landed)
					{
						// Exactly one typing attempt at the FIRST visibility of
						// the field — no retry, no waiting for readiness: the
						// dialog is formed before its first input by design.
						edit->setFocus();
						edit->selectAll();
						QTest::keyClicks(edit, wanted);
						if (edit->text() != wanted)
							qFatal("fasttype: the first-visibility input did not land — edit='%s'", qPrintable(edit->text()));
						*landed = true;
						std::fprintf(stderr, "FACT fasttype round input landed edit='%s'\n", qPrintable(edit->text()));
						return;
					}
					if (edit->text() != wanted)
						qFatal("fasttype: the asynchronous initialization replaced the user input '%s' with '%s'",
							qPrintable(wanted), qPrintable(edit->text()));
					static int fwait = 0;
					if (++fwait < saveDelay)
						return;
					fwait = 0;
					if (clickSave())
						*fphase = 4;
				}
				return;
			}
			if (*fphase == 6)
			{
				// The immediate Save of round 2 owes the overwrite question of the
				// very same target once more — approve it.
								for (auto *top : QApplication::topLevelWidgets())
					if (auto *box = qobject_cast<QMessageBox *>(top))
						if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
						{
							if (!box->text().contains(QStringLiteral("fastcopy.txt")))
								qFatal("fasttype: the repeated overwrite question is not about fastcopy.txt");
							*secondQuestion = true;
							for (auto *button : box->findChildren<QPushButton *>())
								if (box->buttonRole(button) == QMessageBox::AcceptRole)
								{
									*approved = true;
									*fphase = 8;
									QTimer::singleShot(0, button, [button] { QTest::mouseClick(button, Qt::LeftButton); });
									return;
								}
						}
				return;
			}
			if (*fphase == 4)
			{
				// No second overwrite question about the declined target is owed:
				// the scan runs well past the write.
				for (auto *top : QApplication::topLevelWidgets())
					if (auto *box = qobject_cast<QMessageBox *>(top))
						if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
							*secondQuestion = true;
				if (++*fscan < 4)
					return;
				*fphase = 5;
				return;
			}
		});
		fdriver->start(100);
		copyAs->trigger();
		if (round < 2)
		{
			if (!spinUntil([&] { return QFile::exists(abs(wanted)); }, 600))
				qFatal("fasttype: round %d never wrote '%s'", round, qPrintable(wanted));
			if (*secondQuestion)
				qFatal("fasttype: round %d raised a second overwrite question", round);
			QFile check(abs(QStringLiteral("fastcopy.txt")));
			if (!check.open(QIODevice::ReadOnly) || check.readAll() != "KEEP-FAST")
				qFatal("fasttype: round %d touched the declined fastcopy.txt", round);
			::unlink(abs(wanted).toLocal8Bit().constData());
		}
		else if (round == 2)
		{
			if (!spinUntil([&] { return *approved; }, 600))
				qFatal("fasttype: the immediate Save never raised the repeated overwrite question");
			if (!*secondQuestion)
				qFatal("fasttype: the immediate Save did not re-ask the overwrite of the same target");
			if (!spinUntil([&] {
					QFile check(abs(QStringLiteral("fastcopy.txt")));
					return check.open(QIODevice::ReadOnly) && check.readAll() != "KEEP-FAST";
				}, 200))
				qFatal("fasttype: the approved repeated overwrite never wrote fastcopy.txt");
			// Plant the original bytes again for the next round.
			QFile replant(abs(QStringLiteral("fastcopy.txt")));
			if (!replant.open(QIODevice::WriteOnly))
				qFatal("fasttype: cannot replant fastcopy.txt");
			replant.write("KEEP-FAST");
			replant.close();
		}
		else
		{
			// The immediate Cancel: nothing may be written at all.
			if (!spinUntil([&] { return *fphase == 8; }, 200))
				qFatal("fasttype: the immediate Cancel never happened");
			for (int settle = 0; settle < 14; ++settle)
			{
				QApplication::processEvents();
				QTest::qWait(25);
			}
			if (QFile::exists(abs(wanted)))
				qFatal("fasttype: the immediate Cancel wrote fastsecond.foo");
			QFile check(abs(QStringLiteral("fastcopy.txt")));
			if (!check.open(QIODevice::ReadOnly) || check.readAll() != "KEEP-FAST")
				qFatal("fasttype: the immediate Cancel touched fastcopy.txt");
		}
		std::fprintf(stderr, "FACT fasttype round %d clean\n", round);
		fdriver->stop();
		fdriver->deleteLater();
	}
}


// fileOpen of the original through the real dialog of the running platform:
// All types first, every language filter UNTRUNCATED, user extensions merged,
// the user defined languages present, several files in one pick, typed names
// verbatim. The KDE filter combo displays only the descriptions — the
// patterns are verified BEHAVIORALLY through the real listing of the dialog:
// a file of the truncated-away tail extension must be LISTED under its
// language filter, a foreign file must not. The Qt generic dialog carries
// the patterns in the combo text itself.
// Stage 143a: the onPreFileOk completion of the original applied to fileOpen —
// a typed single extension-less name is completed with the first extension of
// the selected filter BEFORE the file-must-exist validation, through every
// confirming path (Return in the name edit, the Open button click), while All
// types keeps the literal name, an explicit extension and directory
// navigation stay verbatim. Behavioral, through the real dialog of both
// shapes — never a reimplementation check.
// Stage 143c: the filter rows are resolved POSITIONALLY — a user defined
// language whose name starts with the whole label of a builtin language
// ("Python file extra") or duplicates it exactly ("Python file") completes
// with its OWN first extension, the typechange confirmation really opens the
// replaced file once the listing refresh of the filter switch is visible,
// and a file opened after navigating directories lands in that directory.
void verifyOpenAppend()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window)
		qFatal("openappend: no main window");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	if (!tabs)
		qFatal("openappend: no document tabs");
	QAction *open = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_OPEN && action->isEnabled())
			open = action;
	if (!open)
		qFatal("openappend: File > Open unavailable");
	QDir::current().mkpath(QStringLiteral("subnav"));
	for (const auto &name : {QStringLiteral("alpha.py"), QStringLiteral("beta2.py"), QStringLiteral("gamma.py"), QStringLiteral("bareplant"),
			QStringLiteral("delta.py"), QStringLiteral("epsilon.pyu"), QStringLiteral("zeta.pdup"),
			QStringLiteral("subnav/inner.txt"), QStringLiteral("subnav/local.py")})
	{
		QFile fixture(name);
		if (!fixture.open(QIODevice::WriteOnly) || fixture.write("fixture\n") == 0)
			qFatal("openappend: cannot plant %s", qPrintable(name));
		fixture.close();
	}
	const bool kdeTheme = qEnvironmentVariable("QT_QPA_PLATFORMTHEME") == "kde";
	// round: 0 enter-append, 1 button-append, 2 all-types literal, 3 explicit
	// extension, 4 OnTypeChange replacement + REAL open of the replaced name,
	// 5 directory guard, 6 prefix-sharing user defined language, 7 exact
	// duplicate user defined language, 8 navigation + correct-directory open.
	struct Shared {
		int round = 0;
		int phase = 0;   // 0 set filter+type, 1 confirm, 2 verify closed, 3 idle
		int step = 0;
		int settle = 0;
		int tabsBefore = 0;
	};
	auto *shared = new Shared();
	shared->tabsBefore = tabs->count();
	auto *driver = new QTimer(qApp);
	const auto scanWindow = [kdeTheme]() -> QWidget * {
		if (kdeTheme)
		{
			if (auto *kfile = pickLiveKFileWidget())
				return kfile->window();
			return nullptr;
		}
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *dlg = qobject_cast<QFileDialog *>(top))
				if (dlg->isVisible())
					return dlg;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [=]() mutable {
		if (shared->round >= 9)
			return;
		if (shared->phase == 2)
		{
			// The dialog of the round must be gone and the tab gained.
			if (scanWindow())
				return;
			shared->phase = 3;
			shared->step = 0;
			return;
		}
		if (shared->phase == 3)
			return;   // the outer loop verifies and re-arms
		QWidget *dialogWindow = scanWindow();
		if (!dialogWindow || !probeWindowReady(dialogWindow))
			return;
		QWidget *kfile = kdeTheme ? pickLiveKFileWidget() : nullptr;
		QComboBox *filterCombo = nullptr;
		QLineEdit *location = nullptr;
		if (kdeTheme)
		{
			if (!kfile)
				return;
			for (auto *combo : kfile->findChildren<QComboBox *>())
				if (combo->inherits("KFileFilterCombo"))
					filterCombo = combo;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					location = le;
		}
		else
		{
			filterCombo = dialogWindow->findChild<QComboBox *>(QStringLiteral("fileTypeCombo"));
			location = dialogWindow->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		}
		if (!filterCombo || !location)
			return;
		const auto listingNames = [dialogWindow]() -> QStringList {
			QStringList listed;
			for (auto *view : dialogWindow->findChildren<QAbstractItemView *>())
				if (view->isVisible() && view->model())
				{
					// The generic dialog file view is a TREE model — the files
					// of the current directory sit under the root index of the
					// view, never at the invalid parent.
					const auto root = view->rootIndex();
					for (int r = 0; r < view->model()->rowCount(root); ++r)
					{
						const auto name = view->model()->data(view->model()->index(r, 0, root)).toString();
						if (!name.isEmpty() && !listed.contains(name))
							listed.append(name);
					}
				}
			return listed;
		};
		// The first row whose displayed text starts with the needle — the
		// builtin rows precede the user defined rows in the model order, so
		// "Python file" lands on the builtin even with the duplicates around.
		const auto selectRowStarts = [filterCombo](const QString &needle) -> bool {
			for (int i = 0; i < filterCombo->count(); ++i)
				if (filterCombo->itemText(i).startsWith(needle))
				{
					if (filterCombo->currentIndex() != i)
						filterCombo->setCurrentIndex(i);
					return true;
				}
			return false;
		};
		// The LAST row of the exact duplicate label — the user defined
		// "Python file" sits behind the builtin one. The KDE rows show the
		// parenthesised duplicate form, the generic rows expose the pdup
		// pattern inside the full filter text.
		const auto selectLastDuplicate = [filterCombo, kdeTheme]() -> bool {
			int found = -1;
			for (int i = 0; i < filterCombo->count(); ++i)
			{
				const auto text = filterCombo->itemText(i);
				const bool match = kdeTheme
					? (text == QStringLiteral("Python file") || text == QStringLiteral("Python file ()"))
					: text.contains(QStringLiteral("*.pdup"));
				if (match)
					found = i;
			}
			if (found < 0)
				return false;
			if (filterCombo->currentIndex() != found)
				filterCombo->setCurrentIndex(found);
			return true;
		};
		const auto clickButton = [dialogWindow](const QStringList &labels) -> bool {
			for (auto *button : dialogWindow->findChildren<QAbstractButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && button->isEnabled() && labels.contains(label)
					&& qobject_cast<QPushButton *>(button))
				{
					QTest::mouseClick(button, Qt::LeftButton);
					return true;
				}
			}
			return false;
		};
		// The genuine user pick evidence of the filter row: the combo takes
		// the focus exactly like when a real user clicks or tabs into it —
		// the typed text is never touched by the pick itself. Both shapes run
		// on a real windowing path of the isolation (xcb), where the focus
		// transfer is the genuine one.
		const auto userPickRow = [filterCombo](const QString &needle) -> bool {
			int row = -1;
			for (int i = 0; i < filterCombo->count(); ++i)
				if (filterCombo->itemText(i).startsWith(needle))
				{
					row = i;
					break;
				}
			if (row < 0)
				return false;
			filterCombo->setFocus();
			if (filterCombo->currentIndex() != row)
				filterCombo->setCurrentIndex(row);
			return true;
		};
		const auto pickPython = [userPickRow]() -> bool {
			return userPickRow(QStringLiteral("Python file"));
		};
		if (shared->phase == 0)
		{
			if (++shared->step < 4)
				return;
			shared->step = 0;
			QString typed;
			bool filterReady = false;
			switch (shared->round)
			{
			case 0: filterReady = selectRowStarts(QStringLiteral("Python file")); typed = QStringLiteral("alpha"); break;
			case 1: filterReady = selectRowStarts(QStringLiteral("Python file")); typed = QStringLiteral("beta2"); break;
			case 2: filterReady = selectRowStarts(QStringLiteral("All types")); typed = QStringLiteral("bareplant"); break;
			case 3: filterReady = selectRowStarts(QStringLiteral("Python file")); typed = QStringLiteral("gamma.py"); break;
			case 4: filterReady = selectRowStarts(QStringLiteral("All types")); typed = QStringLiteral("delta.txt"); break;
			case 5: filterReady = selectRowStarts(QStringLiteral("All types")); typed = QStringLiteral("subnav"); break;
			case 6: filterReady = selectRowStarts(QStringLiteral("Python file extra")); typed = QStringLiteral("epsilon"); break;
			case 7: filterReady = selectLastDuplicate(); typed = QStringLiteral("zeta"); break;
			case 8: filterReady = selectRowStarts(QStringLiteral("All types")); typed = QStringLiteral("subnav"); break;
			}
			if (!filterReady)
				qFatal("openappend: round %d filter row missing", shared->round);
			location->setFocus();
			location->selectAll();
			QTest::keyClicks(location, typed);
			shared->phase = 1;
			return;
		}
		if (shared->phase == 1)
		{
			++shared->step;
			if (shared->step < 2)
				return;
			if (shared->round == 1)
			{
				// The Open button click — the second confirming path.
				if (clickButton({QStringLiteral("Open"), QStringLiteral("&Open"), QStringLiteral("Choose"), QStringLiteral("Открыть")}))
					shared->phase = 2;
				return;
			}
			if (shared->round == 4)
			{
				// OnTypeChange of the original: the user pick of the concrete
				// Python filter replaces the typed extension — delta.txt must
				// become delta.py before any confirmation. The combo pick of a
				// real user moves the focus OUT of the name edit first.
				if (!pickPython())
					qFatal("openappend: no Python row at the typechange round");
				shared->phase = 5;   // typechange verification + real open
				shared->step = 0;
				shared->settle = 0;
				return;
			}
			if (shared->round == 5)
			{
				// The directory guard of the type change: the user pick of the
				// concrete Python filter must NOT corrupt the typed directory
				// path — subnav stays subnav.
				if (!pickPython())
					qFatal("openappend: no Python row at the directory guard round");
				shared->phase = 6;   // dirguard verification
				shared->step = 0;
				return;
			}
			if (shared->round == 8)
			{
				// The navigation step: Return on the bare directory name must
				// NAVIGATE, never complete to subnav.py.
				location->setFocus();
				QTest::keyClick(location, Qt::Key_Return);
				shared->phase = 4;   // navigation verification + in-directory open
				shared->step = 0;
				return;
			}
			location->setFocus();
			QTest::keyClick(location, Qt::Key_Return);
			shared->phase = 2;
			return;
		}
		if (shared->phase == 5)
		{
			// Round 4: the replaced name must be visible right after the pick.
			if (++shared->step > 60)
				qFatal("openappend: the listing never refreshed after the filter switch");
			if (location->text() != QStringLiteral("delta.py"))
				qFatal("openappend: the Python pick did not replace the extension: '%s'", qPrintable(location->text()));
			if (shared->step < 4)
				return;
			if (kdeTheme && shared->settle == 0)
			{
				// The KDE accept racing the asynchronous relisting of the
				// filter switch deadlocks inside the platform — the behavioral
				// wait of the probe is the visible refresh of the listing
				// itself: the python files of the directory present, the
				// foreign bareplant filtered out. Not a product delay. The Qt
				// generic shape owes no such wait — its accept never
				// deadlocks — the real opening of the replaced name is
				// verified unconditionally there.
				const auto listed = listingNames();
				if (!listed.contains(QStringLiteral("delta.py")) || listed.contains(QStringLiteral("bareplant")))
					return;
				shared->settle = 1;
				return;
			}
			if (++shared->settle < 4)
				return;
			std::fprintf(stderr, "FACT openappend typechange delta.txt -> delta.py%s\n",
				kdeTheme ? ", listing refreshed" : "");
			// The confirmation of the REPLACED name really opens delta.py.
			location->setFocus();
			QTest::keyClick(location, Qt::Key_Return);
			shared->phase = 2;
			return;
		}
		if (shared->phase == 6)
		{
			if (++shared->step < 3)
				return;
			shared->step = 0;
			if (location->text() != QStringLiteral("subnav"))
				qFatal("openappend: the Python pick corrupted the directory path: '%s'", qPrintable(location->text()));
			std::fprintf(stderr, "FACT openappend typechange directory guard clean\n");
			clickButton({QStringLiteral("Cancel"), QStringLiteral("&Cancel"), QStringLiteral("Отмена")});
			shared->phase = 2;
			return;
		}
		if (shared->phase == 4)
		{
			// Round 8: the navigation must have landed inside subnav — then a
			// file opened through the completion must land in THIS directory.
			++shared->step;
			if (shared->step == 6)
			{
				const auto listed = listingNames();
				if (kdeTheme && !listed.contains(QStringLiteral("inner.txt")))
					qFatal("openappend: the bare directory name did not navigate (listing: %s)", qPrintable(listed.join(u',')));
				if (location->text().contains(QStringLiteral(".py")))
					qFatal("openappend: the navigation input was corrupted with an extension: %s", qPrintable(location->text()));
				std::fprintf(stderr, "FACT openappend navigation into subnav clean\n");
				// The concrete filter pick inside the navigated directory —
				// the edit is empty after the navigation, so the type change
				// has nothing to replace — then the bare name is typed and
				// completed against the CURRENT directory.
				if (!pickPython())
					qFatal("openappend: no Python row inside the navigated directory");
				return;
			}
			if (shared->step == 9)
			{
				location->setFocus();
				location->selectAll();
				QTest::keyClicks(location, QStringLiteral("local"));
				return;
			}
			if (shared->step >= 12)
			{
				location->setFocus();
				QTest::keyClick(location, Qt::Key_Return);
				shared->phase = 2;
				shared->step = 0;
			}
			return;
		}
	});
	driver->start(100);
	open->trigger();
	// The file a round must open — empty for the cancelled guard round.
	const QStringList expectActive = {
		QStringLiteral("/alpha.py"), QStringLiteral("/beta2.py"), QStringLiteral("/bareplant"),
		QStringLiteral("/gamma.py"), QStringLiteral("/delta.py"), QString(),
		QStringLiteral("/epsilon.pyu"), QStringLiteral("/zeta.pdup"), QStringLiteral("/subnav/local.py")
	};
	int opened = 0;
	for (int spin = 0; spin < 9000 && shared->round < 9; ++spin)
	{
		QApplication::processEvents();
		if (shared->phase == 3)
		{
			const QString expected = expectActive.at(shared->round);
			if (!expected.isEmpty())
			{
				++opened;
				const int wantTabs = shared->tabsBefore + opened;
				if (tabs->count() != wantTabs)
					qFatal("openappend: round %d did not open its file (tabs %d want %d)", shared->round, tabs->count(), wantTabs);
				if (!window->windowFilePath().endsWith(expected))
					qFatal("openappend: round %d opened the wrong file: %s (want %s)", shared->round, qPrintable(window->windowFilePath()), qPrintable(expected));
				std::fprintf(stderr, "FACT openappend round %d clean (%s)\n", shared->round,
					qPrintable(expected));
			}
			const bool lastRound = shared->round == 8;
			++shared->round;
			shared->phase = 0;
			shared->step = 0;
			shared->settle = 0;
			if (lastRound)
			{
				std::printf("PASS fileOpen typed-name completion: bare name + filter opens by Return and by the Open button, All types literal, explicit extension verbatim, typechange replacement really opens, prefix-sharing and exact duplicate user defined languages keep their own extensions, directory navigation and in-directory open correct (%s)\n",
					kdeTheme ? "native KDE KFileWidget" : "Qt generic");
				std::fflush(stdout);
				::_exit(0);
			}
			// The cancelled dialog of the verification rounds unwinds its exec
			// asynchronously — the re-trigger must wait out the close or the
			// new dialog never opens.
			QTest::qWait(300);
			open->trigger();
		}
		QTest::qWait(10);
	}
	if (shared->round < 9)
		qFatal("openappend: stuck in round %d phase %d", shared->round, shared->phase);
	qFatal("openappend: the final round never completed");
}

void verifyOpenFilters()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window)
		qFatal("openfilters: no main window");
	auto *tabs = window->findChild<QTabWidget *>("mainDocumentTabs");
	if (!tabs)
		qFatal("openfilters: no document tabs");
	QAction *open = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_OPEN && action->isEnabled())
			open = action;
	if (!open)
		qFatal("openfilters: File > Open unavailable");
	for (const auto &name : {QStringLiteral("alpha.txt"), QStringLiteral("beta.txt"), QStringLiteral("fx.xml"),
			QStringLiteral("fx.ilproj"), QStringLiteral("fx.zzopenx"), QStringLiteral("fx.mini"), QStringLiteral("fx.c")})
	{
		QFile fixture(name);
		if (!fixture.open(QIODevice::WriteOnly) || fixture.write("fixture\n") == 0)
			qFatal("openfilters: cannot plant %s", qPrintable(name));
		fixture.close();
	}
	const int tabsBefore = tabs->count();
	const bool kdeTheme = qEnvironmentVariable("QT_QPA_PLATFORMTHEME") == "kde";
	auto *phase = new int(0);   // 0 inspect combo, 1..3 listing checks, 4 type, 5 click Open, 6 clicked
	auto *step = new int(0);
	auto *driver = new QTimer(qApp);
	const auto scanDialog = [kdeTheme]() -> QWidget * {
		if (kdeTheme)
		{
			if (auto *kfile = pickLiveKFileWidget())
				return kfile->window();
			return nullptr;
		}
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *dlg = qobject_cast<QFileDialog *>(top))
				if (dlg->isVisible())
					return dlg;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [=]() mutable {
		QWidget *dialogWindow = scanDialog();
		if (!dialogWindow || !probeWindowReady(dialogWindow))
			return;
		QWidget *kfile = kdeTheme ? pickLiveKFileWidget() : nullptr;
		QComboBox *filterCombo = nullptr;
		QLineEdit *location = nullptr;
		if (kdeTheme)
		{
			if (!kfile)
				return;
			for (auto *combo : kfile->findChildren<QComboBox *>())
				if (combo->inherits("KFileFilterCombo"))
					filterCombo = combo;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					location = le;
		}
		else
		{
			filterCombo = dialogWindow->findChild<QComboBox *>(QStringLiteral("fileTypeCombo"));
			location = dialogWindow->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
		}
		if (!filterCombo || !location)
			return;
		const auto entries = [filterCombo]() -> QStringList {
			QStringList out;
			for (int i = 0; i < filterCombo->count(); ++i)
				out.append(filterCombo->itemText(i));
			return out;
		};
		const auto listed = [dialogWindow]() -> QStringList {
			QStringList out;
			for (auto *view : dialogWindow->findChildren<QAbstractItemView *>())
				if (view->isVisible() && view->model())
					for (int r = 0; r < view->model()->rowCount(); ++r)
					{
						const auto name = view->model()->data(view->model()->index(r, 0)).toString();
						if (!name.isEmpty() && !out.contains(name))
							out.append(name);
					}
			return out;
		};
		if (*phase == 0)
		{
			const auto all = entries();
			if (all.isEmpty() || !all.first().startsWith(QStringLiteral("All types")))
				qFatal("openfilters: the first filter is not All types: %s", qPrintable(all.value(0)));
			const auto hasEntry = [&all](const QString &needle) -> bool {
				for (const auto &entry : all)
					if (entry.contains(needle))
						return true;
				return false;
			};
			if (!kdeTheme)
			{
				// The Qt generic combo carries the patterns in the text itself:
				// ilproj is the LAST extension of the xml row — truncated away in
				// the SAVE dialog at 40 input characters, always full in fileOpen.
				if (!hasEntry(QStringLiteral("*.ilproj")))
					qFatal("openfilters: the xml filter is truncated — *.ilproj missing");
				if (!hasEntry(QStringLiteral("*.profile")))
					qFatal("openfilters: the bash filter misses its last extension *.profile");
				if (!hasEntry(QStringLiteral("*.zzopenx")))
					qFatal("openfilters: the user extension zzopenx of the cpp lexer is not merged");
				if (!hasEntry(QStringLiteral("*.mini")))
					qFatal("openfilters: the user defined language mini is missing");
				std::fprintf(stderr, "FACT openfilters combo contract clean (%d entries)\n", static_cast<int>(all.size()));
				*phase = 4;
				return;
			}
			// KDE: the behavioral proof — pick the xml filter by its description.
			int xmlIndex = -1;
			for (int i = 0; i < filterCombo->count(); ++i)
				if (filterCombo->itemText(i).contains(QStringLiteral("eXtensible Markup Language")))
					xmlIndex = i;
			if (xmlIndex < 0)
				qFatal("openfilters: the xml filter row is missing entirely");
			if (!hasEntry(QStringLiteral("C++ source file")))
				qFatal("openfilters: the C++ filter row is missing");
			if (!hasEntry(QStringLiteral("mini")))
				qFatal("openfilters: the user defined language mini row is missing");
			filterCombo->setCurrentIndex(xmlIndex);
			*phase = 1;
			*step = 0;
			return;
		}
		if (*phase >= 1 && *phase <= 3)
		{
			// The listing of the dialog re-filters asynchronously after the
			// combo switch — the owed evidence is the final state only.
			const auto files = listed();
			if (files.isEmpty())
				return;
			if (++*step < 8)
				return;
			if (*phase == 1)
			{
				// xml filter: the tail extension ilproj is listed — the list was
				// never truncated — the foreign zzopenx is filtered out.
				if (!files.contains(QStringLiteral("fx.ilproj")) && !files.contains(QStringLiteral("x.ilproj")))
					qFatal("openfilters: the xml filter does not list fx.ilproj — the extension list is truncated: %s",
						qPrintable(files.join(u',')));
				if (!files.contains(QStringLiteral("fx.xml")))
					qFatal("openfilters: the xml filter does not list fx.xml");
				if (files.contains(QStringLiteral("fx.zzopenx")) || files.contains(QStringLiteral("fx.c")))
					qFatal("openfilters: the xml filter leaks foreign files: %s", qPrintable(files.join(u',')));
				std::fprintf(stderr, "FACT openfilters xml behavioral clean\n");
				int cppIndex = -1;
				for (int i = 0; i < filterCombo->count(); ++i)
					if (filterCombo->itemText(i).startsWith(QStringLiteral("C++ source file")))
						cppIndex = i;
				filterCombo->setCurrentIndex(cppIndex);
				*phase = 2;
				*step = 0;
				return;
			}
			if (*phase == 2)
			{
				// cpp filter with the merged user extension: zzopenx listed.
				if (!files.contains(QStringLiteral("fx.zzopenx")))
					qFatal("openfilters: the cpp filter does not list the user extension zzopenx: %s", qPrintable(files.join(u',')));
				if (files.contains(QStringLiteral("fx.xml")))
					qFatal("openfilters: the cpp filter leaks xml files");
				std::fprintf(stderr, "FACT openfilters cpp+user behavioral clean\n");
				int miniIndex = -1;
				for (int i = 0; i < filterCombo->count(); ++i)
					if (filterCombo->itemText(i).startsWith(QStringLiteral("mini")))
						miniIndex = i;
				if (miniIndex < 0)
					qFatal("openfilters: the mini UDL row missing at behavioral stage");
				filterCombo->setCurrentIndex(miniIndex);
				*phase = 3;
				*step = 0;
				return;
			}
			// mini UDL filter: exactly the udl extension.
			if (!files.contains(QStringLiteral("fx.mini")))
				qFatal("openfilters: the mini UDL filter does not list fx.mini: %s", qPrintable(files.join(u',')));
			if (files.contains(QStringLiteral("fx.xml")) || files.contains(QStringLiteral("fx.c")))
				qFatal("openfilters: the mini UDL filter leaks foreign files");
			std::fprintf(stderr, "FACT openfilters udl behavioral clean\n");
			filterCombo->setCurrentIndex(0);   // All types — the pick of real files
			*phase = 4;
			*step = 0;
			return;
		}
		if (*phase == 4)
		{
			if (++*step < 4)
				return;
			// The multi-file pick through the location bar: both names quoted —
			// the verbatim typed input of a user, never modified by the dialog.
			location->setFocus();
			location->selectAll();
			QTest::keyClicks(location, QStringLiteral("\"alpha.txt\" \"beta.txt\""));
			*phase = 5;
			return;
		}
		if (*phase == 5)
		{
			QStringList labels;
			if (kdeTheme)
				labels = {QStringLiteral("Open"), QStringLiteral("Открыть")};
			else
				labels = {QStringLiteral("Open"), QStringLiteral("&Open"), QStringLiteral("Choose"), QStringLiteral("Открыть")};
			for (auto *button : dialogWindow->findChildren<QAbstractButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && button->isEnabled() && labels.contains(label)
					&& qobject_cast<QPushButton *>(button))
				{
					QTest::mouseClick(button, Qt::LeftButton);
					*phase = 6;
					return;
				}
			}
			return;
		}
	});
	driver->start(100);
	open->trigger();
	for (int spin = 0; spin < 800; ++spin)
	{
		QApplication::processEvents();
		if (*phase == 6 && tabs->count() == tabsBefore + 2)
			break;
		QTest::qWait(10);
	}
	if (*phase != 6)
		qFatal("openfilters: the Open click never happened (phase %d)", *phase);
	if (tabs->count() != tabsBefore + 2)
		qFatal("openfilters: the multi-file pick did not open both files (tabs %d -> %d)", tabsBefore, tabs->count());
	// The original activates the LAST opened buffer of the pick.
	if (!window->windowFilePath().endsWith(QStringLiteral("/beta.txt")))
		qFatal("openfilters: the last file of the pick is not active: %s", qPrintable(window->windowFilePath()));
	std::printf("PASS fileOpen filters: All types first, untruncated language and user extensions, UDL rows, multi-file pick verbatim (%s)\n",
		kdeTheme ? "native KDE KFileWidget" : "Qt generic");
	std::fflush(stdout);
	::_exit(0);
}

// Stage 143d regression of the user-reported save-side filter pick through
// the REAL native KDE KFileWidget: a single user defined language
// "Python file extra" (ext pfx) on the last row, original.txt Save a Copy
// As — the exact confirmed steps of the keyboard pick (combo focus, popup,
// End, Return). Before the fix the pick reverted instantly: the legitimate
// extension rewrite of the filter switch was restored away by the seed
// protection (the popup keys never disarmed it — the popup is a separate
// top level) and the platform re-resolved the filter of the restored .txt
// — the retyped bare name landed as copy.txt instead of copy.pfx.
// round 0 — the exact reproduction: pick the UDL row, retype a bare name,
//   the write lands with the FIRST EXTENSION OF THE PICKED FILTER (copy.pfx);
// round 1 — OnTypeChange on the hand-typed name: manual.md typed first, the
//   UDL pick replaces the extension in place (manual.pfx) exactly like the
//   replaceExt of the original;
// round 2 — the wildcard leaves the typed name untouched: keep.md typed,
//   the All types pick rewrites nothing and the write stays verbatim.
void verifyPickUdl()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window)
		qFatal("pickudl: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("pickudl: no Save a Copy As action");

	struct Round {
		QString pretype;     // typed BEFORE the pick — empty: type after the pick
		QString typed;       // typed after the pick (or the confirm name)
		bool pickLast;       // the UDL row — otherwise the All types wildcard
		bool clearFirst = false;    // the edit is emptied before the pick
		bool uncheckFirst = false;  // the auto-extension box is driven off before the pick
		int expectBox = -1;  // the checkbox state after the pick — -1: unchecked by the round
		bool cancel = false; // cancel instead of confirming — nothing is written
		QString expectEdit;  // the edit content right before the confirm
		QString written;     // the file that must exist afterwards
	};
	const QList<Round> rounds = {
		{QString(), QStringLiteral("copy"), true, false, false, -1, false, QStringLiteral("copy"), QStringLiteral("copy.pfx")},
		{QStringLiteral("manual.md"), QString(), true, false, false, -1, false, QStringLiteral("manual.pfx"), QStringLiteral("manual.pfx")},
		{QStringLiteral("keep.md"), QString(), false, false, false, -1, false, QStringLiteral("keep.md"), QStringLiteral("keep.md")},
		// The non-empty name does re-check: driven-off box, typed name, the
		// UDL pick replaces the extension AND re-checks the box exactly like
		// the SetCheckButtonState(TRUE) of the original. The empty-name half
		// of the contract is unverifiable here: the KDE platform re-checks
		// its own auto-extension box inside the pick cascade no matter what
		// the product does (proven by the evaluation-time trace — the product
		// saw the empty name and correctly did nothing) — the widget form,
		// where the product owns the box, is verified in verifyPickUdlGeneric.
		{QStringLiteral("rebox.md"), QString(), true, false, true, 1, false, QStringLiteral("rebox.pfx"), QStringLiteral("rebox.pfx")},
	};
	struct Shared {
		int round = 0;
		int phase = 0;   // 0 formed+pretype+pick, 1 observe+type, 2 confirm, 3 closed
		bool needTrigger = false;
	};
	auto *shared = new Shared();
	auto *driver = new QTimer(qApp);
	const auto findEdit = [](QWidget *kfile) -> QLineEdit * {
		if (!kfile)
			return nullptr;
		for (auto *le : kfile->findChildren<QLineEdit *>())
			if (le->isVisible() && le->parentWidget()
				&& le->parentWidget()->inherits("KUrlComboBox")
				&& !le->parentWidget()->inherits("KFileFilterCombo"))
				return le;
		return nullptr;
	};
	const auto findCombo = [](QWidget *kfile) -> QComboBox * {
		if (!kfile)
			return nullptr;
		for (auto *combo : kfile->findChildren<QComboBox *>())
			if (combo->inherits("KFileFilterCombo"))
				return combo;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [driver, shared, copyAs, findEdit, findCombo, rounds] {
		if (shared->round >= rounds.size())
			return;
		const Round &current = rounds.at(shared->round);
		QWidget *kfile = pickLiveKFileWidget();
		if (shared->phase == 0)
		{
			if (!kfile)
				return;
			QLineEdit *edit = findEdit(kfile);
			QComboBox *combo = findCombo(kfile);
			if (!edit || !combo || edit->text().isEmpty())
				return;
			static int formed = 0;
			if (++formed < 12)
				return;
			formed = 0;
			std::fprintf(stderr, "FACT pickudl round %d initial edit='%s'\n", shared->round, qPrintable(edit->text()));
			if (!current.pretype.isEmpty())
			{
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, current.pretype);
			}
			if (current.clearFirst)
			{
				edit->setFocus();
				edit->selectAll();
				QTest::keyClick(edit, Qt::Key_Delete);
			}
			if (current.uncheckFirst)
				for (auto *cb : kfile->findChildren<QCheckBox *>())
					if (cb->isVisible() && cb->isChecked())
						cb->setChecked(false);
			// The exact confirmed keyboard pick: the combo takes the focus,
			// the popup opens, End or Home move to the row, Return picks it.
			combo->setFocus();
			combo->showPopup();
			QTest::keyClick(combo->view(), current.pickLast ? Qt::Key_End : Qt::Key_Home);
			QTest::keyClick(combo->view(), Qt::Key_Return);
			if (current.pretype.isEmpty())
				shared->phase = 1;
			else
			{
				// The replacement of the hand-typed extension lands inside
				// the pick cascade — the next tick verifies it in place.
				shared->phase = 1;
			}
			return;
		}
		if (shared->phase == 1)
		{
			// The 600ms observation window of the confirmed steps: the picked
			// filter must STICK — the reverted row was the bug.
			static int observed = 0;
			if (++observed < 24)
				return;
			observed = 0;
			QLineEdit *edit = findEdit(kfile);
			QComboBox *combo = findCombo(kfile);
			if (!edit || !combo)
				return;
			// The empty-name round does not pin the edit content: the platform
			// back-fills its own last-confirmed name memory inside the pick
			// cascade — the checkbox state below is the exact pin of the
			// original divergence (no re-check for the empty name).
			if (!current.pretype.isEmpty() && edit->text() != current.expectEdit)
				qFatal("pickudl round %d: the pick did not replace the hand-typed extension — edit '%s', expected '%s'",
					shared->round, qPrintable(edit->text()), qPrintable(current.expectEdit));
			if (current.expectBox >= 0)
			{
				bool boxChecked = false;
				for (auto *cb : kfile->findChildren<QCheckBox *>())
					if (cb->isVisible())
						boxChecked = cb->isChecked();
				if (boxChecked != (current.expectBox == 1))
					qFatal("pickudl round %d: the append box state after the pick is %d, expected %d — the original re-checks only a replaced non-empty name",
						shared->round, boxChecked ? 1 : 0, current.expectBox);
			}
			if (current.pickLast && combo->currentIndex() != combo->count() - 1)
				qFatal("pickudl round %d: the picked UDL row reverted to index %d — the confirmed bug",
					shared->round, combo->currentIndex());
			if (!current.pickLast && combo->currentIndex() != 0)
				qFatal("pickudl round %d: the All types pick did not land on row 0 (index %d)",
					shared->round, combo->currentIndex());
			if (!current.typed.isEmpty())
			{
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, current.typed);
			}
			shared->phase = 2;
			return;
		}
		if (shared->phase == 2)
		{
			static int settle = 0;
			if (++settle < 6)
				return;
			settle = 0;
			QLineEdit *edit = findEdit(kfile);
			if (!edit)
				return;
			if (edit->text() != current.expectEdit)
				qFatal("pickudl round %d: pre-accept edit '%s', expected '%s'",
					shared->round, qPrintable(edit->text()), qPrintable(current.expectEdit));
			const QStringList wanted = current.cancel
				? QStringList{QStringLiteral("Cancel"), QStringLiteral("Отмена")}
				: QStringList{QStringLiteral("Save"), QStringLiteral("Сохранить")};
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && wanted.contains(label))
				{
					QTest::mouseClick(button, Qt::LeftButton);
					shared->phase = 3;
					return;
				}
			}
			return;
		}
		if (shared->phase == 3)
		{
			if (pickLiveKFileWidget())
				return;
			static int gone = 0;
			if (++gone < 8)
				return;
			gone = 0;
			if (!current.cancel && !QFile::exists(current.written))
				qFatal("pickudl round %d: '%s' was not written", shared->round, qPrintable(current.written));
			std::fprintf(stderr, "FACT pickudl round %d clean (%s)\n", shared->round,
				qPrintable(current.cancel ? QStringLiteral("cancelled") : current.written));
			++shared->round;
			shared->phase = 0;
			if (shared->round >= rounds.size())
			{
				driver->stop();
				std::printf("PASS pickudl: keyboard filter pick sticks, OnTypeChange replaces the hand-typed extension, All types verbatim, replaced name re-checks the append box, bare retype written with the picked first extension (native KDE KFileWidget)\n");
				std::fflush(stdout);
				::_exit(0);
			}
			// The re-open of the next round belongs to the probe mainline:
			// trigger() parks inside the modal exec of the fresh dialog and
			// a trigger issued from within the timer slot itself starves the
			// very timer that drives the rounds.
			shared->needTrigger = true;
			return;
		}
	});
	driver->start(25);
	// The confirming pattern of the working native probes: the action is
	// triggered from the probe mainline — the modal exec of the dialog parks
	// it — and the timer drives every step from inside that nested loop.
	copyAs->trigger();
	for (;;)
	{
		QApplication::processEvents();
		QTest::qWait(20);
		if (shared->needTrigger)
		{
			shared->needTrigger = false;
			copyAs->trigger();
		}
	}
}

// The empty-name half of the OnTypeChange checkbox contract in the WIDGET
// save dialog — the only form where the product owns the append checkbox:
// the original re-checks the box on a type change exactly when replaceExt
// succeeded, and replaceExt fails for the empty name. Round A: driven-off
// box, emptied edit, the UDL pick — the box stays off and nothing is
// written into the empty edit. Round B: typed name, driven-off box, the
// same pick — the extension is replaced AND the box re-checks.
void verifyPickUdlGeneric()
{
	QMainWindow *window = nullptr;
	for (auto *top : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(top))
			window = main;
	if (!window)
		qFatal("pickudl-generic: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("pickudl-generic: no Save a Copy As action");

	struct Shared {
		int round = 0;   // 0 empty-name no-recheck + cancel, 1 non-empty recheck + write
		int phase = 0;   // 0 formed+drive+pick, 1 verify, 2 confirm/cancel, 3 closed
		bool needTrigger = false;
	};
	auto *shared = new Shared();
	auto *driver = new QTimer(qApp);
	const auto scanDialog = []() -> QFileDialog * {
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *dlg = qobject_cast<QFileDialog *>(top))
				if (dlg->isVisible())
					return dlg;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [driver, shared, copyAs, scanDialog] {
		if (shared->round >= 2)
			return;
		const bool emptyRound = shared->round == 0;
		QFileDialog *dlg = scanDialog();
		if (shared->phase == 0)
		{
			if (!dlg)
				return;
			auto *edit = dlg->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
			auto *combo = dlg->findChild<QComboBox *>(QStringLiteral("fileTypeCombo"));
			auto *box = dlg->findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			if (!edit || !combo || !box || edit->text().isEmpty())
				return;
			static int formed = 0;
			if (++formed < 10)
				return;
			formed = 0;
			if (!emptyRound)
			{
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, QStringLiteral("wbox.md"));
			}
			if (box->isChecked())
				box->click();
			if (emptyRound)
			{
				edit->setFocus();
				edit->selectAll();
				QTest::keyClick(edit, Qt::Key_Delete);
			}
			combo->setFocus();
			combo->showPopup();
			QTest::keyClick(combo->view(), Qt::Key_End);
			QTest::keyClick(combo->view(), Qt::Key_Return);
			shared->phase = 1;
			return;
		}
		if (shared->phase == 1)
		{
			static int settle = 0;
			if (++settle < 16)
				return;
			settle = 0;
			auto *edit = dlg->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
			auto *box = dlg->findChild<QCheckBox *>(QStringLiteral("saveAppendExtension"));
			if (!edit || !box)
				return;
			if (emptyRound)
			{
				if (!edit->text().isEmpty())
					qFatal("pickudl-generic round A: the empty edit gained '%s' at the pick — nothing may replace into an empty name",
						qPrintable(edit->text()));
				if (box->isChecked())
					qFatal("pickudl-generic round A: the append box re-checked for the EMPTY name — the original returns false there");
				std::fprintf(stderr, "FACT pickudl-generic round A clean (empty name: box stays off, edit stays empty)\n");
			}
			else
			{
				if (edit->text() != QStringLiteral("wbox.pfx"))
					qFatal("pickudl-generic round B: edit '%s', expected wbox.pfx", qPrintable(edit->text()));
				if (!box->isChecked())
					qFatal("pickudl-generic round B: the append box did not re-check for the replaced non-empty name");
				std::fprintf(stderr, "FACT pickudl-generic round B clean (wbox.pfx replaced, box re-checked)\n");
			}
			shared->phase = 2;
			return;
		}
		if (shared->phase == 2)
		{
			if (emptyRound)
			{
				for (auto *button : dlg->findChildren<QPushButton *>())
				{
					const auto label = NppUiLanguage::plainCaption(button->text());
					if (button->isVisible() && (label == QStringLiteral("Cancel") || label == QStringLiteral("Отмена")))
					{
						button->click();
						shared->phase = 3;
						return;
					}
				}
				return;
			}
			for (auto *button : dlg->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					button->click();
					shared->phase = 3;
					return;
				}
			}
			return;
		}
		if (shared->phase == 3)
		{
			if (scanDialog())
				return;
			static int gone = 0;
			if (++gone < 6)
				return;
			gone = 0;
			++shared->round;
			shared->phase = 0;
			if (shared->round >= 2)
			{
				driver->stop();
				if (!QFile::exists(QStringLiteral("wbox.pfx")))
					qFatal("pickudl-generic: wbox.pfx was not written");
				std::printf("PASS pickudl-generic: empty name never re-checks the append box and stays unreplaced, non-empty name replaces and re-checks (Qt widget dialog)\n");
				std::fflush(stdout);
				::_exit(0);
			}
			shared->needTrigger = true;
			return;
		}
	});
	driver->start(25);
	copyAs->trigger();
	for (;;)
	{
		QApplication::processEvents();
		QTest::qWait(20);
		if (shared->needTrigger)
		{
			shared->needTrigger = false;
			copyAs->trigger();
		}
	}
}

// Path-carrying typed input through the native KDE save dialog — the .pdf.p
// data-loss class of the stage: KDE appends its own derived extension even
// when the typed input is an absolute or a relative-with-directory path,
// and the platform-accepted directory is correct while the filename is
// mangled. Round 0: absolute path with a planted foreign decoy of the very
// mangled name — the write must land at the typed path byte-exact and the
// decoy must survive. Round 1: the absolute target exists — exactly one
// overwrite question for the FINAL recovered path, never for the mangled
// one. Round 2: the same for a relative path with a directory part.
// The exact blocker reproduction of the stage: the foreign sub.dir/copy.pdf.p
// alone in the subdirectory, the target absent — the relative typed input
// sub.dir/copy.pdf confirmed by a fast click SIGSEGVed inside
// KFileWidget::accept (the location-history insertion reselecting items of a
// model the not-yet-written file never joined). The product normalization
// must make the accept safe, the write land byte-exact at the typed target
// and the foreign decoy survive.
// Navigation fidelity probe of the snap-time normalization: the user first
// navigates into navA inside the dialog, then types the relative inner/file
// — the resolution base must be the REAL directory the platform navigated
// to, never the initial one, or the write lands in the wrong directory.
void verifyNavrepro()
{
	auto *window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
	if (!window)
		for (auto *w : QApplication::topLevelWidgets())
			if (auto *candidate = qobject_cast<QMainWindow *>(w))
				window = candidate;
	if (!window)
		qFatal("navrepro: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("navrepro: no Save a Copy As action");

	auto *phase = new int(0);
	auto *driver = new QTimer(qApp);
	const auto findEdit = [](QWidget *kfile) -> QLineEdit * {
		if (!kfile)
			return nullptr;
		for (auto *le : kfile->findChildren<QLineEdit *>())
			if (le->isVisible() && le->parentWidget()
				&& le->parentWidget()->inherits("KUrlComboBox")
				&& !le->parentWidget()->inherits("KFileFilterCombo"))
				return le;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [driver, phase, findEdit] {
		QWidget *kfile = pickLiveKFileWidget();
		if (*phase == 0)
		{
			QLineEdit *edit = findEdit(kfile);
			if (!edit || edit->text().isEmpty())
				return;
			static int formed = 0;
			if (++formed < 12)
				return;
			formed = 0;
			// The location-bar navigation into navA — exactly like the
			// mangling navdir case.
			edit->setFocus();
			edit->selectAll();
			QTest::keyClicks(edit, QStringLiteral("navA"));
			QTest::keyClick(edit, Qt::Key_Return);
			*phase = 1;
			return;
		}
		if (*phase == 1)
		{
			static int navsettle = 0;
			if (++navsettle < 14)
				return;
			navsettle = 0;
			QLineEdit *edit = findEdit(kfile);
			if (!edit)
				return;
			edit->setFocus();
			edit->selectAll();
			QTest::keyClicks(edit, QStringLiteral("inner/copynav.pdf"));
			*phase = 2;
			return;
		}
		if (*phase == 2)
		{
			static int settle = 0;
			if (++settle < 5)
				return;
			settle = 0;
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					QTest::mouseClick(button, Qt::LeftButton);
					*phase = 3;
					return;
				}
			}
			return;
		}
		if (*phase == 3)
		{
			if (pickLiveKFileWidget())
				return;
			static int gone = 0;
			if (++gone < 8)
				return;
			gone = 0;
			driver->stop();
			const QString correct = QDir::current().absoluteFilePath(QStringLiteral("navA/inner/copynav.pdf"));
			const QString wrong = QDir::current().absoluteFilePath(QStringLiteral("inner/copynav.pdf"));
			if (QFile::exists(wrong))
				qFatal("navrepro: the write landed in the INITIAL directory — the normalization base ignores navigation");
			if (!QFile::exists(correct))
				qFatal("navrepro: typed inner/copynav.pdf after navigating into navA never produced navA/inner/copynav.pdf");
			std::printf("PASS navrepro: relative input after in-dialog navigation resolves against the REAL navigated directory\n");
			std::fflush(stdout);
			::_exit(0);
		}
	});
	driver->start(25);
	copyAs->trigger();
	for (;;)
	{
		QApplication::processEvents();
		QTest::qWait(20);
	}
}

void verifyCrashrepro()
{
	auto *window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
	if (!window)
		for (auto *w : QApplication::topLevelWidgets())
			if (auto *candidate = qobject_cast<QMainWindow *>(w))
				window = candidate;
	if (!window)
		qFatal("crashrepro: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("crashrepro: no Save a Copy As action");

	auto *phase = new int(0);
	auto *driver = new QTimer(qApp);
	QObject::connect(driver, &QTimer::timeout, [driver, phase] {
		QWidget *kfile = pickLiveKFileWidget();
		if (*phase == 0)
		{
			if (!kfile)
				return;
			QLineEdit *edit = nullptr;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					edit = le;
			if (!edit || edit->text().isEmpty())
				return;
			static int formed = 0;
			if (++formed < 12)
				return;
			formed = 0;
			edit->setFocus();
			edit->selectAll();
			QTest::keyClicks(edit, QStringLiteral("sub.dir/copy.pdf"));
			std::fprintf(stderr, "FACT crashrepro typed edit='%s'\n", qPrintable(edit->text()));
			*phase = 1;
			return;
		}
		if (*phase == 1)
		{
			// The exact confirmed timing: 100ms after the typing, the plain
			// mouse click on Save.
			static int wait = 0;
			if (++wait < 4)
				return;
			wait = 0;
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					QTest::mouseClick(button, Qt::LeftButton);
					*phase = 2;
					return;
				}
			}
			return;
		}
		if (*phase == 2)
		{
			if (pickLiveKFileWidget())
				return;
			static int gone = 0;
			if (++gone < 8)
				return;
			gone = 0;
			driver->stop();
			const QString target = QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf"));
			if (!QFile::exists(target))
				qFatal("crashrepro: the typed sub.dir/copy.pdf was never written");
			if (QFile::exists(QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf.p"))))
			{
				QFile decoy(QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf.p")));
				if (!decoy.open(QIODevice::ReadOnly) || decoy.readAll() != "OTHER")
					qFatal("crashrepro: the foreign copy.pdf.p bytes were overwritten — the write went OFF TARGET");
			}
			std::printf("PASS crashrepro: relative sub.dir/copy.pdf accept safe, written byte-exact, foreign decoy intact\n");
			std::fflush(stdout);
			::_exit(0);
		}
	});
	driver->start(25);
	// The dirty document of the confirmed report.
	for (auto *view : window->findChildren<QTabWidget *>())
		if (view->count() > 0)
			if (auto *page = qobject_cast<ScintillaEditBase *>(view->widget(0)))
			{
				page->send(SCI_APPENDTEXT, 4, reinterpret_cast<sptr_t>("DIRT"));
				break;
			}
	copyAs->trigger();
	for (;;)
	{
		QApplication::processEvents();
		QTest::qWait(20);
	}
}

void verifyPathsave()
{
	auto *window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
	if (!window)
		for (auto *w : QApplication::topLevelWidgets())
			if (auto *candidate = qobject_cast<QMainWindow *>(w))
				window = candidate;
	if (!window)
		qFatal("pathsave: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("pathsave: no Save a Copy As action");

	// QTest::keyClicks is ASCII-only and the project tree is Cyrillic — the
	// harness hands over an ASCII target directory exactly like the
	// save-asis-focus regression does.
	const QString area = QString::fromLocal8Bit(qgetenv("PREVIEW_PATHSAVE_ABSDIR"));
	if (area.isEmpty() || !QDir(area).exists())
		qFatal("pathsave: ASCII target dir env missing");
	QDir::current().mkpath(QStringLiteral("subdeep"));
	QDir::current().mkpath(QStringLiteral("sub.dir"));
	// The bytes every target must carry exactly — the untouched buffer of the
	// launched document, copied verbatim by the Copy As flow.
	QByteArray sourceBytes;
	{
		QFile source(QStringLiteral("second.txt"));
		if (!source.open(QIODevice::ReadOnly))
			qFatal("pathsave: cannot read the launched source");
		sourceBytes = source.readAll();
	}
	if (sourceBytes.isEmpty())
		qFatal("pathsave: the launched source is empty");
	// The dirty buffer of the confirmed report: the document is modified
	// before the very first dialog — every round then copies exactly these
	// bytes, never the clean disk content.
	for (auto *view : window->findChildren<QTabWidget *>())
		if (view->count() > 0)
			if (auto *page = qobject_cast<ScintillaEditBase *>(view->widget(0)))
			{
				page->send(SCI_APPENDTEXT, 4, reinterpret_cast<sptr_t>("DIRT"));
				break;
			}
	sourceBytes += "DIRT";

	struct Round {
		QString typed;      // what the user types — absolute or relative-with-dir
		QString target;     // the exact file that must be written
		QString decoy;      // the foreign mangled-name neighbour that must survive — empty: none
		bool overwrite;     // the target pre-exists — exactly one question for the final path
		bool cancel = false; // cancel the dialog instead — nothing may be written anywhere
		int settleTicks = 6;   // the pause before the click — 4 reproduces the confirmed 100ms
		int accept = 0;     // 0 mouse click, 1 Space on the focused button, 2 its Alt accelerator
	};
	const QString copyabs = area + QStringLiteral("/copyabs.pdf");
	const QString copyexist = area + QStringLiteral("/copyexist.pdf");
	// PREVIEW_PATHSAVE_SINGLE=mouse|space|alt — the verbatim standalone
	// report: the FIRST and ONLY dialog of the process, nothing typed
	// before, the location history of the platform pristine — the crash
	// shape of the confirmed report never survives the multi-round state.
	const QByteArray single = qgetenv("PREVIEW_PATHSAVE_SINGLE");
	const int singleMethod = single == "space" ? 1 : single == "alt" ? 2 : 0;
	const QList<Round> rounds = !single.isEmpty()
		? QList<Round>{
			{QStringLiteral("sub.dir/copy.pdf"),
				QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf")),
				QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf.p")), false, false, 4, singleMethod},
		}
		: QList<Round>{
		{copyabs, copyabs, area + QStringLiteral("/copyabs.pdf.p"), false},
		{copyexist, copyexist, area + QStringLiteral("/copyexist.pdf.p"), true},
		{QStringLiteral("subdeep/copyrel.foo"),
			QDir::current().absoluteFilePath(QStringLiteral("subdeep/copyrel.foo")),
			QDir::current().absoluteFilePath(QStringLiteral("subdeep/copyrel.foo.f")), false},
		// The exact confirmed blocker: the foreign copy.pdf.p alone in the
		// subdirectory, the target absent — the relative accept SIGSEGVed the
		// platform before the normalization. The dot in the directory name is
		// the verbatim shape of the report.
		{QStringLiteral("sub.dir/copy.pdf"),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf")),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/copy.pdf.p")), false, false, 4},
		// The exact second blocker: the SAME shape confirmed by Space on the
		// focused Save button — the activation on key release never carried a
		// Return and crashed before the confirming-path coverage. The decoy
		// is mandatory, the buffer is dirty — the verbatim report.
		{QStringLiteral("sub.dir/space.pdf"),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/space.pdf")),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/space.pdf.p")), false, false, 4, 1},
		// The third confirming keyboard path: the Alt accelerator of the
		// button caption.
		{QStringLiteral("sub.dir/accel.pdf"),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/accel.pdf")),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/accel.pdf.p")), false, false, 4, 2},
		// The cancel symmetry: a typed relative path cancelled away writes
		// nothing — neither the target nor anything else.
		{QStringLiteral("sub.dir/cancelme.pdf"),
			QDir::current().absoluteFilePath(QStringLiteral("sub.dir/cancelme.pdf")),
			QString(), false, true, 4},
	};
	// Plant the decoys and the overwrite target BEFORE the first dialog ever
	// opens — visible in the listing from the start, exactly like the user's
	// pre-existing files.
	for (const auto &round : rounds)
	{
		if (!round.decoy.isEmpty())
		{
			QFile decoyFile(round.decoy);
			if (!decoyFile.open(QIODevice::WriteOnly))
				qFatal("pathsave: cannot plant the decoy");
			decoyFile.write("FOREIGN-BYTES-MUST-SURVIVE");
			decoyFile.close();
			// The decoy of the blocker rounds is MANDATORY — the crash shape
			// exists only with the foreign neighbour present — the planting
			// is verified byte-exact before any dialog ever opens, a silent
			// plant failure can never degrade the regression into a pass
			// without the very condition it exists for.
			QFile verifyFile(round.decoy);
			if (!verifyFile.open(QIODevice::ReadOnly) || verifyFile.readAll() != "FOREIGN-BYTES-MUST-SURVIVE")
				qFatal("pathsave: the mandatory decoy '%s' never landed on disk", qPrintable(round.decoy));
		}
		if (round.overwrite)
		{
			QFile targetFile(round.target);
			if (!targetFile.open(QIODevice::WriteOnly))
				qFatal("pathsave: cannot plant the overwrite target");
			targetFile.write("PLANTED-TARGET-BYTES");
			targetFile.close();
		}
	}

	struct Shared {
		int round = 0;
		int phase = 0;   // 0 formed+type, 1 settle+click, 2 question/gone, 3 closed
		int questions = 0;
		bool needTrigger = false;
	};
	auto *shared = new Shared();
	auto *driver = new QTimer(qApp);
	const auto findEdit = [](QWidget *kfile) -> QLineEdit * {
		if (!kfile)
			return nullptr;
		for (auto *le : kfile->findChildren<QLineEdit *>())
			if (le->isVisible() && le->parentWidget()
				&& le->parentWidget()->inherits("KUrlComboBox")
				&& !le->parentWidget()->inherits("KFileFilterCombo"))
				return le;
		return nullptr;
	};
	const auto overwriteBox = []() -> QMessageBox * {
		for (auto *top : QApplication::topLevelWidgets())
			if (auto *box = qobject_cast<QMessageBox *>(top))
				if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
					return box;
		return nullptr;
	};
	QObject::connect(driver, &QTimer::timeout, [driver, shared, copyAs, findEdit, overwriteBox, rounds, sourceBytes, single] {
		if (shared->round >= rounds.size())
			return;
		const Round &current = rounds.at(shared->round);
		QWidget *kfile = pickLiveKFileWidget();
		if (shared->phase == 0)
		{
			if (!kfile)
				return;
			QLineEdit *edit = findEdit(kfile);
			if (!edit || edit->text().isEmpty())
				return;
			static int formed = 0;
			if (++formed < 12)
				return;
			formed = 0;
			// The checkbox is persisted across dialogs — drive it ON so the
			// platform auto-extension is active exactly like the confirmed
			// report, and wait for the platform to show the state.
			bool ready = false;
			for (auto *cb : kfile->findChildren<QCheckBox *>())
				if (cb->isVisible())
				{
					if (!cb->isChecked())
						cb->setChecked(true);
					else
						ready = true;
				}
			if (!ready)
				return;
			edit->setFocus();
			edit->selectAll();
			QTest::keyClicks(edit, current.typed);
			std::fprintf(stderr, "FACT pathsave round %d typed '%s' edit='%s'\n",
				shared->round, qPrintable(current.typed), qPrintable(edit->text()));
			shared->phase = 1;
			return;
		}
		if (shared->phase == 1)
		{
			static int settle = 0;
			if (++settle < current.settleTicks)
				return;
			settle = 0;
			const QStringList wanted = current.cancel
				? QStringList{QStringLiteral("Cancel"), QStringLiteral("Отмена")}
				: QStringList{QStringLiteral("Save"), QStringLiteral("Сохранить")};
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && wanted.contains(label))
				{
					button->setFocus();
					if (current.accept == 1)
					{
						// The exact confirmed report: focus the button, then
						// the plain Space key — the activation rides the key
						// release without any Return anywhere.
						QTest::keyClick(button, Qt::Key_Space);
					}
					else if (current.accept == 2)
					{
						// The Alt accelerator of the caption — the letter is
						// the one the platform marked, never assumed.
						const QString text = button->text();
						const int amp = text.indexOf(u'&');
						if (amp < 0 || amp + 1 >= text.size())
							qFatal("pathsave round %d: the button caption carries no accelerator", shared->round);
						const ushort uni = text.at(amp + 1).unicode();
						int key = Qt::Key_unknown;
						if (uni >= 'a' && uni <= 'z')
							key = Qt::Key_A + (uni - 'a');
						else if (uni >= 'A' && uni <= 'Z')
							key = Qt::Key_A + (uni - 'A');
						else if (uni >= '0' && uni <= '9')
							key = Qt::Key_0 + (uni - '0');
						else
							key = (int)uni;   // the unicode key codes of every alphabet
						QTest::keyClick(button, (Qt::Key)key, Qt::AltModifier);
					}
					else
						QTest::mouseClick(button, Qt::LeftButton);
					shared->phase = 2;
					return;
				}
			}
			return;
		}
		if (shared->phase == 2)
		{
			if (auto *box = overwriteBox())
			{
				// Exactly one question, about the FINAL recovered path —
				// the mangled derivation must never be the subject. Note the
				// mangled name contains the final one as a prefix — the
				// negative check must name the full mangled form.
				++shared->questions;
				if (shared->questions > 1)
					qFatal("pathsave round %d: more than one overwrite question", shared->round);
				const QString text = box->text() + box->informativeText();
				const QString finalName = QFileInfo(current.target).fileName();
				if (!text.contains(finalName) || text.contains(finalName + QStringLiteral(".p"))
					|| text.contains(finalName + QStringLiteral(".f")))
					qFatal("pathsave round %d: overwrite question about the WRONG target: '%s'",
						shared->round, qPrintable(text.left(200)));
				for (auto *button : box->findChildren<QPushButton *>())
					if (box->buttonRole(button) == QMessageBox::AcceptRole)
					{
						button->click();
						shared->phase = 3;
						return;
					}
				qFatal("pathsave round %d: overwrite question has no accept button", shared->round);
			}
			if (!current.overwrite && !pickLiveKFileWidget())
				shared->phase = 3;
			return;
		}
		if (shared->phase == 3)
		{
			if (pickLiveKFileWidget())
				return;
			if (overwriteBox())
				return;
			static int gone = 0;
			if (++gone < 6)
				return;
			gone = 0;
			// The round is over — verify the exact landing BEFORE the next
			// one: the typed path byte-exact, the foreign decoy untouched.
			if (current.cancel)
			{
				if (QFile::exists(current.target))
					qFatal("pathsave round %d: the CANCELLED write still produced '%s'",
						shared->round, qPrintable(current.target));
			}
			else
			{
				QFile targetFile(current.target);
				if (!targetFile.open(QIODevice::ReadOnly))
					qFatal("pathsave round %d: typed '%s' never produced '%s'",
						shared->round, qPrintable(current.typed), qPrintable(current.target));
				const QByteArray written = targetFile.readAll();
				if (written != sourceBytes)
					qFatal("pathsave round %d: '%s' carries %d wrong bytes instead of the exact %d source bytes",
						shared->round, qPrintable(current.target), (int)written.size(), (int)sourceBytes.size());
			}
			if (!current.decoy.isEmpty())
			{
				QFile decoyFile(current.decoy);
				if (!decoyFile.open(QIODevice::ReadOnly) || decoyFile.readAll() != "FOREIGN-BYTES-MUST-SURVIVE")
					qFatal("pathsave round %d: the foreign decoy '%s' was overwritten — the write went OFF TARGET",
						shared->round, qPrintable(current.decoy));
			}
			if (current.overwrite && shared->questions != 1)
				qFatal("pathsave round %d: overwrite target written with %d questions instead of exactly one",
					shared->round, shared->questions);
			std::fprintf(stderr, "FACT pathsave round %d clean (%s)\n", shared->round, qPrintable(current.target));
			++shared->round;
			shared->phase = 0;
			shared->questions = 0;
			if (shared->round >= rounds.size())
			{
				driver->stop();
				if (!single.isEmpty())
				{
					std::printf("PASS pathsave-single: the verbatim standalone blocker confirmed by %s — target byte-exact, foreign decoy intact, dirty buffer copied\n", single.constData());
					std::fflush(stdout);
					::_exit(0);
				}
				std::printf("PASS pathsave: absolute typed path written verbatim byte-exact in its own directory, foreign mangled-name decoys never overwritten, overwrite target asks exactly once for the FINAL recovered path, relative-with-directory input verbatim incl. the sub.dir blocker shape at the confirmed 100ms click, Space and Alt accelerator confirmations, cancel writes nothing, dirty buffer byte-exact (native KDE KFileWidget)\n");
				std::fflush(stdout);
				::_exit(0);
			}
			shared->needTrigger = true;
			return;
		}
	});
	driver->start(25);
	copyAs->trigger();
	for (;;)
	{
		QApplication::processEvents();
		QTest::qWait(20);
		if (shared->needTrigger)
		{
			shared->needTrigger = false;
			copyAs->trigger();
		}
	}
}

void verifyMangling()
{
	auto *window = qobject_cast<QMainWindow *>(QApplication::activeWindow());
	if (!window)
		for (auto *w : QApplication::topLevelWidgets())
			if (auto *candidate = qobject_cast<QMainWindow *>(w))
				window = candidate;
	if (!window)
		qFatal("mangling: no main window");
	QAction *copyAs = nullptr;
	for (auto *action : window->findChildren<QAction *>())
		if (action->data().toInt() == IDM_FILE_SAVECOPYAS && action->isEnabled())
			copyAs = action;
	if (!copyAs)
		qFatal("mangling: no Save a Copy As action");

	const bool fastOnlyMode = qEnvironmentVariableIsSet("PREVIEW_FASTTYPE_ONLY");
	if (fastOnlyMode)
	{
		runFasttypeRounds(copyAs, qEnvironmentVariableIntValue("PREVIEW_FASTTYPE_ONLY"));
		::_exit(0);
	}

	// tail reproduces the exact confirmed race of этап 142b: the
	// final keystroke lands and the confirm fires in the same event burst —
	// the product must still write the FULL typed name, never the mid-typing
	// prefix. spaced proves internal spaces of the typed name survive.
	// accept: 0 — physical Shift+Return on the Save button (the exact
	// confirmed report), 1 — the plain button click, 2 — Return inside the
	// location edit. All three confirming paths must deliver the typed name.
	// navdir is LAST: the platform remembers the navigated directory across
	// dialog instances — every case after it would land inside subdeep.
	// navdir: the location-bar navigation into a subdirectory before typing —
	// the bare name must land strictly inside the directory the platform
	// actually accepts in, never back in the initial one.
	struct Case { QString navdir; QString typed; QString tail; QString expect; bool uncheck; int accept; QString pretype; QString decoy; };
	const QList<Case> cases = {
		{QString(), QStringLiteral("copyfoo.foo"), QString(), QStringLiteral("copyfoo.foo"), false, 0},
		{QString(), QStringLiteral(".hidden"), QString(), QStringLiteral(".hidden"), false, 2},
		{QString(), QStringLiteral("copybare"), QString(), QStringLiteral("copybare"), true, 1},
		{QString(), QStringLiteral("copytxt"), QString(), QStringLiteral("copytxt.txt"), false, 2},
		{QString(), QStringLiteral("cop"), QStringLiteral("y"), QStringLiteral("copy.txt"), false, 0},
		{QString(), QStringLiteral("copy me"), QString(), QStringLiteral("copy me.txt"), false, 1},
		{QString(), QStringLiteral("copyretype"), QString(), QStringLiteral("copyretype.txt"), false, 0, QStringLiteral("zzstale")},
		{QString(), QStringLiteral("copyclash.foo"), QString(), QStringLiteral("copyclash.foo"), false, 1, QString(), QStringLiteral("copyclash.foo.f")},
		{QStringLiteral("subdeep"), QStringLiteral("copydeep"), QString(), QStringLiteral("subdeep/copydeep.txt"), false, 0},
	};
	QDir::current().mkpath(QStringLiteral("subdeep"));
	auto *index = new int(-1);
	auto *navDone = new int(0);
	auto *phase = new int(0);   // 0 wait dialog+type, 1 typed settle, 2 clicked
	auto *driver = new QTimer(qApp);
	QObject::connect(driver, &QTimer::timeout, [driver, index, phase, cases, copyAs, navDone] {
		if (*index < 0 || *index >= cases.size())
			return;
		const Case &current = cases.at(*index);
		QWidget *kfile = pickLiveKFileWidget();
		if (!kfile)
			return;
		QLineEdit *edit = nullptr;
		for (auto *le : kfile->findChildren<QLineEdit *>())
			if (le->isVisible() && le->parentWidget()
				&& le->parentWidget()->inherits("KUrlComboBox")
				&& !le->parentWidget()->inherits("KFileFilterCombo"))
				edit = le;
		if (!edit)
			return;
		if (*phase == 0)
		{
			// Wait for the dialog fully formed — the platform keeps rewriting
			// the edit while it assembles (deferred preselection, prefill
			// propagation, listing settle), so typing is only realistic once
			// the dialog had its form time. Stability counting proved flaky
			// against the reused platform widget — a fixed form window is what
			// a user perceives as "the dialog is there".
			static int formed = 0;
			if (!current.navdir.isEmpty() && *navDone == 1)
			{
				// The navigation settle runs free of the form gate below —
				// the location edit legitimately goes empty while the platform
				// enters the directory.
				static int navsettle = 0;
				if (++navsettle < 12)
					return;
				navsettle = 0;
				*navDone = 2;
			}
			// No particular filter is awaited here: the persisted unchecked
			// preference legitimately forces the wildcard (the case four dialog
			// opens on All types exactly like the original) — the form time is
			// purely about the platform finishing its own assembly.
			// After the directory navigation the edit legitimately stays empty
			// in save mode — the form gate only guards the initial assembly.
			if (edit->text().isEmpty() && (current.navdir.isEmpty() || *navDone < 2))
			{
				formed = 0;
				return;
			}
			if (++formed < 12)
				return;
			formed = 0;
			// The checkbox is persisted across dialogs — exactly like the
			// original preference — so every case first drives it to its own
			// required state and waits for the platform to show it.
			{
				bool ready = false;
				for (auto *cb : kfile->findChildren<QCheckBox *>())
					if (cb->isVisible())
					{
						if (cb->isChecked() != !current.uncheck)
							cb->setChecked(!current.uncheck);
						else
							ready = true;
					}
				if (!ready)
					return;
			}
			if (!current.navdir.isEmpty() && !*navDone)
			{
				// The location-bar navigation of the platform: type the
				// directory, confirm — the widget changes into it — then the
				// bare name typed afterwards must land strictly there.
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, current.navdir);
				QTest::keyClick(edit, Qt::Key_Return);
				*navDone = 1;
				return;
			}
			edit->setFocus();
			edit->selectAll();
			if (!current.pretype.isEmpty())
			{
				// The retype probe: a first name is typed and then REPLACED
				// wholesale — the select-all replacement keystroke must not
				// confuse the manual-input tracking, only the last typed text
				// may reach the final path. The truly STALE snapshot needs a
				// confirming input in between — that is what navdir exercises
				// (the navigation Return snapshots the directory text).
				QTest::keyClicks(edit, current.pretype);
				edit->selectAll();
			}
			QTest::keyClicks(edit, current.typed);
			std::fprintf(stderr, "FACT mangling typed '%s' edit='%s'\n", qPrintable(current.typed), qPrintable(edit->text()));
			*phase = 1;
			return;
		}
		if (*phase == 1)
		{
			// The user pause before the click — the platform digests input.
			// For the race cases the tail keystrokes land after the pause and
			// the confirm follows INSIDE THE SAME event burst — exactly the
			// confirmed lost-keystroke report of the stage.
			static int settle = 0;
			const int pause = current.tail.isEmpty() ? 6 : 4;
			if (++settle < pause)
				return;
			settle = 0;
			if (!current.tail.isEmpty())
				QTest::keyClicks(edit, current.tail);
			std::fprintf(stderr, "FACT mangling accept edit='%s'\n", qPrintable(edit->text()));
			if (current.accept == 2)
			{
				// Return straight inside the location edit.
				edit->setFocus();
				QTest::keyClick(edit, Qt::Key_Return);
				*phase = 2;
				return;
			}
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					button->setFocus();
					if (current.accept == 1)
						button->click();
					else
						QTest::keyClick(button, Qt::Key_Return, Qt::ShiftModifier);
					*phase = 2;
					return;
				}
			}
			return;
		}
	});
	driver->start(25);

	const auto abs = [](const QString &n) { return QDir::current().absoluteFilePath(n); };
	const auto spinUntil = [](const std::function<bool()> &pred, int spins) {
		for (int t = 0; t < spins; ++t)
		{
			QApplication::processEvents();
			QTest::qWait(20);
			if (pred())
				return true;
		}
		return pred();
	};
	// The repick pair of the confirmed report: BOTH the final target and the
	// foreign mangled file exist before the first dialog ever opens.
	for (const char *pair : {"copyboth.foo", "copyboth.foo.f"})
	{
		const QString pairName = QString::fromLatin1(pair);
		QFile pairFile(abs(pairName));
		if (!pairFile.open(QIODevice::WriteOnly))
			qFatal("mangling: cannot plant the repick pair");
		pairFile.write(pairName.endsWith(QStringLiteral(".f")) ? "FOREIGN-BYTES-MUST-SURVIVE" : "PLANTED-TARGET-BYTES");
		pairFile.close();
	}
	for (const auto &planted : cases)
		if (!planted.decoy.isEmpty())
		{
			// The foreign mangled file of the confirmed report: planted
			// BEFORE the first dialog ever opens — visible in the listing
			// from the start, exactly like the user's pre-existing file.
			QFile decoyFile(abs(planted.decoy));
			if (!decoyFile.open(QIODevice::WriteOnly))
				qFatal("mangling: cannot plant the decoy");
			decoyFile.write("FOREIGN-BYTES-MUST-SURVIVE");
			decoyFile.close();
		}
	// The repick restoration of the confirmed report: the overwrite question
	// for the correct final target copyboth.foo is DECLINED, the platform
	// mangles the edit asynchronously on the re-show — the product must
	// restore the hand-typed name, and a repeated Save WITHOUT retyping must
	// ask exactly about copyboth.foo again and write only there.
	auto *rphase = new int(0);
	auto *rdriver = new QTimer(qApp);
	QObject::connect(rdriver, &QTimer::timeout, [rphase, copyAs] {
		QWidget *kfile = pickLiveKFileWidget();
		const auto overwriteBox = []() -> QMessageBox * {
			for (auto *top : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(top))
					if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
						return box;
			return nullptr;
		};
		const auto clickBoxButton = [](QMessageBox *box, bool accept) {
			for (auto *button : box->findChildren<QPushButton *>())
			{
				const auto role = box->buttonRole(button);
				if ((accept && role == QMessageBox::AcceptRole) || (!accept && role == QMessageBox::RejectRole))
				{
					button->click();
					return;
				}
			}
		};
		const auto verifyQuestion = [](QMessageBox *box) {
			const QString text = box->text();
			if (!text.contains(QStringLiteral("copyboth.foo")) || text.contains(QStringLiteral("copyboth.foo.f")))
				qFatal("repick: overwrite question about the WRONG target: '%s'", qPrintable(text));
		};
		if (*rphase == 0)
		{
			if (!kfile)
				return;
			static int rformed = 0;
			if (++rformed < 12)
				return;
			QLineEdit *edit = nullptr;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					edit = le;
			if (!edit || edit->text().isEmpty())
				return;
			for (auto *cb : kfile->findChildren<QCheckBox *>())
				if (cb->isVisible() && !cb->isChecked())
					cb->setChecked(true);
			edit->setFocus();
			edit->selectAll();
			QTest::keyClicks(edit, QStringLiteral("copyboth.foo"));
			*rphase = 1;
			return;
		}
		if (*rphase == 1)
		{
			static int rsettle = 0;
			if (++rsettle < 6)
				return;
			rsettle = 0;
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					button->setFocus();
					QTest::mouseClick(button, Qt::LeftButton);
					*rphase = 2;
					return;
				}
			}
			return;
		}
		if (*rphase == 2)
		{
			if (auto *box = overwriteBox())
			{
				verifyQuestion(box);
				clickBoxButton(box, false);   // decline — the repick re-entry
				*rphase = 3;
			}
			return;
		}
		if (*rphase == 3)
		{
			if (!kfile)
				return;
			// The FAST repick of the confirmed report: the repeated click
			// lands at the first visibility of the re-shown field — no
			// retyping, no waiting for the platform to settle.
			static int rwait = 0;
			if (++rwait < 2)
				return;
			QLineEdit *edit = nullptr;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					edit = le;
			if (!edit || edit->text().isEmpty())
				return;
			std::fprintf(stderr, "FACT repick re-show edit='%s'\n", qPrintable(edit->text()));
			if (edit->text() != QStringLiteral("copyboth.foo"))
				qFatal("repick: the re-shown edit holds '%s' instead of the hand-typed copyboth.foo", qPrintable(edit->text()));
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					button->setFocus();
					QTest::mouseClick(button, Qt::LeftButton);   // repeated Save WITHOUT retyping
					*rphase = 4;
					return;
				}
			}
			return;
		}
		if (*rphase == 4)
		{
			if (auto *box = overwriteBox())
			{
				verifyQuestion(box);
				clickBoxButton(box, true);   // confirmed — the write happens
				*rphase = 5;
			}
			return;
		}
	});
	rdriver->start(25);
	copyAs->trigger();
	const auto pairTarget = abs(QStringLiteral("copyboth.foo"));
	if (!spinUntil([&] {
			QFile target(pairTarget);
			return target.open(QIODevice::ReadOnly) && target.readAll() != "PLANTED-TARGET-BYTES";
		}, 600))
		qFatal("repick: the repeated Save never wrote copyboth.foo");
	{
		QFile decoyFile(abs(QStringLiteral("copyboth.foo.f")));
		if (!decoyFile.open(QIODevice::ReadOnly) || decoyFile.readAll() != "FOREIGN-BYTES-MUST-SURVIVE")
			qFatal("repick: the foreign copyboth.foo.f was overwritten");
	}
	if (*rphase < 5)
		qFatal("repick: the scenario never reached the confirmed write (phase %d)", *rphase);
	// The no-clobber guarantee of the restoration: real input after the
	// repick re-show — typed EARLY inside the deferred window and LATE after
	// it — must never be replaced by the pending restoration.
	for (int round = 0; round < 2; ++round)
	{
		const bool early = round == 0;
		const QString wanted = early ? QStringLiteral("retaken.txt") : QStringLiteral("laterwin.txt");
		auto *xphase = new int(0);
		auto *typed = new bool(false);
		auto *xdriver = new QTimer(qApp);
		QObject::connect(xdriver, &QTimer::timeout, [xphase, typed, wanted, early] {
			// The CURRENT dialog only: with the reused platform windows of the
			// earlier rounds still visible a blind pick can land in a finished
			// zombie dialog whose buttons click into nothing. The live dialog
			// is the active modal one — prefer it strictly.
			QWidget *kfile = pickLiveKFileWidget();
			const auto findEdit = [kfile]() -> QLineEdit * {
				if (!kfile)
					return nullptr;
				for (auto *le : kfile->findChildren<QLineEdit *>())
					if (le->isVisible() && le->parentWidget()
						&& le->parentWidget()->inherits("KUrlComboBox")
						&& !le->parentWidget()->inherits("KFileFilterCombo"))
						return le;
				return nullptr;
			};
			const auto clickSave = [kfile]() -> bool {
				for (auto *button : kfile->findChildren<QPushButton *>())
				{
					const auto label = NppUiLanguage::plainCaption(button->text());
					if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
					{
						QTest::mouseClick(button, Qt::LeftButton);
						return true;
					}
				}
				return false;
			};
			if (*xphase == 0)
			{
				if (auto *edit = findEdit())
				{
					static int xformed = 0;
					if (++xformed < 12)
						return;
					xformed = 0;
					if (edit->text().isEmpty())
						return;
					edit->setFocus();
					edit->selectAll();
					QTest::keyClicks(edit, QStringLiteral("copyboth.foo"));
					*xphase = 1;
				}
				return;
			}
			if (*xphase == 1)
			{
				static int xsettle = 0;
				if (++xsettle < 6)
					return;
				xsettle = 0;
				if (clickSave())
					*xphase = 2;
				return;
			}
			if (*xphase == 2)
			{
				// Decline the overwrite question — the repick re-entry.
				for (auto *top : QApplication::topLevelWidgets())
					if (auto *box = qobject_cast<QMessageBox *>(top))
						if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
						{
							for (auto *button : box->findChildren<QPushButton *>())
								if (box->buttonRole(button) == QMessageBox::RejectRole)
								{
									button->click();
									*xphase = 3;
									return;
								}
						}
				return;
			}
			if (*xphase == 3)
			{
				// The new input of the user: EARLY — straight inside the
				// deferred restoration window, LATE — only after it ended.
				if (!kfile)
					return;
				static int xwait = 0;
				const int need = early ? 10 : 56;
				if (++xwait < need)
					return;
				xwait = 0;
				if (auto *edit = findEdit())
				{
					// The re-shown dialog assembles asynchronously — the fast
					// user input lands once the field actually carries text.
					if (edit->text().isEmpty())
						return;
					edit->setFocus();
					edit->selectAll();
					QTest::keyClicks(edit, wanted);
					std::fprintf(stderr, "FACT noclobber typed edit='%s'\n", qPrintable(edit->text()));
					*typed = true;
					*xphase = 4;
				}
				return;
			}
			if (*xphase == 4)
			{
				// Across the whole remaining restoration window the typed
				// text must survive untouched — the pending restoration is
				// cancelled by the real input, early or late.
				static int xguard = 0;
				if (++xguard < 60)
				{
					if (auto *edit = findEdit())
					{
						if (*typed && edit->text() != wanted)
							qFatal("noclobber: the restoration replaced the user input '%s' with '%s'",
								qPrintable(wanted), qPrintable(edit->text()));
					}
					return;
				}
				xguard = 0;
				if (clickSave())
				{
					*xphase = 5;
				}
				return;
			}
		});
		xdriver->start(25);
		copyAs->trigger();
		const auto expectName = wanted;
		if (!spinUntil([&] { return QFile::exists(abs(expectName)); }, 600))
			qFatal("noclobber: '%s' never written", qPrintable(expectName));
		if (*xphase < 5)
			qFatal("noclobber: round %d never reached the write (phase %d)", round, *xphase);
		::unlink(abs(expectName).toLocal8Bit().constData());
		std::fprintf(stderr, "FACT noclobber round %d clean\n", round);
		xdriver->stop();
		xdriver->deleteLater();
	}
	// The checkbox/filter continuity of the confirmed report: copy typed
	// with an existing copy.txt, overwrite declined — the fresh repick
	// dialog must keep the append checkbox and the concrete filter, so a
	// bare second lands exactly as second.txt.
	{
		QFile copyTxt(abs(QStringLiteral("copy.txt")));
		if (!copyTxt.open(QIODevice::WriteOnly))
			qFatal("noclobber: cannot plant copy.txt");
		copyTxt.write("PLANTED-COPY-TXT");
		copyTxt.close();
	}
	auto *cphase = new int(0);
	auto *cdriver = new QTimer(qApp);
	QObject::connect(cdriver, &QTimer::timeout, [cphase] {
		QWidget *kfile = pickLiveKFileWidget();
		const auto findEdit = [kfile]() -> QLineEdit * {
			if (!kfile)
				return nullptr;
			for (auto *le : kfile->findChildren<QLineEdit *>())
				if (le->isVisible() && le->parentWidget()
					&& le->parentWidget()->inherits("KUrlComboBox")
					&& !le->parentWidget()->inherits("KFileFilterCombo"))
					return le;
			return nullptr;
		};
		const auto clickSave = [kfile]() -> bool {
			for (auto *button : kfile->findChildren<QPushButton *>())
			{
				const auto label = NppUiLanguage::plainCaption(button->text());
				if (button->isVisible() && (label == QStringLiteral("Save") || label == QStringLiteral("Сохранить")))
				{
					button->setFocus();
					QTest::mouseClick(button, Qt::LeftButton);
					return true;
				}
			}
			return false;
		};
		if (*cphase == 0)
		{
			if (auto *edit = findEdit())
			{
				static int cformed = 0;
				if (++cformed < 12)
					return;
				if (edit->text().isEmpty())
					return;
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, QStringLiteral("copy"));
				*cphase = 1;
			}
			return;
		}
		if (*cphase == 1)
		{
			static int csettle = 0;
			if (++csettle < 6)
				return;
			csettle = 0;
			if (clickSave())
				*cphase = 2;
			return;
		}
		if (*cphase == 2)
		{
			for (auto *top : QApplication::topLevelWidgets())
				if (auto *box = qobject_cast<QMessageBox *>(top))
					if (box->objectName() == QStringLiteral("sessionOverwriteConfirm") && box->isVisible())
					{
						for (auto *button : box->findChildren<QPushButton *>())
							if (box->buttonRole(button) == QMessageBox::RejectRole)
							{
								button->click();
								*cphase = 3;
								return;
							}
					}
			return;
		}
		if (*cphase == 3)
		{
			if (auto *edit = findEdit())
			{
				static int cwait = 0;
				if (++cwait < 10)
					return;
				if (edit->text().isEmpty())
					return;
				// The state continuity check of the report: the append checkbox
				// must still be checked in the fresh dialog.
				bool boxChecked = false;
				for (auto *cb : kfile->findChildren<QCheckBox *>())
					if (cb->isVisible() && cb->isChecked())
						boxChecked = true;
				std::fprintf(stderr, "FACT continuity checkbox=%d edit='%s'\n", int(boxChecked), qPrintable(edit->text()));
				if (!boxChecked)
					qFatal("continuity: the append checkbox is clear in the repick dialog");
				edit->setFocus();
				edit->selectAll();
				QTest::keyClicks(edit, QStringLiteral("secondcopy"));
				*cphase = 4;
			}
			return;
		}
		if (*cphase == 4)
		{
			static int csettle2 = 0;
			if (++csettle2 < 6)
				return;
			csettle2 = 0;
			if (clickSave())
				*cphase = 5;
			return;
		}
	});
	cdriver->start(25);
	copyAs->trigger();
	if (!spinUntil([&] { return QFile::exists(abs(QStringLiteral("secondcopy.txt"))); }, 600))
		qFatal("continuity: bare secondcopy never landed as secondcopy.txt");
	if (*cphase < 5)
		qFatal("continuity: the scenario never reached the write (phase %d)", *cphase);
	if (QFile::exists(abs(QStringLiteral("secondcopy"))))
		qFatal("continuity: bare extension-less secondcopy written — the append state was lost");
	::unlink(abs(QStringLiteral("secondcopy.txt")).toLocal8Bit().constData());
	runFasttypeRounds(copyAs, -1);

	std::fprintf(stderr, "FACT continuity scenario clean\n");
	std::fprintf(stderr, "FACT repick scenario clean\n");

	for (int c = 0; c < cases.size(); ++c)
	{
		const auto &current = cases.at(c);
		::unlink(abs(current.expect).toLocal8Bit().constData());
		const auto before = QDir(QDir::current()).entryList(QDir::Files | QDir::Hidden);
		if (current.expect != current.typed)
			::unlink(abs(current.typed).toLocal8Bit().constData());
		*index = c;
		*phase = 0;
		*navDone = current.navdir.isEmpty() ? 2 : 0;
		copyAs->trigger();
		if (!spinUntil([&] { return QFile::exists(abs(current.expect)); }, 400))
			qFatal("mangling: typed '%s' did not produce exactly '%s'", qPrintable(current.typed), qPrintable(current.expect));
		// No stray file may appear: the platform append must never leak into
		// the final path — copyfoo.foo.f, .hidden.h, cop.txt, copy me.txt.txt.
		// Compared as a before/after delta so the earlier cases never confuse
		// the prefix matching.
		QDir here(QDir::current());
		const auto after = here.entryList(QDir::Files | QDir::Hidden);
		for (const auto &entry : after)
			if (!before.contains(entry) && entry != current.expect)
				qFatal("mangling: stray sibling '%s' beside '%s'", qPrintable(entry), qPrintable(current.expect));
		if (!current.decoy.isEmpty())
		{
			QFile decoyFile(abs(current.decoy));
			if (!decoyFile.open(QIODevice::ReadOnly) || decoyFile.readAll() != "FOREIGN-BYTES-MUST-SURVIVE")
				qFatal("mangling: the foreign decoy '%s' was overwritten", qPrintable(current.decoy));
		}
		std::fprintf(stderr, "FACT mangling case '%s' clean\n", qPrintable(current.typed));
	}
	std::printf("PASS native KDE mangling: manual copyfoo.foo verbatim, dotfile .hidden verbatim, unchecked platform checkbox keeps copybare extension-less, no filter auto-switch corruption\n");
	std::fflush(stdout);
	::_exit(0);
}

void verify()
{
	if (!hasKdeTranslations())
	{
		std::puts("SKIP KDE platform theme or its Russian translation catalogs unavailable");
		qApp->quit();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_LIVE"))
	{
		verifyLiveSwitch();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_COPYOPEN"))
	{
		verifyCopyOpen();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_OPENFILTERS"))
	{
		verifyOpenFilters();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_OPENAPPEND"))
	{
		verifyOpenAppend();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_PICKUDL"))
	{
		verifyPickUdl();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_PICKUDL_GENERIC"))
	{
		verifyPickUdlGeneric();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_PATHSAVE"))
	{
		verifyPathsave();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_CRASHREPRO"))
	{
		verifyCrashrepro();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_NAVREPRO"))
	{
		verifyNavrepro();
		return;
	}
	if (qEnvironmentVariableIsSet("PREVIEW_PLATFORM_MANGLING"))
	{
		verifyMangling();
		return;
	}
	const bool ru = qEnvironmentVariable("NPP_UI_LANGUAGE") == "russian";
	const QString cancel = ru ? "Отмена" : "Cancel", open = ru ? "Открыть" : "Open";
	QMessageBox box(QMessageBox::Question, {}, {}, QMessageBox::Ok | QMessageBox::Cancel);
	if (NppUiLanguage::plainCaption(box.button(QMessageBox::Cancel)->text()) != cancel)
		qFatal("Wrong standard Cancel button: %s (run language %s, expected %s)", qPrintable(box.button(QMessageBox::Cancel)->text()),
			qgetenv("NPP_UI_LANGUAGE").constData(), qPrintable(cancel));

	verifyDirtyReload();
	QFileDialog chooser;
	chooser.open();
	QApplication::processEvents();
	for (auto *top : QApplication::topLevelWidgets())
		if (top->isVisible())
			for (auto *part : top->findChildren<QWidget *>())
				if (part->inherits("KFileWidget"))
				{
					QStringList buttons;
					for (auto *button : top->findChildren<QPushButton *>())
						if (button->isVisible())
							buttons.append(NppUiLanguage::plainCaption(button->text()));
					if (!buttons.contains(open) || !buttons.contains(cancel))
						qFatal("Wrong native KDE buttons: %s", qPrintable(buttons.join(", ")));
					std::printf("PASS %s standard buttons, safe Enter on dirty reload and native KDE file chooser\n", ru ? "Russian" : "English");
					chooser.reject();
					qApp->quit();
					return;
				}
	qFatal("The installed KDE platform theme did not display a KFileWidget");
}

void schedule()
{
	qunsetenv("LD_PRELOAD"); // KIO helpers must not start another probe.
	QTimer::singleShot(0, verify);
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
