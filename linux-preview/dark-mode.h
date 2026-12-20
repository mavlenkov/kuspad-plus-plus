#pragma once

#include <QGuiApplication>
#include <QVariant>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"


// Preferences → Dark Mode of the original, ported to what a Qt application
// can honestly do. The numeric color tables are verbatim NppDarkMode.cpp of
// this tree: the seven tones are the black base plus the very same per-channel
// offsets, and the customized slot starts from the black defaults exactly like
// darkCustomizedColors. What the original does with uxtheme subclassing has no
// equivalent on Linux — the port applies the colors as the application
// QPalette instead, and the honest role mapping is documented in PORTING.md.
namespace NppDarkMode
{
struct Colors
{
	int background = 0x202020;      // content background  (customColorMain)
	int softerBackground = 0x383838; // control background (customColorActive)
	int hotBackground = 0x454545;    // hot track item     (customColorMenuHotTrack)
	int pureBackground = 0x202020;   // dialog background  (customColorTop)
	int errorBackground = 0xB00000;  // error              (customColorError)
	int text = 0xE0E0E0;
	int darkerText = 0xC0C0C0;
	int disabledText = 0x808080;
	int linkText = 0xFFFF00;
	int edge = 0x646464;
	int hotEdge = 0x9B9B9B;
	int disabledEdge = 0x484848;
};

// NppDarkMode::ColorTone of the original — the numeric values round-trip with
// the same meaning, customizedTone included.
enum ColorTone {
	blackTone  = 0,
	redTone    = 1,
	greenTone  = 2,
	blueTone   = 3,
	purpleTone = 4,
	cyanTone   = 5,
	oliveTone  = 6,
	customizedTone = 32
};

// The tone arithmetic of the original: the offsets are added to the packed
// color and never carry across byte lanes, so the operation is the same in
// any channel order — red adds 0x10 to the red lane, blue 0x20 to the blue
// lane, the mixed tones their combinations, and the edge colors additionally
// shift by the symmetric 0x1C1C1C.
constexpr int addLane(int color, int red, int green, int blue)
{
	return ((color + (red << 16)) & 0xFF0000) | ((color + (green << 8)) & 0xFF00) | ((color + blue) & 0xFF);
}

constexpr Colors toneColors(int red, int green, int blue)
{
	constexpr Colors base{};
	Colors out;
	out.background = addLane(base.background, red, green, blue);
	out.softerBackground = addLane(base.softerBackground, red, green, blue);
	out.hotBackground = addLane(base.hotBackground, red, green, blue);
	out.pureBackground = addLane(base.pureBackground, red, green, blue);
	out.errorBackground = base.errorBackground;
	out.text = base.text;
	out.darkerText = base.darkerText;
	out.disabledText = base.disabledText;
	out.linkText = base.linkText;
	out.edge = addLane(base.edge + 0x1C1C1C, red, green, blue);
	out.hotEdge = addLane(base.hotEdge, red, green, blue);
	out.disabledEdge = addLane(base.disabledEdge, red, green, blue);
	return out;
}

// getDarkModeDefaultColors of the original: black is the default branch,
// customized reads the custom slot rather than a fixed table and is therefore
// answered with black here, exactly like the original's default case.
inline Colors defaultColors(int tone)
{
	switch (tone)
	{
		case redTone:    return toneColors(0x10, 0x00, 0x00);
		case greenTone:  return toneColors(0x00, 0x10, 0x00);
		case blueTone:   return toneColors(0x00, 0x00, 0x20);
		case purpleTone: return toneColors(0x10, 0x00, 0x20);
		case cyanTone:   return toneColors(0x00, 0x10, 0x20);
		case oliveTone:  return toneColors(0x10, 0x10, 0x00);
		default:         return Colors{};
	}
}

// The mode triad of the page: light/dark are the first two radios, follow is
// the Follow-Windows radio of the original rebound to the Linux desktop
// palette. The numeric values are the port's own ini representation.
enum Mode { lightMode = 0, darkMode = 1, followSystem = 2 };

inline constexpr auto modeKey = "DarkMode/Mode";
inline constexpr auto toneKey = "DarkMode/ColorTone";
inline constexpr auto darkThemeKey = "DarkMode/DarkThemeName";
inline constexpr auto lightThemeKey = "DarkMode/LightThemeName";
// The twelve customized colors carry the attribute names of the original
// GUIConfig DarkMode element in the original's own camelCase spelling, so
// the mapping never needs a legend. The VALUES are plain RGB integers
// (0xRRGGBB, the Qt convention) — not the byte-reversed COLORREF the Windows
// original persists — because nothing outside this feature reads them.
inline constexpr auto customKeys = {
	"DarkMode/CustomColorMain",         // background — content background
	"DarkMode/CustomColorActive",       // softerBackground — control background
	"DarkMode/CustomColorMenuHotTrack", // hotBackground — hot track item
	"DarkMode/CustomColorTop",          // pureBackground — dialog background
	"DarkMode/CustomColorError",        // errorBackground — error
	"DarkMode/CustomColorText",
	"DarkMode/CustomColorDarkText",
	"DarkMode/CustomColorDisabledText",
	"DarkMode/CustomColorLinkText",
	"DarkMode/CustomColorEdge",
	"DarkMode/CustomColorHotEdge",
	"DarkMode/CustomColorDisabledEdge"
};

// Existing profiles predate the page: their entire history is the desktop
// palette being followed implicitly, so the absent key means follow-system —
// only an explicit user choice ever pins light or dark. The original's
// factory default (light) therefore never applies to a profile that already
// exists; brand-new profiles follow the desktop exactly the same way.
inline int mode(const QSettings &settings)
{
	const int value = settings.value(QLatin1String(modeKey), followSystem).toInt();
	return value >= lightMode && value <= followSystem ? value : followSystem;
}

// The colorTone validation of Parameters.cpp: 0..6 or exactly 32, everything
// else is black.
inline int tone(const QSettings &settings)
{
	const int value = settings.value(QLatin1String(toneKey), blackTone).toInt();
	if (value == customizedTone || (value >= blackTone && value <= oliveTone))
		return value;
	return blackTone;
}

inline Colors customColors(const QSettings &settings)
{
	const Colors fallback = defaultColors(blackTone);
	const auto read = [&settings](const char *key, int initial) {
		bool numeric = false;
		const long long value = settings.value(QLatin1String(key)).toLongLong(&numeric);
		return numeric ? static_cast<int>(value) & 0xFFFFFF : initial;
	};
	const char *const *keys = customKeys.begin();
	Colors out;
	out.background = read(keys[0], fallback.background);
	out.softerBackground = read(keys[1], fallback.softerBackground);
	out.hotBackground = read(keys[2], fallback.hotBackground);
	out.pureBackground = read(keys[3], fallback.pureBackground);
	out.errorBackground = read(keys[4], fallback.errorBackground);
	out.text = read(keys[5], fallback.text);
	out.darkerText = read(keys[6], fallback.darkerText);
	out.disabledText = read(keys[7], fallback.disabledText);
	out.linkText = read(keys[8], fallback.linkText);
	out.edge = read(keys[9], fallback.edge);
	out.hotEdge = read(keys[10], fallback.hotEdge);
	out.disabledEdge = read(keys[11], fallback.disabledEdge);
	return out;
}

inline void writeCustomColors(QSettings &settings, const Colors &colors)
{
	const int values[] = {colors.background, colors.softerBackground, colors.hotBackground,
		colors.pureBackground, colors.errorBackground, colors.text, colors.darkerText,
		colors.disabledText, colors.linkText, colors.edge, colors.hotEdge, colors.disabledEdge};
	int index = 0;
	for (const char *key : customKeys)
		settings.setValue(QLatin1String(key), static_cast<long long>(values[index++]));
}

// The colors in effect for a tone choice: the fixed table for the seven
// tones, the user slot for customized — changeCustomTheme/getTheme of the
// original in one pure function.
inline Colors effectiveColors(const QSettings &settings, int toneChoice)
{
	if (toneChoice == customizedTone)
		return customColors(settings);
	return defaultColors(toneChoice);
}

// The system darkness bit the Follow radio is bound to — the Linux
// replacement of isDarkModeReg. Qt 6.5+ reports the desktop color scheme
// through the style hints; where the platform cannot tell (the generic theme
// of minimal sessions reports Unknown), the fallback is the palette the
// application STARTED with, captured before any override of ours — otherwise
// our own dark palette would read as "the system is dark" forever.
inline bool systemDark(bool startupPaletteDark)
{
	const auto scheme = QGuiApplication::styleHints()->colorScheme();
	if (scheme == Qt::ColorScheme::Dark)
		 return true;
	if (scheme == Qt::ColorScheme::Light)
		return false;
	return startupPaletteDark;
}

inline bool effectiveDark(const QSettings &settings, bool startupPaletteDark)
{
	const int choice = mode(settings);
	if (choice == darkMode)
		return true;
	if (choice == lightMode)
		return false;
	return systemDark(startupPaletteDark);
}

// The hidden darkTabUseTheme advanced option of the original
// (Parameters.cpp reads the darkTabUseTheme attribute of the GUIConfig
// DarkMode element, NppDarkMode.cpp:663 gates the tab colour substitution
// on it). There is no checkbox upstream either — the original exposes it
// only through the XML config — so the port mirrors it as a plain ini key
// of the same section, without inventing a GUI. When set, the WidgetStyle
// rows of the active theme own the inactive/active tab text and the
// inactive fill even in dark mode; when absent or false the dark tone
// colors substitute them, exactly like the original. The light twin
// lightTabUseTheme of the original is behaviorally dead upstream (the
// substitution it gates only ever runs in dark mode) and is not mirrored.
inline constexpr auto tabUseThemeKey = "DarkMode/DarkTabUseTheme";
inline bool tabUseTheme(const QSettings &settings)
{
	return settings.value(QLatin1String(tabUseThemeKey), false).toBool();
}
// The mode in effect RIGHT NOW as the running application resolved it,
// published by PreviewWindow::applyDarkMode on every resolution. Paint-time
// consumers (tab colours, find status) must follow the real mode — not a
// palette lightness heuristic, which a customized tone with light colors
// in an active dark mode deliberately breaks. Outside the window machinery
// (bare widget probes) the property is absent and the palette heuristic is
// the fallback, matching what those probes actually construct.
inline bool runtimeDark()
{
	if (!qApp)
		return false;
	const QVariant published = qApp->property("nppEffectiveDark");
	if (published.isValid())
		return published.toBool();
	return qApp->palette().color(QPalette::Base).lightness() < 128;
}
// Tone channels the tab bar resolves live in dark mode — getBackgroundColor,
// getTextColor, getDarkerTextColor of the original. Published as plain RGB
// integers on the application by the mode machinery; the fallback is the
// black tone table, the same values the compile-time defaults carry.
inline QRgb toneChannel(const char *property, QRgb blackToneValue)
{
	if (!qApp)
		return blackToneValue;
	const QVariant published = qApp->property(property);
	return published.isValid() ? static_cast<QRgb>(published.toUInt()) : blackToneValue;
}

inline QColor rgb(int color)
{
	return QColor::fromRgb(static_cast<QRgb>(color) & 0xFFFFFF);
}

// The guaranteed-readable light palette for a PINNED Light mode whose
// desktop AND whose Qt style are both dark — the fixed light colors of the
// original have no style to borrow from in that corner, so the fallback is
// explicit. Deterministic by construction: classic fusion-like light values,
// every role the tone palette sets plus the foreground/disabled halves.
inline QPalette lightPalette()
{
	QPalette palette;
	const QColor window(0xF0, 0xF0, 0xF0), base(0xFF, 0xFF, 0xFF), text(0x11, 0x11, 0x11);
	const QColor button(0xF0, 0xF0, 0xF0), disabled(0x80, 0x80, 0x80);
	palette.setColor(QPalette::Window, window);
	palette.setColor(QPalette::Base, base);
	palette.setColor(QPalette::AlternateBase, QColor(0xF7, 0xF7, 0xF7));
	palette.setColor(QPalette::Button, button);
	palette.setColor(QPalette::Text, text);
	palette.setColor(QPalette::WindowText, text);
	palette.setColor(QPalette::ButtonText, text);
	palette.setColor(QPalette::BrightText, QColor(0xFF, 0xFF, 0xFF));
	palette.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xDC));
	palette.setColor(QPalette::ToolTipText, text);
	palette.setColor(QPalette::Highlight, QColor(0x30, 0x8C, 0xC6));
	palette.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
	palette.setColor(QPalette::Link, QColor(0x00, 0x00, 0xFF));
	palette.setColor(QPalette::LinkVisited, QColor(0xFF, 0x00, 0xFF));
	palette.setColor(QPalette::Accent, QColor(0x30, 0x8C, 0xC6));
	palette.setColor(QPalette::Light, QColor(0xFF, 0xFF, 0xFF));
	palette.setColor(QPalette::Midlight, QColor(0xF7, 0xF7, 0xF7));
	palette.setColor(QPalette::Mid, QColor(0xA0, 0xA0, 0xA0));
	palette.setColor(QPalette::Dark, QColor(0x70, 0x70, 0x70));
	palette.setColor(QPalette::Shadow, QColor(0x50, 0x50, 0x50));
	palette.setColor(QPalette::PlaceholderText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::Text, disabled);
	palette.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::Base, window);
	return palette;
}

