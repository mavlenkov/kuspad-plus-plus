#pragma once

// Preferences > Margins/Border/Edge — IDD_PREFERENCE_SUB_MARGING_BORDER_EDGE
// of the original: fold margin style, line number margin with dynamic/constant
// width, bookmark margin, change history in margin/text with the restart
// deferral of the original, vertical edge columns with background mode,
// border width with the no-edge frame, text zone padding and the distraction
// free divisor. Every control applies live to both views and clones exactly
// like the NPPM_INTERNAL_* broadcasts of preferenceDlg.cpp — except enabling
// Change History from a fully disabled state, which the original defers to
// the next session with a one-time warning.
// Copyright (C) 2021 Don HO <don.h@free.fr>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSettings>
#include <QSlider>
#include <QVBoxLayout>
#include <functional>

#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "bookmarks.h"
#include "change-history.h"
#include "folding.h"
#include "ui-language.h"
#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"

namespace NppMargins
{
// Upstream ScintillaViewParams defaults.
inline constexpr auto foldStyleKey = "Margins/foldStyle"; // 1 simple, 2 arrow, 3 circle, 4 box (default), 5 none
inline constexpr auto lineNumberMarginKey = "Margins/lineNumberMargin"; // true
inline constexpr auto lineNumberDynamicWidthKey = "Margins/lineNumberDynamicWidth"; // true
inline constexpr auto bookmarkMarginKey = "Margins/bookmarkMargin"; // true
inline constexpr auto changeHistoryKey = "Margins/changeHistory"; // 0 disable, 1 margin (default), 2 indicator, 3 both — the persisted next-session state
inline constexpr auto showBorderEdgeKey = "Margins/showBorderEdge"; // true
inline constexpr auto edgeColumnsKey = "Margins/edgeColumns"; // space separated decimals, empty
inline constexpr auto edgeBgModeKey = "Margins/edgeBgMode"; // false
inline constexpr auto borderWidthKey = "Margins/borderWidth"; // 2, 0..30
inline constexpr auto paddingLeftKey = "Margins/paddingLeft"; // 0, 0..30
inline constexpr auto paddingRightKey = "Margins/paddingRight"; // 0, 0..30
inline constexpr auto distractionFreeDivPartKey = "Margins/distractionFreeDivPart"; // 4, 3..9

inline constexpr int borderWidthDefault = 2;
inline constexpr int sliderLargest = 30; // BORDERWIDTH_LARGEST == PADDING_LARGEST
inline constexpr int distractionFreeDefault = 4;

inline int foldStyle(const QSettings &prefs)
{
	return qBound(1, prefs.value(QLatin1String(foldStyleKey), 4).toInt(), 5);
}

inline int borderWidth(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(borderWidthKey), borderWidthDefault).toInt(), sliderLargest);
}

inline int paddingLeft(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(paddingLeftKey), 0).toInt(), sliderLargest);
}

inline int paddingRight(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(paddingRightKey), 0).toInt(), sliderLargest);
}

inline int distractionFreeDivPart(const QSettings &prefs)
{
	return qBound(3, prefs.value(QLatin1String(distractionFreeDivPartKey), distractionFreeDefault).toInt(), 9);
}

// Parameters.h getDistractionFreePadding: divisors below 3 fall back to the
// default part, and a zero-length result retries with the default divisor.
inline int distractionFreePadding(const QSettings &prefs, int editViewWidth)
{
	// Exactly getDistractionFreePadding of the original: divide by the
	// configured part (3..9 clamped on load, so the <=2 fallback of the
	// original is unreachable), retry with the default part when the
	// division produced nothing.
	const int divisor = distractionFreeDivPart(prefs);
	int padding = editViewWidth / divisor;
	if (padding <= 0)
		padding = editViewWidth / distractionFreeDefault;
	return padding;
}

// The runtime Change History state of the original ScintillaViewParams: the
// persisted integer loads once per session, and the margin/indicator booleans
// track the dialog afterwards. Once the history has been disabled live,
// Scintilla's edition log is gone — the original blocks every re-enable until
// the next session (stopActionUntilNextSession of NppBigSwitch), so the
// dialog defers enabling from a fully disabled state with a warning instead.
struct ChangeHistorySession
{
	bool initialized = false;
	bool margin = true;
	bool indicator = false;
	// The applied snapshot: what the last live ENABLECHANGEHISTORY broadcast
	// actually did. The deferred re-enable of the original updates the
	// checkbox state but never the editors — the margin must not reappear
	// when an unrelated setting of the page is applied afterwards.
	bool appliedMargin = true;
	bool appliedIndicator = false;
	bool stopUntilRestart = false;
	bool warningGiven = false;
};

