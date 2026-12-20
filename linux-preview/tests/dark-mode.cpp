// Behavioural probe of IDD_PREFERENCE_SUB_DARKMODE in the port: the mode
// triad with live application, the seven tones with the exact colors of
// NppDarkMode.cpp, the customized twelve with the reset split menu, the
// per-mode editor theme memory, follow-system re-resolution, persistence
// across restarts and the migration of pre-existing profiles.
#include "menuCmdID.h"
#include "ScintillaEditBase.h"
#include "dark-mode.h"
#include "style-theme.h"
#include "ui-language.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QColorDialog>
#include <QDialog>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QTest>
#include <QProxyStyle>
#include <cstdio>

namespace
{

// A Qt style whose standard palette is dark — the acceptance reproduction of
// a desktop style that cannot lend any light colors. Installed only for the
// darkstyle stage, inside the preloaded probe's startup function: early
// enough that the seeded-mode startup resolution already faces it.
class DarkProxyStyle final : public QProxyStyle
{
public:
	DarkProxyStyle() : QProxyStyle(QStringLiteral("fusion")) {}
	QPalette standardPalette() const override
	{
		QPalette palette = QProxyStyle::standardPalette();
		const QColor dark(0x11, 0x11, 0x11), light(0xEE, 0xEE, 0xEE);
		for (auto role : {QPalette::Window, QPalette::Button, QPalette::Base})
			palette.setColor(role, dark);
		for (auto role : {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
			palette.setColor(role, light);
		return palette;
	}
};



void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("DarkMode probe: %s", message);
}

void pass(const char *message)
{
	std::fprintf(stderr, "PASS %s\n", message);
	std::fflush(stderr);
	std::exit(0);
}

void pump(int ms)
{
	QTest::qWait(ms);
}

QSettings settings()
{
	return QSettings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
}

void command(QMainWindow &window, int id)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == id && item->isEnabled())
		{
			item->trigger();
			return;
		}
	qFatal("DarkMode probe: missing command %d", id);
}

QMainWindow &window()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *main = qobject_cast<QMainWindow *>(widget))
			return *main;
	qFatal("DarkMode probe: no main window");
}

QTabWidget *mainTabs(QMainWindow &win)
{
	return win.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
}

