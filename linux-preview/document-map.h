#pragma once

// Port of PowerEditor/src/WinControls/DocumentMap/documentMap.cpp: a docked
// miniature of the active document sharing its Scintilla document pointer,
// with a translucent zone overlay marking the editor's visible range. The
// overlay swallows every input event before the map's Scintilla widget can
// see it, so the panel can never modify the shared document, its undo history
// or its savepoint; navigation is a pure SCI_LINESCROLL of the active editor,
// exactly like the upstream DOCUMENTMAP_MOUSECLICKED handler.
//
// Sharing the document pointer does NOT share presentation in this Scintilla:
// the contraction state lives in the view's EditModel (hidden lines of a
// folded block stay visible in a freshly attached view) and the style table
// is per-view as well (every colour reads zero until the view is configured).
// The panel therefore mirrors the upstream reloadMap/setSyntaxHiliting pair:
// on a full reload it reapplies the active document's language styles with
// the shared lexer and replays the editor's contracted fold headers into the
// map view (getCurrentFoldStates/syncFoldStateWith of the original), while
// scroll synchronisation stays a handful of position lookups and never walks
// the document.

#include "ScintillaEditBase.h"
#include "languages.h"
#include "print-support.h"
#include "ui-language.h"

#include <QDebug>
#include <QDockWidget>
#include <QDropEvent>
#include <QMimeData>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QPointer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <functional>
#include <vector>

// Shared file-drop acceptance for every surface of the window — the document
// map, the editor pages and the main window itself. Qt replaces a forced copy
// action with the drag's proposed action when the source never offered copy
// at all, and a move-completing source may then delete the original file:
// files therefore open strictly as copies or not at all. Anything without a
// local file or without copy among the possible actions is refused with an
// explicit ignore, so no fallback handler or parent widget can accept it.
inline QStringList acceptLocalFileDrop(QDropEvent *event)
{
	QStringList paths;
	for (const auto &url : event->mimeData()->urls())
		if (url.isLocalFile())
			paths.append(url.toLocalFile());
	if (paths.isEmpty() || !(event->possibleActions() & Qt::CopyAction))
	{
		event->ignore();
		return {};
	}
	event->setDropAction(Qt::CopyAction);
	event->accept();
	return paths;
}

class DocumentMapPanel final : public QDockWidget
{
public:
	using ActiveEditor = std::function<ScintillaEditBase *()>;
	using ActiveLanguage = std::function<int()>;

	// The translucent canvas of the upstream ViewZoneDlg: it covers the whole
	// map viewport, paints the frosted sheet and the focus zone, and converts
	// clicks, drags, wheel rotations and navigation keys into editor scrolls.
	class Overlay final : public QWidget
	{
	public:
		explicit Overlay(DocumentMapPanel *panel, QWidget *parent) : QWidget(parent), _panel(panel)
		{
			setAttribute(Qt::WA_TranslucentBackground);
			setFocusPolicy(Qt::ClickFocus);
			setMouseTracking(false);
		}

		void setZone(int higher, int lower)
		{
			if (higher == _higher && lower == _lower)
				return;
			_higher = higher;
			_lower = lower;
			update();
		}

		int center() const { return (_higher + _lower) / 2; }

		void setColours(const QColor &focus, const QColor &frost)
		{
			setProperty("focusColor", focus);
			setProperty("frostColor", frost);
			if (focus == _focus && frost == _frost)
				return;
			_focus = focus;
			_frost = frost;
			update();
		}

	protected:
		void paintEvent(QPaintEvent *) override
		{
			QPainter painter(this);
			// Keep the miniature text crisp and readable: use only a subtle tint
			// outside the focus zone (upstream sets layered window alpha 50/256)
			// and highlight the visible viewport slice clearly.
			QColor frost = _frost;
			frost.setAlpha(20);
			painter.fillRect(rect(), frost);
			if (_lower > _higher)
			{
				QColor fill = _focus;
				fill.setAlpha(80);
				painter.fillRect(QRect(0, _higher, width(), _lower - _higher), fill);
				QColor border = _focus;
				border.setAlpha(220);
				painter.setPen(border);
				painter.drawLine(0, _higher, width(), _higher);
				painter.drawLine(0, _lower - 1, width(), _lower - 1);
			}
		}