inline ChangeHistorySession &chSession()
{
	static ChangeHistorySession session;
	return session;
}

inline void beginSession(const QSettings &prefs)
{
	auto &session = chSession();
	if (session.initialized)
		return;
	session.initialized = true;
	const int state = qBound(0, prefs.value(QLatin1String(changeHistoryKey), 1).toInt(), 3);
	session.margin = state == 1 || state == 3;
	session.indicator = state == 2 || state == 3;
	session.appliedMargin = session.margin;
	session.appliedIndicator = session.indicator;
	// Notepad_plus_Window.cpp sends NPPM_INTERNAL_ENABLECHANGEHISTORY once at
	// startup: a session that begins disabled applies DISABLED there, which
	// sets stopActionUntilNextSession for the whole session — enabling is
	// deferred to the restart no matter how the boxes are toggled afterwards.
	if (state == 0)
		session.stopUntilRestart = true;
}

inline bool chMarginEnabled(const QSettings &prefs)
{
	beginSession(prefs);
	return chSession().margin;
}

inline bool chIndicatorEnabled(const QSettings &prefs)
{
	beginSession(prefs);
	return chSession().indicator;
}

// The live flag combination honouring the block of the original: once the
// history has been disabled in this session nothing re-enables it until the
// next launch — exactly stopActionUntilNextSession of NppBigSwitch.
inline long chEffectiveFlags(const QSettings &prefs)
{
	beginSession(prefs);
	const auto &session = chSession();
	if (session.stopUntilRestart)
		return SC_CHANGE_HISTORY_DISABLED;
	if (!session.appliedMargin && !session.appliedIndicator)
		return SC_CHANGE_HISTORY_DISABLED;
	long flags = SC_CHANGE_HISTORY_ENABLED;
	if (session.appliedMargin)
		flags |= SC_CHANGE_HISTORY_MARKERS;
	if (session.appliedIndicator)
		flags |= SC_CHANGE_HISTORY_INDICATORS;
	return flags;
}

// The SCI_SETCHANGEHISTORY flag combination of NPPM_INTERNAL_ENABLECHANGEHISTORY.
inline long chFlags(const QSettings &prefs)
{
	if (!chMarginEnabled(prefs) && !chIndicatorEnabled(prefs))
		return SC_CHANGE_HISTORY_DISABLED;
	long flags = SC_CHANGE_HISTORY_ENABLED;
	if (chMarginEnabled(prefs))
		flags |= SC_CHANGE_HISTORY_MARKERS;
	if (chIndicatorEnabled(prefs))
		flags |= SC_CHANGE_HISTORY_INDICATORS;
	return flags;
}

// str2numberVector of Common.cpp: only digits and spaces are valid at all;
// empty tokens and numbers of five digits and more are dropped. Invalid text
// rejects the whole vector — the control keeps the text but nothing applies.
inline bool parseEdgeColumns(const QString &text, QList<int> &columns)
{
	columns.clear();
	for (const QChar ch : text)
		if ((ch < QLatin1Char('0') || ch > QLatin1Char('9')) && ch != QLatin1Char(' '))
			return false; // ASCII digits and spaces only, exactly str2numberVector.
	for (const QString &token : text.split(QLatin1Char(' '), Qt::SkipEmptyParts))
		if (token.size() < 5)
			columns.append(token.toInt());
	return true;
}

inline QList<int> edgeColumns(const QSettings &prefs)
{
	QList<int> columns;
	parseEdgeColumns(prefs.value(QLatin1String(edgeColumnsKey)).toString(), columns);
	return columns;
}

// NPPM_INTERNAL_EDGEMULTISETSIZE of the original: clear everything, re-add the
// valid columns (2^13 and beyond are ignored) with the theme edge colour, then
// pick the mode — none, background for a single column when enabled, multiline.
inline void applyVerticalEdge(ScintillaEditBase &editor, const QSettings &prefs)
{
	editor.send(SCI_MULTIEDGECLEARALL, 0, 0);
	const auto columns = edgeColumns(prefs);
	const int colour = static_cast<int>(editor.send(SCI_GETEDGECOLOUR, 0, 0));
	int added = 0;
	for (const int column : columns)
	{
		if (column > 8192) // the original ignores strictly greater than 2^13
			continue;
		editor.send(SCI_MULTIEDGEADDLINE, column, colour);
		++added;
	}
	long mode = EDGE_NONE;
	if (added == 1)
	{
		if (prefs.value(QLatin1String(edgeBgModeKey), false).toBool())
		{
			mode = EDGE_BACKGROUND;
			editor.send(SCI_SETEDGECOLUMN, columns.first(), 0);
		}
		else
			mode = EDGE_MULTILINE;
	}
	else if (added > 1)
		mode = EDGE_MULTILINE;
	editor.send(SCI_SETEDGEMODE, mode, 0);
}