ScintillaEditBase &editorOf(QMainWindow &win)
{
	auto *tabs = mainTabs(win);
	check(tabs && tabs->currentWidget(), "a current document exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

// The Dark Mode row of the original category order: Editing 2 then Dark Mode
// then Margins — position 5 of the port's list (0-based).
void openPreferencesAtRow(QMainWindow &win, int targetRow, const std::function<void(QDialog *)> &body)
{
	QTimer::singleShot(0, [targetRow, body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *list = dialog->findChild<QListWidget *>();
		check(list && targetRow < list->count(), "category list exists");
		list->setCurrentRow(targetRow);
		QCoreApplication::processEvents();
		body(dialog);
		dialog->accept();
		QCoreApplication::processEvents();
	});
	command(win, IDM_SETTING_PREFERENCE);
}

void openPreferencesAtDarkMode(QMainWindow &win, const std::function<void(QDialog *)> &body)
{
	QTimer::singleShot(0, [body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		auto *list = dialog->findChild<QListWidget *>();
		check(list, "category list exists");
		bool found = false;
		for (int row = 0; row < list->count(); ++row)
			if (list->item(row)->text() == NppUiLanguage::attribute("Preference/DarkMode", "title"))
			{
				list->setCurrentRow(row);
				found = true;
				break;
			}
		check(found, "Dark Mode category exists");
		QCoreApplication::processEvents();
		body(dialog);
		dialog->accept();
		QCoreApplication::processEvents();
	});
	command(win, IDM_SETTING_PREFERENCE);
}

void closePreferences()
{
	if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
		dialog->accept();
	pump(120);
}

// ---------- unit: the exact tables and the ini logic ----------

void stageUnit()
{
	const auto black = NppDarkMode::defaultColors(NppDarkMode::blackTone);
	check(black.background == 0x202020 && black.softerBackground == 0x383838 && black.hotBackground == 0x454545,
		"black tone backgrounds exact");
	check(black.pureBackground == 0x202020 && black.errorBackground == 0xB00000, "black pure/error exact");
	check(black.text == 0xE0E0E0 && black.darkerText == 0xC0C0C0 && black.disabledText == 0x808080, "black texts exact");
	check(black.linkText == 0xFFFF00, "black link exact");
	check(black.edge == 0x646464 && black.hotEdge == 0x9B9B9B && black.disabledEdge == 0x484848,
		"black edges exact — the 0x1C1C1C edge offset belongs to the tones, not the black base");
	const auto red = NppDarkMode::defaultColors(NppDarkMode::redTone);
	check(red.background == 0x302020 && red.softerBackground == 0x483838 && red.hotBackground == 0x554545,
		"red tone adds 0x10 to the red lane of the backgrounds");
	check(red.edge == 0x908080 && red.hotEdge == 0xAB9B9B && red.disabledEdge == 0x584848, "red tone edges exact");
	check(red.text == black.text && red.errorBackground == black.errorBackground, "tone offsets never touch text/error");
	const auto blue = NppDarkMode::defaultColors(NppDarkMode::blueTone);
	check(blue.background == 0x202040 && blue.pureBackground == 0x202040, "blue tone adds 0x20 to the blue lane");
	const auto purple = NppDarkMode::defaultColors(NppDarkMode::purpleTone);
	check(purple.background == 0x302040, "purple is red+blue lanes");
	const auto cyan = NppDarkMode::defaultColors(NppDarkMode::cyanTone);
	check(cyan.background == 0x203040, "cyan is green+blue lanes");
	const auto olive = NppDarkMode::defaultColors(NppDarkMode::oliveTone);
	check(olive.background == 0x303020, "olive is red+green lanes");
	check(NppDarkMode::defaultColors(NppDarkMode::customizedTone).background == black.background,
		"customized reads the black default table like the original default branch");
	check(NppDarkMode::defaultColors(99).background == black.background, "out-of-range tone is black");

	QSettings ini = settings();
	ini.setValue(QLatin1String(NppDarkMode::toneKey), 7);
	check(NppDarkMode::tone(ini) == NppDarkMode::blackTone, "tone 7 falls back to black like Parameters.cpp");
	ini.setValue(QLatin1String(NppDarkMode::toneKey), 32);
	check(NppDarkMode::tone(ini) == NppDarkMode::customizedTone, "tone 32 is customized");
	ini.remove(QLatin1String(NppDarkMode::toneKey));

	check(NppDarkMode::mode(ini) == NppDarkMode::followSystem, "absent mode key means follow-system — the pre-page profile behaviour");
	ini.setValue(QLatin1String(NppDarkMode::modeKey), 99);
	check(NppDarkMode::mode(ini) == NppDarkMode::followSystem, "out-of-range mode falls back to follow-system");
	ini.setValue(QLatin1String(NppDarkMode::modeKey), 1);
	check(NppDarkMode::mode(ini) == NppDarkMode::darkMode, "mode 1 is dark");
	ini.remove(QLatin1String(NppDarkMode::modeKey));

	auto custom = NppDarkMode::defaultColors(NppDarkMode::redTone);
	NppDarkMode::writeCustomColors(ini, custom);
	const auto readBack = NppDarkMode::customColors(ini);
	check(readBack.background == custom.background && readBack.hotEdge == custom.hotEdge && readBack.errorBackground == custom.errorBackground,
		"customized twelve round-trip through the original attribute names");
	check(ini.contains(QStringLiteral("DarkMode/CustomColorMain")) && ini.contains(QStringLiteral("DarkMode/CustomColorEdge")),
		"the ini keys carry the GUIConfig attribute names of the original");
	ini.remove(QStringLiteral("DarkMode"));
	pass("unit: exact tone tables, ini validation of Parameters.cpp, customized round-trip");
}

// ---------- ui: page composition in the catalog languages ----------

static QSize darkPageHint;
static QSize generalPageHint;


void stageUi()
{
	auto &win = window();
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		auto *light = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"));
		auto *dark = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"));
		auto *follow = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeFollow"));
		check(light && dark && follow, "the mode triad exists");
		check(light->text() == NppUiLanguage::dialog("Preference/DarkMode", IDC_RADIO_DARKMODE_LIGHTMODE), "light caption from the catalog");
		check(dark->text() == NppUiLanguage::dialog("Preference/DarkMode", IDC_RADIO_DARKMODE_DARKMODE), "dark caption from the catalog");
		check(!follow->text().contains(QStringLiteral("Windows")), "the follow caption never binds Windows on Linux");
		const QString expected7133 = QString(NppUiLanguage::dialog("Preference/DarkMode", IDC_RADIO_DARKMODE_FOLLOWWINDOWS)).replace(QStringLiteral("Windows"), QStringLiteral("system"));
		check(follow->text() == expected7133, "follow caption is the catalog 7133 with only the binding adapted");
		for (int tone : {0, 1, 2, 3, 4, 5, 6})
			check(dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone%1").arg(tone)), "tone radio exists");
		check(dialog->findChild<QRadioButton *>(QStringLiteral("darkModeToneCustomized")), "customized radio exists");
		for (int index = 1; index <= 12; ++index)
		{
			check(dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor%1").arg(index)), "twelve swatches exist");
			auto *label = dialog->findChild<QLabel *>(QStringLiteral("darkModeColorLabel%1").arg(index));
			check(label && !label->text().isEmpty(), "twelve labels exist with text");
			check(label->sizeHint().width() > 10, "labels are not collapsed");
		}
		auto *reset = dialog->findChild<QToolButton *>(QStringLiteral("darkModeReset"));
		check(reset && reset->menu(), "reset split button exists with a menu");
		check(reset->menu()->actions().size() == 7, "the reset menu has the seven tones of the original");
		check(reset->menu()->actions().first()->text() == NppUiLanguage::dialog("Preference/DarkMode", 7102),
			"the first reset entry is Black like IDD_CUSTOMIZED_RESET_BUTTON");
		// Factory state of a fresh profile: follow-system checked, tones
		// answer the effective desktop darkness of the test harness (light).
		check(follow->isChecked(), "a fresh profile follows the system");
		check(!dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone0"))->isEnabled()
			|| NppDarkMode::systemDark(false), "tones disable outside an effective dark mode");
		check(reset->text() == NppUiLanguage::dialog("Preference/DarkMode", IDD_CUSTOMIZED_RESET_BUTTON), "reset caption from the catalog");
		for (int tone : {0, 1, 2, 3, 4, 5, 6})
		{
			auto *toneRadio = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone%1").arg(tone));
			check(!toneRadio->text().isEmpty() && toneRadio->sizeHint().width() < 200, "tone captions stay short");
		}
		// Small-screen fitness, measured honestly: the reference is the same
		// dialog standing on its first (long accepted) category — the Dark
		// Mode page must not push the dialog beyond what the settings already
		// are, and the absolute ceiling keeps it inside a 1024x768 desktop
		// with its title bar and panels. QLabel size hints are the full
		// untruncated captions — nothing is clipped by construction of the
		// layouts, so the page either fits or the dialog grows, which is
		// exactly what is bounded here.
		darkPageHint = dialog->sizeHint();
	});
	openPreferencesAtRow(win, 0, [](QDialog *dialog) {
		generalPageHint = dialog->sizeHint();
	});
	check(darkPageHint.width() <= generalPageHint.width() + 60 && darkPageHint.height() <= generalPageHint.height() + 60,
		qPrintable(QStringLiteral("the page does not outgrow the existing settings dialog (dark %1x%2 vs first page %3x%4)")
			.arg(darkPageHint.width()).arg(darkPageHint.height()).arg(generalPageHint.width()).arg(generalPageHint.height())));
	check(darkPageHint.width() <= 980 && darkPageHint.height() <= 700,
		qPrintable(QStringLiteral("the dialog stays inside a small 1024x768 desktop (%1x%2)").arg(darkPageHint.width()).arg(darkPageHint.height())));
	pass("ui: page composition, catalog captions of both languages, factory enablement, small-screen fitness");
}

// ---------- switch: live application without restart ----------

void stageSwitch()
{
	auto &win = window();
	auto &editor = editorOf(win);
	// Dirty state, selection and undo depth the mode switch must not touch.
	const auto initialLength = editor.send(SCI_GETLENGTH);
	editor.send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("darkmode-probe"));
	editor.send(SCI_SETSEL, 0, 4);
	pump(80);
	const auto lightBack = editor.send(SCI_STYLEGETBACK, STYLE_DEFAULT);
	const QPalette lightPalette = qApp->palette();
	const auto modifyBefore = editor.send(SCI_GETMODIFY);
	check(modifyBefore, "the document is dirty before the switch — the probe state itself proves it");
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(300);
	check(editor.send(SCI_GETMODIFY) == modifyBefore, "the modify flag is untouched by the dark switch");
	check(settings().value(QLatin1String(NppDarkMode::modeKey)).toInt() == NppDarkMode::darkMode, "the dark radio writes the mode live");
	const QPalette dark = qApp->palette();
	check(dark.color(QPalette::Window).rgb() == 0xFF202020, "Window role is the dialog background of the black tone");
	check(dark.color(QPalette::Base).rgb() == 0xFF202020, "Base role is the content background");
	check(dark.color(QPalette::Highlight).rgb() == 0xFF454545, "Highlight is the hot track item");
	check(dark.color(QPalette::Text).rgb() == 0xFFE0E0E0, "Text role is the tone text");
	check(dark.color(QPalette::Disabled, QPalette::Text).rgb() == 0xFF808080, "disabled text exact");
	check(dark.color(QPalette::Link).rgb() == 0xFFFFFF00, "link exact");
	const auto darkBack = editor.send(SCI_STYLEGETBACK, STYLE_DEFAULT);
	check(darkBack != lightBack, "the editor restyles live into the dark theme");
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"the dark slot theme is DarkModeDefault.xml like the original default");
	check(editor.send(SCI_GETSELECTIONSTART) == 0 && editor.send(SCI_GETSELECTIONEND) == 4, "selection survives the mode switch");
	{
		const auto length = editor.send(SCI_GETLENGTH);
		QByteArray content(length + 1, 0);
		editor.send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(content.data()));
		check(content.startsWith("darkmode-probe"), "document bytes survive the mode switch");
	}
	editor.send(SCI_UNDO);
	pump(60);
	check(editor.send(SCI_GETLENGTH) == initialLength, "undo survives the mode switch — history depth intact");
	editor.send(SCI_REDO);
	pump(60);
	check(editor.send(SCI_GETMODIFY) == modifyBefore, "the modify flag survives undo/redo across the switches");
	// Tone switching live: red tone backgrounds shift exactly by the offset.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone1"))->click();
	});
	pump(250);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF302020, "red tone applies live with the exact offset");
	check(settings().value(QLatin1String(NppDarkMode::toneKey)).toInt() == 1, "the tone writes live");
	// Back to light: the startup palette returns, the editor theme follows.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"))->click();
	});
	pump(300);
	check(editor.send(SCI_GETMODIFY) == modifyBefore, "the modify flag is untouched by the light switch back");
	check(qApp->palette().color(QPalette::Window) == lightPalette.color(QPalette::Window),
		"the light radio restores the pre-override palette");
	check(editor.send(SCI_STYLEGETBACK, STYLE_DEFAULT) == lightBack, "the editor is back in the light theme");
	pass("switch: live palette with exact tone colors, theme swap, data/undo/selection intact");
}

