#pragma once

// Incremental search bar, based on PowerEditor/src/ScintillaComponent/FindReplaceDlg.cpp
// (FindIncrementDlg) and PowerEditor/src/NppCommands.cpp.
// Copyright (C) 2021 Don HO <don.h@free.fr>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QSettings>
#include <QShortcut>
#include <QToolButton>

#include "mark.h"
#include "ui-language.h"
#include "SciLexer.h"

// The bar operates on the bytes of the active editor. The needle is converted
// from UTF-8 into the document encoding so multi-byte text matches exactly the
// same bytes the native searchInTarget would compare.
namespace NppIncrementalFind
{
inline QByteArray encode(const ScintillaEditBase &editor, const QString &text)
{
	const QByteArray utf8 = text.toUtf8();
	const auto converted = editor.send(SCI_ENCODEDFROMUTF8, reinterpret_cast<uptr_t>(utf8.constData()), 0);
	if (!converted)
		return utf8;
	QByteArray bytes(static_cast<int>(converted), '\0');
	editor.send(SCI_ENCODEDFROMUTF8, reinterpret_cast<uptr_t>(utf8.constData()), reinterpret_cast<sptr_t>(bytes.data()));
	bytes.resize(static_cast<int>(editor.send(SCI_ENCODEDFROMUTF8, reinterpret_cast<uptr_t>(utf8.constData()), reinterpret_cast<sptr_t>(bytes.data()))));
	return bytes;
}

struct Result
{
	sptr_t start = -1, end = -1;
	bool wrapped = false;
};

inline Result search(ScintillaEditBase &editor, const QByteArray &needle, bool forward, bool advance, bool matchCase)
{
	Result result;
	sptr_t end = -1;
	const auto length = editor.send(SCI_GETLENGTH);
	const auto anchor = editor.send(SCI_GETANCHOR);
	const auto caret = editor.send(SCI_GETCURRENTPOS);
	const sptr_t selMin = std::min(anchor, caret), selMax = std::max(anchor, caret);
	sptr_t start, limit;
	if (forward)
	{
		start = advance ? selMin + 1 : selMin;
		limit = length;
	}
	else
	{
		start = advance ? selMax - 1 : selMax;
		limit = 0;
	}
	editor.send(SCI_SETSEARCHFLAGS, matchCase ? SCFIND_MATCHCASE : 0);
	const auto positionOf = [&](sptr_t from, sptr_t to) -> sptr_t {
		editor.send(SCI_SETTARGETSTART, from);
		editor.send(SCI_SETTARGETEND, to);
		return editor.send(SCI_SEARCHINTARGET, needle.size(), reinterpret_cast<sptr_t>(needle.constData()));
	};
	// An out-of-document caret can invert the target; an inverted Scintilla
	// target would search backwards, so out-of-zone positions simply miss.
	sptr_t found = forward ? (start <= limit ? positionOf(start, limit) : -1)
		: (start >= limit ? positionOf(start, limit) : -1);
	if (found < 0)
	{
		const sptr_t wrapEnd = forward ? std::min(start, length) : limit;
		found = positionOf(forward ? 0 : length, wrapEnd);
		result.wrapped = found >= 0;
	}
	result.start = found;
	if (found >= 0)
		result.end = editor.send(SCI_GETTARGETEND);
	return result;
}

inline void highlight(ScintillaEditBase &editor, const QByteArray &needle, bool matchCase)
{
	const int style = SCE_UNIVERSAL_FOUND_STYLE_INC;
	editor.send(SCI_SETINDICATORCURRENT, style);
	editor.send(SCI_INDICATORCLEARRANGE, 0, editor.send(SCI_GETLENGTH));
	if (needle.isEmpty())
		return;
	editor.send(SCI_SETSEARCHFLAGS, matchCase ? SCFIND_MATCHCASE : 0);
	const auto length = editor.send(SCI_GETLENGTH);
	for (sptr_t at = 0; at < length;)
	{
		editor.send(SCI_SETTARGETSTART, at);
		editor.send(SCI_SETTARGETEND, length);
		const auto found = editor.send(SCI_SEARCHINTARGET, needle.size(), reinterpret_cast<sptr_t>(needle.constData()));
		if (found < 0)
			break;
		const auto end = editor.send(SCI_GETTARGETEND);
		if (end > found)
			editor.send(SCI_INDICATORFILLRANGE, found, end - found);
		if (end <= at)
			break;
		at = end;
	}
}

inline void configureIndicator(ScintillaEditBase &editor)
{
	NppMark::configureStyle(editor, SCE_UNIVERSAL_FOUND_STYLE_INC, NppMark::colour(editor.palette()));
}

// Counts every match of the needle in the whole document, like processAll(ProcessCountAll).
inline QList<std::pair<sptr_t, sptr_t>> matches(ScintillaEditBase &editor, const QByteArray &needle, bool matchCase)
{
	QList<std::pair<sptr_t, sptr_t>> result;
	if (needle.isEmpty())
		return result;
	editor.send(SCI_SETSEARCHFLAGS, matchCase ? SCFIND_MATCHCASE : 0);
	const auto length = editor.send(SCI_GETLENGTH);
	for (sptr_t at = 0; at < length;)
	{
		editor.send(SCI_SETTARGETSTART, at);
		editor.send(SCI_SETTARGETEND, length);
		const auto found = editor.send(SCI_SEARCHINTARGET, needle.size(), reinterpret_cast<sptr_t>(needle.constData()));
		if (found < 0)
			break;
		const auto end = editor.send(SCI_GETTARGETEND);
		if (end > found)
			result.append({found, end});
		if (end <= at)
			break;
		at = end;
	}
	return result;
}
}