// nbDigitsFromNbLines of Common.cpp.
inline int digitCount(qint64 lines)
{
	int digits = 1;
	while (lines >= 10)
	{
		lines /= 10;
		++digits;
	}
	return digits;
}

// The wrap feedback guard of the dynamic width, one per view. With word wrap
// on, the width computation is circular: the last visible document line
// depends on the wrap layout, which depends on the margin width itself. Near
// a digit boundary both widths can be self-contradicting, and every
// SCN_PAINTED then flips the width back and forth without any user input —
// a strict period-2 limit cycle repainting the text area endlessly (the
// user-visible flicker). The cycle needs BOTH directions though: growth alone
// can only ratchet once and is always safe to grant — a wider margin is
// benign while clipped numbers are a real defect — so the guard gates only
// the SHRINK. A shrink is legitimate exactly when the view state changed
// since the last applied change; on an unmoved view it is necessarily the
// width change itself talking and is refused, so the conflict always commits
// to the wider width and no repaint at the reverted width ever happens. The
// scroll position is tracked ONLY as the document line at the viewport top —
// it is frozen exactly in the limit cycle, while the visual row is not a
// usable signal at all: the rewrap of the giant lines above the viewport,
// triggered by the width change itself, shifts the visual row back and forth
// by one (measured 40602/40603 alternating with the width 32/40), so counting
// it as navigation re-arms the shrink on every frame and re-establishes the
// very oscillation the guard exists to break. Navigation inside one huge
// wrapped line therefore does not re-arm either — by design, because the
// width requirement cannot change there: the last visible document line is
// the same giant line throughout. Caret, line count, zoom, lines-on-screen,
// the widget width (horizontal resize rewraps) and the wrap mode complete the
// snapshot. Without word wrap no feedback exists at all and both directions
// apply directly. Fold commands and margin clicks invalidate the snapshot at
// the call sites, because folding changes the visible content without moving
// anything in it.
struct LineWidthFeedback
{
	bool valid = false;
	long topLine = -1;    // document line at the viewport top — the only scroll signal
	long linesOnScreen = -1;
	long lineCount = 0;
	long caret = -1;
	long editWidth = -1;  // widget width — the horizontal resize watch
	int zoom = 0;
	int wrapMode = -1;
};