// ---------- custom: pickers, reset split menu, cancel ----------

void stageCustom()
{
	auto &win = window();
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
		pump(150);
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeToneCustomized"))->click();
	});
	pump(250);
	check(settings().value(QLatin1String(NppDarkMode::toneKey)).toInt() == NppDarkMode::customizedTone, "customized tone writes");
	// The picker dialog: Cancel leaves everything exactly as it was.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor1"));
		check(picker && picker->isEnabled(), "the content background swatch is enabled under customized");
		QTimer::singleShot(0, [] {
			auto *chooser = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
			check(chooser, "the colour dialog opens");
			chooser->reject();
		});
		picker->click();
		pump(200);
	});
	check(!settings().contains(QStringLiteral("DarkMode/CustomColorMain")), "cancel writes nothing, exactly like ColourPicker");
	// OK with a real color: drive the dialog to a chosen value and accept.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor1"));
		QTimer::singleShot(0, [] {
			auto *chooser = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
			check(chooser, "the colour dialog opens for the OK path");
			chooser->setCurrentColor(QColor(0x12, 0x34, 0x56));
			chooser->accept();
		});
		picker->click();
		pump(250);
	});
	check(settings().value(QStringLiteral("DarkMode/CustomColorMain")).toLongLong() == 0x123456, "OK writes the picked color live");
	check(qApp->palette().color(QPalette::Base).rgb() == 0xFF123456, "the customized content background recolors the palette live");
	// The reset split button: the main press resets to black defaults.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QToolButton *>(QStringLiteral("darkModeReset"))->click();
	});
	pump(200);
	check(settings().value(QStringLiteral("DarkMode/CustomColorMain")).toLongLong() == 0x202020, "reset restores the black content background");
	check(qApp->palette().color(QPalette::Base).rgb() == 0xFF202020, "reset applies live");
	// The dropdown entries reset to their own tone: Red for entry 2.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		auto *reset = dialog->findChild<QToolButton *>(QStringLiteral("darkModeReset"));
		reset->menu()->actions().at(1)->trigger(); // Red
	});
	pump(200);
	check(settings().value(QStringLiteral("DarkMode/CustomColorMain")).toLongLong() == 0x302020, "the dropdown Red entry resets to the red table");
	check(qApp->palette().color(QPalette::Base).rgb() == 0xFF302020, "the dropdown reset applies live");
	pass("custom: picker cancel/OK, live recoloring, reset button and dropdown tones");
}

// ---------- restart: seeded startup state ----------

