#pragma once

#include <algorithm>
#include <functional>
#include <utility>

#include <QAbstractButton>
#include <QApplication>
#include <QGuiApplication>
#include <QContextMenuEvent>
#include <QDialog>
#include <QHoverEvent>
#include <QKeyEvent>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScopedValueRollback>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QWheelEvent>

#include "../PowerEditor/src/menuCmdID.h"
#include "dark-mode.h"
#include "ui-language.h"

class DocumentTabs : public QTabWidget
{
public:
	// The explicit counterpart of the PaletteChange hook: flipping the dark mode
	// can keep the very same palette (a customized light tone inside the active
	// dark mode), so no PaletteChange arrives — yet the icon set, the 16/11 size
	// and the gap all key on the mode and must be rebuilt. The click handlers are
	// re-established by installButtons; the dying buttons are deleteLater-ed.
	void reinstallAllButtons()
	{
		for (int i = 0; i < count(); ++i)
			installButtons(i);
	}
	explicit DocumentTabs(QWidget *parent = nullptr) : QTabWidget(parent), _switcher(new QListWidget(this))
	{
		_switcher->hide();
		_switcher->setAccessibleName(NppUiLanguage::plainCaption(NppUiLanguage::dialog("Preference/MISC", 6324)));
		_switcher->setFocusPolicy(Qt::NoFocus);
		_switcher->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		_switcher->setTextElideMode(Qt::ElideMiddle);
		tabBar()->setAttribute(Qt::WA_Hover);
		tabBar()->setMouseTracking(true);
		connect(this, &QTabWidget::currentChanged, this, [this](int index) {
			_switcher->hide();
			if (!_shared->history.isEmpty())
				for (int i = 0; i < count(); ++i)
					if (recentKey(widget(i)) == _shared->history.first())
					{
						repaintButtons(widget(i));
						break;
					}
			if (auto *page = widget(index))
			{
				// buf->increaseRecentTag() of the original: activation recency
				// is tracked across BOTH views in one list, because the Ctrl+Tab
				// task list of the original spans the main and the sub view.
				noteRecency(page);
				repaintButtons(page);
			}
		});
		connect(_switcher, &QListWidget::itemClicked, this, [this] { acceptSelection(); });
		qApp->installEventFilter(this);
	}

	~DocumentTabs() override
	{
		qApp->removeEventFilter(this);
	}

	std::function<void(QWidget *, bool)> pinnedChanged;
	std::function<void()> activated;
	std::function<bool(QWidget *)> canTransfer;
	std::function<void(QWidget *, bool)> transferRequested;
	// NppNotification.cpp "Drop outside of current Notepad++": releasing the drag
	// beyond the window frame hands the document to a new instance at the drop
	// point — page, global position, Ctrl-clone flag.
	std::function<void(QWidget *, const QPoint &, bool)> dragOutRequested;
	// Real Qt drag-and-drop handoff: when the pressed tab leaves the window
	// frame the gesture becomes a compositor-routed QDrag, so a drop can
	// land on the concrete window under the cursor — another running
	// instance or free desktop space — without guessing foreign window
	// geometry. The callback runs synchronously inside the mouse event
	// (the Wayland press serial is only valid there) and returns true when
	// it took the gesture over; the internal machine then stands down.
	std::function<bool(QWidget *)> externalDragGesture;
	// Asked BEFORE any handoff: may this document travel outside at all?
	// The internal machine only disarms for an eligible drag — everything
	// else (dirty, untitled, unavailable) keeps reordering inside exactly
	// like upstream, with no drag object ever created for it.
	std::function<bool(QWidget *)> externalDragEligible;
	// Live readers of the MISC Document Switcher pair of the original —
	// _doTaskList (Enable) and _styleMRU (Enable MRU behaviour). Null means
	// the factory default of the original: both enabled.
	std::function<bool()> taskListEnabled;
	std::function<bool()> mruEnabled;
	// Buffer::getFullPathName of the original: the task list rows show the
	// real file path, the untitled name otherwise — never the bare tab label.
	std::function<QString(QWidget *)> switcherPath;
	// TCN_MOUSEHOVERING / TCN_MOUSEHOVERSWITCHING / TCN_MOUSELEAVING of the
	// original tab bar: sent SYNCHRONOUSLY from the mouse move itself — the
	// original has no hover delay anywhere (WM_MOUSEMOVE of TabBar.cpp
	// notifies directly, TrackMouseEvent is only ever armed with TME_LEAVE).
	// The first fires the moment the pointer enters a tab or slides onto
	// another one, the second the moment it leaves the tab zone — onto empty
	// strip space included — plus the port's own interruption endings: a press
	// on the strip or the window losing activation. Null callbacks mean no
	// Document Peeker.
	std::function<void(QWidget *)> tabPeekHovered;
	std::function<void()> tabPeekEnded;

	void setPeer(DocumentTabs *peer)
	{
		_peer = peer;
		if (peer)
			peer->_shared = _shared;
	}

	void setCommandsActive(bool active)
	{
		_commandsActive = active;
		tabBar()->setProperty("nppInactiveView", !active);
		tabBar()->update();
		if (!active)
			_switcher->hide();
	}

	bool isPinned(const QWidget *page) const
	{
		return page && indexOf(page) >= 0 && page->property(pinnedProperty).toBool();
	}

	int pinnedCount() const
	{
		int end = 0;
		while (end < count() && widget(end)->property(pinnedProperty).toBool())
			++end;
		return end;
	}

