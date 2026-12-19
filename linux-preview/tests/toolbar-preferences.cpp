// Behavioural probe of IDD_PREFERENCE_SUB_TOOLBAR in the port: Hide, the five
// icon sets with their two sizes, complete/partial colorization with real
// pixel checks, the fixed colors, Default, System Accent, Custom with the
// picker cancel, persistence across restarts and the special-mode interplay.
#include "menuCmdID.h"

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QDialog>
#include <QGroupBox>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPixmap>
#include <QTabWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QToolBar>
#include <QTimer>
#include <QEventLoop>
#include <QElapsedTimer>
#include <cstdio>
#include <functional>

namespace
{

void check(bool ok, const char *message)
{
	if (!ok)
		qFatal("Toolbar preferences: %s", message);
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
	qFatal("Toolbar preferences: missing command %d", id);
}

QToolBar *toolbar(QMainWindow &window)
{
	auto *bar = window.findChild<QToolBar *>(QStringLiteral("editorToolBar"));
	check(bar, "editor toolbar exists");
	return bar;
}

QAction *saveAction(QMainWindow &window)
{
	for (auto *item : window.findChildren<QAction *>())
		if (item->data().toInt() == IDM_FILE_SAVE)
			return item;
	qFatal("Toolbar preferences: save action missing");
	return nullptr;
}

void openPreferencesAtToolbar(QMainWindow &window, const std::function<void(QDialog *)> &body)
{
	QTimer::singleShot(0, [body] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog, "Preferences opens");
		dialog->findChild<QListWidget *>()->setCurrentRow(1); // Toolbar follows General
		qApp->processEvents();
		body(dialog);
		dialog->accept();
		qApp->processEvents();
	});
	command(window, IDM_SETTING_PREFERENCE);
}

// Semi-transparent pixels survive the premultiplied round trip of the pixmap
// cache with a few units of channel rounding — the tolerance comparison of
// the original's own recolor is the honest check.
int coloredPixels(const QPixmap &pixmap, QRgb rgb)
{
	const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
	const int tr = qRed(rgb), tg = qGreen(rgb), tb = qBlue(rgb);
	int count = 0;
	for (int y = 0; y < image.height(); ++y)
		for (int x = 0; x < image.width(); ++x)
		{
			const QRgb pixel = image.pixel(x, y);
			if (qAlpha(pixel) >= 32 && qAbs(qRed(pixel) - tr) <= 8 && qAbs(qGreen(pixel) - tg) <= 8 && qAbs(qBlue(pixel) - tb) <= 8)
				++count;
		}
	return count;
}

int visiblePixels(const QPixmap &pixmap)
{
	const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
	int count = 0;
	for (int y = 0; y < image.height(); ++y)
		for (int x = 0; x < image.width(); ++x)
			if (qAlpha(image.pixel(x, y)) >= 32)
				++count;
	return count;
}

