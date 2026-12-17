#pragma once

// Port of PowerEditor/src/WinControls/DocumentMap/documentSnapshot.cpp: the
// Document Peeker popup of the original — a small non-activating snapshot of
// a hovered background tab, shown under the tab strip without ever taking
// the focus or activating the document.
//
// The upstream preview shares the Scintilla document pointer of the buffer
// (SCI_SETDOCPOINTER) instead of copying the text, and so does the port: one
// pointer swap per hover, no matter how large the file is. Scintilla reference
// counts the document, so even closing the peeked tab mid-preview cannot
// dangle; on hide the view re-attaches to an empty scratch document so the
// preview never pins a large document in memory after the tab is gone.
//
// Where the original reads a per-buffer MapPosition cache (its background
// tabs share one Scintilla view), every tab of the port owns its editor
// widget with its live scroll and fold state — the snapshot therefore reads
// the same numbers straight from the source editor, which is exactly what
// saveCurrentSnapshot of the original would have captured.
//
// Input safety: the whole popup is transparent for mouse events, can never
// receive the keyboard focus and refuses drops, and an event filter on the
// view consumes every input event that could still be synthesised at it.
// SCI_SETREADONLY is NOT part of the defence, on purpose: in this Scintilla
// the read-only flag lives on the DOCUMENT (Message::SetReadOnly forwards to
// pdoc->SetReadOnly), so setting it here would mark the user's shared document
// read-only in the working editor too — the original snapshot never sets it
// either. Nothing a user can do through the preview can reach the shared
// document, its undo history or its savepoint.

#include "ScintillaEditBase.h"
#include "languages.h"

#include <QGuiApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QScreen>
#include <QWidget>

#include <algorithm>
#include <vector>