	void setPinned(QWidget *page, bool pinned)
	{
		const int from = indexOf(page);
		if (from < 0 || isPinned(page) == pinned)
			return;
		const int boundary = pinnedCount();
		page->setProperty(pinnedProperty, pinned);
		moveTab(from, pinned ? boundary : boundary - 1);
		refreshPin(page);
		if (pinnedChanged)
			pinnedChanged(page, pinned);
	}

	void moveCurrentWithinGroup(int target)
	{
		const int from = currentIndex();
		if (from < 0)
			return;
		const int boundary = pinnedCount();
		const bool pinned = isPinned(currentWidget());
		moveTab(from, std::clamp(target, pinned ? 0 : boundary, pinned ? boundary - 1 : count() - 1));
	}

	void reorder(const QList<QWidget *> &pages)
	{
		for (int to = 0; to < pages.size(); ++to)
			moveTab(indexOf(pages[to]), to);
	}

	bool pinEnabled() const { return _pinEnabled; }

	void setButtonOptions(bool close, bool pin, bool onlyPinned, bool inactive)
	{
		if (_closeEnabled == close && _pinEnabled == pin && _onlyPinned == onlyPinned && _showInactive == inactive)
			return;
		const bool clearPins = _pinEnabled && !pin;
		_closeEnabled = close;
		_pinEnabled = pin;
		_onlyPinned = onlyPinned;
		_showInactive = inactive;
		QList<QWidget *> unpinned;
		for (int i = 0; i < count(); ++i)
		{
			auto *page = widget(i);
			if (clearPins && isPinned(page))
			{
				page->setProperty(pinnedProperty, false);
				unpinned.append(page);
			}
			installButtons(i);
		}
		// Observers see the complete, unchanged tab order even when several flags were cleared.
		if (pinnedChanged)
			for (auto *page : std::as_const(unpinned))
				pinnedChanged(page, false);
	}

	void removeDocument(QWidget *page)
	{
		if (!page || indexOf(page) < 0)
			return;
		_switcher->hide();
		const int index = indexOf(page);
		QWidget *target = nullptr;
		if (page == currentWidget() && count() > 1)
		{
			// fileClose of the original without _styleMRU: the neighbour on
			// the right activates (the same post-removal index); closing the
			// last tab falls back to the left one.
			target = widget(index == count() - 1 ? index - 1 : index + 1);
			if (useMru())
			{
				// With _styleMRU the MRU-sorted task list decides instead:
				// the first entry of THIS view that is not the closing one.
				for (const quintptr key : std::as_const(_shared->history))
				{
					QWidget *candidate = nullptr;
					for (int i = 0; i < count(); ++i)
						if (widget(i) != page && recentKey(widget(i)) == key)
						{
							candidate = widget(i);
							break;
						}
					if (candidate)
					{
						target = candidate;
						break;
					}
				}
			}
		}
		// Activate the successor BEFORE the removal: once the closing page is
		// no longer current, Qt does not auto-activate a neighbour and the
		// recency history is not polluted by a tab the user never chose.
		if (target)
			setCurrentWidget(target);
		removeTab(index);
		// Closing one representation of a clone keeps the buffer of the
		// original alive — the recency tag dies only with the last one.
		const quintptr key = recentKey(page);
		bool alive = false;
		for (int i = 0; i < count() && !alive; ++i)
			alive = recentKey(widget(i)) == key;
		if (!alive && _peer)
			for (int i = 0; i < _peer->count() && !alive; ++i)
				alive = recentKey(_peer->widget(i)) == key;
		if (!alive)
			_shared->history.removeOne(key);
	}

protected:
	void tabInserted(int index) override
	{
		QTabWidget::tabInserted(index);
		installButtons(index);
	}

	void changeEvent(QEvent *event) override
	{
		QTabWidget::changeEvent(event);
		if (event->type() == QEvent::PaletteChange)
			for (int i = 0; i < count(); ++i)
				installButtons(i);
	}