// Page composition in both languages, factory defaults, the Standard-enabled
// state of the original NPPM_INTERNAL_CHANGETOOLBARCOLORABLESTATE.
void stageUi(QMainWindow &window)
{
	check(toolbar(window)->isVisible(), "toolbar visible in a clean profile");
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		const char *controls[]{
			"toolbarHide", "toolbarSetFluentSmall", "toolbarSetFluentLarge", "toolbarSetFilledSmall",
			"toolbarSetFilledLarge", "toolbarSetStandard", "toolbarColorComplete", "toolbarColorPartial",
			"toolbarColorRed", "toolbarColorGreen", "toolbarColorBlue", "toolbarColorPurple",
			"toolbarColorCyan", "toolbarColorOlive", "toolbarColorYellow",
			"toolbarColorDefault", "toolbarColorAccent", "toolbarColorCustom",
			"toolbarCustomColorButton", "toolbarAccentTip",
		};
		for (const char *name : controls)
			check(dialog->findChild<QWidget *>(QString::fromUtf8(name)), name);
		check(!dialog->findChild<QCheckBox *>("toolbarHide")->isChecked(), "factory Hide unchecked");
		check(dialog->findChild<QRadioButton *>("toolbarSetStandard")->isChecked(), "factory Standard icons checked");
		check(dialog->findChild<QRadioButton *>("toolbarColorPartial")->isChecked(), "factory Partial checked");
		check(dialog->findChild<QRadioButton *>("toolbarColorDefault")->isChecked(), "factory Default color checked");
		// Standard ships multicolour bitmaps: the whole recolor half disabled.
		check(!dialog->findChild<QGroupBox *>("toolbarColorizationGroup")->isEnabled(), "colorization disabled on Standard");
		check(!dialog->findChild<QGroupBox *>("toolbarColorChoiceGroup")->isEnabled(), "color choice disabled on Standard");
		check(!dialog->findChild<QPushButton *>("toolbarCustomColorButton")->isEnabled(), "picker disabled on Standard");
		const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == QStringLiteral("russian");
		const QString hide = dialog->findChild<QCheckBox *>("toolbarHide")->text();
		check(hide == (russian ? QStringLiteral("Скрыть") : QStringLiteral("Hide")), "exact Hide caption");
		const QString accent = dialog->findChild<QRadioButton *>("toolbarColorAccent")->text();
		check(accent == (russian ? QStringLiteral("Системный") : QStringLiteral("System Accent")), "exact accent caption");
		check(!dialog->findChild<QLabel *>("toolbarAccentTip")->toolTip().isEmpty(), "accent tip carries the tooltip");
	});
	std::printf("PASS %s toolbar page composition, factory defaults and enabled states\n", qPrintable(qEnvironmentVariable("NPP_UI_LANGUAGE", "english")));
	std::fflush(stdout);
	std::exit(0);
}

// Every set switch changes what is on screen: sizes 16/32, distinct images
// per set, real recoloring pixels, persistence of every key.
void stageSets(QMainWindow &window)
{
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		QPixmap baseline;
		const struct { const char *name; int key; int expectSize; } sets[]{
			{"toolbarSetFluentSmall", 0, 16}, {"toolbarSetFluentLarge", 1, 32},
			{"toolbarSetFilledSmall", 2, 16}, {"toolbarSetFilledLarge", 3, 32},
			{"toolbarSetStandard", 4, 16},
		};
		for (const auto &row : sets)
		{
			dialog->findChild<QRadioButton *>(row.name)->click();
			qApp->processEvents();
			check(settings().value("Interface/LightToolBarIconSet").toInt() == row.key, "icon set persisted");
			check(toolbar(window)->iconSize().width() == row.expectSize, "icon size follows the set");
			const QPixmap pixmap = saveAction(window)->icon().pixmap(row.expectSize, row.expectSize);
			check(visiblePixels(pixmap) > 20, "the set renders real icons");
			if (row.key == 0)
				baseline = pixmap;
			else if (!baseline.isNull())
			{
				if (pixmap.toImage() == baseline.toImage())
					qFatal("set %s renders the baseline image (%dx%d, %d visible)", row.name,
						pixmap.width(), pixmap.height(), visiblePixels(pixmap));
			}
		}
		// Back to fluent small for the color checks: enablement follows live.
		dialog->findChild<QRadioButton *>("toolbarSetFluentSmall")->click();
		qApp->processEvents();
		check(dialog->findChild<QGroupBox *>("toolbarColorizationGroup")->isEnabled(), "colorization enabled on fluent");
		check(dialog->findChild<QGroupBox *>("toolbarColorChoiceGroup")->isEnabled(), "color choice enabled on fluent");

		// Complete + Red: EVERY visible pixel of the monochrome repaint is red.
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		dialog->findChild<QRadioButton *>("toolbarColorRed")->click();
		qApp->processEvents();
		check(settings().value("Interface/LightToolBarColorMono").toBool(), "mono persisted");
		check(settings().value("Interface/LightToolBarColorChoice").toInt() == 1, "red persisted");
		{
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			const int red = coloredPixels(pixmap, qRgb(0xE8, 0x11, 0x23));
			const int visible = visiblePixels(pixmap);
			check(red > 20 && red == visible, "complete red recolors every visible pixel");
		}
		// Partial + Red: only the blue accents turn red — the dark strokes stay.
		dialog->findChild<QRadioButton *>("toolbarColorPartial")->click();
		qApp->processEvents();
		{
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			const int red = coloredPixels(pixmap, qRgb(0xE8, 0x11, 0x23));
			const int visible = visiblePixels(pixmap);
			check(red > 0 && red < visible, "partial red recolors only the accent pixels");
		}
		// Default + Partial: the factory blue survives intact.
		dialog->findChild<QRadioButton *>("toolbarColorDefault")->click();
		qApp->processEvents();
		{
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			check(coloredPixels(pixmap, qRgb(0xE8, 0x11, 0x23)) == 0, "default partial carries no recolor");
		}
		// System Accent: the resolved colour is never the fixed red.
		dialog->findChild<QRadioButton *>("toolbarColorAccent")->click();
		qApp->processEvents();
		{
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			check(coloredPixels(pixmap, qRgb(0xE8, 0x11, 0x23)) == 0, "accent does not fall back to a fixed color");
			check(visiblePixels(pixmap) > 20, "accent renders real icons");
		}
		// Custom with the seeded green: every pixel of complete custom is green.
		settings().setValue("Interface/LightToolBarCustomColor", 0x008000);
		dialog->findChild<QRadioButton *>("toolbarColorCustom")->click();
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		qApp->processEvents();
		check(dialog->findChild<QPushButton *>("toolbarCustomColorButton")->isEnabled(), "picker enabled for custom");
		{
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			const int green = coloredPixels(pixmap, qRgb(0x00, 0x80, 0x00));
			check(green > 20 && green == visiblePixels(pixmap), "complete custom recolors every pixel to the custom color");
		}
	});
	std::puts("PASS icon sets, sizes, recoloring pixels and persistence");
	std::fflush(stdout);
	std::exit(0);
}