// ScintillaEditView::updateLineNumberWidth — dynamic width follows the last
// visible document line (at least 3 digits), constant width the whole line
// count (at least 4 digits); hidden margins take width zero.
inline void updateLineNumberWidth(ScintillaEditBase &editor, const QSettings &prefs, LineWidthFeedback &feedback)
{
	if (!prefs.value(QLatin1String(lineNumberMarginKey), true).toBool())
	{
		if (editor.send(SCI_GETMARGINWIDTHN, 0, 0) != 0)
			editor.send(SCI_SETMARGINWIDTHN, 0, 0);
		feedback = LineWidthFeedback{};
		return;
	}
	const auto linesVisible = editor.send(SCI_LINESONSCREEN, 0, 0);
	if (!linesVisible)
		return;
	int digits;
	const bool dynamicWidth = prefs.value(QLatin1String(lineNumberDynamicWidthKey), true).toBool();
	if (dynamicWidth)
	{
		const auto firstVisible = editor.send(SCI_GETFIRSTVISIBLELINE, 0, 0);
		const auto lastDoc = editor.send(SCI_DOCLINEFROMVISIBLE, linesVisible + firstVisible + 1, 0);
		digits = qMax(3, digitCount(lastDoc));
	}
	else
		digits = qMax(4, digitCount(editor.send(SCI_GETLINECOUNT, 0, 0)));
	const int width = 8 + digits * static_cast<int>(editor.sends(SCI_TEXTWIDTH, STYLE_LINENUMBER, "8"));
	const auto current = editor.send(SCI_GETMARGINWIDTHN, 0, 0);
	if (!dynamicWidth)
	{
		if (current != width)
			editor.send(SCI_SETMARGINWIDTHN, 0, width);
		return;
	}
	if (current == width)
		return;
	// No feedback without word wrap: the wrap layout cannot answer the width
	// change, so both directions apply directly.
	const int wrapModeNow = static_cast<int>(editor.send(SCI_GETWRAPMODE, 0, 0));
	if (wrapModeNow == SC_WRAP_NONE)
	{
		editor.send(SCI_SETMARGINWIDTHN, 0, width);
		return;
	}
	const auto firstVisibleNow = editor.send(SCI_GETFIRSTVISIBLELINE, 0, 0);
	const auto topLineNow = editor.send(SCI_DOCLINEFROMVISIBLE, firstVisibleNow, 0);
	const auto lineCountNow = editor.send(SCI_GETLINECOUNT, 0, 0);
	const auto caretNow = editor.send(SCI_GETCURRENTPOS, 0, 0);
	const int zoomNow = static_cast<int>(editor.send(SCI_GETZOOM, 0, 0));
	const long editWidthNow = editor.width();
	const bool moved = !feedback.valid || feedback.topLine != topLineNow
		|| feedback.linesOnScreen != linesVisible || feedback.lineCount != lineCountNow || feedback.caret != caretNow
		|| feedback.zoom != zoomNow || feedback.wrapMode != wrapModeNow || feedback.editWidth != editWidthNow;
	if (width < current && !moved)
		return; // a shrink on an unmoved view is the width change itself talking — the cycle would never repaint at the committed width
	editor.send(SCI_SETMARGINWIDTHN, 0, width);
	feedback.valid = true;
	feedback.topLine = topLineNow;
	feedback.linesOnScreen = linesVisible;
	feedback.lineCount = lineCountNow;
	feedback.caret = caretNow;
	feedback.zoom = zoomNow;
	feedback.wrapMode = wrapModeNow;
	feedback.editWidth = editWidthNow;
}

inline int scaled(ScintillaEditBase &editor, int base)
{
	const auto scale = editor.send(SCI_GETSCALETECHNIQUE, 0, 0) == SCALE_TECHNIQUE_PIXEL_ALIGNED ? editor.devicePixelRatioF() : 1.0;
	return qRound(base * scale);
}

// The fold margin marker set of ScintillaEditView::_markersArray — simple,
// arrow, circle and box rows applied to the seven folder marker ids.
inline void defineFoldMarkers(ScintillaEditBase &editor, int style)
{
	static constexpr int ids[7]{SC_MARKNUM_FOLDEROPEN, SC_MARKNUM_FOLDER, SC_MARKNUM_FOLDERSUB,
		SC_MARKNUM_FOLDERTAIL, SC_MARKNUM_FOLDEREND, SC_MARKNUM_FOLDEROPENMID, SC_MARKNUM_FOLDERMIDTAIL};
	static constexpr int symbols[4][7]{
		{SC_MARK_MINUS, SC_MARK_PLUS, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY},
		{SC_MARK_ARROWDOWN, SC_MARK_ARROW, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY, SC_MARK_EMPTY},
		{SC_MARK_CIRCLEMINUS, SC_MARK_CIRCLEPLUS, SC_MARK_VLINE, SC_MARK_LCORNERCURVE, SC_MARK_CIRCLEPLUSCONNECTED,
			SC_MARK_CIRCLEMINUSCONNECTED, SC_MARK_TCORNERCURVE},
		{SC_MARK_BOXMINUS, SC_MARK_BOXPLUS, SC_MARK_VLINE, SC_MARK_LCORNER, SC_MARK_BOXPLUSCONNECTED,
			SC_MARK_BOXMINUSCONNECTED, SC_MARK_TCORNER}
	};
	// setMakerStyle of the original: FOLDER_STYLE_NONE still defines the box
	// markers — only the margin visibility changes.
	if (style == 5)
		style = 4;
	if (style < 1 || style > 4)
		return;
	for (int i = 0; i < 7; ++i)
		editor.send(SCI_MARKERDEFINE, ids[i], symbols[style - 1][i]);
}