	bool eventFilter(QObject *receiver, QEvent *event) override
	{
		const auto type = event->type();
		// The modal barrier of the original task list comes BEFORE anything
		// else — before the view activation, the tab bar, the close buttons
		// and the editors of BOTH views. Either view may own the open list;
		// both filters of the window enforce the barrier for it.
		auto *visible = _switcher->isVisible() ? _switcher
			: (_peer && _peer->_switcher->isVisible() ? _peer->_switcher : nullptr);
		if ((visible || _shared->eatingClick) && (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease))
		{
			auto *target = qobject_cast<QWidget *>(receiver);
			if (target && target->window() == window())
			{
				if (visible && (target == visible || visible->isAncestorOf(target)))
				{
					// Inside the list itself the clicks still work: the right
					// button picks the row, the left one reaches itemClicked.
					if (type == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::RightButton)
					{
						const auto *mouse = static_cast<QMouseEvent *>(event);
						if (auto *item = visible->itemAt(visible->viewport()->mapFromGlobal(mouse->globalPosition().toPoint())))
						{
							visible->setCurrentItem(item);
							// The list is always the direct child of its view.
							if (auto *owner = static_cast<DocumentTabs *>(visible->parentWidget()))
								owner->acceptSelection();
						}
						return true;
					}
				}
				else if (type == QEvent::MouseButtonPress && visible)
				{
					// The dismissing click never reaches the widgets underneath.
					visible->hide();
					_shared->eatingClick = true;
					return true;
				}
				else if (_shared->eatingClick)
				{
					const auto *mouse = static_cast<QMouseEvent *>(event);
					if (type == QEvent::MouseButtonPress)
					{
						// The rest of the gesture is eaten too: extra buttons
						// pressed while the first ones are still held arrive
						// with the held buttons set in the event state. A press
						// carrying nothing but its own button means the final
						// release was lost somewhere — the gesture is over and
						// this is a new independent click, never swallowed.
						if (int(mouse->buttons()) & ~int(mouse->button()))
							return true;
						_shared->eatingClick = false;
					}
					else
					{
						// Eat every release of the gesture in either order of
						// the buttons; the gesture ends only when nothing is
						// held any more.
						if (mouse->buttons() != Qt::NoButton)
							return true;
						_shared->eatingClick = false;
						return true;
					}
				}
			}
			else if (target && type == QEvent::MouseButtonPress && visible)
				visible->hide();
			else if (type == QEvent::MouseButtonRelease && static_cast<QMouseEvent *>(event)->buttons() == Qt::NoButton)
				// A release in a foreign window is never eaten, but it still
				// ends the gesture — nothing is held any longer.
				_shared->eatingClick = false;
		}
		const bool focusChanged = type == QEvent::FocusIn && !_reordering && (!_peer || !_peer->_reordering);
		if (!_commandsActive && activated && (focusChanged || type == QEvent::MouseButtonPress || type == QEvent::ContextMenu))
		{
			auto *target = qobject_cast<QWidget *>(receiver);
			if (target && target->window() == window() && (target == this || isAncestorOf(target)))
			{
				activated();
				// switchEditViewTo → notifyBufferActivated → increaseRecentTag
				// of the original (Notepad_plus.cpp:5069,7023): activating a
				// view reactivates its current buffer even when the tab itself
				// does not change — a pure focus move is a recency event.
				// A press landing on a DIFFERENT tab skips this: that tab is
				// about to become the current one and bumps itself, while the
				// previous tab was never really reactivated.
				bool switchingTab = false;
				if (type == QEvent::MouseButtonPress && target == tabBar())
				{
					const int pressed = visibleTabAt(static_cast<QMouseEvent *>(event)->pos());
					switchingTab = pressed >= 0 && pressed != currentIndex();
				}
				if (!switchingTab && currentWidget())
					noteRecency(currentWidget());
				// A right click on the already selected tab does not change the
				// index. Give this view focus before its context menu saves it.
				if (type != QEvent::FocusIn && currentWidget() && (target == tabBar() || tabBar()->isAncestorOf(target)))
					currentWidget()->setFocus(Qt::MouseFocusReason);
			}
		}
		if (receiver == tabBar())
		{
			if (type == QEvent::ContextMenu)
			{
				const auto *request = static_cast<QContextMenuEvent *>(event);
				if (currentWidget() && (request->reason() == QContextMenuEvent::Keyboard || visibleTabAt(request->pos()) >= 0))
					currentWidget()->setFocus(Qt::MouseFocusReason);
			}
			else if (type == QEvent::HoverMove || type == QEvent::HoverEnter)
			{
				// WM_MOUSEMOVE of the original returns before ANY hover
				// processing while a drag is in progress: no tab switching
				// notifications, no repaints, no peeks until it is over.
				if (!_dragging)
					updateHover(hoverIndexAt(static_cast<QHoverEvent *>(event)->position().toPoint()));
			}
			else if (type == QEvent::Leave)
				updateHover(-1);
			else if (type == QEvent::MouseButtonPress || type == QEvent::MouseMove || type == QEvent::MouseButtonRelease)
			{
				// A press activates, closes or starts dragging a tab — the hover
				// gesture behind any of those is over, the rest of the cleanup
				// follows through currentChanged and the close hooks.
				if (type == QEvent::MouseButtonPress)
					endPeekHover();
				if (handleTabMouse(static_cast<QMouseEvent *>(event)))
					return true;
			}
		}
		if (type == QEvent::WindowDeactivate && receiver == window())
		{
			_switcher->hide();
			endPeekHover();
			// A release escaping while the window is inactive must not stick
			// the gesture: the next click is independent again.
			_shared->eatingClick = false;
		}
		if (type == QEvent::Wheel && _switcher->isVisible())
		{
			// WM_MOUSEWHEEL of the original moves the selection only inside
			// the Notepad++ window itself: the low-level hook of TaskListDlg
			// forwards nothing that happens in another window.
			const auto *target = qobject_cast<QWidget *>(receiver);
			if (!target || target->window() != window())
				return false;
			const auto *wheel = static_cast<QWheelEvent *>(event);
			moveSelection(wheel->angleDelta().y() > 0 ? -1 : 1);
			return true;
		}
		if (!_commandsActive || !isVisible() || (type != QEvent::ShortcutOverride && type != QEvent::KeyPress && type != QEvent::KeyRelease))
			return false;
		const auto *target = qobject_cast<QWidget *>(receiver);
		if (!target)
			return false;
		if (target->window() != window())
		{
			// The Find dialog has its own Ctrl+Tab cycle through search modes.
			const auto *dialog = qobject_cast<QDialog *>(target->window());
			if (!dialog || dialog->objectName() == "findDialog" || dialog->isModal() ||
				!dialog->parentWidget() || dialog->parentWidget()->window() != window())
				return false;
		}

		auto *key = static_cast<QKeyEvent *>(event);
		const auto modifiers = key->modifiers();
		const bool ctrlTab = (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)
			&& (modifiers == Qt::ControlModifier || modifiers == (Qt::ControlModifier | Qt::ShiftModifier));
		if (ctrlTab)
		{
			if (type == QEvent::ShortcutOverride)
				key->accept();
			// IDC_NEXT_DOC/IDC_PREV_DOC of the original: the documents of both
			// visible views count, and the MISC Enable checkbox decides between
			// the task list popup and the direct cyclic activation.
			if (type == QEvent::KeyPress && totalDocuments() > 1)
			{
				// Held-down repeat steps exactly like pressing again — the
				// original receives the same repeating accelerators.
				const int step = modifiers.testFlag(Qt::ShiftModifier) || key->key() == Qt::Key_Backtab ? -1 : 1;
				if (useTaskList())
					cycle(step);
				else
					cycleDirect(step);
			}
			return true;
		}
		if (_switcher->isVisible())
		{
			// While the list is open it absorbs the keyboard exactly like the
			// modal task list dialog of the original — no input may reach the
			// editor underneath.
			if (type == QEvent::KeyRelease && key->key() == Qt::Key_Control && !key->isAutoRepeat())
			{
				acceptSelection();
				return true;
			}
			if (key->key() == Qt::Key_Escape)
			{
				// IDCANCEL of the original: the pending switch is dropped.
				key->accept();
				if (type == QEvent::KeyPress)
					_switcher->hide();
				return true;
			}
			if (type == QEvent::KeyPress && key->key() == Qt::Key_F4 && modifiers.testFlag(Qt::ControlModifier))
			{
				// Ctrl+F4 dismisses the original switcher without picking.
				_switcher->hide();
				return true;
			}
			if (type == QEvent::KeyRelease && key->key() == Qt::Key_W && modifiers.testFlag(Qt::ControlModifier) && !key->isAutoRepeat())
			{
				// Releasing W of Ctrl+W dismisses the original switcher before
				// the close can reach the newly focused editor.
				_switcher->hide();
				return true;
			}
			if (type == QEvent::KeyPress && (key->key() == Qt::Key_Down || key->key() == Qt::Key_Right))
			{
				moveSelection(1);
				return true;
			}
			if (type == QEvent::KeyPress && (key->key() == Qt::Key_Up || key->key() == Qt::Key_Left))
			{
				moveSelection(-1);
				return true;
			}
			if (type == QEvent::KeyPress || type == QEvent::KeyRelease || type == QEvent::ShortcutOverride)
			{
				// Swallowing the override alone is not enough: an unaccepted
				// ShortcutOverride still reaches the shortcut map and fires
				// commands like Ctrl+X underneath the open list.
				key->accept();
				return true;
			}
		}
		return false;
	}

private:
	static constexpr auto pinnedProperty = "nppTabPinned";
	// Cross-view activation recency, most-recent-first — one list per window,
	// shared between the main and the sub view through setPeer. The entries
	// are document keys, not pages: the recent tag of the original lives on
	// the Buffer, so the clones of one document share a single tag.
	struct SwitcherShared
	{
		QList<quintptr> history;
		// The press that dismisses the modal task list is eaten together with
		// its release — one flag per window, whichever view saw the press.
		bool eatingClick = false;
	};
	// The document identity of a page: clonePage of the window shares one
	// DocumentState between the representations, published as a property.
	// Pages without it (tests, foreign widgets) key by themselves.
	static quintptr recentKey(const QWidget *page)
	{
		if (!page)
			return 0;
		const QVariant key = page->property("nppRecentKey");
		return key.isValid() ? key.value<quintptr>() : reinterpret_cast<quintptr>(page);
	}
	void noteRecency(QWidget *page)
	{
		const quintptr key = recentKey(page);
		_shared->history.removeOne(key);
		_shared->history.prepend(key);
	}
	std::shared_ptr<SwitcherShared> _shared = std::make_shared<SwitcherShared>();
	// The displayed ordering of the open Ctrl+Tab list — page pointers into
	// either view, resolved at commit time.
	QList<QWidget *> _switchEntries;
	QListWidget *_switcher;
	QPointer<DocumentTabs> _peer;
	QPointer<QWidget> _hovered, _pressed;
	QPoint _pressPoint;
	int _previousSwap = -1;
	bool _dragging = false;
	// Set the first time the pressed-drag cursor genuinely leaves the window
	// rect — a release outside without that journey (a jittery slip of a few
	// pixels straight from the strip) must never become a drag-out.
	bool _dragBeyondFrame = false;
	// Latched the first time a handoff into real drag-and-drop fails to even
	// start — the release is still owed to the internal machine then, and
	// every further crossing of the frame within the same press must not
	// re-attempt the handoff (it would only repeat the failure, possibly
	// against a different window the cursor happens to pass over).
	bool _externalDragFailed = false;
	bool _commandsActive = true;
	bool _reordering = false;
	bool _closeEnabled = true, _pinEnabled = true, _onlyPinned = false, _showInactive = false;