// Hide applies live, survives the special modes with the in-mode toggle
// honoured in both directions, and the menu/toolbar/shortcut trio stays in
// sync — commands never duplicated.
void stageHideModes(QMainWindow &window)
{
	check(toolbar(window)->isVisible(), "toolbar visible at start");
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("toolbarHide")->click();
		qApp->processEvents();
		check(toolbar(window)->isHidden(), "Hide hides the toolbar live");
	});
	check(settings().value("Interface/HideToolBar").toBool(), "hide persisted");
	// Inside fullscreen the mode owns the chrome; the exit must honour the
	// in-mode toggle instead of a stale capture.
	command(window, IDM_VIEW_FULLSCREENTOGGLE);
	qApp->processEvents();
	check(toolbar(window)->isHidden(), "toolbar hidden inside fullscreen");
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QCheckBox *>("toolbarHide")->click();
		qApp->processEvents();
		check(toolbar(window)->isHidden(), "mode still owns the chrome after the in-mode toggle");
	});
	QTimer::singleShot(300, [&window] {
		command(window, IDM_VIEW_FULLSCREENTOGGLE);
		qApp->processEvents();
		check(toolbar(window)->isVisible(), "fullscreen exit honours the in-mode unhide");
		// Reverse direction through post-it: hide inside, hidden after.
		command(window, IDM_VIEW_POSTIT);
		qApp->processEvents();
		openPreferencesAtToolbar(window, [&](QDialog *dialog) {
			dialog->findChild<QCheckBox *>("toolbarHide")->click();
			qApp->processEvents();
		});
		QTimer::singleShot(300, [&window] {
			command(window, IDM_VIEW_POSTIT);
			qApp->processEvents();
			check(toolbar(window)->isHidden(), "post-it exit honours the in-mode hide");
			// The command still works exactly once through the hidden toolbar:
			// menus and shortcuts are unaffected by the visual configuration.
			auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
			const int before = tabs->count();
			command(window, IDM_FILE_NEW);
			qApp->processEvents();
			check(tabs->count() == before + 1, "commands fire exactly once with the toolbar hidden");
			std::puts("PASS live hide, in-mode toggles honoured at mode exits, commands unduplicated");
			std::fflush(stdout);
			std::exit(0);
		});
	});
}

