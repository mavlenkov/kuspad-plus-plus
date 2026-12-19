#pragma once

#include <QBitmap>
#include <QEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QPalette>
#include <QPixmap>
#include <QToolBar>
#include <QToolButton>

#include "upstream-menu.h"

class EditorToolBar final : public QToolBar
{
public:
	// The visual configuration of IDD_PREFERENCE_SUB_TOOLBAR, persisted under
	// Interface/ToolBar* — iconSet is the original toolBarStatusType order
	// (0 fluent small, 1 fluent large, 2 filled small, 3 filled large,
	// 4 standard), color the original FluentColor order (0 default, 1..7 the
	// fixed colors, 8 accent, 9 custom).
	struct Visuals
	{
		int iconSet = 4;
		bool mono = false;
		int color = 0;
		QRgb customColor = 0;
		bool operator==(const Visuals &other) const
		{
			return iconSet == other.iconSet && mono == other.mono && color == other.color && customColor == other.customColor;
		}
		// The factory slots of the original AdvancedOptions: light starts on
		// the classic bitmaps, dark on the small fluent set — the unconfigured
		// toolbar follows the theme, exactly like the clean-config original.
		static Visuals lightDefault() { return {}; }
		static Visuals darkDefault() { return {0, false, 0, 0}; }
	};

	explicit EditorToolBar(const UpstreamMenu &menus, QWidget *parent = nullptr) :
		QToolBar(NppUiLanguage::attribute("Preference/Toolbar", "title"), parent)
	{
		setObjectName("editorToolBar");
		setAccessibleName(NppUiLanguage::plainCaption(windowTitle()));
		setMovable(false);
		setFloatable(false);
		setAllowedAreas(Qt::TopToolBarArea);
		setIconSize(QSize(16, 16));
		setToolButtonStyle(Qt::ToolButtonIconOnly);

		for (const auto &entry : entries)
		{
			if (!entry.command)
			{
				addSeparator();
				continue;
			}
			auto *action = menus.command(entry.command);
			if (!action)
				continue;
			const auto label = NppUiLanguage::plainCaption(action->text().section('\t', 0, 0));
			action->setIconVisibleInMenu(false);
			action->setToolTip(label);
			addAction(action);
			if (auto *button = qobject_cast<QToolButton *>(widgetForAction(action)))
			{
				button->setAccessibleName(label);
				if (entry.command == IDM_VIEW_ALL_CHARACTERS)
				{
					auto *menu = new QMenu(button);
					menu->setObjectName(QStringLiteral("showSymbolDropdown"));
					for (int id : {IDM_VIEW_TAB_SPACE, IDM_VIEW_EOL, IDM_VIEW_NPC, IDM_VIEW_NPC_CCUNIEOL, 0, IDM_VIEW_ALL_CHARACTERS})
					{
						if (!id)
							menu->addSeparator();
						else if (auto *sub = menus.command(id))
							menu->addAction(sub);
					}
					button->setMenu(menu);
					button->setPopupMode(QToolButton::MenuButtonPopup);
				}
			}
		}
		updateIcons();
	}

	// NPPM_INTERNAL_RELOADNATIVELANG for the toolbar: the menu retranslation
	// only replaces the action texts — tool tips and the accessible names of
	// the buttons are copies made at construction and need the same refresh.
	// NPPM_INTERNAL_TOOLBAR*-messages of the original: the running toolbar
	// re-renders at once — size, icon set, recolor — without a restart.
	// Both persisted slots at once — like the dark/lightTb* attributes of the
	// original: the active half is chosen by the current palette, so a theme
	// change re-renders the bar without any help from the window.
	void applyVisuals(const Visuals &light, const Visuals &dark, bool force = false)
	{
		if (!force && _lightVisuals == light && _darkVisuals == dark)
			return;
		_lightVisuals = light;
		_darkVisuals = dark;
		updateIcons();
	}

	const Visuals &visuals() const { return darkTheme() ? _darkVisuals : _lightVisuals; }

	static QRgb accentColorPublic(bool dark) { return accentColor(dark); }