class IncrementalFindBar final : public QWidget
{
public:
	IncrementalFindBar(QWidget *parent, QSettings *settings) : QWidget(parent), _settings(settings)
	{
		setObjectName(QStringLiteral("incrementalFindBar"));
		auto *layout = new QHBoxLayout(this);
		layout->setContentsMargins(4, 1, 4, 1);
		layout->setSpacing(4);
		_label = new QLabel(this);
		_label->setObjectName(QStringLiteral("incrementalLabel"));
		_field = new QLineEdit(this);
		_field->setObjectName(QStringLiteral("incrementalField"));
		_field->installEventFilter(this);
		// IDC_GOUPDOWN_TOGGLE_BUTTON of the original: the glyph shows where the bar
		// will move, so the docked-at-top bar carries the down arrow.
		_moveUpDown = new QToolButton(this);
		_previous = new QToolButton(this);
		_previous->setObjectName(QStringLiteral("incrementalPrevious"));
		_previous->setText(QStringLiteral("<"));
		_next = new QToolButton(this);
		_next->setObjectName(QStringLiteral("incrementalNext"));
		_next->setText(QStringLiteral(">"));
		_matchCase = new QCheckBox(this);
		_matchCase->setObjectName(QStringLiteral("incrementalMatchCase"));
		_highlightAll = new QCheckBox(this);
		_highlightAll->setObjectName(QStringLiteral("incrementalHighlightAll"));
		_count = new QCheckBox(this);
		_count->setObjectName(QStringLiteral("incrementalCount"));
		_status = new QLabel(this);
		_status->setObjectName(QStringLiteral("incrementalStatus"));
		_status->setMinimumWidth(120);
		_close = new QToolButton(this);
		_close->setText(QStringLiteral("✕"));
		_close->setAutoRaise(true);
		layout->addWidget(_moveUpDown);
		layout->addWidget(_label);
		layout->addWidget(_field, 1);
		layout->addWidget(_previous);
		layout->addWidget(_next);
		layout->addWidget(_matchCase);
		layout->addWidget(_highlightAll);
		layout->addWidget(_count);
		layout->addWidget(_status);
		layout->addWidget(_close);
		retranslate();
		if (_settings)
		{
			_matchCase->setChecked(_settings->value(QStringLiteral("Search/incrementalMatchCase"), false).toBool());
			_highlightAll->setChecked(_settings->value(QStringLiteral("Search/incrementalHighlightAll"), false).toBool());
			_count->setChecked(_settings->value(QStringLiteral("Search/incrementalCount"), false).toBool());
			// FindHistory._incrementalSearchBarAtTop of the original defaults to the bottom.
			_atTop = _settings->value(QStringLiteral("Search/incrementalSearchBarAtTop"), false).toBool();
		}
		_moveUpDown->setText(_atTop ? QStringLiteral("˅") : QStringLiteral("˄"));
		connect(_moveUpDown, &QToolButton::clicked, this, [this] {
			_atTop = !_atTop;
			_moveUpDown->setText(_atTop ? QStringLiteral("˅") : QStringLiteral("˄"));
			if (_settings)
				_settings->setValue(QStringLiteral("Search/incrementalSearchBarAtTop"), _atTop);
			// Moving the bar must not disturb the query, the selection, the focus or the options.
			if (relocate)
				relocate(_atTop);
		});
		// The find-next/find-prev keys inside the bar belong to the incremental
		// query — the accelerator table the original installs for its increment
		// dialog (processIncrFindAccel). They are NOT hardcoded shortcuts here:
		// the host window vetoes the shortcut machinery for the LIVE bindings
		// of IDM_SEARCH_FINDNEXT/IDM_SEARCH_FINDPREV while the focus is inside
		// the bar and routes the presses to advanceNext/advancePrevious, which
		// both follows rebinding and survives conflicts with menu commands.
		connect(_field, &QLineEdit::textChanged, this, [this] { run(false, true); });
		connect(_previous, &QToolButton::clicked, this, [this] { run(true, false); });
		connect(_next, &QToolButton::clicked, this, [this] { run(true, true); });
		connect(_matchCase, &QCheckBox::toggled, this, [this](bool checked) {
			if (_settings)
				_settings->setValue(QStringLiteral("Search/incrementalMatchCase"), checked);
			run(false, true, true);
		});
		connect(_highlightAll, &QCheckBox::toggled, this, [this](bool checked) {
			if (_settings)
				_settings->setValue(QStringLiteral("Search/incrementalHighlightAll"), checked);
			if (auto *view = _editor())
			{
				view->send(SCI_SETINDICATORCURRENT, SCE_UNIVERSAL_FOUND_STYLE_INC);
				view->send(SCI_INDICATORCLEARRANGE, 0, view->send(SCI_GETLENGTH));
				const auto bytes = needle();
				if (checked && !bytes.isEmpty())
					NppIncrementalFind::highlight(*view, bytes, matchCase());
			}
		});
		connect(_count, &QCheckBox::toggled, this, [this](bool checked) {
			if (_settings)
				_settings->setValue(QStringLiteral("Search/incrementalCount"), checked);
			run(false, true);
		});
		connect(_close, &QToolButton::clicked, this, [this] { dismiss(); });
		// The very first show already carries the state of the mode: a dark
		// desktop paints the control colors before any query was ever typed.
		applyErrorTint();
		hide();
	}