// The picker dialog: Cancel changes nothing, the swatch and the icons keep
// the previously applied color exactly like the original ColourPicker.
void stagePickerCancel(QMainWindow &window)
{
	settings().setValue("Interface/LightToolBarCustomColor", 0x008000);
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QRadioButton *>("toolbarSetFluentSmall")->click();
		dialog->findChild<QRadioButton *>("toolbarColorCustom")->click();
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		qApp->processEvents();
		const QPixmap beforePixmap = saveAction(window)->icon().pixmap(16, 16);
		// Clicking the picker opens the color dialog on the next turn; the
		// probe rejects it — the Cancel path of the original ColourPicker.
		QTimer::singleShot(0, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *colors = qobject_cast<QColorDialog *>(widget))
				{
					colors->reject();
					return;
				}
			qFatal("Toolbar preferences: the color dialog did not open");
		});
		dialog->findChild<QPushButton *>("toolbarCustomColorButton")->click();
		qApp->processEvents();
		QCoreApplication::processEvents();
		check(settings().value("Interface/LightToolBarCustomColor").toLongLong() == 0x008000, "cancel keeps the stored custom color");
		const QPixmap afterPixmap = saveAction(window)->icon().pixmap(16, 16);
		check(afterPixmap.toImage() == beforePixmap.toImage(), "cancel leaves the rendered icons untouched");
	});
	std::puts("PASS picker cancel preserves the color, the swatch and the icons");
	std::fflush(stdout);
	std::exit(0);
}

// Seeded visual configuration at startup: everything applied before the
// first show, sizes and pixels verify the restart path.
void stageRestart(QMainWindow &window)
{
	check(toolbar(window)->isHidden(), "seeded hide applies at startup");
	check(toolbar(window)->iconSize().width() == 32, "seeded large size applies at startup");
	const QPixmap pixmap = saveAction(window)->icon().pixmap(32, 32);
	const int purple = coloredPixels(pixmap, qRgb(0xB1, 0x46, 0xC2));
	check(purple > 20 && purple == visiblePixels(pixmap), "seeded complete purple applies at startup");
	std::puts("PASS seeded visual configuration applies at startup");
	std::fflush(stdout);
	std::exit(0);
}

// The X11/Wayland-confirmed defect: settings open in the light theme, the
// palette flips to black — the page must follow the ACTIVE slot (dark factory
// is fluent small) without writing anything, and a user click must land in
// the dark slot only. Flip back: the light slot is intact.
void stageThemeFlip(QMainWindow &window)
{
	// Mark the light slot with a non-factory choice first: fluent large red.
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QRadioButton *>("toolbarSetFluentLarge")->click();
		dialog->findChild<QRadioButton *>("toolbarColorRed")->click();
		qApp->processEvents();
	});
	check(settings().value("Interface/LightToolBarIconSet").toInt() == 1, "light slot marked fluent large");
	check(!settings().contains("Interface/DarkToolBarIconSet"), "dark slot untouched by the light writes");

	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		check(dialog->findChild<QRadioButton *>("toolbarSetFluentLarge")->isChecked(), "light page shows the light choice");
		check(!dialog->findChild<QCheckBox *>("toolbarHide")->isChecked(), "factory Hide still unchecked");
		// The flip: window palette to black exactly like the reported scenario.
		QPalette dark = qApp->palette();
		dark.setColor(QPalette::Window, Qt::black);
		qApp->setPalette(dark);
		qApp->processEvents();
		// The page re-reads the ACTIVE dark slot: factory fluent small —
		// never the stale light fluent large.
		check(dialog->findChild<QRadioButton *>("toolbarSetFluentSmall")->isChecked(),
			"theme flip switches the page to the dark slot factory");
		check(!dialog->findChild<QRadioButton *>("toolbarSetFluentLarge")->isChecked(), "stale light choice not shown");
		check(dialog->findChild<QRadioButton *>("toolbarColorDefault")->isChecked(), "dark color slot factory default");
		// The sync itself wrote nothing at all.
		check(!settings().contains("Interface/DarkToolBarIconSet"), "sync does not write the dark slot");
		check(!settings().contains("Interface/DarkToolBarColorChoice"), "sync does not write the dark color");
		// A user click now lands in the DARK slot only.
		dialog->findChild<QRadioButton *>("toolbarColorPurple")->click();
		qApp->processEvents();
		check(settings().value("Interface/DarkToolBarColorChoice").toInt() == 4, "click during dark writes the dark slot");
		check(!settings().contains("Interface/LightToolBarColorChoice") || settings().value("Interface/LightToolBarColorChoice").toInt() == 1,
			"the light slot keeps its own red");
		// Back to light: the page returns to the light slot state.
		QPalette light = qApp->palette();
		light.setColor(QPalette::Window, Qt::white);
		qApp->setPalette(light);
		qApp->processEvents();
		check(dialog->findChild<QRadioButton *>("toolbarSetFluentLarge")->isChecked(), "flip back restores the light choice on the page");
		check(dialog->findChild<QRadioButton *>("toolbarColorRed")->isChecked(), "light red survives the round trip");
	});
	std::puts("PASS theme flip with open settings: page follows the active slot, sync writes nothing, clicks hit the active slot");
	std::fflush(stdout);
	std::exit(0);
}

