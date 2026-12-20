#pragma once

#include <algorithm>
#include <QPainter>
#include <QProxyStyle>
#include <QStyleOptionTab>
#include <QTabBar>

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
				painter->fillRect(QRect(tab->rect.topLeft(), QSize(tab->rect.width(), 4)), stripe);
			}
			return;
		}
		auto fill = option->palette.color(QPalette::Window);
		if (coloured)
			fill = QColor::fromRgb(theme.backgrounds[id]);
		else if (_bar.property("nppDrawInactiveTab").toBool())
			fill = QColor::fromRgb(theme.inactiveBackground);
		if ((tab->state & State_MouseOver) && fill != option->palette.color(QPalette::Window))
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

	bool dark() const { return _bar.palette().color(QPalette::Base).lightness() < 128; }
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
		const bool darkBank = bar.palette().color(QPalette::Base).lightness() < 128;
		Theme theme = themes[darkBank];
		const auto &store = NppStyleTheme::Store::instance();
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
		apply(store.global(QStringLiteral("Active tab focused indicator")), true, theme.focused);
		apply(store.global(QStringLiteral("Active tab unfocused indicator")), true, theme.unfocused);
		// TabBarPlus::drawItem of the original: dark mode without the hidden
		// useTabTheme advanced option substitutes the desktop dark colors for
		// the inactive background/text and the active text — only the stripes
		// and the individual tab colors follow the theme there. The Linux
		// preview implements no useTabTheme option, so the gate is fixed.
		if (!darkBank)
		{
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