void stageRestart()
{
	auto &win = window();
	// The seeded ini of the harness: dark mode, blue tone. Everything must be
	// applied before the first window is visible — no restart step anywhere.
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202040, "a seeded dark blue profile starts in the blue tone");
	check(qApp->palette().color(QPalette::Text).rgb() == 0xFFE0E0E0, "seeded startup texts");
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"the dark editor theme applies at startup");
	auto &editor = editorOf(win);
	const auto back = editor.send(SCI_STYLEGETBACK, STYLE_DEFAULT);
	check(back != 0xFFFFFF, "the editor is dark at startup");
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		check(dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->isChecked(), "the dark radio reads back");
		check(dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone3"))->isChecked(), "the blue tone reads back");
		auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor1"));
		check(picker && !picker->isEnabled(), "non-customized tones keep the swatches disabled");
	});
	pass("restart: seeded mode/tone fully applied at startup, page reads back");
}

// ---------- follow: desktop scheme changes resolve live ----------

void stageFollow()
{
	auto &win = window();
	// Fresh profile — follow is the default. The generic test platform cannot
	// report a color scheme at all (QStyleHints stays Unknown and even the
	// explicit setter does not stick — verified by spike), so the desktop
	// change is simulated through the channel that is real on Linux: the
	// platform theme pushing a new application palette.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		check(dialog->findChild<QRadioButton *>(QStringLiteral("darkModeFollow"))->isChecked(), "follow reads back in a fresh profile");
	});
	const QPalette before = qApp->palette();
	QPalette systemWentDark = before;
	systemWentDark.setColor(QPalette::Window, QColor(0x30, 0x30, 0x30));
	systemWentDark.setColor(QPalette::Base, QColor(0x25, 0x25, 0x25));
	qApp->setPalette(systemWentDark);
	pump(400);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202020,
		"the desktop going dark applies the tone palette without any restart");
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"the editor theme follows the desktop into dark");
	qApp->setPalette(before);
	pump(400);
	check(qApp->palette().color(QPalette::Window) == before.color(QPalette::Window),
		"the desktop going light restores the pre-override palette");
	check(!NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"the editor theme follows the desktop back into light");
	qApp->setPalette(before);
	pump(150);
	pass("follow: live palette-channel resolution both ways without recursion");
}

// ---------- pin: pinned modes against the desktop, both directions ----------

void stagePin()
{
	auto &win = window();
	const QPalette before = qApp->palette();
	// A dark desktop under the factory follow mode resolves into the tones.
	QPalette desktopDark = before;
	desktopDark.setColor(QPalette::Window, QColor(0x11, 0x11, 0x11));
	desktopDark.setColor(QPalette::WindowText, QColor(0xEE, 0xEE, 0xEE));
	qApp->setPalette(desktopDark);
	pump(400);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202020, "follow resolved the dark desktop into the tones");
	// Scenario 1 of the acceptance: an explicit Light over a really dark
	// desktop is a READABLE light palette — the fixed light colors of the
	// original — never the dark desktop the user pinned against.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"))->click();
	});
	pump(300);
	const QColor pinnedLight = qApp->palette().color(QPalette::Window);
	check(pinnedLight.lightness() >= 128 && pinnedLight.rgb() != 0xFF111111 && pinnedLight.rgb() != 0xFF202020,
		qPrintable(QStringLiteral("explicit Light over a dark desktop is readable light, not the desktop, not the tones (%1)").arg(pinnedLight.name())));
	// Scenario 2: a pinned Dark holds against the desktop flipping light.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(250);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202020, "the dark pin applies");
	QPalette desktopLight = before;
	desktopLight.setColor(QPalette::Window, QColor(0xEE, 0xEE, 0xEE));
	desktopLight.setColor(QPalette::WindowText, QColor(0x11, 0x11, 0x11));
	qApp->setPalette(desktopLight);
	pump(400);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202020,
		"the pinned dark holds against the desktop flip — the pin never follows");
	// …yet the tracking underneath never stopped: switching to Follow now
	// returns the ACTUAL current desktop palette, not a stale snapshot.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeFollow"))->click();
	});
	pump(300);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFFEEEEEE,
		"follow returns the actual current desktop palette, tracked under the pin");
	qApp->setPalette(before);
	pump(150);
	pass("pin: readable explicit light, dark pin holds the desktop flip, follow returns the tracked actual palette");
}

// ---------- enablement: live on the open page, both directions ----------

void stageEnablement()
{
	auto &win = window();
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		const QPalette before = qApp->palette();
		auto *tone0 = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone0"));
		auto *tone1 = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeTone1"));
		auto *customized = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeToneCustomized"));
		auto *follow = dialog->findChild<QRadioButton *>(QStringLiteral("darkModeFollow"));
		auto *reset = dialog->findChild<QToolButton *>(QStringLiteral("darkModeReset"));
		auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor1"));
		check(follow->isChecked(), "the fresh profile starts in follow");
		check(!tone0->isEnabled() && !reset->isEnabled() && !picker->isEnabled(), "light desktop: tones, pickers and reset disabled");
		// The desktop goes dark UNDERNEATH THE OPEN PAGE.
		QPalette desktopDark = before;
		desktopDark.setColor(QPalette::Window, QColor(0x11, 0x11, 0x11));
		desktopDark.setColor(QPalette::WindowText, QColor(0xEE, 0xEE, 0xEE));
		qApp->setPalette(desktopDark);
		pump(400);
		check(tone0->isEnabled(), "the tones enable live on the open page when the desktop goes dark");
		check(!reset->isEnabled() && !picker->isEnabled(), "the customized half still waits for the customized tone");
		// Choosing a tone never resets the follow mode — the original writes
		// only the tone in IDC_RADIO_DARKMODE_*.
		tone1->click();
		pump(120);
		check(follow->isChecked(), "the tone write keeps the follow mode selection");
		check(settings().value(QLatin1String(NppDarkMode::modeKey), NppDarkMode::followSystem).toInt() == NppDarkMode::followSystem,
			"the mode key itself is untouched by the tone write");
		customized->click();
		pump(120);
		check(reset->isEnabled() && picker->isEnabled(), "the customized tone enables its twelve and the reset live");
		// Back to a light desktop: everything disables again on the open page.
		qApp->setPalette(before);
		pump(400);
		check(!tone0->isEnabled() && !reset->isEnabled() && !picker->isEnabled(),
			"everything disables live when the desktop goes light again");
		// And once more — the cycles never stick.
		qApp->setPalette(desktopDark);
		pump(400);
		check(tone0->isEnabled() && reset->isEnabled(), "the repeated cycle re-enables — no stuck enablement");
		qApp->setPalette(before);
		pump(200);
	});
	pass("enablement: live both directions on the open page, tone writes never reset follow");
}