	class TabButton final : public QAbstractButton
	{
	public:
		TabButton(DocumentTabs &tabs, QWidget *page, bool pin, QWidget *parent) :
			QAbstractButton(parent), _tabs(tabs), _page(page), _pin(pin)
		{
			setFocusPolicy(Qt::NoFocus);
			setObjectName(pin ? "tabPinButton" : "tabCloseButton");
			const int dimension = dark() ? 16 : 11;
			setFixedSize(dimension, dimension);
			refresh();
		}

		void refresh()
		{
			const bool pinned = _tabs.isPinned(_page);
			QString label;
			if (!_pin)
				label = NppUiLanguage::menu("TabBar", QString::number(IDM_FILE_CLOSE), QStringLiteral("Close"));
			else if (pinned)
				label = NppUiLanguage::menu("TabBar", QString::number(IDM_PINTAB) + "/alternativeName", QStringLiteral("Unpin Tab"));
			else
				label = NppUiLanguage::menu("TabBar", QString::number(IDM_PINTAB), QStringLiteral("Pin Tab"));
			const auto caption = NppUiLanguage::plainCaption(label);
			setAccessibleName(caption);
			setToolTip(caption);
			const bool available = !_pin || !_tabs._onlyPinned || pinned;
			setEnabled(available);
			setAttribute(Qt::WA_TransparentForMouseEvents, !available);
			update();
		}

