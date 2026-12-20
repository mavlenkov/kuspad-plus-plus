#pragma once

#include <algorithm>
#include <QPainter>
#include <QProxyStyle>
#include <QStyleOptionTab>
#include <QTabBar>

#include "dark-mode.h"
#include "print-support.h"
#include "style-theme.h"
#include "upstream-menu.h"

class TabColours final : public QProxyStyle
{
public:
	TabColours(QTabBar &bar, UpstreamMenu &menus) : QProxyStyle(bar.style()->name()), _bar(bar), _menus(menus)
	{
		setParent(&bar);
		bar.setStyle(this);
		bar.installEventFilter(this);
		updateMenuIcons();
	}

	static int colourId(const QTabBar &bar, int index)
	{
		const auto value = bar.tabData(index);
		return value.isValid() ? value.toInt() : -1;
	}

	static QColor background(const QTabBar &bar, int id)
	{
		return id >= 0 && id < 5 ? QColor::fromRgb(themeFor(bar).backgrounds[id]) : QColor();
	}

	// Style-configurator apply of the original redraws every open tab bar and
	// recomputes the swatch icons of the View menu — the cached pixmaps are
	// the only part a plain repaint cannot refresh by itself.
	void refreshTheme()
	{
		updateMenuIcons();
		_bar.update();
	}

	void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override
	{
		const auto *tab = qstyleoption_cast<const QStyleOptionTab *>(option);
		if (element != CE_TabBarTab || !tab || tab->tabIndex < 0 || widget != &_bar)
		{
			QProxyStyle::drawControl(element, option, painter, widget);
			return;
		}
		const auto theme = themeFor(_bar);
		const int id = colourId(_bar, tab->tabIndex);
		const bool coloured = id >= 0 && id < 5;
		if (tab->state & State_Selected)
		{
			// TabBarPlus activeText of the original: the WidgetStyle "Active
			// tab text" recolours the label of the selected tab. With no
			// styled colour the system default of the base style is kept.
			auto copy = *tab;
			if (theme.hasActiveText)
			{
				const auto ink = QColor::fromRgb(theme.activeText);
				copy.palette.setColor(QPalette::WindowText, ink);
				copy.palette.setColor(QPalette::ButtonText, ink);
			}
			QProxyStyle::drawControl(element, &copy, painter, widget);
			if (_bar.property("nppDrawTabTopBar").toBool())
			{
				const bool focused = !_bar.property("nppInactiveView").toBool();
				const auto stripe = coloured ? (focused ? swatch(id) : QColor::fromRgb(theme.backgrounds[id])) :
					QColor::fromRgb(focused ? theme.focused : theme.unfocused);
				// Upstream scales the stripe as _dpiManager.scale(4) — four
				// LOGICAL pixels at 96 dpi grown by the monitor dpi. Qt
				// widget geometry is already in device-independent pixels,
				// so the literal 4 IS the scaled logical size and applying
				// any factor here would double-scale on HiDPI.
				painter->fillRect(QRect(tab->rect.topLeft(), QSize(tab->rect.width(), 4)), stripe);
			}
			return;
		}
		auto fill = option->palette.color(QPalette::Window);
		if (coloured)
			fill = QColor::fromRgb(theme.backgrounds[id]);
		else if (_bar.property("nppDrawInactiveTab").toBool())
			fill = QColor::fromRgb(theme.inactiveBackground);
		// TabBar.cpp:1619 of the original: the hover lightening is suppressed
		// while a tab is being dragged — the drag state arrives as a dynamic
		// property the document tab bar publishes on its own bar.
		if ((tab->state & State_MouseOver) && !_bar.property("nppTabDragging").toBool() && fill != option->palette.color(QPalette::Window))
			fill = QColor::fromHslF(fill.hslHueF(), fill.hslSaturationF(), std::min(1.0f, fill.lightnessF() + 15.0f / 240));
		painter->fillRect(tab->rect.adjusted(0, 1, -1, 0), fill);
		auto label = *tab;
		const auto ink = QColor::fromRgb(theme.inactiveText);
		label.palette.setColor(QPalette::WindowText, ink);
		label.palette.setColor(QPalette::ButtonText, ink);
		QProxyStyle::drawControl(CE_TabBarTabLabel, &label, painter, widget);
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (watched == &_bar && event->type() == QEvent::PaletteChange)
			updateMenuIcons();
		return QProxyStyle::eventFilter(watched, event);
	}

private:
	struct Theme { QRgb backgrounds[5], focused, unfocused, inactiveBackground, inactiveText, activeText = 0; bool hasActiveText = false; };
	QTabBar &_bar;
	UpstreamMenu &_menus;