// The application palette of a dark tone. The honest role mapping — every
// role the twelve colors can genuinely drive in Qt, nothing pretending:
//   content background  → Base (and the alternate rows) — the content surfaces
//   dialog background   → Window — the dialog/menu surfaces of the application
//   control background  → Button — push buttons, combo frames, tab bases
//   hot track item      → Highlight — menu/combo hot-tracking and selection
//   text/darker/disabled→ the foreground roles and their disabled halves
//   link                → Link/LinkVisited
//   edge trio           → the frame roles fusion actually reads (Dark/Mid/
//                         Shadow/Light) — an approximation documented in
//                         PORTING, Qt has no per-state edge color concept
//   error background    → no palette role at all: it is applied where the
//                         original applies it — the not-found feedback of the
//                         incremental search field — never globally.
inline QPalette darkPalette(const Colors &colors)
{
	QPalette palette;
	const QColor window = rgb(colors.pureBackground);
	const QColor base = rgb(colors.background);
	const QColor button = rgb(colors.softerBackground);
	const QColor text = rgb(colors.text);
	const QColor disabled = rgb(colors.disabledText);
	palette.setColor(QPalette::Window, window);
	palette.setColor(QPalette::Base, base);
	palette.setColor(QPalette::AlternateBase, base);
	palette.setColor(QPalette::Button, button);
	palette.setColor(QPalette::Text, text);
	palette.setColor(QPalette::WindowText, text);
	palette.setColor(QPalette::ButtonText, text);
	palette.setColor(QPalette::BrightText, text);
	palette.setColor(QPalette::HighlightedText, text);
	palette.setColor(QPalette::Highlight, rgb(colors.hotBackground));
	// The Accent role gets an explicit tone-coherent value as well: roles left
	// implicit in a written palette are re-resolved by Qt against the style's
	// standard palette, which would make the effective tone colors depend on
	// the palette history instead of the tone table alone.
	palette.setColor(QPalette::Accent, rgb(colors.hotBackground));
	palette.setColor(QPalette::Link, rgb(colors.linkText));
	palette.setColor(QPalette::LinkVisited, rgb(colors.linkText));
	palette.setColor(QPalette::ToolTipBase, button);
	palette.setColor(QPalette::ToolTipText, text);
	palette.setColor(QPalette::PlaceholderText, rgb(colors.darkerText));
	// The darker text of the original is the dimmed-but-enabled foreground —
	// Qt has no such role; Dark doubles as a frame role in fusion, so the
	// approximation is documented rather than invented.
	palette.setColor(QPalette::Dark, rgb(colors.edge));
	palette.setColor(QPalette::Mid, rgb(colors.edge));
	palette.setColor(QPalette::Midlight, rgb(colors.hotEdge));
	palette.setColor(QPalette::Light, rgb(colors.hotEdge));
	palette.setColor(QPalette::Shadow, rgb(colors.disabledEdge));
	palette.setColor(QPalette::Disabled, QPalette::Text, disabled);
	palette.setColor(QPalette::Disabled, QPalette::WindowText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::HighlightedText, disabled);
	palette.setColor(QPalette::Disabled, QPalette::Dark, rgb(colors.disabledEdge));
	palette.setColor(QPalette::Disabled, QPalette::Mid, rgb(colors.disabledEdge));
	palette.setColor(QPalette::Disabled, QPalette::Light, rgb(colors.disabledEdge));
	return palette;
}

} // namespace NppDarkMode