	protected:
		void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
		void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
		void paintEvent(QPaintEvent *) override
		{
			const bool pinned = _pin && _tabs.isPinned(_page);
			const bool selected = _tabs.currentWidget() == _page;
			const bool hovered = _tabs._hovered == _page || underMouse();
			if (!isEnabled() || (!pinned && !selected && !hovered && !_tabs._showInactive))
				return;
			// These pairs mirror the light and dark IDR_PINTAB/IDR_CLOSETAB resources.
			enum Icon { Pin, Pinned, Close, CloseOnTab, CloseHover, ClosePressed };
			static const QIcon light[]{QIcon(":/tabs/pin.ico"), QIcon(":/tabs/pinned.ico"), QIcon(":/tabs/close.ico"),
				QIcon(":/tabs/close-on-tab.ico"), QIcon(":/tabs/close-hover.ico"), QIcon(":/tabs/close-pressed.ico")};
			static const QIcon night[]{QIcon(":/tabs/dark-pin.ico"), QIcon(":/tabs/dark-pinned.ico"), QIcon(":/tabs/dark-close.ico"),
				QIcon(":/tabs/dark-close-on-tab.ico"), QIcon(":/tabs/dark-close-hover.ico"), QIcon(":/tabs/dark-close-pressed.ico")};
			const bool darkPalette = dark();
			Icon img = Close;
			if (_pin)
				img = (pinned != underMouse()) ? Pinned : Pin;
			else if (isDown())
				img = ClosePressed;
			else if (underMouse())
				img = CloseHover;
			else if (!selected && (hovered || !darkPalette))
				img = CloseOnTab;
			QPainter painter(this);
			(darkPalette ? night : light)[img].paint(&painter, rect());
		}

	private:
		// NppDarkMode::isEnabled() of TabBar.cpp:529/579 — the icon set and the
		// 16/11 pixel size key on the real dark MODE, never on the palette: a
		// customized light tone inside an active dark mode still takes the dark
		// resources, exactly like upstream.
		bool dark() const { return NppDarkMode::runtimeDark(); }
		DocumentTabs &_tabs;
		QPointer<QWidget> _page;
		bool _pin;
	};

	void installButtons(int index)
	{
		auto *bar = tabBar();
		auto *page = widget(index);
		auto *old = bar->tabButton(index, QTabBar::RightSide);
		QWidget *buttons = nullptr;
		if (_pinEnabled || _closeEnabled)
		{
			buttons = new QWidget(bar);
			buttons->setObjectName("tabButtons");
			auto *pin = _pinEnabled ? new TabButton(*this, page, true, buttons) : nullptr;
			auto *close = _closeEnabled ? new TabButton(*this, page, false, buttons) : nullptr;
			const int gap = NppDarkMode::runtimeDark() ? 4 : 8;
			const int closeX = pin && close ? pin->width() + gap : 0;
			if (pin)
				connect(pin, &QAbstractButton::clicked, this, [this, page] {
					const bool wasPinned = isPinned(page);
					const bool activate = wasPinned || indexOf(page) > 0;
					setPinned(page, !wasPinned);
					if (activate)
						setCurrentWidget(page);
				});
			if (close)
			{
				close->move(closeX, 0);
				connect(close, &QAbstractButton::clicked, this, [this, page] { emit tabCloseRequested(indexOf(page)); });
			}
			const auto size = (pin ? pin : close)->size();
			buttons->setFixedSize(closeX + size.width(), size.height());
		}
		bar->setTabButton(index, QTabBar::RightSide, buttons);
		if (old)
			old->deleteLater();
	}

	void refreshPin(QWidget *page)
	{
		auto *buttons = tabBar()->tabButton(indexOf(page), QTabBar::RightSide);
		if (buttons)
			if (auto *pin = buttons->findChild<QAbstractButton *>("tabPinButton"))
				static_cast<TabButton *>(pin)->refresh();
	}

	void repaintButtons(QWidget *page)
	{
		const int index = indexOf(page);
		auto *buttons = index >= 0 ? tabBar()->tabButton(index, QTabBar::RightSide) : nullptr;
		if (buttons)
			for (auto *button : buttons->findChildren<QAbstractButton *>(Qt::FindDirectChildrenOnly))
				button->update();
	}