		void mousePressEvent(QMouseEvent *event) override;
		void mouseMoveEvent(QMouseEvent *event) override;
		void wheelEvent(QWheelEvent *event) override;
		void keyPressEvent(QKeyEvent *event) override;

	private:
		DocumentMapPanel *_panel;
		int _higher = 0, _lower = 0;
		QColor _focus{255, 128, 0}, _frost{255, 255, 255};

		friend class DocumentMapPanel;
	};

	DocumentMapPanel(QWidget *parent, ActiveEditor active, ActiveLanguage language) :
		QDockWidget(NppUiLanguage::panel("DocumentMap", "PanelTitle"), parent), _active(std::move(active)), _languageOf(std::move(language))
	{
		setObjectName(QStringLiteral("documentMap"));
		_body = new QWidget(this);
		_body->setObjectName(QStringLiteral("documentMapBody"));
		auto *layout = new QVBoxLayout(_body);
		layout->setContentsMargins(0, 0, 0, 0);
		_map = new ScintillaEditBase(_body);
		_map->setObjectName(QStringLiteral("documentMapView"));
		_map->send(SCI_SETZOOM, -8);
		_map->send(SCI_SETVSCROLLBAR, 0);
		_map->send(SCI_SETHSCROLLBAR, 0);
		_map->send(SCI_SETMODEVENTMASK, 0);
		_map->send(SCI_SETCARETWIDTH, 0);
		_map->send(SCI_SETINDENTATIONGUIDES, SC_IV_NONE);
		_map->send(SCI_SETMARGINS, 0);
		_map->setFocusPolicy(Qt::NoFocus);
		layout->addWidget(_map);
		setWidget(_body);
		// Input reaches Scintilla through its scroll-area viewport, so the
		// overlay lives there; the panel's own filter on the viewport is the
		// second line of defence keeping every edit gesture away from the
		// shared document even if the overlay geometry ever lags a resize.
		_overlay = new Overlay(this, _map->viewport());
		_overlay->setObjectName(QStringLiteral("documentMapOverlay"));
		applyThemeColours();
		_overlay->show();
		_overlay->raise();
		_intentTimer.setInterval(80);
		connect(&_intentTimer, &QTimer::timeout, this, [this] { applyIntent(); });
		_map->viewport()->installEventFilter(this);
		_map->installEventFilter(this);
	}

	ScintillaEditBase *map() const { return _map; }

	// Local files dropped over the map open like drops over the main window;
	// anything else is rejected before it can reach the shared document.
	std::function<void(const QStringList &)> filesDropped;

	// reloadMap + setSyntaxHiliting of the original: reattach the active
	// document, mirror its wrap mode, reapply the language styles when the
	// language changed, replay the fold state and recompute the focus zone.
	void reload()
	{
		// While a temporary hover preview owns the miniature, a reload must
		// refresh THAT attachment — the original keeps showing the hovered
		// buffer until the mouse leaves. Reattaching the active document here
		// instead would fight the temporary state on every periodic sync:
		// contractionDiffers compares against the temporary source, so the map
		// would flap between the two documents on a 30 ms cycle.
		if (_temporary)
			return attach(_temporary, _temporaryLanguage);
		auto *editor = currentEditor();
		if (!editor)
			return;
		attach(editor, _languageOf ? _languageOf() : -1);
	}

	// The shared reattach of reloadMap and showInMapTemporarily: the same
	// pointer swap, wrap mirror, style reapply and fold replay for either the
	// active editor or a hovered background one. One pointer swap per call —
	// the document bytes are never copied, no matter the file size.
	void attach(ScintillaEditBase *editor, int language)
	{
		if (!editor)
			return;
		const auto document = editor->send(SCI_GETDOCPOINTER);
		if (_map->send(SCI_GETDOCPOINTER) != document)
		{
			_map->send(SCI_SETDOCPOINTER, 0, document);
			_language = -1; // styles of the previous document do not apply here
		}
		const auto wrap = editor->send(SCI_GETWRAPMODE);
		if (_map->send(SCI_GETWRAPMODE) != wrap)
			_map->send(SCI_SETWRAPMODE, wrap);
		if (language >= 0 && language != _language && Languages::apply(*_map, language, true))
			_language = language;
		applyThemeColours();
		syncFolds(editor);
		syncZone();
	}