// The full per-editor state of the page, applied to one view. The language is
// the document language of the page — the fold margin visibility depends on it.
// In the port the border width of the original — a window inset of the edit
// view inside the tab — is composed into the editor's inner left/right margins
// together with the text zone padding: the text wrap geometry of the original
// is reproduced exactly, while the strip colour follows the editor background
// instead of the dialog grey (documented divergence, see PORTING.md). The
// distraction free mode replaces the padding part through the same composition.
inline void applyToEditor(ScintillaEditBase &editor, const QSettings &prefs, int language, bool distractionFree, int editViewWidth,
	LineWidthFeedback &feedback)
{
	feedback = LineWidthFeedback{};
	// Fold margin style and visibility.
	const int style = foldStyle(prefs);
	editor.setProperty("nppFoldStyleNone", style == 5);
	defineFoldMarkers(editor, style);
	editor.send(SCI_SETMARGINWIDTHN, NppFolding::margin, NppFolding::visibleWidth(editor, language));

	// Line number and bookmark margins.
	updateLineNumberWidth(editor, prefs, feedback);
	const bool bookmarks = prefs.value(QLatin1String(bookmarkMarginKey), true).toBool();
	editor.send(SCI_SETMARGINWIDTHN, NppBookmarks::margin, bookmarks ? scaled(editor, 16) : 0);

	// Change history: the flags stick to the document, the margin width per view.
	// The effective flags are applied to every view of every document — the
	// original broadcast hits both edit views unconditionally, and the stop
	// flag (already set by the toggle or the startup state) only blocks
	// re-enabling through chEffectiveFlags, never the disable itself.
	const long flags = chEffectiveFlags(prefs);
	if (editor.send(SCI_GETCHANGEHISTORY, 0, 0) != flags)
		editor.send(SCI_SETCHANGEHISTORY, flags, 0);
	// The margin visibility of the original showChangeHistoryMargin: applied
	// only together with the flags — a deferred re-enable never re-shows it.
	editor.send(SCI_SETMARGINWIDTHN, NppChangeHistory::margin,
		chSession().appliedMargin && !chSession().stopUntilRestart ? scaled(editor, 9) : 0);

	// Vertical edge columns.
	applyVerticalEdge(editor, prefs);

	// Border width + text zone padding composed into the inner margins; in
	// distraction free the padding part is the divided width of the original.
	const int border = borderWidth(prefs);
	int left = paddingLeft(prefs);
	int right = paddingRight(prefs);
	if (distractionFree)
		left = right = distractionFreePadding(prefs, editViewWidth);
	editor.send(SCI_SETMARGINLEFT, 0, border + left);
	editor.send(SCI_SETMARGINRIGHT, 0, border + right);

	// No edge drops the border frame of the editor widget: the WS_BORDER edge
	// of the original does not consume client space, so the port paints the
	// one-pixel frame over the outermost surface pixel in paintEvent instead
	// of using a QFrame (which would shift the whole text geometry).
	editor.setProperty("nppBorderEdge", prefs.value(QLatin1String(showBorderEdgeKey), true).toBool());
	editor.viewport()->update();
}
}