	// The four transitions of the original WM_MOUSEMOVE hover logic, all
	// synchronous with the move itself: entering a tab zone notifies
	// TCN_MOUSEHOVERING, sliding from one tab into another notifies
	// TCN_MOUSEHOVERSWITCHING, moving off the last tab onto empty strip space
	// or out of the strip notifies TCN_MOUSELEAVING, and moving inside the
	// same tab — or outside any tab — does nothing at all.
	void updateHover(int index)
	{
		// The modal Ctrl+Tab list of either view intercepts the mouse gesture
		// entirely in the original — the strip receives no mouse input while
		// it is up, so its hover state stays frozen exactly as it was.
		if (_switcher->isVisible() || (_peer && _peer->_switcher->isVisible()))
			return;
		auto *page = widget(index);
		if (_hovered == page)
			return;
		repaintButtons(_hovered);
		QWidget *const was = _hovered;
		_hovered = page;
		repaintButtons(page);
		if (!page && was)
			endPeekHover();
		else if (page && page != was && tabPeekHovered)
			tabPeekHovered(page);
	}

	// The leaving half of the original pair: the hover is over, in whatever
	// way it ended. Firing unconditionally keeps the window side trivial —
	// hiding an invisible preview is a no-op there.
	void endPeekHover()
	{
		if (tabPeekEnded)
			tabPeekEnded();
	}

	// getTabIndexAt of the original for hover purposes: the close and pin
	// buttons live INSIDE the tab rectangle, so hovering them is still
	// hovering the tab — unlike the click hit-test of visibleTabAt.
	int hoverIndexAt(const QPoint &pos) const
	{
		auto *bar = tabBar();
		if (!bar->rect().contains(pos))
			return -1;
		return bar->tabAt(pos);
	}

	void moveTab(int from, int to)
	{
		if (from == to)
			return;
		// QTabWidget removes and reinserts the page. Qt can focus a widget in
		// the other view during that interval, even when moving a background tab.
		const QScopedValueRollback<bool> guard(_reordering, true);
		const QPointer<QWidget> focused = QApplication::focusWidget();
		tabBar()->moveTab(from, to);
		if (focused && focused->isVisible() && QApplication::focusWidget() != focused)
			focused->setFocus(Qt::OtherFocusReason);
	}

	int visibleTabAt(const QPoint &pos) const
	{
		auto *bar = tabBar();
		// During a drag Qt keeps sending moves outside the bar. tabAt() alone
		// also finds virtual tab rectangles beyond the viewport and under its scroll arrows.
		if (!bar->rect().contains(pos) || qobject_cast<QToolButton *>(bar->childAt(pos)))
			return -1;
		return bar->tabAt(pos);
	}

	// The source bar holds the mouse grab. Look up the actual widget under the
	// release so a floating dialog over either editor cannot receive a tab.
	enum class DropTarget { None, OwnEditor, OtherView };

	DropTarget dropTarget(const QPoint &global) const
	{
		if (!_peer || !transferRequested)
			return DropTarget::None;
		auto *hit = QApplication::widgetAt(global);
		if (!hit || hit->window() != window())
			return DropTarget::None;
		if (currentWidget() && (hit == currentWidget() || currentWidget()->isAncestorOf(hit)))
			return DropTarget::OwnEditor;
		if (hit == _peer->tabBar() || _peer->tabBar()->isAncestorOf(hit) ||
			(_peer->currentWidget() && (hit == _peer->currentWidget() || _peer->currentWidget()->isAncestorOf(hit))))
			return DropTarget::OtherView;
		return DropTarget::None;
	}

	void dropOutside(QPointer<QWidget> page, const QPoint &global, bool clone)
	{
		const auto where = dropTarget(global);
		if (where == DropTarget::None)
		{
			// Upstream isInNppZone: a release inside the window frame is a no-op,
			// anywhere beyond it the document travels into a new instance.
			// The beyond-frame journey is required only where it can physically
			// be observed: on xcb/wayland the pressed grab delivers out-of-frame
			// motion, so a release outside without that journey is no drag-out.
			// Synthetic offscreen input never delivers such motion at all —
			// there the release position remains the only available evidence.
			static const bool grabObserved =
				QGuiApplication::platformName() == QLatin1String("xcb") ||
				QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
			if (dragOutRequested && page && (!grabObserved || _dragBeyondFrame) && !window()->frameGeometry().contains(global))
			{
				QTimer::singleShot(0, this, [this, page, global, clone] {
					if (page && indexOf(page) >= 0 && dragOutRequested)
						dragOutRequested(page, global, clone);
				});
			}
			return;
		}
		// Let QTabBar finish the native release before reparenting its selected page.
		QTimer::singleShot(0, this, [this, page, global, clone, where] {
			if (!page || indexOf(page) < 0 || !transferRequested || (canTransfer && !canTransfer(page)))
				return;
			if (where == DropTarget::OtherView)
			{
				transferRequested(page, clone);
				return;
			}
			auto *menu = new QMenu(this);
			menu->setAttribute(Qt::WA_DeleteOnClose);
			menu->setObjectName("tabDropMenu");
			auto *move = menu->addAction(NppUiLanguage::menu("TabBar", QString::number(IDM_VIEW_GOTO_ANOTHER_VIEW), QStringLiteral("Move to Other View")));
			menu->addAction(NppUiLanguage::menu("TabBar", QString::number(IDM_VIEW_CLONE_TO_ANOTHER_VIEW), QStringLiteral("Clone to Other View")));
			connect(menu, &QMenu::triggered, this, [this, page, move](QAction *chosen) {
				if (page && indexOf(page) >= 0 && transferRequested && (!canTransfer || canTransfer(page)))
					transferRequested(page, chosen != move);
			});
			menu->popup(global);
		});
	}

