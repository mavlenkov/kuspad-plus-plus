#pragma once
// drawAutocompleteColoursFromTheme of Notepad_plus.cpp:6724-6775 plus the
// application half of AutoCompletion::drawAutocomplete
// (AutoCompletion.cpp:1328-1345). Colours derive ONLY from the raw Default
// Style row of the active theme — never merged with the global override,
// exactly like the original reads the styler array.
//
// Qt-Scintilla port note: the upstream owner-drawn ListBoxX does not exist
// here. The core hands the four element colours to the platform through
// ListOptions (ScintillaBase.cxx:293), but the Qt backend drops every colour
// field of it — ListBoxImpl::SetOptions of PlatQt.cpp reads only imageScale —
// and renders the completion list as a plain QListWidget (a ToolTip window
// marked with the ScintillaScale property). The four SCI_SETELEMENTCOLOUR
// writes below are therefore inert on this backend yet still sent, bit for
// bit like the original; the visible list colours reach the widget through a
// palette override applied by a Show-event hook owned by this file. The
// calltip is core-painted through the surface, so the three SCI_CALLTIPSET*
// messages are fully effective as they are. Nothing inside scintilla/ or
// lexilla/ is modified.

#include "ScintillaEditBase.h"

#include <QApplication>
#include <QEvent>
#include <QListWidget>
#include <QPalette>

namespace NppAutocompleteColours {

struct Colours
{
	// themed=false is the white branch: the list takes the DESKTOP system
	// colours exactly like GetSysColor of the original — never the
	// application palette, which the forced dark/light mode substitutes —
	// and the calltip takes the fixed triple of the original.
	bool themed = false;
	// The initial seven of AutoCompletion.cpp:1269-1276 — the static members
	// of the original before the first theme recompute: black text on white,
	// white selected text on RGB(00,78,D7) (0xD77800 as a COLORREF), and the
	// fixed calltip triple. They are what a rowless first start keeps.
	unsigned listText = 0, listBack = 0xffffff, listSelectedText = 0xffffff, listSelectedBack = 0xD77800;
	unsigned calltipBack = 0xffffff, calltipText = 0x808080, calltipHighlight = 0x800000;
};

inline unsigned colorref(const QColor &colour)
{
	return static_cast<unsigned>(colour.red() | (colour.green() << 8) | (colour.blue() << 16));
}

inline QColor qcolor(unsigned colour)
{
	return QColor::fromRgb(colour & 0xff, (colour >> 8) & 0xff, (colour >> 16) & 0xff);
}

// Bit-for-bit the channel arithmetic of the original, clamps included:
// darker floors at 0, lighter caps at 255, and the pure-black background
// exceptionally yields a LIGHTER list background for distinguishability.
inline int darker(int channel) { return channel - 20 <= 0 ? 0 : channel - 20; }
inline int lighter(int channel) { return channel + 20 >= 255 ? 255 : channel + 20; }
inline unsigned shift(unsigned colour, int (*op)(int))
{
	return static_cast<unsigned>(op(colour & 0xff) | (op((colour >> 8) & 0xff) << 8) | (op((colour >> 16) & 0xff) << 16));
}

// The desktop palette captured by the window BEFORE any dark/light override
// (nppSystemPalette of window.cpp, the same source editor-toolbar.h reads) —
// GetSysColor of the original knows nothing about the application-owned tone
// either. The fallback covers the paths running before the window exists.
inline QPalette desktopPalette()
{
	const QVariant captured = qApp->property("nppSystemPalette");
	if (captured.isValid() && captured.canConvert<QPalette>())
		return captured.value<QPalette>();
	return qApp->palette();
}

inline Colours compute(unsigned fg, unsigned bg)
{
	Colours out;
	if (bg == 0xffffff)
	{
		// GetSysColor(COLOR_WINDOW/HIGHLIGHT/WINDOWTEXT/HIGHLIGHTTEXT) of the
		// original — the closest Qt roles of the DESKTOP palette, so a forced
		// application tone never leaks into the system branch, while a real
		// desktop dark/light flip is honoured the way the system branch is.
		const auto palette = desktopPalette();
		out.listBack = colorref(palette.color(QPalette::Base));
		out.listSelectedBack = colorref(palette.color(QPalette::Highlight));
		out.listText = colorref(palette.color(QPalette::Text));
		out.listSelectedText = colorref(palette.color(QPalette::HighlightedText));
		// The fixed triple of CallTip::CallTip: white background, grey text,
		// navy highlight — independent of any palette.
		out.calltipBack = 0xffffff;
		out.calltipText = 0x808080;
		out.calltipHighlight = 0x800000;
		return out;
	}
	out.themed = true;
	unsigned bgDarker = shift(bg, darker);
	if (bg == 0) // the pure-black exception of the original
		bgDarker = 20 | (20 << 8) | (20 << 16);
	const unsigned fgDarker = shift(fg, darker);
	const unsigned fgLighter = shift(fg, lighter);
	out.listBack = bgDarker;
	out.listSelectedBack = bg;
	out.listText = fgDarker;
	out.listSelectedText = fg;
	out.calltipBack = bgDarker;
	out.calltipText = fgDarker;
	out.calltipHighlight = fgLighter;
	return out;
}

// The colours most recently computed for the application — the hook paints
// every newly shown completion list with them.
inline Colours &current()
{
	static Colours colours;
	return colours;
}

inline void paintList(QListWidget &list)
{
	// Both branches of the original are EXPLICIT colour sets, so the override
	// is applied in the system branch as well: a forced application tone must
	// not leak in, and a widget created under a coloured theme loses the old
	// colours in place on the way back to white — no residue by construction.
	const auto &colours = current();
	QPalette palette = list.palette();
	// setColor(role, colour) writes every group — the popup is never disabled,
	// and inactive is identical to active like the owner-drawn original.
	palette.setColor(QPalette::Base, qcolor(colours.listBack));
	palette.setColor(QPalette::Text, qcolor(colours.listText));
	palette.setColor(QPalette::Highlight, qcolor(colours.listSelectedBack));
	palette.setColor(QPalette::HighlightedText, qcolor(colours.listSelectedText));
	list.setPalette(palette);
}

// The completion list widget is created fresh for every session by the Qt
// backend, so applying once is impossible: this hook repaints each list as it
// is shown. Only widgets carrying the backend's own ScintillaScale marker are
// touched — no other list of the application is affected.
class Hook final : public QObject
{
public:
	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() == QEvent::Show)
			if (auto *list = qobject_cast<QListWidget *>(object); list && list->property("ScintillaScale").isValid())
				paintList(*list);
		return QObject::eventFilter(object, event);
	}
};