// ---------- migration: a pre-existing profile keeps its theme ----------

void stageMigration()
{
	auto &win = window();
	// The harness seeded Style/ThemeFile with an installed bank theme and no
	// dark-mode keys at all — the profile of a user from before the page.
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("Obsidian.xml")),
		"the seeded user theme is active at startup");
	// Switching to dark and back must return the USER's theme, never a factory
	// reset — the slot of the light mode inherits the pre-existing choice once.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(300);
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"dark applies the dark slot theme");
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"))->click();
	});
	pump(300);
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("Obsidian.xml")),
		"the user's own theme comes back with the light mode — no factory reset");
	check(settings().value(QLatin1String(NppDarkMode::lightThemeKey)).toString() == QStringLiteral("Obsidian.xml"),
		"the light slot inherited the pre-existing choice once");
	pass("migration: pre-existing user theme survives mode round trips, slot inherited");
}

// ---------- both views: the split areas restyle together ----------

void stageBothViews()
{
	auto &win = window();
	auto &first = editorOf(win);
	// A clone in the second view: two DISTINCT tab widgets, two distinct
	// editor objects, ONE shared document — bytes and undo history shared.
	first.send(SCI_INSERTTEXT, 0, reinterpret_cast<sptr_t>("clone-bytes"));
	pump(80);
	command(win, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	pump(300);
	auto *mainTabs = win.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *subTabs = win.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
	check(mainTabs && subTabs && mainTabs != subTabs, "two distinct view tab widgets exist");
	auto *firstEditor = qobject_cast<ScintillaEditBase *>(mainTabs->currentWidget());
	auto *cloneEditor = qobject_cast<ScintillaEditBase *>(subTabs->currentWidget());
	check(firstEditor && cloneEditor && firstEditor != cloneEditor, "the clone is a distinct editor object in the other view");
	check(firstEditor->send(SCI_GETDOCPOINTER) == cloneEditor->send(SCI_GETDOCPOINTER), "both views share one document");
	const auto lightBackFirst = firstEditor->send(SCI_STYLEGETBACK, STYLE_DEFAULT);
	const auto lightBackClone = cloneEditor->send(SCI_STYLEGETBACK, STYLE_DEFAULT);
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(300);
	check(firstEditor->send(SCI_STYLEGETBACK, STYLE_DEFAULT) != lightBackFirst, "the main view restyles into the dark theme");
	check(cloneEditor->send(SCI_STYLEGETBACK, STYLE_DEFAULT) != lightBackClone, "the clone view restyles into the dark theme");
	// The shared document is byte-identical in both views after the switch —
	// the restyle never writes document content.
	const auto length = firstEditor->send(SCI_GETLENGTH);
	QByteArray inMain(length + 1, 0), inClone(length + 1, 0);
	firstEditor->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(inMain.data()));
	cloneEditor->send(SCI_GETTEXT, length + 1, reinterpret_cast<sptr_t>(inClone.data()));
	check(inMain == inClone && inMain.startsWith("clone-bytes"), "the shared document bytes are identical and intact in both views");
	// The undo history is shared through the one document: undoing in one
	// view is visible in the other, and the switch added nothing to undo.
	firstEditor->send(SCI_UNDO);
	pump(80);
	const auto afterLength = cloneEditor->send(SCI_GETLENGTH);
	QByteArray reverted(afterLength + 1, 0);
	cloneEditor->send(SCI_GETTEXT, afterLength + 1, reinterpret_cast<sptr_t>(reverted.data()));
	check(!reverted.startsWith("clone-bytes"), "the shared undo reverts the insertion — visible from the clone view");
	pass("both-views: distinct tab widgets, one shared document, both restyle, bytes and undo shared");
}


// ---------- tab buttons: the mode, not the palette, owns the icon geometry ----------
// NppDarkMode::isEnabled() of TabBar.cpp:529/579 — the close/pin icon set, the
// 16/11 pixel size of NppConstants.h:373-376 and the inter-button gap key on the
// real dark MODE. A customized light tone inside the active dark mode makes the
// palette light — the buttons still take the dark geometry, exactly like upstream.
void stageTabButtons()
{
	auto &win = window();
	auto *tabs = win.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs, "main tabs present");
	command(win, IDM_FILE_NEW);
	pump(150);
	check(tabs->count() == 2, "two tabs for the close-click check");
	const auto buttons = [tabs](int index, const char *name) -> QAbstractButton * {
		auto *container = tabs->tabBar()->tabButton(index, QTabBar::RightSide);
		return container ? container->findChild<QAbstractButton *>(name) : nullptr;
	};
	const auto geometry = [&buttons](int index, int &width, int &gap) {
		auto *close = buttons(index, "tabCloseButton");
		auto *pin = buttons(index, "tabPinButton");
		check(close && pin, "close and pin buttons present");
		width = close->width();
		gap = close->x() - pin->width();
	};
	int width = 0, gap = 0;
	geometry(0, width, gap);
	std::printf("FACT light geometry width=%d gap=%d\n", width, gap);
	check(width == 11 && gap == 8, "light mode starts at the 11 pixel icons with the 8 pixel gap");
	// Dark mode with the customized tone and a LIGHT content colour: the palette
	// base is light, the mode is dark — the buttons must follow the mode.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
		pump(150);
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeToneCustomized"))->click();
	});
	pump(250);
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		auto *picker = dialog->findChild<QPushButton *>(QStringLiteral("darkModeColor1"));
		check(picker && picker->isEnabled(), "the content background swatch is enabled under customized");
		QTimer::singleShot(0, [] {
			auto *chooser = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
			check(chooser, "the colour dialog opens");
			chooser->setCurrentColor(QColor(0xF0, 0xF0, 0xF0));
			chooser->accept();
		});
		picker->click();
		pump(250);
	});
	pump(250);
	check(qApp->palette().color(QPalette::Base).lightness() >= 128, "trap confirmed: light palette base inside the dark mode");
	check(NppDarkMode::runtimeDark(), "the mode in effect is dark");
	geometry(0, width, gap);
	std::printf("FACT dark-lighttone geometry width=%d gap=%d\n", width, gap);
	check(width == 16, "the dark mode takes the 16 pixel icons even with the light customized base");
	check(gap == 4, "the dark mode takes the 4 pixel gap even with the light customized base");
	// The round trip: light shrinks back, dark re-expands — the explicit reinstall
	// covers the flip that keeps the very same palette and sends no PaletteChange.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"))->click();
	});
	pump(300);
	geometry(0, width, gap);
	check(width == 11 && gap == 8, "the flip back to light restores the small geometry");
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(300);
	geometry(0, width, gap);
	check(width == 16 && gap == 4, "the repeated flip rebuilds the dark geometry again");
	// The safe click after all the rebuilds: the close button still closes its tab.
	auto *close = buttons(1, "tabCloseButton");
	check(close && close->isEnabled(), "the rebuilt close button is live");
	close->click();
	pump(200);
	check(tabs->count() == 1, "the rebuilt close button still closes its tab");
	pass("tabbuttons: mode-owned icon geometry under a light customized tone, round trips, safe click");
}