	std::function<ScintillaEditBase *()> editor;
	std::function<void()> refocus;
	// Implemented by the host window: re-dock the bar above or below the editor area.
	std::function<void(bool)> relocate;
	bool atTop() const { return _atTop; }

	// changeDlgLang("IncrementalFind") of the original (Notepad_plus.cpp:7544):
	// the created bar re-reads its captions from the new catalog in place —
	// texts, accessible names and tooltips only. The arrow tooltips are the
	// real Commands entries 43002/43010 of nativeLang (the wrong 4308/4309
	// never resolved and pinned the English fallback). The query, the search
	// status, the highlight, the options, the focus and the dock position are
	// runtime state of the user and are never re-run or rewritten here.
	void retranslate()
	{
		_label->setText(NppUiLanguage::dialog("IncrementalFind", 1681, QStringLiteral("Find:")));
		_field->setAccessibleName(NppUiLanguage::plainCaption(_label->text()));
		_matchCase->setText(NppUiLanguage::dialog("IncrementalFind", 1685, QStringLiteral("Match case")));
		_highlightAll->setText(NppUiLanguage::dialog("IncrementalFind", 1690, QStringLiteral("Highlight all")));
		_count->setText(NppUiLanguage::dialog("IncrementalFind", 1691, QStringLiteral("Count")));
		// plainCaption of the menu caption: the mnemonic marker of the Commands
		// catalog ("Find &Next", "&Weitersuchen") is a menu accelerator, never a
		// literal character of the tooltip or the accessible name.
		_previous->setToolTip(NppUiLanguage::plainCaption(NppUiLanguage::menu("Commands", QString::number(43010), QStringLiteral("Find Previous"))));
		_previous->setAccessibleName(NppUiLanguage::plainCaption(NppUiLanguage::menu("Commands", QString::number(43010), QStringLiteral("Find Previous"))));
		_next->setToolTip(NppUiLanguage::plainCaption(NppUiLanguage::menu("Commands", QString::number(43002), QStringLiteral("Find Next"))));
		_next->setAccessibleName(NppUiLanguage::plainCaption(NppUiLanguage::menu("Commands", QString::number(43002), QStringLiteral("Find Next"))));
	}