	bool handleTabMouse(QMouseEvent *mouse)
	{
		const auto pos = mouse->position().toPoint();
		const int over = visibleTabAt(pos);
		if (mouse->type() == QEvent::MouseButtonPress && mouse->button() == Qt::LeftButton)
		{
			_pressed = widget(over);
			_pressPoint = pos;
			_previousSwap = -1;
			_dragging = false;
			_dragBeyondFrame = false;
			_externalDragFailed = false;
			tabBar()->setProperty("nppTabDragging", false);
		}
		else if (mouse->type() == QEvent::MouseMove && mouse->buttons().testFlag(Qt::LeftButton) && _pressed && isMovable())
		{
			if (!_dragging && (pos - _pressPoint).manhattanLength() < QApplication::startDragDistance())
				return true;
			_dragging = true;
			// TabBar.cpp:1619 of the original suppresses the hover lightening
			// while dragging — the colour proxy style reads the state off
			// this property, it has no other channel into the drag machine.
			tabBar()->setProperty("nppTabDragging", true);
			setCurrentWidget(_pressed);
			// Real drag-and-drop exists only where a window system can carry it:
			// xcb and wayland are the two desktops this port targets. On any
			// other platform (offscreen included) Qt's exec() is an inert no-op
			// that cannot even report where the release happened — there the
			// legacy internal machine below stays in charge of the gesture.
			// The latch and the now-test are deliberately separate: the latch
			// is evidence for dropOutside (did the gesture ever cross the
			// frame), while the handoff itself must fire only while the
			// cursor is CURRENTLY outside. Testing the latch here stranded
			// the machine after any crossing — a dirty or untitled tab whose
			// drag came back inside could never reorder again, and a failed
			// DND start was retried against whatever the cursor passed over.
			const bool nowBeyondFrame = !window()->rect().contains(tabBar()->mapTo(window(), pos));
			if (nowBeyondFrame)
				_dragBeyondFrame = true;
			static const bool platformDrags =
				QGuiApplication::platformName() == QLatin1String("xcb") ||
				QGuiApplication::platformName().startsWith(QLatin1String("wayland"));
			if (platformDrags && _pressed && externalDragGesture && nowBeyondFrame && !_externalDragFailed)
			{
				// The drag has crossed the window frame: the rest of the
				// gesture belongs to real Qt drag-and-drop, delivered by the
				// compositor or the X server to whichever window is under the
				// cursor. The crossing test works in WINDOW-LOCAL coordinates —
				// on Wayland neither global positions nor frameGeometry carry
				// any meaning, while the pressed-button grab keeps delivering
				// out-of-bounds motion to the strip on both platforms. exec()
				// is modal and consumes the release itself, so the internal
				// machine is fully disarmed before handing over.
				const QPointer<QWidget> leaving = _pressed;
				// Two phases, deliberately ordered. First the cheap walls:
				// a document that may not travel refuses here and the
				// internal machine simply continues — the drag can still
				// come back inside and reorder exactly like upstream. Only
				// an eligible drag disarms, and it disarms BEFORE exec():
				// the modal loop and the event settling after it re-enter
				// this very handler with the tail of the gesture, and a
				// disarmed machine is the only state in which that release
				// cannot be mistaken for a fresh drop.
				if (externalDragEligible && !externalDragEligible(leaving))
					return true;
				_dragging = false;
				tabBar()->setProperty("nppTabDragging", false);
				_pressed.clear();
				tabBar()->unsetCursor();
				// A refused or failed start (the document vanished mid-gesture,
				// the private channel could not be created) must not strand the
				// machine: re-arm so the drag coming back inside reorders
				// exactly as if the crossing never happened.
				if (!externalDragGesture(leaving))
				{
					_externalDragFailed = true;
					if (leaving)
					{
						_pressed = leaving;
						_dragging = true;
						tabBar()->setProperty("nppTabDragging", true);
					}
				}
				return true;
			}
			if (_peer && transferRequested)
			{
				const auto where = dropTarget(mouse->globalPosition().toPoint());
				const auto shape = where != DropTarget::None
					? (mouse->modifiers().testFlag(Qt::ControlModifier) ? Qt::DragCopyCursor : Qt::DragMoveCursor)
					: (tabBar()->rect().contains(pos) ? Qt::ArrowCursor : Qt::ForbiddenCursor);
				tabBar()->setCursor(shape);
			}
			const int from = indexOf(_pressed);
			if (over == from || over < 0)
				_previousSwap = -1;
			else if (over != _previousSwap && isPinned(_pressed) == isPinned(widget(over)))
			{
				moveTab(from, over);
				_previousSwap = from;
			}
			return true;
		}
		else if (mouse->type() == QEvent::MouseButtonRelease)
		{
			if (mouse->button() == Qt::MiddleButton && over >= 0)
			{
				emit tabCloseRequested(over);
				return true;
			}
			if (mouse->button() == Qt::LeftButton)
			{
				if (_dragging && _pressed)
					dropOutside(_pressed, mouse->globalPosition().toPoint(), mouse->modifiers().testFlag(Qt::ControlModifier));
				_dragging = false;
				tabBar()->setProperty("nppTabDragging", false);
				_pressed.clear();
				tabBar()->unsetCursor();
			}
		}
		return false;
	}