	// The mode decisions of the original follow the REAL dark mode bit
	// (NppDarkMode::isEnabled), never the colors — a customized tone may
	// paint a light background inside an active dark mode and the banks,
	// swatches and substitutions still follow the mode.
	bool dark() const { return NppDarkMode::runtimeDark(); }
	// drawTabbarColoursFromStylerArray of the original: the WidgetStyle rows
	// of the active XML theme replace the compiled-in defaults wherever the
	// styled channel is set — the -1 sentinel keeps the default. Resolution
	// runs at paint time, so preview/cancel of the style configurator and a
	// theme switch never need an invalidation pass beyond a plain repaint.
	static Theme themeFor(const QTabBar &bar)
	{
		static constexpr Theme themes[]{
#include "tab-colours.inc"
		};
		const bool darkBank = NppDarkMode::runtimeDark();
		Theme theme = themes[darkBank];
		const auto &store = NppStyleTheme::Store::instance();
		// drawTabbarColoursFromStylerArray of the original applies a styled
		// channel only when the parsed color is not -1 — a missing attribute
		// stays STYLE_NOT_USED and an invalid hex string collapses to the
		// same 0xFFFFFFFF sentinel through hexStrVal, so BOTH are excluded
		// upstream and the compiled default keeps ownership. The individual
		// fills (initIndividualTabColour) and the find status rows lack that
		// guard upstream and would turn white on the same input; the port
		// deliberately does not copy that artifact — treating -1 as absent
		// is the documented adaptation, confined to hand-broken XML because
		// the model merge fills every legitimate row.
		const auto apply = [](const NppStyleTheme::XmlStyle *style, bool foreground, QRgb &out) {
			if (!style)
				return;
			const int value = foreground ? style->foreground : style->background;
			if (value != -1)
				out = static_cast<QRgb>(NppPrint::sciColour(value).rgb());
		};
		// initIndividualTabColour-like half of the original: the light bank
		// follows the plain rows, the dark bank the "dark mode" twins.
		for (int i = 0; i < 5; ++i)
			apply(store.global(QStringLiteral("Tab color ") + (darkBank ? QStringLiteral("dark mode ") : QString()) + QString::number(i + 1)),
				false, theme.backgrounds[i]);
		// The stripes have no dark substitution anywhere upstream — the
		// theme rows own them in both modes — and their fallback when a row
		// is absent or -1 is the mode-INDEPENDENT compiled pair of
		// TabBar.cpp:49, RGB(250,170,60)/RGB(250,210,150), not the model
		// theme values (the model's FFCAB0 unfocused differs from the
		// compiled FAD296 and only ever shows through the row itself).
		theme.focused = 0xFAAA3C;
		theme.unfocused = 0xFAD296;
		apply(store.global(QStringLiteral("Active tab focused indicator")), true, theme.focused);
		apply(store.global(QStringLiteral("Active tab unfocused indicator")), true, theme.unfocused);
		// TabBarPlus::drawItem of the original: dark mode without the hidden
		// darkTabUseTheme advanced option substitutes the LIVE dark tone
		// colors for the inactive background/text and the active text —
		// getBackgroundColor/getDarkerTextColor/getTextColor follow every
		// tone switch, so nothing of these channels may be compiled in.
		// Only the stripes and the individual tab colors follow the theme
		// there. With the option set the theme rows own the channels exactly
		// like in light mode.
		const bool useTheme = darkBank && qApp && qApp->property("nppDarkTabUseTheme").toBool();
		if (!darkBank || useTheme)
		{
			// Light-mode fallbacks are the compiled statics of the original:
			// inactive fill RGB(192,192,192), inactive text grey — and the
			// active text falls back to the system default, i.e. no
			// recolouring at all. The statics are mode-independent upstream,
			// so the useTheme-in-dark path starts from the same pair.
			theme.inactiveBackground = 0xC0C0C0;
			theme.inactiveText = 0x808080;
			if (const auto *inactive = store.global(QStringLiteral("Inactive tabs")))
			{
				apply(inactive, true, theme.inactiveText);
				apply(inactive, false, theme.inactiveBackground);
			}
			if (const auto *style = store.global(QStringLiteral("Active tab text")); style && style->foreground != -1)
			{
				theme.activeText = static_cast<QRgb>(NppPrint::sciColour(style->foreground).rgb());
				theme.hasActiveText = true;
			}
		}
		else
		{
			theme.inactiveBackground = NppDarkMode::toneChannel("nppDarkToneBackground", 0x202020);
			theme.inactiveText = NppDarkMode::toneChannel("nppDarkToneDarkerText", 0xC0C0C0);
			theme.activeText = NppDarkMode::toneChannel("nppDarkToneText", 0xE0E0E0);
			theme.hasActiveText = true;
		}
		return theme;
	}

	QColor swatch(int id) const
	{
		// Notepad++ computes menu swatches and the selected tab stripe in Win32 HLS units (0..240).
		const auto base = background(_bar, id);
		const auto saturation = std::min(240, qRound(base.hslSaturationF() * 240) + (dark() ? 100 : 30));
		return QColor::fromHslF(base.hslHueF(), saturation / 240.0f, (dark() ? 146 : 140) / 240.0f);
	}

	void updateMenuIcons()
	{
		for (int i = 0; i < 5; ++i)
		{
			QPixmap image(16, 16);
			image.fill(Qt::black);
			QPainter painter(&image);
			painter.fillRect(1, 1, 14, 14, swatch(i));
			painter.end();
			auto *action = _menus.command(IDM_VIEW_TAB_COLOUR_1 + i);
			action->setIcon(QIcon(image));
			action->setIconVisibleInMenu(true);
		}
	}
};