	// Opening the bar seeds it with the current selection exactly like the native dialog.
	void present(ScintillaEditBase *active)
	{
		if (!isVisible() && active)
		{
			const auto length = active->send(SCI_GETSELTEXT, 0, 0);
			if (length > 0)
			{
				QByteArray bytes(static_cast<int>(length) + 1, '\0');
				active->send(SCI_GETSELTEXT, 0, reinterpret_cast<sptr_t>(bytes.data()));
				bytes.resize(static_cast<int>(length));
				if (!bytes.contains('\0') && !bytes.contains('\r') && !bytes.contains('\n'))
					_field->setText(QString::fromUtf8(bytes));
			}
		}
		show();
		_field->setFocus();
		_field->selectAll();
		if (!_field->text().isEmpty())
			run(false, true);
	}

	// The accelerator-table advance of the original increment dialog — the
	// host window routes the vetoed presses of the live Find Next/Previous
	// bindings here while the bar owns the focus.
	void advanceNext() { run(true, true); }
	void advancePrevious() { run(true, false); }

	// Ctrl+Alt+I inside the bar first returns focus to the edit field, then repeats forward.
	bool focusOrAdvance()
	{
		if (!_field->hasFocus())
		{
			_field->setFocus();
			_field->selectAll();
			return false;
		}
		run(true, true);
		return true;
	}

	void dismiss()
	{
		for (auto *view : std::initializer_list<ScintillaEditBase *>{_editor()})
			if (view)
			{
				view->send(SCI_SETINDICATORCURRENT, SCE_UNIVERSAL_FOUND_STYLE_INC);
				view->send(SCI_INDICATORCLEARRANGE, 0, view->send(SCI_GETLENGTH));
			}
		hide();
		if (refocus)
			refocus();
	}

public:
	// The dark machinery repaints the tint itself after every mode
	// application: the property change does not always come with a palette
	// write (a light resolution can be a no-op write), so the bar cannot rely
	// on palette events alone.
	void refreshErrorTint() { applyErrorTint(); }

protected:
	void changeEvent(QEvent *event) override
	{
		QWidget::changeEvent(event);
		// The tint must answer a dark-mode flip live — the application palette
		// change reaches the bar without any new search, and the ACTIVE
		// not-found state repaints into or out of the error colour in place.
		if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::PaletteChange)
			applyErrorTint();
	}

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		if (watched == _field && event->type() == QEvent::KeyPress)
		{
			auto *key = static_cast<QKeyEvent *>(event);
			if (key->key() == Qt::Key_Escape)
			{
				dismiss();
				return true;
			}
			if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
			{
				run(true, !(key->modifiers() & Qt::ShiftModifier));
				return true;
			}
		}
		return QWidget::eventFilter(watched, event);
	}