class DocumentPeeker final : public QWidget
{
public:
	explicit DocumentPeeker(QWidget *parent) : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint)
	{
		setObjectName(QStringLiteral("documentPeeker"));
		setAttribute(Qt::WA_ShowWithoutActivating);
		// Clicks fall through to whatever is underneath: the preview is a
		// purely visual overlay, exactly like the SWP_NOACTIVATE snapshot of
		// the original that the mouse never interacts with.
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setFocusPolicy(Qt::NoFocus);
		setAcceptDrops(false);
		auto *layout = new QHBoxLayout(this);
		layout->setContentsMargins(0, 0, 0, 0);
		_view = new ScintillaEditBase(this);
		_view->setObjectName(QStringLiteral("documentPeekerView"));
		_view->send(SCI_SETZOOM, -10);
		_view->send(SCI_SETVSCROLLBAR, 0);
		_view->send(SCI_SETHSCROLLBAR, 0);
		_view->send(SCI_SETMODEVENTMASK, 0); // MODEVENTMASK_OFF of the original
		_view->send(SCI_SETINDENTATIONGUIDES, SC_IV_NONE);
		_view->send(SCI_SETMARGINS, 0);
		_view->send(SCI_SETCARETSTYLE, CARETSTYLE_INVISIBLE);
		_view->setFocusPolicy(Qt::NoFocus);
		_view->setAcceptDrops(false);
		// Defence in depth behind the transparency and the focus policy: any
		// input event ever synthesised at the view directly is consumed here —
		// the shared document is never a write target of this popup.
		_view->installEventFilter(this);
		_view->viewport()->installEventFilter(this);
		layout->addWidget(_view);
		// Scratch document the idle view points at: created once and kept for
		// the whole session, so hiding the preview releases the reference to
		// the peeked document immediately instead of pinning it in memory.
		_empty = _view->send(SCI_CREATEDOCUMENT, 0, 0);
		_view->send(SCI_SETDOCPOINTER, 0, _empty);
	}

	~DocumentPeeker() override
	{
		if (_view && _empty)
			_view->send(SCI_RELEASEDOCUMENT, 0, _empty);
	}

	ScintillaEditBase *view() const { return _view; }

	// syncDisplay + goTo of the original: attach the hovered document, replay
	// the source folding, mirror the wrap and scroll position, size the popup
	// after the editor viewport aspect and show it under the tab — without
	// activating anything.
	void peek(ScintillaEditBase *source, int language, const QRect &tabGlobal)
	{
		if (!source)
			return endPeek();
		const auto document = source->send(SCI_GETDOCPOINTER);
		if (!document)
			return endPeek();
		if (_view->send(SCI_GETDOCPOINTER) != document)
		{
			_view->send(SCI_SETDOCPOINTER, 0, document);
			_language = -1; // styles of a previous document do not apply here
		}
		const auto wrap = source->send(SCI_GETWRAPMODE);
		if (_view->send(SCI_GETWRAPMODE) != wrap)
			_view->send(SCI_SETWRAPMODE, wrap);
		const auto wrapIndent = source->send(SCI_GETWRAPINDENTMODE);
		if (_view->send(SCI_GETWRAPINDENTMODE) != wrapIndent)
			_view->send(SCI_SETWRAPINDENTMODE, wrapIndent);
		if (language >= 0 && language != _language && Languages::apply(*_view, language, true))
			_language = language;
		syncFolds(source);

		// MapPosition arithmetic of the original: the height fits exactly the
		// lines the editor viewport shows, scaled down to the miniature line
		// height; the width keeps the editor text zone aspect. Both are then
		// clamped into the screen — the port addition the task requires.
		const sptr_t firstVisible = source->send(SCI_GETFIRSTVISIBLELINE);
		const sptr_t linesOnScreen = qMax<sptr_t>(source->send(SCI_LINESONSCREEN, firstVisible), 1);
		const sptr_t lineHeight = qMax<sptr_t>(_view->send(SCI_TEXTHEIGHT, 0), 1);
		int height = static_cast<int>(linesOnScreen * lineHeight) + 4;
		const double zoneWidth = qMax(source->viewport()->width(), 1);
		const double zoneHeight = qMax(source->viewport()->height(), 1);
		int width = static_cast<int>(zoneWidth / zoneHeight * height);
		auto *screen = QGuiApplication::screenAt(tabGlobal.bottomLeft());
		if (!screen)
			screen = QGuiApplication::primaryScreen();
		const QRect available = screen ? screen->availableGeometry() : QRect(0, 0, 1024, 768);
		// std::clamp with lo > hi is undefined behaviour, so the minimum is
		// capped by the available extent first — a tiny screen never inverts
		// the range.
		const int maxWidth = std::max(available.width() * 9 / 10, 1);
		const int maxHeight = std::max(available.height() / 2, 1);
		width = std::clamp(width, std::min(120, maxWidth), maxWidth);
		height = std::clamp(height, std::min(60, maxHeight), maxHeight);
		// goTo() of the original shows the snapshot 10 px under the tab; the
		// port only keeps the whole popup inside the screen it appears on.
		QPoint pos(tabGlobal.left(), tabGlobal.bottom() + 10);
		if (pos.x() + width > available.right() + 1)
			pos.setX(available.right() + 1 - width);
		if (pos.x() < available.left())
			pos.setX(available.left());
		if (pos.y() + height > available.bottom() + 1)
			pos.setY(qMax(available.top(), available.bottom() + 1 - height));
		setGeometry(QRect(pos, QSize(width, height)));

		// HOMEDISPLAY + LINESCROLL of the original: horizontal scroll reset,
		// then the first visible display line of the source.
		_view->send(SCI_SETXOFFSET, 0);
		const sptr_t current = _view->send(SCI_GETFIRSTVISIBLELINE);
		if (firstVisible != current)
			_view->send(SCI_LINESCROLL, 0, firstVisible - current);
		if (!isVisible())
			show();
		raise();
	}

	// display(false) of the original plus the memory discipline of the port:
	// hide and drop the shared document reference at once.
	void endPeek()
	{
		if (_empty && _view->send(SCI_GETDOCPOINTER) != _empty)
		{
			_view->send(SCI_SETDOCPOINTER, 0, _empty);
			_language = -1;
		}
		hide();
	}

protected:
	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (watched == _view || watched == _view->viewport())
			switch (event->type())
			{
				case QEvent::KeyPress:
				case QEvent::KeyRelease:
				case QEvent::MouseButtonPress:
				case QEvent::MouseButtonRelease:
				case QEvent::MouseButtonDblClick:
				case QEvent::MouseMove:
				case QEvent::Wheel:
				case QEvent::DragEnter:
				case QEvent::DragMove:
				case QEvent::Drop:
				case QEvent::InputMethod:
					return true;
				default:
					break;
			}
		return QWidget::eventFilter(watched, event);
	}

private:
	// getCurrentFoldStates + syncFoldStateWith of the original, exactly the
	// document-map algorithm: both walks use SCI_CONTRACTEDFOLDNEXT, so their
	// cost follows the number of folded headers, never the line count.
	void syncFolds(ScintillaEditBase *source)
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
		const auto want = collect(source);
		const auto have = collect(_view);
		if (want == have)
			return;
		auto missing = [](const std::vector<sptr_t> &inside, const std::vector<sptr_t> &outside) {
			std::vector<sptr_t> difference;
			std::set_difference(inside.begin(), inside.end(), outside.begin(), outside.end(), std::back_inserter(difference));
			return difference;
		};
		for (const sptr_t line : missing(have, want))
			_view->send(SCI_FOLDLINE, line, SC_FOLDACTION_EXPAND);
		for (const sptr_t line : missing(want, have))
			_view->send(SCI_FOLDLINE, line, SC_FOLDACTION_CONTRACT);
	}

	ScintillaEditBase *_view = nullptr;
	sptr_t _empty = 0;
	int _language = -1;
};