	// showInMapTemporarily + setTemporarilyShowing of the original: while the
	// tab hover preview lasts the miniature mirrors the HOVERED document —
	// scroll zone included — and the periodic synchronisation reads the same
	// source editor, so the active document is never scrolled, refolded or
	// otherwise touched. The source is a QPointer: closing the peeked tab in
	// between cannot dangle, the next sync simply falls back to the active
	// document through endTemporary().
	void showTemporarily(ScintillaEditBase *source, int language)
	{
		if (!source)
			return;
		_temporary = source;
		_temporaryLanguage = language;
		attach(source, language);
	}

	void endTemporary()
	{
		if (!_temporary)
			return;
		_temporary = nullptr;
		reload();
	}

	bool temporarilyShowing() const { return _temporary != nullptr; }
	ScintillaEditBase *temporarySource() const { return _temporary; }

	// Reapply the current XML theme to the already shared miniature lexer and
	// mirror the WidgetStyle named Document map into the overlay. The upstream
	// WordStyleDlg performs this through ViewZoneDlg::setColour(focus, frost).
	void refreshTheme()
	{
		// Same attachment discipline as reload(): the theme reapplication must
		// target the lexer of the document the miniature actually shows —
		// the temporary source during a hover preview, the active one else.
		const int language = _temporary ? _temporaryLanguage : (_languageOf ? _languageOf() : -1);
		if (language >= 0 && _language >= 0 && Languages::apply(*_map, language, true))
			_language = language;
		applyThemeColours();
	}

	void applyThemeColours()
	{
		const auto *style = NppStyleTheme::Store::instance().global(QStringLiteral("Document map"));
		if (!style)
			return;
		// WidgetStyle direct readers upstream do not apply the lexer colorStyle
		// bitmask here; the stored colour drives focus/frost even when the bit is off.
		const QColor focus = NppPrint::sciColour(style->foreground);
		const QColor frost = NppPrint::sciColour(style->background);
		_overlay->setColours(focus, frost);
	}

	// getCurrentFoldStates + syncFoldStateWith of the original, in both
	// directions: contract exactly the headers the editor has contracted and
	// expand whatever the map still hides from an earlier state. Both walks
	// use SCI_CONTRACTEDFOLDNEXT, so their cost follows the number of folded
	// headers, never the line count of the document.
	void syncFolds(ScintillaEditBase *editor)
	{
		auto collect = [](ScintillaEditBase *view) {
			std::vector<sptr_t> contracted;
			sptr_t line = 0;
			while ((line = view->send(SCI_CONTRACTEDFOLDNEXT, line)) != -1)
			{
				contracted.push_back(line);
				++line;
			}
			return contracted;
		};
		const auto want = collect(editor);
		const auto have = collect(_map);
		if (want == have)
			return;
		auto missing = [](const std::vector<sptr_t> &inside, const std::vector<sptr_t> &outside) {
			std::vector<sptr_t> difference;
			std::set_difference(inside.begin(), inside.end(), outside.begin(), outside.end(), std::back_inserter(difference));
			return difference;
		};
		// Parents sort before their nested headers in both walks; expanding
		// outer-to-inner keeps each child's own contracted state intact.
		for (const sptr_t line : missing(have, want))
			_map->send(SCI_FOLDLINE, line, SC_FOLDACTION_EXPAND);
		for (const sptr_t line : missing(want, have))
			_map->send(SCI_FOLDLINE, line, SC_FOLDACTION_CONTRACT);
	}