// Custom=0: the picker opens on the REALLY applied accent (Accent and
// Highlight deliberately different), OK without changes writes nothing.
void stagePickerAccent(QMainWindow &window)
{
	// Distinct Accent vs Highlight: the effective accent follows Accent.
	QPalette palette = qApp->palette();
	palette.setColor(QPalette::Accent, QColor(0x12, 0x34, 0x56));
	palette.setColor(QPalette::Highlight, QColor(0xAA, 0xBB, 0xCC));
	qApp->setPalette(palette);
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QRadioButton *>("toolbarSetFluentSmall")->click();
		dialog->findChild<QRadioButton *>("toolbarColorCustom")->click();
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		qApp->processEvents();
		// The icons already render the accent with custom never picked.
		const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
		const int accent = coloredPixels(pixmap, qRgb(0x12, 0x34, 0x56));
		check(accent > 20 && accent == visiblePixels(pixmap), "custom=0 renders the palette Accent, not the Highlight");
		// Open the picker and accept it unchanged — nothing may be written.
		QTimer::singleShot(0, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *colors = qobject_cast<QColorDialog *>(widget))
				{
					// The dialog opens on the really applied accent.
					if (colors->currentColor() != QColor(0x12, 0x34, 0x56))
						qFatal("picker initial %s is not the applied accent", qPrintable(colors->currentColor().name()));
					colors->accept();
					return;
				}
			qFatal("Toolbar preferences: the color dialog did not open");
		});
		dialog->findChild<QPushButton *>("toolbarCustomColorButton")->click();
		qApp->processEvents();
		QCoreApplication::processEvents();
		check(settings().value("Interface/LightToolBarCustomColor", -1).toLongLong() == -1,
			"OK without changes writes no custom color");
	});
	std::puts("PASS picker opens on the really applied accent, unchanged OK writes nothing");
	std::fflush(stdout);
	std::exit(0);
}

// The dark-mode regression of the acceptance: under the factory follow mode
// a dark desktop push makes the tone palette own the application palette —
// the Accent/Highlight roles of the DESKTOP would be lost underneath it.
// The picker must still open on the system accent, exactly like before the
// dark machinery existed.
void stagePickerAccentDark(QMainWindow &window)
{
	QPalette palette = qApp->palette();
	palette.setColor(QPalette::Window, Qt::black);
	palette.setColor(QPalette::WindowText, Qt::white);
	palette.setColor(QPalette::Accent, QColor(0xa3, 0x50, 0x23));
	palette.setColor(QPalette::Highlight, QColor(0x19, 0xbf, 0xc7));
	qApp->setPalette(palette);
	// The follow resolution owns the application palette with the tone colors
	// by now — the pre-condition of the regression itself.
	QElapsedTimer settle;
	settle.start();
	while (settle.elapsed() < 400)
		qApp->processEvents(QEventLoop::AllEvents, 25);
	if (qApp->palette().color(QPalette::Window).rgb() != 0xFF202020)
		qFatal("Toolbar preferences: the follow resolution did not apply the tone palette");
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		dialog->findChild<QRadioButton *>("toolbarSetFilledLarge")->click();
		dialog->findChild<QRadioButton *>("toolbarColorCustom")->click();
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		qApp->processEvents();
		// The rendered icons already prove the resolution: the pixels are the
		// SYSTEM accent underneath the tone palette, not any tone color.
		const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
		check(coloredPixels(pixmap, qRgb(0xa3, 0x50, 0x23)) > 20, "the icons render the system accent under the tone override");
		QTimer::singleShot(0, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *colors = qobject_cast<QColorDialog *>(widget))
				{
					if (colors->currentColor() != QColor(0xa3, 0x50, 0x23))
						qFatal("picker initial %s is not the system accent under the tone override", qPrintable(colors->currentColor().name()));
					colors->accept();
					return;
				}
			qFatal("Toolbar preferences: the color dialog did not open");
		});
		dialog->findChild<QPushButton *>("toolbarCustomColorButton")->click();
		qApp->processEvents();
		QCoreApplication::processEvents();
		check(settings().value("Interface/DarkToolBarCustomColor", -1).toLongLong() == -1
			&& settings().value("Interface/LightToolBarCustomColor", -1).toLongLong() == -1,
			"OK without changes writes no custom color in either slot");
		// Independence: the dark machinery never clobbered the per-palette
		// slots of the toolbar page — the dark slot owns the filled-large
		// choice written above, the light slot keeps its own factory values.
		check(settings().value("Interface/DarkToolBarIconSet").toInt() == 3, "the dark slot owns the filled-large choice");
		check(settings().value("Interface/LightToolBarIconSet", 4).toInt() == 4, "the light slot is untouched by the dark-side writes");
	});
	std::puts("PASS picker opens on the system accent under the dark-mode tone override, slots independent");
	std::fflush(stdout);
	std::exit(0);
}