	void refreshCaptions()
	{
		setWindowTitle(NppUiLanguage::attribute("Preference/Toolbar", "title"));
		setAccessibleName(NppUiLanguage::plainCaption(windowTitle()));
		for (auto *action : actions())
		{
			if (!action->data().toInt())
				continue;
			const auto label = NppUiLanguage::plainCaption(action->text().section('\t', 0, 0));
			action->setToolTip(label);
			if (auto *button = qobject_cast<QToolButton *>(widgetForAction(action)))
				button->setAccessibleName(label);
		}
	}

protected:
	void changeEvent(QEvent *event) override
	{
		QToolBar::changeEvent(event);
		if (event->type() == QEvent::PaletteChange)
			updateIcons();
	}

private:
	struct Entry
	{
		int command;
		const char *standard;
		const char *fluent;
		const char *fluentDisabled;
		const char *filled;
		const char *filledDisabled;
		const char *dark;
		const char *darkDisabled;
		const char *darkFilled;
		const char *darkFilledDisabled;
	};
	static constexpr Entry entries[]{
#include "toolbar-data.inc"
	};

	static QPixmap standardPixmap(const char *path)
	{
		const QImage image(QString::fromUtf8(path));
		QPixmap pixmap = QPixmap::fromImage(image);
		if (!pixmap.isNull())
		{
			// The classic BMPs use a colour-key background instead of an alpha channel.
			const auto grey = qRgb(192, 192, 192);
			const auto x = image.width() - 1;
			const auto y = image.height() - 1;
			const bool greyCorner = image.pixel(0, 0) == grey || image.pixel(x, 0) == grey
				|| image.pixel(0, y) == grey || image.pixel(x, y) == grey;
			pixmap.setMask(greyCorner ? pixmap.createMaskFromColor(grey) : pixmap.createHeuristicMask());
		}
		return pixmap;
	}

	// The fixed color choice table of the original ImageListSet.cpp.
	static QRgb fixedColor(int choice)
	{
		switch (choice)
		{
			case 1: return qRgb(0xE8, 0x11, 0x23); // red
			case 2: return qRgb(0x00, 0x8B, 0x00); // green
			case 3: return qRgb(0x00, 0x78, 0xD4); // blue
			case 4: return qRgb(0xB1, 0x46, 0xC2); // purple
			case 5: return qRgb(0x00, 0xB7, 0xC3); // cyan
			case 6: return qRgb(0x49, 0x82, 0x05); // olive
			case 7: return qRgb(0xFF, 0xB9, 0x00); // yellow
		}
		return 0;
	}

	// System Accent on Linux: the palette of the desktop theme is the exact
	// counterpart — QPalette::Accent where the Qt platform theme provides one,
	// Highlight everywhere else, and the original's own secondary fallback
	// when the palette answers neither. The Windows HLS lightness adjustment
	// is deliberately absent: a Linux theme accent is already tuned for its
	// own light or dark surrounding, unlike the single OS-wide Windows accent.
	static QRgb accentColor(bool dark)
	{
		// The accent is the DESKTOP's color by definition — under a dark-mode
		// tone override the application palette carries the tone colors and
		// the system accent would be lost, so the pre-override palette the
		// dark machinery publishes takes precedence wherever it exists.
		auto palette = QGuiApplication::palette();
		if (qApp)
		{
			const QVariant sys = qApp->property("nppSystemPalette");
			if (sys.isValid() && sys.canConvert<QPalette>())
				palette = sys.value<QPalette>();
		}
		const QColor accent = palette.color(QPalette::Accent);
		if (accent.isValid() && accent != QColor())
			return accent.rgb();
		const QColor highlight = palette.color(QPalette::Highlight);
		if (highlight.isValid())
			return highlight.rgb();
		return dark ? qRgb(0x4C, 0xC2, 0xFF) : qRgb(0x00, 0x78, 0xD4);
	}

	// changeFluentIconColor of the original, pixel for pixel: monochrome
	// ("Complete") replaces EVERY non-transparent pixel with the target —
	// cOld == 0 means changeEverything — while "Partial" repaints only the
	// pixels within tolerance 3 of the shipped secondary blue, exactly like
	// the tolerance-3 channel comparison of the original. The alpha channel
	// is never touched.
	static QImage recolorFluent(QImage image, bool mono, QRgb secondary, QRgb target)
	{
		image = image.convertToFormat(QImage::Format_ARGB32);
		const int tr = qRed(target), tg = qGreen(target), tb = qBlue(target);
		const int sr = qRed(secondary), sg = qGreen(secondary), sb = qBlue(secondary);
		for (int y = 0; y < image.height(); ++y)
		{
			auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
			for (int x = 0; x < image.width(); ++x)
			{
				const QRgb pixel = line[x];
				if (qAlpha(pixel) == 0)
					continue;
				if (!mono && (qAbs(qRed(pixel) - sr) > 3 || qAbs(qGreen(pixel) - sg) > 3 || qAbs(qBlue(pixel) - sb) > 3))
					continue;
				line[x] = qRgba(tr, tg, tb, qAlpha(pixel));
			}
		}
		return image;
	}