private:
	ScintillaEditBase *_editor() const { return editor ? editor() : nullptr; }
	bool matchCase() const { return _matchCase->isChecked(); }
	QByteArray needle() const
	{
		if (auto *view = _editor())
			return NppIncrementalFind::encode(*view, _field->text());
		return {};
	}

	// The not-found feedback of the original exists in BOTH modes: light is
	// the fixed #ff6666/white pair, dark the tone error colors — so the field
	// background answers the customized colour for real instead of the
	// setting being a dead write.
	void applyErrorTint()
	{
		// WM_CTLCOLOREDIT of the original FindIncrementDlg, in full:
		// an effective dark mode paints the field through the dark machinery
		// in EVERY state — the softer control background with the tone text of
		// onCtlColorCtrl for the normal (empty or found) query, the tone error
		// pair of onCtlColorError for the failure — while light mode keeps the
		// system look for the normal state and the fixed #ff6666/white pair of
		// NppConstants.h for the failure.
		const QByteArray darkKey = qApp ? qApp->property("nppDarkErrorBackground").toByteArray() : QByteArray();
		if (!darkKey.isEmpty())
		{
			const QByteArray darkText = qApp->property("nppDarkErrorText").toByteArray();
			const QString text = QString::fromLatin1(darkText.isEmpty() ? QByteArray("#e0e0e0") : darkText);
			if (_notFound)
				_field->setStyleSheet(QStringLiteral("background-color: %1; color: %2").arg(QString::fromLatin1(darkKey), text));
			else
			{
				const QByteArray control = qApp->property("nppDarkControlBackground").toByteArray();
				_field->setStyleSheet(QStringLiteral("background-color: %1; color: %2")
					.arg(QString::fromLatin1(control.isEmpty() ? QByteArray("#383838") : control), text));
			}
			return;
		}
		if (_notFound)
			_field->setStyleSheet(QStringLiteral("background-color: #ff6666; color: #ffffff"));
		else
			_field->setStyleSheet(QString());
	}

	void run(bool advance, bool forwardDirection, bool caseChanged = false)
	{
		auto *view = _editor();
		if (!view || !isVisible())
			return;
		const auto bytes = needle();
		_status->clear();
		if (!bytes.isEmpty())
		{
			const auto result = NppIncrementalFind::search(*view, bytes, forwardDirection, advance, matchCase());
			int nth = 0, total = 0;
			if (_count->isChecked())
			{
				// Like the original, the count always describes the active document in
				// its current state — edits, undo/redo, tab and view switches invalidate
				// it (reInitCount), so nothing is cached across two searches.
				const auto found = NppIncrementalFind::matches(*view, bytes, matchCase());
				total = static_cast<int>(found.size());
				for (int i = 0; i < total; ++i)
					if (found[i].first == result.start && found[i].second == result.end)
					{
						nth = i + 1;
						break;
					}
			}
			if (result.start >= 0)
			{
				// Backward search selects reversed so the caret leads in the search direction.
				if (forwardDirection)
					view->send(SCI_SETSEL, result.start, result.end);
				else
					view->send(SCI_SETSEL, result.end, result.start);
				view->send(SCI_ENSUREVISIBLE, view->send(SCI_LINEFROMPOSITION, result.start));
			}
			else if (caseChanged)
			{
				const auto anchor = view->send(SCI_GETANCHOR), caret = view->send(SCI_GETCURRENTPOS);
				view->send(SCI_SETSEL, static_cast<sptr_t>(-1), std::min(anchor, caret));
			}
			// setFindStatus of the original: the counter comes first and the localized
			// wrap message follows after " - "; "not found" replaces everything.
			QString status;
			if (result.start < 0)
				status = NppUiLanguage::misc("IncrementalFind-FSNotFound", QStringLiteral("Phrase not found"));
			else
			{
				if (_count->isChecked() && total > 0)
					status = QStringLiteral("%1/%2").arg(nth).arg(total);
				if (result.wrapped)
				{
					const auto message = NppUiLanguage::misc(forwardDirection ? "IncrementalFind-FSEndReached" : "IncrementalFind-FSTopReached",
						QStringLiteral("Wrapped"));
					if (status.isEmpty())
						status = message;
					else
						status += QStringLiteral(" - ") + message;
				}
			}
			_status->setText(status);
			_notFound = result.start < 0;
		}
		else
			_notFound = false;
		applyErrorTint();
		if (_highlightAll->isChecked() && !bytes.isEmpty())
			NppIncrementalFind::highlight(*view, bytes, matchCase());
		else
		{
			view->send(SCI_SETINDICATORCURRENT, SCE_UNIVERSAL_FOUND_STYLE_INC);
			view->send(SCI_INDICATORCLEARRANGE, 0, view->send(SCI_GETLENGTH));
		}
	}

	QSettings *_settings;
	QLabel *_label, *_status;
	QLineEdit *_field;
	QToolButton *_previous, *_next, *_close, *_moveUpDown;
	QCheckBox *_matchCase, *_highlightAll, *_count;
	bool _atTop = false;
	bool _notFound = false;
};