// The exact X11/Wayland scenario: light Filled large Complete Custom #2378ab,
// flip to dark, open the picker in dark, choose #008877, flip the palette to
// light INSIDE the modal picker, confirm. The write must land in the slot the
// picker was opened for — dark — the light custom survives untouched, and
// returning to dark renders the new color. Cancel with a flip writes nothing.
void stagePickerFlip(QMainWindow &window)
{
	// The clean light desktop palette of the stage start, before any flip of
	// the simulation — the follow machinery of dark mode answers every push,
	// so the later pushes are built from this explicit base instead of the
	// (possibly tone-overridden) current palette.
	const QPalette baseLight = qApp->palette();
	// The light half of the scenario: Filled large complete custom #2378ab.
	settings().setValue("Interface/LightToolBarIconSet", 3);
	settings().setValue("Interface/LightToolBarColorMono", true);
	settings().setValue("Interface/LightToolBarColorChoice", 9);
	settings().setValue("Interface/LightToolBarCustomColor", 0x2378ab);
	settings().sync();
	openPreferencesAtToolbar(window, [&](QDialog *dialog) {
		// Flip to dark: the page syncs to the dark factory slot.
		QPalette dark = qApp->palette();
		dark.setColor(QPalette::Window, Qt::black);
		qApp->setPalette(dark);
		qApp->processEvents();
		check(dialog->findChild<QRadioButton *>("toolbarSetFluentSmall")->isChecked(), "dark slot factory on the page");
		// User input in dark: custom + complete, then the picker.
		dialog->findChild<QRadioButton *>("toolbarColorCustom")->click();
		dialog->findChild<QRadioButton *>("toolbarColorComplete")->click();
		qApp->processEvents();
		check(settings().value("Interface/DarkToolBarColorChoice").toInt() == 9, "dark custom choice written");
		QTimer::singleShot(0, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *colors = qobject_cast<QColorDialog *>(widget))
				{
					colors->setCurrentColor(QColor(0x00, 0x88, 0x77));
					// The flip inside the still-open modal picker.
					QPalette light = qApp->palette();
					light.setColor(QPalette::Window, Qt::white);
					qApp->setPalette(light);
					colors->accept();
					return;
				}
			qFatal("Toolbar preferences: the color dialog did not open");
		});
		dialog->findChild<QPushButton *>("toolbarCustomColorButton")->click();
		qApp->processEvents();
		QCoreApplication::processEvents();
		// The write belongs to the dark slot the picker was opened for.
		check(settings().value("Interface/DarkToolBarCustomColor").toLongLong() == 0x008877, "changed OK writes the open-time dark slot");
		check(settings().value("Interface/LightToolBarCustomColor").toLongLong() == 0x2378ab, "the light custom survives the flip untouched");
		// The theme is light now: the icons must NOT carry the dark color.
		{
			const QPixmap lightPixmap = saveAction(window)->icon().pixmap(32, 32);
			check(coloredPixels(lightPixmap, qRgb(0x00, 0x88, 0x77)) == 0, "no foreign color leaks into the active theme");
			check(coloredPixels(lightPixmap, qRgb(0x23, 0x78, 0xab)) > 20, "the light icons keep their own custom color");
		}
		// Back in dark the new color renders.
		QPalette darkAgain = qApp->palette();
		darkAgain.setColor(QPalette::Window, Qt::black);
		qApp->setPalette(darkAgain);
		qApp->processEvents();
		{
			const QPixmap darkPixmap = saveAction(window)->icon().pixmap(16, 16);
			const int teal = coloredPixels(darkPixmap, qRgb(0x00, 0x88, 0x77));
			check(teal > 20 && teal == visiblePixels(darkPixmap), "returning to dark renders the picked color");
		}
		// Cancel with a flip inside the picker writes nothing anywhere.
		const long long darkBefore = settings().value("Interface/DarkToolBarCustomColor").toLongLong();
		const long long lightBefore = settings().value("Interface/LightToolBarCustomColor").toLongLong();
		QTimer::singleShot(0, [] {
			for (auto *widget : QApplication::topLevelWidgets())
				if (auto *colors = qobject_cast<QColorDialog *>(widget))
				{
					colors->setCurrentColor(QColor(0xFF, 0x00, 0x00));
					QPalette light = qApp->palette();
					light.setColor(QPalette::Window, Qt::white);
					qApp->setPalette(light);
					colors->reject();
					return;
				}
			qFatal("Toolbar preferences: the color dialog did not reopen");
		});
		dialog->findChild<QPushButton *>("toolbarCustomColorButton")->click();
		qApp->processEvents();
		QCoreApplication::processEvents();
		check(settings().value("Interface/DarkToolBarCustomColor").toLongLong() == darkBefore, "cancel keeps the dark custom");
		check(settings().value("Interface/LightToolBarCustomColor").toLongLong() == lightBefore, "cancel keeps the light custom");
		// The accent choice stays dynamic: it resolves the palette accent at
		// render time instead of fixating a stored value. Measured on the
		// light side of the follow resolution — a clean light desktop leaves
		// the pushed palette itself in effect, so the shift is deterministic.
		qApp->setPalette(baseLight);
		for (int i = 0; i < 16; ++i)
			qApp->processEvents(QEventLoop::AllEvents, 25);
		dialog->findChild<QRadioButton *>("toolbarColorAccent")->click();
		qApp->processEvents();
		{
			QPalette shifted = baseLight;
			shifted.setColor(QPalette::Accent, QColor(0x77, 0x11, 0x99));
			shifted.setColor(QPalette::Highlight, QColor(0x77, 0x11, 0x99));
			qApp->setPalette(shifted);
			for (int i = 0; i < 16; ++i)
				qApp->processEvents(QEventLoop::AllEvents, 25);
			const QPixmap pixmap = saveAction(window)->icon().pixmap(16, 16);
			check(coloredPixels(pixmap, qRgb(0x77, 0x11, 0x99)) > 0, "system accent follows the live palette dynamically");
		}
	});
	std::puts("PASS picker write lands in the open-time slot across mid-dialog flips, cancel writes nothing, accent stays dynamic");
	std::fflush(stdout);
	std::exit(0);
}

void verify(QMainWindow &window)
{
	setbuf(stdout, nullptr);
	const auto stage = qEnvironmentVariable("PREVIEW_TOOLBAR_STAGE");
	if (stage == "ui") stageUi(window);
	else if (stage == "sets") stageSets(window);
	else if (stage == "hide-modes") stageHideModes(window);
	else if (stage == "picker-cancel") stagePickerCancel(window);
	else if (stage == "restart") stageRestart(window);
	else if (stage == "theme-flip") stageThemeFlip(window);
	else if (stage == "picker-accent") stagePickerAccent(window);
	else if (stage == "picker-accent-dark") stagePickerAccentDark(window);
	else if (stage == "picker-flip") stagePickerFlip(window);
	else qFatal("Toolbar preferences: unknown stage %s", stage.toUtf8().constData());
}

void schedule()
{
	QTimer::singleShot(1500, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *main = qobject_cast<QMainWindow *>(widget))
			{
				verify(*main);
				return;
			}
		qFatal("Toolbar preferences: no window");
	});
}

}
Q_COREAPP_STARTUP_FUNCTION(schedule)