inline void ensureHook()
{
	static Hook *hook = [] {
		auto *created = new Hook;
		qApp->installEventFilter(created);
		return created;
	}();
	(void)hook;
}

// A theme change while a list is visible: existing widgets are repainted in
// place — the palette override is rewritten with the new colours of either
// branch, including the white return.
inline void repaintVisibleLists()
{
	for (auto *widget : QApplication::topLevelWidgets())
		if (auto *list = qobject_cast<QListWidget *>(widget); list && list->property("ScintillaScale").isValid())
			paintList(*list);
}

// setColour+drawAutocompleteColoursFromTheme of the original: the persistent
// colour set is replaced wholesale — the static members of AutoCompletion
// keep whatever they had when a theme carries no styleID-32 row, exactly
// like upstream never resets them either.
inline void recompute(unsigned fg, unsigned bg)
{
	current() = compute(fg, bg);
}

// AutoCompletion::drawAutocomplete of the original: every element colour is
// written with the alpha byte set like the other port elements, the calltip
// messages take the plain colours. Unconditional per editor — both views,
// clones and documents created later — because upstream calls it for the
// views even when the recompute was skipped.
inline void sendToEditor(ScintillaEditBase &editor)
{
	const auto &colours = current();
	const auto element = [&editor](int elementId, unsigned colour) {
		editor.send(SCI_SETELEMENTCOLOUR, elementId, static_cast<sptr_t>(colour | 0xff000000u));
	};
	element(SC_ELEMENT_LIST, colours.listText);
	element(SC_ELEMENT_LIST_BACK, colours.listBack);
	element(SC_ELEMENT_LIST_SELECTED, colours.listSelectedText);
	element(SC_ELEMENT_LIST_SELECTED_BACK, colours.listSelectedBack);
	editor.send(SCI_CALLTIPSETBACK, colours.calltipBack);
	editor.send(SCI_CALLTIPSETFORE, colours.calltipText);
	editor.send(SCI_CALLTIPSETFOREHLT, colours.calltipHighlight);
	ensureHook();
	repaintVisibleLists();
}

}