	// scrollMap of the original: translate the editor's visible span into map
	// coordinates and redraw the zone. Nothing here touches the document.
	void syncZone()
	{
		auto *editor = zoneEditor();
		if (!editor || isHidden())
			return;
		const auto document = editor->send(SCI_GETDOCPOINTER);
		if (_map->send(SCI_GETDOCPOINTER) != document)
		{
			// The active editor drifting away from the map attachment outside
			// a temporary preview is the ordinary reattach of reloadMap; during
			// one it simply means the hover restore is still pending.
			if (_temporary)
				return;
			return reload();
		}
		const sptr_t higherPos = editor->send(SCI_POSITIONFROMPOINT, 0, 0);
		const sptr_t lowerPos = editor->send(SCI_POSITIONFROMPOINT, editor->width(), editor->height());
		_map->send(SCI_GOTOPOS, higherPos);
		_map->send(SCI_GOTOPOS, lowerPos);
		const sptr_t higherY = _map->send(SCI_POINTYFROMPOSITION, 0, higherPos);
		const sptr_t lineHeight = qMax<sptr_t>(_map->send(SCI_TEXTHEIGHT, 0), 1);
		sptr_t lowerY;
		if (!editor->send(SCI_GETWRAPMODE))
		{
			const sptr_t editorLineHeight = qMax<sptr_t>(editor->send(SCI_TEXTHEIGHT, 0), 1);
			lowerY = higherY + lineHeight * editor->height() / editorLineHeight;
		}
		else
			lowerY = _map->send(SCI_POINTYFROMPOSITION, 0, lowerPos) + lineHeight;
		_overlay->setZone(static_cast<int>(higherY), static_cast<int>(lowerY));
	}

	// Two constant-time lookups: whether the hidden-line situation of the two
	// views diverged (automatic folding on edits does not raise any event).
	bool contractionDiffers()
	{
		auto *editor = zoneEditor();
		return editor && !isHidden()
			&& editor->send(SCI_GETALLLINESVISIBLE) != _map->send(SCI_GETALLLINESVISIBLE);
	}

	// DOCUMENTMAP_MOUSECLICKED of the original, but converted through document
	// positions instead of miniature line counts: the upstream line arithmetic
	// is only valid because its wrapMap resizes the map widget to the editor
	// width divided by the zoom ratio, making the wrapped sublines correspond
	// one-to-one. Counting display lines in the miniature breaks down as soon
	// as the two widths differ — the same logical line then wraps into a
	// different number of sublines in each view, and with one long logical
	// line even the first-visible-line check passes while the clicked fragment
	// stays screens away. Document positions are view-independent, so the
	// click is first translated into the exact position under the cursor in
	// the map, then the editor is scrolled by the pixel delta of that position
	// against its own viewport centre in its OWN layout — SCI_POINTYFROMPOSITION
	// is exact for off-screen positions in this Scintilla (display-line
	// arithmetic plus on-demand layout of the queried line), so the fragment
	// lands in the visible area at any width, zoom or wrap combination. The
	// scroll itself is a pure SCI_LINESCROLL: caret, selection, undo and the
	// savepoint are untouched.
	void navigateTo(QPoint at)
	{
		auto *editor = zoneEditor();
		if (!editor)
			return;
		const sptr_t pos = _map->send(SCI_POSITIONFROMPOINT, at.x(), at.y());
		correctScroll(editor, pos);
		// The click right after a resize is computed against a wrap layout
		// that Scintilla is still reflowing: display-line heights update line
		// by line, measurements of the target and the viewport centre mix
		// reflowed and unreflowed regions, and chasing the moving target only
		// random-walks the scroll. The intent — this exact document position —
		// is therefore kept on a timer that waits for the whole-document
		// reflow probe to stabilise and only then applies the final correction:
		// on a settled layout one position-exact correction places the fragment
		// in the viewport deterministically. Any explicit user action wins:
		// wheel, key or mouse input aimed at the editor cancels through an
		// event filter installed for the lifetime of the intent, a caret move
		// or edit cancels through the caret snapshot, a scroll position change
		// cancels once the reflow probe is stable (during the reflow the same
		// shift happens on its own), switching the tab or document cancels
		// through the editor/document identity, and wheel/keyboard scrolling
		// on the map itself replaces the intent outright. The newest click or
		// drag movement simply re-arms the intent with its own position.
		if (_intentEditor && _intentEditor != editor)
			cancelIntent();
		_caretWatch = false;
		_intentEditor = editor;
		_intentEditor->installEventFilter(this);
		_intentEditor->viewport()->installEventFilter(this);
		_intentEditor->verticalScrollBar()->installEventFilter(this);
		_intentEditor->horizontalScrollBar()->installEventFilter(this);
		_intentDoc = editor->send(SCI_GETDOCPOINTER);
		_intentPos = pos;
		_intentTicks = 0;
		_intentProbeStable = 0;
		_intentEndLine = -1;
		snapshotIntent();
		_intentTimer.start();
		syncZone();
	}