	// The multi-size ICOs of the original: the small toolbar uses the 16px
	// frame, the large one the 32px frame — never a scaled copy of the other.
	static QImage loadIconFrame(const char *path, int size)
	{
		QImageReader reader(QString::fromUtf8(path));
		QImage best;
		int bestScore = -1;
		for (int i = 0, count = reader.imageCount(); i < count; ++i)
		{
			if (!reader.jumpToImage(i))
				break;
			const QImage frame = reader.read();
			if (frame.isNull())
				continue;
			const int side = frame.width();
			// Exact or larger frames win over upscaled smaller ones.
			const int score = side >= size ? side - size : (size - side) * 16;
			if (bestScore < 0 || score < bestScore)
			{
				bestScore = score;
				best = frame;
			}
		}
		if (best.isNull()) // a plain single-image file: the whole image
			best = QImage(QString::fromUtf8(path));
		if (!best.isNull() && best.width() != size)
			best = best.scaled(size, size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
		return best;
	}

	bool darkTheme() const
	{
		return palette().color(QPalette::Window).lightness() < 128;
	}

	// The recolor target resolution of the original switch: Default with
	// Complete means the main foreground colour, Custom without a chosen
	// colour falls through to Default, Default with Partial means no recolor
	// at all — the icons ship in their factory colors.
	bool recolorTarget(bool dark, QRgb &target) const
	{
		const QRgb main = dark ? qRgb(0xDE, 0xDE, 0xDE) : qRgb(0x21, 0x21, 0x21);
		const Visuals &active = visuals();
		if (active.color >= 1 && active.color <= 7)
		{
			target = fixedColor(active.color);
			return true;
		}
		if (active.color == 8) // accent
		{
			target = accentColor(dark);
			return true;
		}
		// Custom: the original getToolbarIconInfo substitutes the system accent
		// for a never-picked zero color, so Custom=0 recolors to the accent —
		// the picker swatch showing that same color is the honest preview.
		if (active.color == 9)
		{
			target = active.customColor ? active.customColor : accentColor(dark);
			return true;
		}
		// default: Complete means the main foreground colour, Partial no recolor
		if (active.mono)
		{
			target = main;
			return true;
		}
		return false;
	}

	void updateIcons()
	{
		const bool dark = darkTheme();
		const Visuals &active = visuals();
		const int size = (active.iconSet == 1 || active.iconSet == 3) ? 32 : 16;
		if (iconSize() != QSize(size, size))
			setIconSize(QSize(size, size));
		const bool standard = active.iconSet == 4;
		const bool filled = active.iconSet == 2 || active.iconSet == 3;
		QRgb target = 0;
		const bool recolor = !standard && recolorTarget(dark, target);
		const QRgb secondary = dark ? qRgb(0x4C, 0xC2, 0xFF) : qRgb(0x00, 0x78, 0xD4);
		QHash<int, QAction *> current;
		for (auto *action : actions())
			current.insert(action->data().toInt(), action);
		for (const auto &entry : entries)
		{
			auto *action = current.value(entry.command);
			if (!entry.command || !action)
				continue;
			QIcon icon;
			if (standard)
				icon = QIcon(standardPixmap(entry.standard));
			else
			{
				const char *normalPath = dark
					? (filled ? entry.darkFilled : entry.dark)
					: (filled ? entry.filled : entry.fluent);
				const char *disabledPath = dark
					? (filled ? entry.darkFilledDisabled : entry.darkDisabled)
					: (filled ? entry.filledDisabled : entry.fluentDisabled);
				QImage normal = loadIconFrame(normalPath, size);
				if (recolor)
					normal = recolorFluent(normal, active.mono, secondary, target);
				icon = QIcon(QPixmap::fromImage(normal));
				if (disabledPath)
				{
					QImage disabled = loadIconFrame(disabledPath, size);
					icon.addPixmap(QPixmap::fromImage(disabled), QIcon::Disabled);
				}
			}
			action->setIcon(icon);
		}
	}

	Visuals _lightVisuals = Visuals::lightDefault();
	Visuals _darkVisuals = Visuals::darkDefault();
};