namespace NppMargins
{
// The Change History checkbox logic of MarginsBorderEdgeSubDlg::run_dlgProc:
// enabling from a fully disabled state is deferred to the next session with a
// one-time warning — the live edition log is gone for good once disabled —
// everything else applies at once through the ENABLECHANGEHISTORY broadcast.
// Returns true when the change applies live.
inline bool chToggle(QSettings &prefs, bool marginBox, bool checked, QWidget *parent)
{
	auto &session = chSession();
	const bool otherEnabled = marginBox ? chIndicatorEnabled(prefs) : chMarginEnabled(prefs);
	if (checked && !otherEnabled)
	{
		if (!session.warningGiven)
		{
			session.warningGiven = true;
			const QString title = NppUiLanguage::message("ChangeHistoryEnabledWarning", "title",
				QStringLiteral("Кусьпад++ needs to be relaunched"));
			const QString text = NppUiLanguage::message("ChangeHistoryEnabledWarning", "message",
				QStringLiteral("You have to restart Кусьпад++ to enable Change History."));
			QMessageBox::information(parent, title, text);
		}
		if (marginBox)
			session.margin = true;
		else
			session.indicator = true;
		prefs.setValue(QLatin1String(changeHistoryKey), marginBox ? 1 : 2);
		return false;
	}
	if (marginBox)
		session.margin = checked;
	else
		session.indicator = checked;
	session.appliedMargin = session.margin;
	session.appliedIndicator = session.indicator;
	const bool margin = session.margin;
	const bool indicator = session.indicator;
	const int next = !margin && !indicator ? 0 : margin && indicator ? 3 : marginBox ? 2 : 1;
	prefs.setValue(QLatin1String(changeHistoryKey), next);
	// The broadcast of the original sets stopActionUntilNextSession the moment
	// the applied combination is fully disabled — once per session, exactly
	// here and never inside the per-editor application.
	if (next == 0)
		chSession().stopUntilRestart = true;
	return true;
}

inline QString caption(int id)
{
	return NppUiLanguage::dialog("Preference/MarginsBorderEdge", id);
}

// IDD_PREFERENCE_SUB_MARGING_BORDER_EDGE. applyAll broadcasts every change to
// all open editors of both views exactly like the parented NPPM_INTERNAL
// messages of the original dialog.
inline QWidget *page(QWidget *parent, QSettings &prefs, const std::function<void()> &applyAll)
{
	beginSession(prefs);
	auto *widget = new QWidget(parent);
	auto *columns = new QHBoxLayout(widget);
	auto *left = new QVBoxLayout;
	auto *middle = new QVBoxLayout;
	auto *right = new QVBoxLayout;

	// --- Fold Margin Style group ---
	auto *foldBox = new QGroupBox(caption(IDC_FMS_GB_STATIC), widget);
	foldBox->setAlignment(Qt::AlignHCenter);
	auto *foldLayout = new QVBoxLayout(foldBox);
	const int currentStyle = foldStyle(prefs);
	const auto foldRadio = [&](int id, int style, const char *name) {
		auto *radio = new QRadioButton(caption(id), foldBox);
		radio->setObjectName(QString::fromLatin1(name));
		radio->setChecked(currentStyle == style);
		QObject::connect(radio, &QRadioButton::toggled, widget, [&prefs, applyAll, style](bool on) {
			if (!on)
				return;
			prefs.setValue(QLatin1String(foldStyleKey), style);
			applyAll();
		});
		foldLayout->addWidget(radio);
		return radio;
	};
	foldRadio(IDC_RADIO_SIMPLE, 1, "foldStyleSimple");
	foldRadio(IDC_RADIO_ARROW, 2, "foldStyleArrow");
	foldRadio(IDC_RADIO_CIRCLE, 3, "foldStyleCircle");
	foldRadio(IDC_RADIO_BOX, 4, "foldStyleBox");
	foldRadio(IDC_RADIO_FOLDMARGENONE, 5, "foldStyleNone");
	left->addWidget(foldBox);

	// --- Border Width group: slider 0..30 with the value echo and No edge ---
	auto *borderBox = new QGroupBox(caption(IDC_BORDERWIDTH_STATIC), widget);
	borderBox->setAlignment(Qt::AlignHCenter);
	auto *borderLayout = new QVBoxLayout(borderBox);
	auto *borderRow = new QHBoxLayout;
	auto *borderSlider = new QSlider(Qt::Horizontal, borderBox);
	borderSlider->setObjectName(QStringLiteral("borderWidthSlider"));
	borderSlider->setRange(0, sliderLargest);
	borderSlider->setPageStep(1);
	borderSlider->setValue(borderWidth(prefs));
	auto *borderDisplay = new QLabel(QString::number(borderWidth(prefs)), borderBox);
	borderDisplay->setObjectName(QStringLiteral("borderWidthDisplay"));
	borderRow->addWidget(borderSlider);
	borderRow->addWidget(borderDisplay);
	borderLayout->addLayout(borderRow);
	auto *noEdge = new QCheckBox(caption(IDC_CHECK_NOEDGE), borderBox);
	noEdge->setObjectName(QStringLiteral("noEdge"));
	noEdge->setChecked(!prefs.value(QLatin1String(showBorderEdgeKey), true).toBool());
	borderLayout->addWidget(noEdge);
	QObject::connect(borderSlider, &QSlider::valueChanged, widget, [&prefs, applyAll, borderDisplay](int value) {
		prefs.setValue(QLatin1String(borderWidthKey), value);
		borderDisplay->setText(QString::number(value));
		applyAll();
	});
	QObject::connect(noEdge, &QCheckBox::toggled, widget, [&prefs, applyAll](bool on) {
		prefs.setValue(QLatin1String(showBorderEdgeKey), !on);
		applyAll();
	});
	left->addWidget(borderBox);
	left->addStretch();
	columns->addLayout(left);

	// --- Vertical Edge Settings group ---
	auto *edgeBox = new QGroupBox(caption(IDC_VES_GB_STATIC), widget);
	edgeBox->setAlignment(Qt::AlignHCenter);
	auto *edgeLayout = new QVBoxLayout(edgeBox);
	auto *tip = new QLabel(QStringLiteral("(?)"), edgeBox);
	tip->setObjectName(QStringLiteral("verticalEdgeTip"));
	tip->setToolTip(NppUiLanguage::misc("verticalEdge-tip",
		QStringLiteral("Add your column marker by indicating its position with a decimal number. You can define several column markers by using white space to separate the different numbers.")));
	edgeLayout->addWidget(tip, 0, Qt::AlignHCenter);
	auto *edgeEdit = new QPlainTextEdit(edgeBox);
	edgeEdit->setObjectName(QStringLiteral("verticalEdgeColumns"));
	edgeEdit->setMaximumHeight(44);
	QString initial;
	for (const int column : edgeColumns(prefs))
		initial += QString::number(column) + QLatin1Char(' ');
	edgeEdit->setPlainText(initial);
	edgeLayout->addWidget(edgeEdit);
	auto *bgMode = new QCheckBox(caption(IDC_CHECK_EDGEBGMODE), edgeBox);
	bgMode->setObjectName(QStringLiteral("edgeBackgroundMode"));
	edgeLayout->addWidget(bgMode);
	{
		QList<int> columns;
		const bool valid = parseEdgeColumns(edgeEdit->toPlainText(), columns);
		bgMode->setEnabled(valid && columns.size() == 1);
		bgMode->setChecked(valid && columns.size() == 1 && prefs.value(QLatin1String(edgeBgModeKey), false).toBool());
	}
	QObject::connect(edgeEdit, &QPlainTextEdit::textChanged, widget, [&prefs, applyAll, edgeEdit, bgMode] {
		QList<int> columns;
		if (!parseEdgeColumns(edgeEdit->toPlainText(), columns))
			return; // Invalid input stays in the edit unapplied, like the original.
		prefs.setValue(QLatin1String(edgeColumnsKey), edgeEdit->toPlainText());
		const bool single = columns.size() == 1;
		bgMode->setEnabled(single);
		if (!single && bgMode->isChecked())
		{
			bgMode->setChecked(false);
			prefs.setValue(QLatin1String(edgeBgModeKey), false);
		}
		applyAll();
	});
	QObject::connect(bgMode, &QCheckBox::toggled, widget, [&prefs, applyAll](bool on) {
		prefs.setValue(QLatin1String(edgeBgModeKey), on);
		applyAll();
	});
	middle->addWidget(edgeBox);

	// --- Change History group ---
	auto *chBox = new QGroupBox(caption(IDC_GB_CHANGHISTORY), widget);
	chBox->setAlignment(Qt::AlignHCenter);
	auto *chLayout = new QVBoxLayout(chBox);
	auto *chMargin = new QCheckBox(caption(IDC_CHECK_CHANGHISTORYMARGIN), chBox);
	chMargin->setObjectName(QStringLiteral("changeHistoryMargin"));
	chMargin->setChecked(chMarginEnabled(prefs));
	auto *chIndicator = new QCheckBox(caption(IDC_CHECK_CHANGHISTORYINDICATOR), chBox);
	chIndicator->setObjectName(QStringLiteral("changeHistoryIndicator"));
	chIndicator->setChecked(chIndicatorEnabled(prefs));
	chLayout->addWidget(chMargin);
	chLayout->addWidget(chIndicator);
	QObject::connect(chMargin, &QCheckBox::toggled, widget, [&prefs, applyAll, widget](bool on) {
		if (chToggle(prefs, true, on, widget))
			applyAll();
	});
	QObject::connect(chIndicator, &QCheckBox::toggled, widget, [&prefs, applyAll, widget](bool on) {
		if (chToggle(prefs, false, on, widget))
			applyAll();
	});
	middle->addWidget(chBox);
	middle->addStretch();
	columns->addLayout(middle);

	// --- Line Number group ---
	auto *lineBox = new QGroupBox(caption(IDC_LINENUMBERMARGE_GB_STATIC), widget);
	lineBox->setAlignment(Qt::AlignHCenter);
	auto *lineLayout = new QVBoxLayout(lineBox);
	auto *display = new QCheckBox(caption(IDC_CHECK_LINENUMBERMARGE), lineBox);
	display->setObjectName(QStringLiteral("lineNumberMargin"));
	display->setChecked(prefs.value(QLatin1String(lineNumberMarginKey), true).toBool());
	auto *dynamic = new QRadioButton(caption(IDC_RADIO_DYNAMIC), lineBox);
	dynamic->setObjectName(QStringLiteral("lineNumberDynamic"));
	auto *constant = new QRadioButton(caption(IDC_RADIO_CONSTANT), lineBox);
	constant->setObjectName(QStringLiteral("lineNumberConstant"));
	const bool dynamicWidth = prefs.value(QLatin1String(lineNumberDynamicWidthKey), true).toBool();
	dynamic->setChecked(dynamicWidth);
	constant->setChecked(!dynamicWidth);
	dynamic->setEnabled(display->isChecked());
	constant->setEnabled(display->isChecked());
	{
		// The radios indent one level under Display in the original rc.
		auto *indent = new QHBoxLayout;
		indent->addSpacing(16);
		auto *radios = new QVBoxLayout;
		radios->addWidget(dynamic);
		radios->addWidget(constant);
		indent->addLayout(radios);
		lineLayout->addWidget(display);
		lineLayout->addLayout(indent);
	}
	QObject::connect(display, &QCheckBox::toggled, widget, [&prefs, applyAll, dynamic, constant](bool on) {
		prefs.setValue(QLatin1String(lineNumberMarginKey), on);
		dynamic->setEnabled(on);
		constant->setEnabled(on);
		applyAll();
	});
	QObject::connect(dynamic, &QRadioButton::toggled, widget, [&prefs, applyAll](bool on) {
		if (!on)
			return;
		prefs.setValue(QLatin1String(lineNumberDynamicWidthKey), true);
		applyAll();
	});
	QObject::connect(constant, &QRadioButton::toggled, widget, [&prefs, applyAll](bool on) {
		if (!on)
			return;
		prefs.setValue(QLatin1String(lineNumberDynamicWidthKey), false);
		applyAll();
	});
	right->addWidget(lineBox);

	// --- Padding group: left/right 0..30 and the distraction free divisor 3..9 ---
	auto *paddingBox = new QGroupBox(caption(IDC_PADDING_STATIC), widget);
	paddingBox->setAlignment(Qt::AlignHCenter);
	auto *paddingLayout = new QVBoxLayout(paddingBox);
	const auto paddingRow = [&](int id, const char *key, int fallback, int smallest, int largest,
		QLabel **labelOut, const char *sliderName, const char *displayName) {
		auto *row = new QHBoxLayout;
		auto *label = new QLabel(caption(id), paddingBox);
		label->setObjectName(QString::fromLatin1(displayName).append("Static"));
		auto *slider = new QSlider(Qt::Horizontal, paddingBox);
		slider->setObjectName(QString::fromLatin1(sliderName));
		slider->setRange(smallest, largest);
		slider->setPageStep(1);
		const int value = qBound(smallest, prefs.value(QLatin1String(key), fallback).toInt(), largest);
		slider->setValue(value);
		auto *displayValue = new QLabel(QString::number(value), paddingBox);
		displayValue->setObjectName(QString::fromLatin1(displayName));
		row->addWidget(label);
		row->addWidget(slider);
		row->addWidget(displayValue);
		paddingLayout->addLayout(row);
		if (labelOut)
			*labelOut = displayValue;
		QObject::connect(slider, &QSlider::valueChanged, widget, [&prefs, applyAll, key, displayValue](int v) {
			prefs.setValue(QLatin1String(key), v);
			displayValue->setText(QString::number(v));
			applyAll();
		});
	};
	paddingRow(IDC_PADDINGLEFT_STATIC, paddingLeftKey, 0, 0, sliderLargest, nullptr, "paddingLeftSlider", "paddingLeftDisplay");
	paddingRow(IDC_PADDINGRIGHT_STATIC, paddingRightKey, 0, 0, sliderLargest, nullptr, "paddingRightSlider", "paddingRightDisplay");
	paddingRow(IDC_DISTRACTIONFREE_STATIC, distractionFreeDivPartKey, distractionFreeDefault, 3, 9, nullptr, "distractionFreeSlider", "distractionFreeDisplay");
	right->addWidget(paddingBox);

	auto *bookmark = new QCheckBox(caption(IDC_CHECK_BOOKMARKMARGE), widget);
	bookmark->setObjectName(QStringLiteral("bookmarkMargin"));
	bookmark->setChecked(prefs.value(QLatin1String(bookmarkMarginKey), true).toBool());
	QObject::connect(bookmark, &QCheckBox::toggled, widget, [&prefs, applyAll](bool on) {
		prefs.setValue(QLatin1String(bookmarkMarginKey), on);
		applyAll();
	});
	right->addWidget(bookmark);
	right->addStretch();
	columns->addLayout(right);
	return widget;
}
}