// ---------- darkstyle: a dark Qt style cannot make Light unreadable ----------

void stageDarkStyle()
{
	auto &win = window();
	// The proxy was installed in the probe's startup function and a dark
	// polish palette pushed before the window existed — the startup state of
	// the acceptance. The seeded profile pins Light.
	check(dynamic_cast<DarkProxyStyle *>(qApp->style()) != nullptr, "the dark proxy style is active");
	check(settings().value(QLatin1String(NppDarkMode::modeKey)).toInt() == NppDarkMode::lightMode, "the seeded profile pins light");
	const QColor startupWindow = qApp->palette().color(QPalette::Window);
	check(startupWindow.lightness() >= 128,
		qPrintable(QStringLiteral("startup with a pinned light on a dark style is readable (%1)").arg(startupWindow.name())));
	check(qApp->palette().color(QPalette::Text).lightness() < 128, "the foreground is dark on the light surface — readable contrast");
	check(qApp->palette().color(QPalette::Base).lightness() >= 128, "the control/content surfaces are light too");
	check(!NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("DarkModeDefault.xml")),
		"the editor theme is the light default, never the dark one");
	// The runtime round trip: Dark applies the tones, back to Light returns
	// the readable light — never the dark standard palette of the style.
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeDark"))->click();
	});
	pump(300);
	check(qApp->palette().color(QPalette::Window).rgb() == 0xFF202020, "the dark tones apply on the dark style as well");
	openPreferencesAtDarkMode(win, [](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QStringLiteral("darkModeLight"))->click();
	});
	pump(300);
	const QColor restored = qApp->palette().color(QPalette::Window);
	check(restored.lightness() >= 128 && restored.rgb() != 0xFF111111,
		qPrintable(QStringLiteral("back to light stays readable — never the dark standard palette (%1)").arg(restored.name())));
	check(qApp->palette().color(QPalette::Base).lightness() >= 128 && qApp->palette().color(QPalette::Button).lightness() >= 128,
		"base and button surfaces readable light as well");
	pass("darkstyle: pinned light readable at startup and round trips on a dark Qt style");
}