	bool useTaskList() const { return !taskListEnabled || taskListEnabled(); }
	bool useMru() const { return !mruEnabled || mruEnabled(); }

	bool peerUsable() const { return _peer && _peer->isVisible() && _peer->count() > 0; }

	int totalDocuments() const { return count() + (peerUsable() ? _peer->count() : 0); }

	// The active document of whichever view a page belongs to gets focus
	// through the same path as a manual tab click — the window-level focus
	// tracking selects the view, so no view state is duplicated here.
	void activateEntry(QWidget *page)
	{
		if (!page)
			return;
		if (indexOf(page) >= 0)
			setCurrentWidget(page);
		else if (_peer && _peer->indexOf(page) >= 0)
		{
			_peer->setCurrentWidget(page);
			page->setFocus();
		}
		// increaseRecentTag of the original applies to every activation,
		// even when the target already is the current tab of its view and
		// no currentChanged fires — otherwise the next Ctrl+Tab would not
		// toggle back to the document just left.
		noteRecency(page);
	}

	// IDC_NEXT_DOC/IDC_PREV_DOC with the task list disabled: activateNextDoc
	// of the original — cyclic in tab order inside the current view, wrapping
	// into the other visible view at the boundaries. Every key press applies
	// immediately, there is nothing to commit.
	void cycleDirect(int step)
	{
		const int nb = count();
		if (!nb)
			return;
		int cur = currentIndex() + step;
		if (cur >= nb)
		{
			if (peerUsable())
			{
				activateEntry(_peer->widget(0));
				return;
			}
			cur = 0;
		}
		else if (cur < 0)
		{
			if (peerUsable())
			{
				activateEntry(_peer->widget(_peer->count() - 1));
				return;
			}
			cur = nb - 1;
		}
		setCurrentIndex(cur);
	}

	void moveSelection(int step)
	{
		const int size = _switcher->count();
		if (size)
			_switcher->setCurrentRow((_switcher->currentRow() + step + size) % size);
	}

	void cycle(int step)
	{
		if (!_switcher->isVisible())
		{
			// WM_GETTASKLISTINFO of the original: the documents of the current
			// view in tab order, then the other visible view in tab order.
			QList<QWidget *> own, other;
			for (int index = 0; index < count(); ++index)
				own.append(widget(index));
			if (peerUsable())
				for (int index = 0; index < _peer->count(); ++index)
					other.append(_peer->widget(index));
			const QList<QWidget *> all = own + other;
			if (useMru())
			{
				// _styleMRU of the original: sorted by the activation recency
				// tag of the Buffer. Clones share the tag, and among equal
				// tags the stable sort keeps the pre-sort order — the current
				// view first, exactly as getTaskListInfo lists it.
				_switchEntries.clear();
				for (const quintptr key : std::as_const(_shared->history))
					for (const auto *page : all)
						if (!_switchEntries.contains(const_cast<QWidget *>(page)) && recentKey(page) == key)
							_switchEntries.append(const_cast<QWidget *>(page));
				// Documents never activated keep their tab order at the end.
				for (const auto *page : all)
					if (!_switchEntries.contains(const_cast<QWidget *>(page)))
						_switchEntries.append(const_cast<QWidget *>(page));
			}
			else
				_switchEntries = all;
			_switcher->clear();
			for (const auto *page : std::as_const(_switchEntries))
			{
				auto *owner = indexOf(const_cast<QWidget *>(page)) >= 0 ? this : static_cast<QTabWidget *>(_peer);
				const int index = owner->indexOf(const_cast<QWidget *>(page));
				// TaskListDlg.cpp:171,228 of the original: the row text is the
				// FULL path of the document — same-named files of different
				// directories stay distinguishable — regardless of the tab
				// tooltip setting. Untitled documents show their real name.
				const QString text = switcherPath ? switcherPath(const_cast<QWidget *>(page))
					: owner->tabText(index).replace("&&", "&");
				auto *item = new QListWidgetItem(owner->tabIcon(index), text, _switcher);
				item->setToolTip(owner->tabToolTip(index));
			}
			const int frame = 2 * _switcher->frameWidth();
			const int w = qMin(width(), qMax(240, _switcher->sizeHintForColumn(0) + frame + 24));
			const int h = qMin(height(), qMin(_switcher->count(), 12) * _switcher->sizeHintForRow(0) + frame);
			_switcher->setGeometry((width() - w) / 2, (height() - h) / 2, w, h);
			// WM_INITDIALOG of the original: the first highlighted row is the
			// neighbour of the current document in the displayed ordering.
			const int current = qMax(0, _switchEntries.indexOf(currentWidget()));
			_switcher->setCurrentRow(current);
			// The open task list owns the mouse gesture from this moment: even
			// an already shown hover preview goes away, exactly like the
			// original where no further mouse notifications reach the strip.
			endPeekHover();
			_switcher->show();
			_switcher->raise();
		}
		moveSelection(step);
	}

	void acceptSelection()
	{
		const int row = _switcher->currentRow();
		_switcher->hide();
		// ID_PICKEDUP of the original: only now does the chosen document
		// activate — browsing the list never switches anything by itself.
		if (row >= 0 && row < _switchEntries.size())
			activateEntry(_switchEntries.at(row));
	}
};
