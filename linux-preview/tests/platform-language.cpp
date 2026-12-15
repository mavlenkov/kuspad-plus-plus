#include "../ui-language.h"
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
#include <QMessageBox>
#include <QPluginLoader>
#include <QPointer>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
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