// ---------- stage 83a: tab tones, useTabTheme, find status sync ----------
int countPixels(const QImage &image, const QRect &area, const std::function<bool(const QColor &)> &accept)
{
	int total = 0;
	const QRect clipped = area.intersected(image.rect());
	for (int y = clipped.top(); y <= clipped.bottom(); ++y)
		for (int x = clipped.left(); x <= clipped.right(); ++x)
			if (accept(image.pixelColor(x, y)))
				++total;
	return total;
}
int countExact(const QImage &image, const QRect &area, const QColor &colour)
{
	return countPixels(image, area, [&](const QColor &c) { return c == colour; });
}
QImage grabBar(QTabBar *bar)
{
	bar->update();
	QCoreApplication::processEvents();
	return bar->grab().toImage();
}
QTabBar *barOf(QMainWindow &win)
{
	auto *tabs = mainTabs(win);
	return tabs ? tabs->tabBar() : nullptr;
}
void flipDarkMode(QMainWindow &win, bool dark)
{
	openPreferencesAtDarkMode(win, [dark](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(dark ? QStringLiteral("darkModeDark") : QStringLiteral("darkModeLight"))->click();
	});
	pump(350);
}
void clickTone(QMainWindow &win, const char *radio)
{
	openPreferencesAtDarkMode(win, [radio](QDialog *dialog) {
		dialog->findChild<QRadioButton *>(QString::fromLatin1(radio))->click();
	});
	pump(300);
}
// Live dark-mode ownership of the tab colours: without darkTabUseTheme the
// inactive fill and both texts are the LIVE tone colors — the theme rows of
// the same channels are substituted away — while stripes and individual
// fills still follow the theme. The tone switch proves the liveness, the
// hidden ini key hands the channels back to the theme.
void stageTabTheme()
{
	auto &win = window();
	auto *tabs = mainTabs(win);
	check(tabs, "main document tabs exist");
	auto *bar = barOf(win);
	command(win, IDM_FILE_NEW);
	pump(120);
	check(tabs->count() == 2, "a second tab exists");
	// unicode.txt keeps the active seat: its long name spreads the ink over
	// most of the tab width. The status/close decorations keep their own
	// constant light pixels in both compared states, so the before/after
	// ratio of the count decides — never a brittle absolute position.
	tabs->setCurrentIndex(0);
	pump(80);
	flipDarkMode(win, true);
	check(qApp->property("nppEffectiveDark").toBool(), "the effective dark bit is published for paint-time consumers");
	check(qApp->palette().color(QPalette::Base).rgb() == 0xFF202020, "the black tone palette is in effect");
	const auto inactiveRect = bar->tabRect(1), activeRect = bar->tabRect(0);
	auto image = grabBar(bar);
	check(countExact(image, inactiveRect, QColor(0x20, 0x20, 0x20)) > 200,
		"dark inactive fill is the LIVE tone background — the C0C0C0 row of DarkModeDefault is substituted away");
	check(countExact(image, inactiveRect, QColor(0xC0, 0xC0, 0xC0)) < 100,
		"the themed inactive bgColor never owns the fill without darkTabUseTheme — only the darkerText of the tone paints in that gray");
	check(countExact(image, QRect(activeRect.left() + 4, activeRect.top() + 1, activeRect.width() - 8, 2), QColor(0x80, 0xD4, 0xB2)) > 10,
		"the focused stripe still follows the theme row — stripes have no dark substitution upstream");
	// The tone switch re-owns the fill live, without any restart.
	clickTone(win, "darkModeTone1");
	check(qApp->palette().color(QPalette::Base).rgb() == 0xFF302020, "the red tone is in effect");
	image = grabBar(bar);
	check(countExact(image, inactiveRect, QColor(0x30, 0x20, 0x20)) > 200,
		"the inactive fill follows the tone switch live — nothing compiled in");
	check(countExact(image, inactiveRect, QColor(0x20, 0x20, 0x20)) == 0,
		"the black tone fill is gone after the switch");
	// The hidden advanced option: write the ini key, re-resolve through a
	// tone click, and the theme rows own the channels exactly like upstream
	// useTabTheme — including the light-gray inactive fill of DarkModeDefault.
	QSettings ini = settings();
	ini.setValue(QLatin1String(NppDarkMode::tabUseThemeKey), true);
	ini.sync();
	clickTone(win, "darkModeTone0");
	image = grabBar(bar);
	check(countExact(image, inactiveRect, QColor(0xC0, 0xC0, 0xC0)) > 100,
		"darkTabUseTheme hands the inactive fill back to the theme row, got tone-substituted otherwise");
	check(countExact(image, QRect(activeRect.left() + 4, activeRect.top() + 1, activeRect.width() - 8, 2), QColor(0x80, 0xD4, 0xB2)) > 10,
		"the stripe still follows the theme — useTabTheme never touches stripes");
	// Individual fills come from the dark bank of the theme in both variants.
	ini.remove(QLatin1String(NppDarkMode::tabUseThemeKey));
	ini.sync();
	clickTone(win, "darkModeTone1");
	tabs->setCurrentIndex(1);
	pump(80);
	command(win, IDM_VIEW_TAB_COLOUR_1);
	pump(100);
	tabs->setCurrentIndex(0);
	pump(100);
	image = grabBar(bar);
	check(countExact(image, bar->tabRect(1), QColor(0x80, 0x78, 0x48)) > 30,
		"the coloured inactive tab fills with the dark-mode twin bank entry of the theme");
	pass("tabtheme: live tone ownership of tab channels, tone switching, darkTabUseTheme, dark bank fills");
}
// The decisive text-channel check: a seeded user theme carries unmistakable
// channel colors — red active text, blue inactive fill — so presence rather
// than absence decides. Without the option the tones substitute every one of
// them; with darkTabUseTheme the theme owns the channels exactly like the
// original useTabTheme.
void stageTabSeeded()
{
	auto &win = window();
	auto *tabs = mainTabs(win);
	check(tabs, "main document tabs exist");
	auto *bar = barOf(win);
	check(qApp->property("nppEffectiveDark").toBool(), "the seeded profile starts dark");
	check(NppStyleTheme::Store::instance().active.path.endsWith(QStringLiteral("TabQA.xml")),
		"the seeded dark slot theme is active");
	command(win, IDM_FILE_NEW);
	pump(120);
	tabs->setCurrentIndex(0);
	pump(100);
	const auto inactiveRect = bar->tabRect(1), activeRect = bar->tabRect(0);
	const auto redInk = [](const QColor &c) { return c.red() > 180 && c.green() < 80 && c.blue() < 80; };
	auto image = grabBar(bar);
	check(countExact(image, inactiveRect, QColor(0x20, 0x20, 0x20)) > 200,
		"without the option the inactive fill is the tone background — the blue theme row is substituted away");
	check(countExact(image, inactiveRect, QColor(0, 0, 0xFF)) == 0,
		"no blue pixel of the theme fill surfaces without darkTabUseTheme");
	// The status pin and the close button keep their own constant brownish
	// decoration pixels — the scan is restricted to the text band between
	// the leading icon and the decorations, where only the label ink lives.
	const QRect textBand(activeRect.left() + 8, activeRect.top() + 8, activeRect.width() / 2, activeRect.height() - 8);
	check(countPixels(image, textBand, redInk) == 0,
		"the active text is the tone ink — no red of the theme row without the option");
	QSettings ini = settings();
	ini.setValue(QLatin1String(NppDarkMode::tabUseThemeKey), true);
	ini.sync();
	clickTone(win, "darkModeTone1");
	image = grabBar(bar);
	check(countExact(image, inactiveRect, QColor(0, 0, 0xFF)) > 100,
		"darkTabUseTheme hands the inactive fill to the blue theme row");
	check(countPixels(image, textBand, redInk) >= 2,
		"the active tab text is the red theme row under useTabTheme");
	pass("tabseeded: decisive channel ownership — tones without the option, theme rows with darkTabUseTheme");
}
// The customized-light-background acceptance corner: dark mode ACTIVE with a
// deliberately light customized tone — every mode decision must still follow
// the real mode, never the palette lightness.
void stageTabCustom()
{
	auto &win = window();
	auto *tabs = mainTabs(win);
	check(tabs, "main document tabs exist");
	auto *bar = barOf(win);
	check(qApp->property("nppEffectiveDark").toBool(), "dark mode is in effect despite the light tone colors");
	check(qApp->palette().color(QPalette::Base).lightness() >= 128, "the customized light background owns the palette — the trap condition");
	command(win, IDM_FILE_NEW);
	pump(100);
	command(win, IDM_FILE_NEW);
	pump(100);
	check(tabs->count() == 3, "three tabs exist — active, coloured inactive and plain inactive");
	// tab2 (current) takes the individual colour, tab0 stays active, tab1 is
	// the plain inactive whose fill must be the live tone background.
	command(win, IDM_VIEW_TAB_COLOUR_1);
	pump(80);
	tabs->setCurrentIndex(0);
	pump(100);
	auto image = grabBar(bar);
	check(countExact(image, bar->tabRect(2), QColor(0x80, 0x78, 0x48)) > 30,
		"the individual fill comes from the DARK bank with a light palette — the mode decides, not the colors");
	check(countExact(image, bar->tabRect(1), QColor(0xE1, 0xE1, 0xE1)) > 200,
		"the inactive fill is the customized light tone background — tone colors rule live even when light");
	pass("tabcustom: light customized tone inside active dark mode — banks and channels follow the real mode");
}
// The find status keeps no color of its own upstream — the owner-drawn strip
// repaints at draw time. The Qt label caches the resolved color in its
// palette, so a mode flip with the SAME theme file in both slots used to
// leave the already written status frozen. The flip must re-resolve without
// any new search, in both directions.
void stageFindFlip()
{
	auto &win = window();
	command(win, IDM_SEARCH_FIND);
	pump(200);
	auto *dialog = win.findChild<QDialog *>(QStringLiteral("findDialog"));
	check(dialog, "the find dialog opens");
	auto *field = dialog->findChild<QComboBox *>(QStringLiteral("findWhat"));
	auto *next = dialog->findChild<QPushButton *>(QStringLiteral("findNext"));
	auto *status = dialog->findChild<QLabel *>(QStringLiteral("findStatus"));
	check(field && next && status, "find dialog controls exist");
	field->setEditText(QStringLiteral("zzz-absent-zzz"));
	next->click();
	pump(120);
	const QColor lightColour = status->palette().color(QPalette::WindowText);
	check(lightColour == QColor(0xFF, 0, 0), qPrintable(QStringLiteral("the light not-found status is the themed red (%1)").arg(lightColour.name())));
	const QString written = status->text();
	check(!written.isEmpty(), "a status is written");
	const QString themeBeforeFlip = NppStyleTheme::Store::instance().active.path;
	flipDarkMode(win, true);
	check(NppStyleTheme::Store::instance().active.path == themeBeforeFlip,
		"both mode slots resolve to the same theme file — the defect condition: no theme reload happens");
	const QColor darkColour = status->palette().color(QPalette::WindowText);
	check(status->text() == written, "the status text is untouched — no new search ran");
	// The independent recomputation of the upstream transform: lightness
	// +50/240, saturation -20/240 in HLS — near-gray safety included.
	const auto expected = QColor::fromHslF(lightColour.hslHueF(),
		std::max(0.0f, lightColour.hslSaturationF() - 20.0f / 240), std::min(1.0f, lightColour.lightnessF() + 50.0f / 240));
	check(darkColour != lightColour, "the already written status re-resolves on the dark flip without a new search");
	check(darkColour == expected,
		qPrintable(QStringLiteral("the dark status is the toRGB4DarkMod transform of the light one (%1 vs %2)").arg(darkColour.name(), expected.name())));
	flipDarkMode(win, false);
	check(status->palette().color(QPalette::WindowText) == lightColour, "the light flip restores the original color — sync in both directions");
	check(status->text() == written, "the status text still untouched after the round trip");
	dialog->close();
	pass("findflip: the written find status re-resolves across light/dark flips with the same theme path, both directions");
}
void schedule()
{
	QTimer::singleShot(2200, [] {
		const QByteArray stage = qgetenv("PREVIEW_DARKMODE_STAGE");
		auto &win = window();
		if (stage == "unit")
			stageUnit();
		else if (stage == "ui")
			stageUi();
		else if (stage == "switch")
			stageSwitch();
		else if (stage == "custom")
			stageCustom();
		else if (stage == "restart")
			stageRestart();
		else if (stage == "follow")
			stageFollow();
		else if (stage == "pin")
			stagePin();
		else if (stage == "enablement")
			stageEnablement();
		else if (stage == "tabtheme")
			stageTabTheme();
		else if (stage == "tabseeded")
			stageTabSeeded();
		else if (stage == "tabcustom")
			stageTabCustom();
		else if (stage == "tabbuttons")
			stageTabButtons();
		else if (stage == "findflip")
			stageFindFlip();
		else if (stage == "migration")
			stageMigration();
		else if (stage == "both-views")
			stageBothViews();
		else if (stage == "darkstyle")
			stageDarkStyle();
		else
			qFatal("DarkMode probe: unknown stage %s", stage.constData());
	});
}

} // namespace
Q_COREAPP_STARTUP_FUNCTION(schedule)

namespace
{
// Preloaded through LD_PRELOAD, this runs at the end of the QApplication
// construction — before any widget exists. For the darkstyle stage only it
// installs the dark standard-palette style AND pushes the dark polish of the
// acceptance reproduction, so the window constructor captures the dark
// desktop honestly.
void installDarkStyle()
{
	if (qgetenv("PREVIEW_DARKMODE_STAGE") != "darkstyle")
		return;
	QApplication::setStyle(new DarkProxyStyle);
	QPalette polish = qApp->palette();
	const QColor dark(0x11, 0x11, 0x11), light(0xEE, 0xEE, 0xEE);
	for (auto role : {QPalette::Window, QPalette::Button, QPalette::Base})
		polish.setColor(role, dark);
	for (auto role : {QPalette::WindowText, QPalette::ButtonText, QPalette::Text})
		polish.setColor(role, light);
	qApp->setPalette(polish);
}
}
Q_COREAPP_STARTUP_FUNCTION(installDarkStyle)