	// One position-exact correction step shared by the click and the deferred
	// intent: scroll the editor so the document position lands at its viewport
	// centre. Returns the viewport y of the position after the scroll.
	sptr_t correctScroll(ScintillaEditBase *editor, sptr_t pos)
	{
		const sptr_t centerPos = editor->send(SCI_POSITIONFROMPOINT, editor->width() / 2, editor->height() / 2);
		const sptr_t yPos = editor->send(SCI_POINTYFROMPOSITION, 0, pos);
		const sptr_t yCenter = editor->send(SCI_POINTYFROMPOSITION, 0, centerPos);
		const sptr_t lineHeight = qMax<sptr_t>(editor->send(SCI_TEXTHEIGHT, 0), 1);
		const sptr_t jump = (yPos - yCenter) / lineHeight;
		if (jump)
			editor->send(SCI_LINESCROLL, 0, jump);
		return editor->send(SCI_POINTYFROMPOSITION, 0, pos);
	}

	void cancelIntent()
	{
		if (_intentEditor)
		{
			_intentEditor->removeEventFilter(this);
			_intentEditor->viewport()->removeEventFilter(this);
			_intentEditor->verticalScrollBar()->removeEventFilter(this);
			_intentEditor->horizontalScrollBar()->removeEventFilter(this);
		}
		_intentEditor = nullptr;
		_intentPos = -1;
		_caretWatch = false;
		_intentTimer.stop();
	}

	void scrollLines(sptr_t lines, bool page)
	{
		cancelIntent();
		auto *editor = currentEditor();
		if (!editor)
			return;
		if (page)
		{
			const auto first = editor->send(SCI_GETFIRSTVISIBLELINE);
			lines *= qMax<sptr_t>(editor->send(SCI_LINESONSCREEN, first), 1);
		}
		editor->send(SCI_LINESCROLL, 0, lines);
		syncZone();
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		// Input aimed at the editor itself while an intent is pending is the
		// user taking control: cancel the deferred correction but never
		// consume the event.
		if (_intentEditor && (watched == _intentEditor || watched == _intentEditor->viewport() || watched == _intentEditor->verticalScrollBar() || watched == _intentEditor->horizontalScrollBar()))
		{
			switch (event->type())
			{
				case QEvent::KeyPress:
					// In watch mode the tick decides: a caret-moving key is
					// ordinary navigation, anything else ends the watch.
					if (_caretWatch)
						_watchKeyPressed = true;
					else if (_intentProbeStable < 3)
					{
						// The keyboard input supersedes the click intent, but
						// the reflow it landed into is still re-anchoring the
						// heights: hand the editor over to the bounded caret
						// watch, arming the key flag so a key that never
						// moves the caret ends the watch at the first tick.
						startCaretWatch();
						_watchKeyPressed = true;
					}
					else
						cancelIntent();
					break;
				case QEvent::Wheel:
				case QEvent::MouseButtonPress:
				case QEvent::MouseButtonDblClick:
					cancelIntent();
					break;
				default:
					break;
			}
			return false;
		}
		// The viewport sits under the overlay only geometrically; any input
		// event that still reaches it (or the frame) is consumed here so the
		// map widget can never gain focus, move a caret or edit the document.
		if ((watched == _map->viewport() || watched == _map) && watched != _overlay)
		{
			if (watched == _map->viewport() && event->type() == QEvent::Resize)
				_overlay->setGeometry(_map->viewport()->rect());
			switch (event->type())
			{
				case QEvent::MouseButtonPress:
				case QEvent::MouseButtonDblClick:
				{
					navigateTo(static_cast<QMouseEvent *>(event)->position().toPoint());
					return true;
				}
				case QEvent::MouseMove:
					if (static_cast<QMouseEvent *>(event)->buttons() & Qt::LeftButton)
					{
						navigateTo(static_cast<QMouseEvent *>(event)->position().toPoint());
						return true;
					}
					break;
				case QEvent::DragEnter:
				case QEvent::DragMove:
				{
					// The overlay does not accept drops, so Qt hands the drag
					// to the scroll-area viewport underneath it — straight to a
					// Scintilla that shares the document with the editor. Only
					// local files with copy among the offered actions are taken
					// (they open as documents through the window callback, like
					// a drop over the main window); any text payload is refused
					// here, before the shared bytes, undo history, savepoint or
					// the drag source can be touched.
					if (filesDropped)
						acceptLocalFileDrop(static_cast<QDropEvent *>(event));
					else
						event->ignore();
					return true;
				}
				case QEvent::Drop:
				{
					QStringList paths;
					if (filesDropped)
						paths = acceptLocalFileDrop(static_cast<QDropEvent *>(event));
					else
						event->ignore();
					if (!paths.isEmpty())
						filesDropped(paths);
					return true;
				}
				case QEvent::Wheel:
				{
					const auto delta = static_cast<QWheelEvent *>(event)->angleDelta().y();
					if (delta)
						scrollLines(-delta / 40, false);
					return true;
				}
				case QEvent::KeyPress:
					return true;
				default:
					break;
			}
		}
		return QDockWidget::eventFilter(watched, event);
	}

	void resizeEvent(QResizeEvent *event) override
	{
		QDockWidget::resizeEvent(event);
		if (_map)
		{
			_overlay->setGeometry(_map->viewport()->rect());
			syncZone();
		}
	}

	void showEvent(QShowEvent *event) override
	{
		QDockWidget::showEvent(event);
		_overlay->setGeometry(_map->viewport()->rect());
		reload();
	}

private:
	ScintillaEditBase *currentEditor() const { return _active ? _active() : nullptr; }

	// The editor the miniature currently speaks for: the hovered background
	// one during a temporary preview, the active one otherwise. A null
	// temporary (its tab was closed mid-hover) falls back to the active
	// editor, matching the reload of the original mouse-leave branch.
	ScintillaEditBase *zoneEditor() const { return _temporary ? _temporary.data() : currentEditor(); }

	void snapshotIntent()
	{
		if (!_intentEditor)
			return;
		_intentFirstVisible = _intentEditor->send(SCI_GETFIRSTVISIBLELINE);
		_intentCaret = _intentEditor->send(SCI_GETCURRENTPOS);
		_intentAnchor = _intentEditor->send(SCI_GETANCHOR);
	}

	// The click intent is gone but its editor, filter and timer stay: while
	// the wrap reflow is still re-anchoring display-line heights, every tick
	// the caret that the user just moved is merely kept inside the viewport —
	// never centred, never touched when it is visible. The watch dies at the
	// first sign of the user taking the scroll into their own hands: wheel,
	// scrollbar or mouse input cancel through the same filter, a keypress
	// that leaves the caret unmoved is scrolling in disguise (Ctrl+Up/Down,
	// typing-free navigation keys) and ends it at the next tick, a caret that
	// keeps moving is ordinary navigation and only re-anchors the snapshot.
	// Tab, document or panel loss cancel through the same identity check the
	// intent uses, and the whole watch is bounded by the same tick budget.
	void startCaretWatch()
	{
		_intentPos = -1;
		_caretWatch = true;
		_watchKeyPressed = false;
		_intentTicks = 0;
		snapshotIntent();
		_watchFirstVisible = _intentEditor ? _intentEditor->send(SCI_GETFIRSTVISIBLELINE) : -1;
		_watchCaretBefore = _intentCaret;
	}

	void applyCaretWatch()
	{
		auto *editor = currentEditor();
		if (!editor || editor != _intentEditor || editor->send(SCI_GETDOCPOINTER) != _intentDoc || isHidden())
			return cancelIntent();
		if (++_intentTicks > 120)
			return cancelIntent();
		const sptr_t caret = editor->send(SCI_GETCURRENTPOS);
		const sptr_t anchor = editor->send(SCI_GETANCHOR);
		if (caret != _intentCaret || anchor != _intentAnchor)
		{
			// Caret-moving keys are ordinary navigation: the snapshot simply
			// follows, and the watch keeps guarding the visibility.
			_intentCaret = caret;
			_intentAnchor = anchor;
			_watchKeyPressed = false;
		}
		const bool keyWithoutCaretMove = _watchKeyPressed;
		_watchKeyPressed = false;
		const sptr_t endLine = editor->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(editor->send(SCI_GETLINECOUNT) - 1, 0));
		if (endLine != _intentEndLine && _intentEndLine >= 0)
			_intentProbeStable = 0;
		else
			++_intentProbeStable;
		_intentEndLine = endLine;
		const bool settled = _intentProbeStable >= 3;
		sptr_t y = editor->send(SCI_POINTYFROMPOSITION, 0, caret);
		bool corrected = false;
		if (y < 0 || y >= editor->viewport()->height())
		{
			editor->send(SCI_SCROLLCARET);
			corrected = true;
		}
		// Outside scrolling the filter cannot see (split-view synchronised
		// scrolling, programmatic scrolls) must win over the watch exactly
		// like it wins over the intent: once the probe is settled, a first
		// visible line shift that neither the watch's own correction nor a
		// caret move explains is the user scrolling elsewhere — cancel. The
		// snapshot refreshes after every own correction so the correction
		// itself never reads as outside input; during the unsettled reflow
		// the re-anchoring shifts mean nothing, same as for the intent.
		const sptr_t firstNow = editor->send(SCI_GETFIRSTVISIBLELINE);
		if (keyWithoutCaretMove && firstNow != _watchFirstVisible)
			return cancelIntent(); // scrolling keys shift the view but not the caret
		if (_intentProbeStable > 3 && !corrected && caret == _watchCaretBefore && firstNow != _watchFirstVisible)
			return cancelIntent();
		if (!settled)
		{
			_watchFirstVisible = firstNow;
			_watchCaretBefore = caret;
			return;
		}
		if (!corrected)
			return cancelIntent(); // caret visible on final heights — nothing to do
		// Re-verify after the correction exactly like the intent does: the
		// probe may have caught a reflow pause, in which case the watch keeps
		// guarding within its tick budget instead of declaring victory.
		y = editor->send(SCI_POINTYFROMPOSITION, 0, caret);
		_watchFirstVisible = editor->send(SCI_GETFIRSTVISIBLELINE);
		_watchCaretBefore = caret;
		if (y >= 0 && y < editor->viewport()->height())
			return cancelIntent(); // delivered on settled heights
		_intentProbeStable = 1;
	}

	// Waits out the wrap reflow and then delivers the deferred click intent.
	// Correcting mid-reflow is pointless — the measurements mix reflowed and
	// unreflowed regions — so the tick only watches the whole-document
	// display-line probe; once it stops moving, a single exact correction is
	// applied. Everything here is a handful of constant-cost lookups per tick,
	// so even huge files stay responsive, and the correction never touches the
	// caret, selection, undo or the savepoint.
	void applyIntent()
	{
		if (_caretWatch)
			return applyCaretWatch();
		if (_intentPos < 0)
			return;
		if (!_intentEditor) // the tab was closed and the widget is gone — QPointer nulled itself
		{
			_intentPos = -1;
			_intentTimer.stop();
			return;
		}
		auto *editor = currentEditor();
		if (!editor || editor != _intentEditor || editor->send(SCI_GETDOCPOINTER) != _intentDoc || isHidden())
			return cancelIntent();
		if (++_intentTicks > 120) // bounded ownership: about ten seconds
			return cancelIntent();
		if (editor->send(SCI_GETCURRENTPOS) != _intentCaret || editor->send(SCI_GETANCHOR) != _intentAnchor)
		{
			// The user navigated while the wrap reflow was still running.
			// Scintilla's own scroll-into-view was computed against a layout
			// the reflow keeps re-anchoring, so the caret can drift out of
			// the viewport as the heights settle; the click intent is
			// cancelled either way, but the caret keeps a bounded watcher
			// that only re-scrolls it into view until the reflow settles.
			if (_intentProbeStable < 3)
				return startCaretWatch();
			return cancelIntent();
		}
		const sptr_t endLine = editor->send(SCI_VISIBLEFROMDOCLINE, qMax<sptr_t>(editor->send(SCI_GETLINECOUNT) - 1, 0));
		const bool probeMoved = endLine != _intentEndLine && _intentEndLine >= 0;
		_intentEndLine = endLine;
		if (probeMoved)
			_intentProbeStable = 0;
		else
			++_intentProbeStable;
		const bool settled = _intentProbeStable >= 3;
		// A scroll shift with a settled layout is the user's own scrolling —
		// during the reflow the same shift happens on its own and means
		// nothing. The check arms only after the first settled tick: the
		// re-anchoring shifts of the reflow itself must not read as scrolling.
		if (_intentProbeStable > 3 && editor->send(SCI_GETFIRSTVISIBLELINE) != _intentFirstVisible)
			return cancelIntent();
		if (!settled)
			return;
		const sptr_t y = correctScroll(editor, _intentPos);
		snapshotIntent();
		syncZone();
		if (y >= 0 && y < editor->height())
			return cancelIntent(); // delivered: the fragment sits in the viewport
		// Not visible even on a settled layout — keep watching a little longer
		// within the tick budget; the probe may have caught a reflow pause.
		_intentProbeStable = 1;
	}

	QPointer<ScintillaEditBase> _intentEditor;
	sptr_t _intentDoc = 0;
	sptr_t _intentPos = -1;
	sptr_t _intentFirstVisible = -1;
	sptr_t _intentCaret = -1;
	sptr_t _intentAnchor = -1;
	sptr_t _intentEndLine = -1;
	int _intentTicks = 0;
	int _intentProbeStable = 0;
	bool _caretWatch = false;
	bool _watchKeyPressed = false;
	sptr_t _watchFirstVisible = -1;
	sptr_t _watchCaretBefore = -1;
	QTimer _intentTimer;

	ActiveEditor _active;
	ActiveLanguage _languageOf;
	int _language = -1;
	QPointer<ScintillaEditBase> _temporary;
	int _temporaryLanguage = -1;
	QWidget *_body = nullptr;
	ScintillaEditBase *_map = nullptr;
	Overlay *_overlay = nullptr;
};

inline void DocumentMapPanel::Overlay::mousePressEvent(QMouseEvent *event)
{
	if (event->button() == Qt::LeftButton)
		_panel->navigateTo(event->position().toPoint());
	event->accept();
}

inline void DocumentMapPanel::Overlay::mouseMoveEvent(QMouseEvent *event)
{
	if (event->buttons() & Qt::LeftButton)
		_panel->navigateTo(event->position().toPoint());
	event->accept();
}

inline void DocumentMapPanel::Overlay::wheelEvent(QWheelEvent *event)
{
	const auto delta = event->angleDelta().y();
	if (delta)
		_panel->scrollLines(-delta / 40, false);
	event->accept();
}

inline void DocumentMapPanel::Overlay::keyPressEvent(QKeyEvent *event)
{
	switch (event->key())
	{
		case Qt::Key_Up: _panel->scrollLines(-1, false); break;
		case Qt::Key_Down: _panel->scrollLines(1, false); break;
		case Qt::Key_PageUp: _panel->scrollLines(-1, true); break;
		case Qt::Key_PageDown: _panel->scrollLines(1, true); break;
		default: QWidget::keyPressEvent(event); return;
	}
	event->accept();
}
