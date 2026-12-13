#pragma once

// Port of the Editing 1 preference page (IDD_PREFERENCE_SUB_EDITING of
// PowerEditor/src/WinControls/Preference/preference.rc) and the behaviour of
// its settings: the caret width/style and blink rate of
// NPPM_INTERNAL_SETCARETWIDTH/NPPM_INTERNAL_SETCARETBLINKRATE, the current line
// indicator modes of NPPM_INTERNAL_HILITECURRENTLINE and
// NPPM_INTERNAL_CARETLINEFRAME, the line wrap indent modes of
// NPPM_INTERNAL_LWDEF/NPPM_INTERNAL_LWALIGN/NPPM_INTERNAL_LWINDENT and the
// smooth-font, virtual-space, scroll-beyond, drag-and-drop and selection
// foreground application of NppBigSwitch.cpp — with the ScintillaViewParams
// and NppGUI defaults of Parameters.h.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSettings>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

#include "../PowerEditor/src/WinControls/Preference/preference_rc.h"
#include "ScintillaEditBase.h"
#include "style-theme.h"
#include "ui-language.h"

namespace NppEditing
{
// NppGUI caret defaults of Parameters.h.
inline constexpr int caretWidthDefault = 1;   // 0-3 line px, 4 Block, 5 Block After
inline constexpr int caretBlinkDefault = 600; // 0 = steady; slider 50..2500, slowest end means 0
inline constexpr int blinkFastest = 50;       // BLINKRATE_FASTEST of preferenceDlg.cpp
inline constexpr int blinkSlowest = 2500;     // BLINKRATE_SLOWEST
// ScintillaViewParams defaults of Parameters.h.
inline constexpr int lineHiliteNone = 0, lineHiliteHilite = 1, lineHiliteFrame = 2;
inline constexpr int lineHiliteDefault = lineHiliteHilite;
inline constexpr int frameSmallest = 1, frameLargest = 6; // CARETLINEFRAME_* of preferenceDlg.cpp
inline constexpr int frameDefault = 1;
inline constexpr int wrapDefaultMode = 0, wrapAligned = 1, wrapIndent = 2;
inline constexpr int lineWrapMethodDefault = wrapAligned; // LINEWRAP_ALIGNED of Parameters.h

inline constexpr auto caretWidthKey = "Editing/caretWidth";
inline constexpr auto caretBlinkRateKey = "Editing/caretBlinkRate";
inline constexpr auto currentLineModeKey = "Editing/currentLineHiliteMode";
inline constexpr auto currentLineFrameWidthKey = "Editing/currentLineFrameWidth";
inline constexpr auto lineWrapMethodKey = "Editing/lineWrapMethod";
inline constexpr auto smoothFontKey = "Editing/smoothFont";
inline constexpr auto virtualSpaceKey = "Editing/virtualSpace";
inline constexpr auto foldToggleableKey = "Editing/foldCmdToggleable";
inline constexpr auto rightClickKeepsKey = "Editing/rightClickKeepsSelection";
// The one key predating the page: style-theme.h honoured it before the page existed.
inline constexpr auto selTextSingleColorKey = "Scintilla/selectedTextForegroundSingleColor";
inline constexpr auto lineCopyCutKey = "Editing/lineCopyCutWithoutSelection";
inline constexpr auto scrollBeyondKey = "Editing/scrollBeyondLastLine";
inline constexpr auto disableAdvScrollKey = "Editing/disableAdvancedScrolling";
inline constexpr auto disableDragDropKey = "Editing/disableSelectedTextDragDrop";
inline constexpr auto wrapByDefaultKey = "Editing/wordWrapByDefault";

inline QString caption(int id)
{
	return NppUiLanguage::dialog("Preference/Scintillas", id);
}

inline int caretWidth(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(caretWidthKey), caretWidthDefault).toInt(), 5);
}

inline int caretBlinkRate(const QSettings &prefs)
{
	const int value = prefs.value(QLatin1String(caretBlinkRateKey), caretBlinkDefault).toInt();
	return value == 0 ? 0 : qBound(blinkFastest, value, blinkSlowest);
}

inline int lineHiliteMode(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(currentLineModeKey), lineHiliteDefault).toInt(), 2);
}

inline int frameWidth(const QSettings &prefs)
{
	return qBound(frameSmallest, prefs.value(QLatin1String(currentLineFrameWidthKey), frameDefault).toInt(), frameLargest);
}

inline int lineWrapMethod(const QSettings &prefs)
{
	return qBound(0, prefs.value(QLatin1String(lineWrapMethodKey), lineWrapMethodDefault).toInt(), 2);
}

inline bool flag(const QSettings &prefs, const char *key, bool fallback)
{
	return prefs.value(QLatin1String(key), fallback).toBool();
}

// The per-editor Scintilla state of the page, applied to one view. Colors of
// the current line highlight come from the active style theme exactly like
// the original "Current line background colour" row of the Style Configurator.
inline void applyToPage(ScintillaEditBase &editor, const QSettings &prefs)
{
	// NPPM_INTERNAL_SETCARETWIDTH of NppBigSwitch.cpp.
	const int width = caretWidth(prefs);
	if (width < 4)
	{
		editor.send(SCI_SETCARETSTYLE, CARETSTYLE_LINE);
		editor.send(SCI_SETCARETWIDTH, width);
	}
	else if (width == 4)
	{
		editor.send(SCI_SETCARETWIDTH, 1);
		editor.send(SCI_SETCARETSTYLE, CARETSTYLE_BLOCK);
	}
	else
	{
		editor.send(SCI_SETCARETWIDTH, 1);
		editor.send(SCI_SETCARETSTYLE, CARETSTYLE_BLOCK | CARETSTYLE_BLOCK_AFTER);
	}
	// NPPM_INTERNAL_SETCARETBLINKRATE.
	editor.send(SCI_SETCARETPERIOD, caretBlinkRate(prefs));
	// NPPM_INTERNAL_HILITECURRENTLINE/NPPM_INTERNAL_CARETLINEFRAME: the caret
	// line is drawn when the element colour is set — a frame when the width is
	// non-zero, a filled background otherwise; none when the colour is reset.
	editor.send(SCI_SETCARETLINEVISIBLEALWAYS, true);
	const int mode = lineHiliteMode(prefs);
	if (mode == lineHiliteNone)
	{
		editor.send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, 0);
		editor.send(SCI_SETCARETLINEFRAME, 0);
	}
	else
	{
		int colour = 0xE8E8FF; // the default theme of stylers.model.xml
		if (const auto *line = NppStyleTheme::Store::instance().global(QStringLiteral("Current line background colour")))
			colour = line->background;
		editor.send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, static_cast<sptr_t>(static_cast<unsigned>(colour) | 0xff000000u));
		editor.send(SCI_SETCARETLINEFRAME, mode == lineHiliteFrame ? frameWidth(prefs) : 0);
	}
	// NPPM_INTERNAL_LWDEF/NPPM_INTERNAL_LWALIGN/NPPM_INTERNAL_LWINDENT.
	const int wrapMode = lineWrapMethod(prefs) == wrapIndent ? SC_WRAPINDENT_INDENT
		: lineWrapMethod(prefs) == wrapAligned ? SC_WRAPINDENT_SAME : SC_WRAPINDENT_FIXED;
	editor.send(SCI_SETWRAPINDENTMODE, wrapMode);
	// NPPM_INTERNAL_SCROLLBEYONDLASTLINE.
	editor.send(SCI_SETENDATLASTLINE, !flag(prefs, scrollBeyondKey, true));
	// NPPM_SETSMOOTHFONT: LCD-optimized maps to the Qt antialiased strategy.
	editor.send(SCI_SETFONTQUALITY, flag(prefs, smoothFontKey, false) ? SC_EFF_QUALITY_LCD_OPTIMIZED : SC_EFF_QUALITY_DEFAULT);
	// NPPM_INTERNAL_VIRTUALSPACE: rectangular selection virtual space stays on
	// unconditionally, like the Editing 2 defaults of the original.
	int virtualSpaceOptions = SCVS_RECTANGULARSELECTION;
	if (flag(prefs, virtualSpaceKey, false))
		virtualSpaceOptions |= SCVS_USERACCESSIBLE | SCVS_NOWRAPLINESTART;
	editor.send(SCI_SETVIRTUALSPACEOPTIONS, virtualSpaceOptions);
	// NPPM_INTERNAL_DISABLESELECTEDTEXTDRAGDROP.
	editor.send(SCI_SETDRAGDROPENABLED, !flag(prefs, disableDragDropKey, false));
	// NPPM_INTERNAL_CHANGESELECTTEXTFORGROUND: the colours themselves are the
	// theme rows applied in style-theme.h; the preference decides between
	// setting the configured foreground and resetting the elements.
	const bool single = flag(prefs, selTextSingleColorKey, false);
	int fore = 0; // black fallback of NppBigSwitch.cpp
	if (const auto *selection = NppStyleTheme::Store::instance().global(QStringLiteral("Selected text colour")))
		fore = selection->foreground;
	for (const int element : {SC_ELEMENT_SELECTION_TEXT, SC_ELEMENT_SELECTION_INACTIVE_TEXT, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT})
	{
		if (single)
			editor.send(SCI_SETELEMENTCOLOUR, element, static_cast<sptr_t>(static_cast<unsigned>(fore) | 0xff000000u));
		else
			editor.send(SCI_RESETELEMENTCOLOUR, element, 0);
	}
}

inline bool lineCopyCutWithoutSelection(const QSettings &prefs)
{
	return flag(prefs, lineCopyCutKey, true);
}

inline bool rightClickKeepsSelection(const QSettings &prefs)
{
	return flag(prefs, rightClickKeepsKey, false);
}

inline bool foldToggleable(const QSettings &prefs)
{
	return flag(prefs, foldToggleableKey, false);
}

inline bool wrapByDefault(const QSettings &prefs)
{
	return flag(prefs, wrapByDefaultKey, false);
}

// IDD_PREFERENCE_SUB_EDITING: the left column of the rc carries the Current
// Line Indicator, Caret Settings and Line Wrap groups, the right column the
// ten checkboxes. Every control applies immediately like the WM_COMMAND and
// WM_HSCROLL handlers of EditingSubDlg::run_dlgProc; the blink slider at the
// slowest end stores 0, the frame-width row is enabled in Frame mode only.
inline QWidget *page(QWidget *parent, QSettings &prefs, const std::function<void()> &applyAll)
{
	auto *widget = new QWidget(parent);
	auto *columns = new QHBoxLayout(widget);
	auto *left = new QVBoxLayout;
	const auto persist = [&prefs, applyAll](const char *key) {
		return [&prefs, key, applyAll](bool checked) {
			prefs.setValue(QLatin1String(key), checked);
			applyAll();
		};
	};

	// --- Current Line Indicator group ---
	auto *clmBox = new QGroupBox(caption(IDC_CURRENTLINEMARK_STATIC), widget);
	clmBox->setAlignment(Qt::AlignHCenter);
	auto *clmLayout = new QVBoxLayout(clmBox);
	auto *clmNone = new QRadioButton(caption(IDC_RADIO_CLM_NONE), clmBox);
	clmNone->setObjectName(QStringLiteral("currentLineNone"));
	auto *clmHilite = new QRadioButton(caption(IDC_RADIO_CLM_HILITE), clmBox);
	clmHilite->setObjectName(QStringLiteral("currentLineHilite"));
	auto *clmFrame = new QRadioButton(caption(IDC_RADIO_CLM_FRAME), clmBox);
	clmFrame->setObjectName(QStringLiteral("currentLineFrame"));
	clmLayout->addWidget(clmNone);
	clmLayout->addWidget(clmHilite);
	clmLayout->addWidget(clmFrame);
	auto *frameRow = new QHBoxLayout;
	auto *frameLabel = new QLabel(caption(IDC_CARETLINEFRAME_WIDTH_STATIC), clmBox);
	frameLabel->setObjectName(QStringLiteral("frameWidthStatic"));
	auto *frameSlider = new QSlider(Qt::Horizontal, clmBox);
	frameSlider->setObjectName(QStringLiteral("frameWidthSlider"));
	frameSlider->setRange(frameSmallest, frameLargest);
	frameSlider->setPageStep(1); // CARETLINEFRAME_INTERVAL
	frameSlider->setValue(frameWidth(prefs));
	auto *frameDisplay = new QLabel(QString::number(frameWidth(prefs)), clmBox);
	frameDisplay->setObjectName(QStringLiteral("frameWidthDisplay"));
	frameRow->addWidget(frameLabel);
	frameRow->addWidget(frameSlider);
	frameRow->addWidget(frameDisplay);
	clmLayout->addLayout(frameRow);
	for (auto *radio : {clmNone, clmHilite, clmFrame})
		QObject::connect(radio, &QRadioButton::toggled, widget, [&prefs, applyAll, radio, clmNone, clmFrame, frameSlider](bool checked) {
			if (!checked)
				return;
			const int mode = radio == clmNone ? lineHiliteNone : radio == clmFrame ? lineHiliteFrame : lineHiliteHilite;
			prefs.setValue(QLatin1String(currentLineModeKey), mode);
			frameSlider->setEnabled(mode == lineHiliteFrame);
			applyAll();
		});
	QObject::connect(frameSlider, &QSlider::valueChanged, widget, [&prefs, applyAll, frameDisplay](int value) {
		prefs.setValue(QLatin1String(currentLineFrameWidthKey), value);
		frameDisplay->setText(QString::number(value));
		applyAll();
	});
	switch (lineHiliteMode(prefs))
	{
		case lineHiliteNone: clmNone->setChecked(true); break;
		case lineHiliteFrame: clmFrame->setChecked(true); break;
		default: clmHilite->setChecked(true); break;
	}
	frameSlider->setEnabled(lineHiliteMode(prefs) == lineHiliteFrame);
	left->addWidget(clmBox);

	// --- Caret Settings group ---
	auto *caretBox = new QGroupBox(caption(IDC_CARETSETTING_STATIC), widget);
	caretBox->setAlignment(Qt::AlignHCenter);
	auto *caretLayout = new QVBoxLayout(caretBox);
	auto *widthRow = new QHBoxLayout;
	auto *widthLabel = new QLabel(caption(IDC_WIDTH_STATIC), caretBox);
	widthLabel->setObjectName(QStringLiteral("caretWidthStatic"));
	auto *widthCombo = new QComboBox(caretBox);
	widthCombo->setObjectName(QStringLiteral("caretWidthCombo"));
	// Added programmatically in the original and never localized.
	for (const QString &entry : {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("Block"), QStringLiteral("Block After")})
		widthCombo->addItem(entry);
	widthCombo->setCurrentIndex(caretWidth(prefs));
	widthLabel->setBuddy(widthCombo);
	widthRow->addWidget(widthLabel);
	widthRow->addWidget(widthCombo);
	widthRow->addStretch();
	caretLayout->addLayout(widthRow);
	auto *blinkRow = new QHBoxLayout;
	auto *blinkLabel = new QLabel(caption(IDC_BLINKRATE_STATIC), caretBox);
	blinkLabel->setObjectName(QStringLiteral("blinkRateStatic"));
	auto *fastLabel = new QLabel(caption(IDC_CARETBLINKRATE_F_STATIC), caretBox);
	fastLabel->setObjectName(QStringLiteral("blinkRateFast"));
	auto *blinkSlider = new QSlider(Qt::Horizontal, caretBox);
	blinkSlider->setObjectName(QStringLiteral("caretBlinkRateSlider"));
	blinkSlider->setRange(blinkFastest, blinkSlowest);
	blinkSlider->setPageStep(50); // BLINKRATE_INTERVAL
	blinkSlider->setValue(caretBlinkRate(prefs) == 0 ? blinkSlowest : caretBlinkRate(prefs));
	auto *slowLabel = new QLabel(caption(IDC_CARETBLINKRATE_S_STATIC), caretBox);
	slowLabel->setObjectName(QStringLiteral("blinkRateSlow"));
	blinkRow->addWidget(blinkLabel);
	blinkRow->addWidget(fastLabel);
	blinkRow->addWidget(blinkSlider);
	blinkRow->addWidget(slowLabel);
	caretLayout->addLayout(blinkRow);
	QObject::connect(widthCombo, &QComboBox::currentIndexChanged, widget, [&prefs, applyAll](int index) {
		prefs.setValue(QLatin1String(caretWidthKey), index);
		applyAll();
	});
	QObject::connect(blinkSlider, &QSlider::valueChanged, widget, [&prefs, applyAll](int value) {
		// The slowest slider end is the steady caret: the original stores 0.
		prefs.setValue(QLatin1String(caretBlinkRateKey), value == blinkSlowest ? 0 : value);
		applyAll();
	});
	left->addWidget(caretBox);

	// --- Line Wrap group ---
	auto *wrapBox = new QGroupBox(caption(IDC_LW_GB_STATIC), widget);
	wrapBox->setAlignment(Qt::AlignHCenter);
	auto *wrapLayout = new QVBoxLayout(wrapBox);
	auto *wrapDef = new QRadioButton(caption(IDC_RADIO_LWDEF), wrapBox);
	wrapDef->setObjectName(QStringLiteral("lineWrapDefault"));
	auto *wrapAlign = new QRadioButton(caption(IDC_RADIO_LWALIGN), wrapBox);
	wrapAlign->setObjectName(QStringLiteral("lineWrapAligned"));
	auto *wrapIndentRadio = new QRadioButton(caption(IDC_RADIO_LWINDENT), wrapBox);
	wrapIndentRadio->setObjectName(QStringLiteral("lineWrapIndent"));
	wrapLayout->addWidget(wrapDef);
	wrapLayout->addWidget(wrapAlign);
	wrapLayout->addWidget(wrapIndentRadio);
	for (auto *radio : {wrapDef, wrapAlign, wrapIndentRadio})
		QObject::connect(radio, &QRadioButton::toggled, widget, [&prefs, applyAll, radio, wrapDef, wrapIndentRadio](bool checked) {
			if (!checked)
				return;
			prefs.setValue(QLatin1String(lineWrapMethodKey), radio == wrapDef ? wrapDefaultMode : radio == wrapIndentRadio ? wrapIndent : wrapAligned);
			applyAll();
		});
	switch (lineWrapMethod(prefs))
	{
		case wrapDefaultMode: wrapDef->setChecked(true); break;
		case wrapIndent: wrapIndentRadio->setChecked(true); break;
		default: wrapAlign->setChecked(true); break;
	}
	left->addWidget(wrapBox);
	left->addStretch();
	columns->addLayout(left);

	// --- The ten checkboxes of the right column, in rc order ---
	auto *right = new QVBoxLayout;
	const auto checkbox = [&](int id, const char *key, bool fallback, const char *name) {
		auto *box = new QCheckBox(caption(id), widget);
		box->setObjectName(QString::fromLatin1(name));
		box->setChecked(flag(prefs, key, fallback));
		QObject::connect(box, &QCheckBox::toggled, widget, persist(key));
		right->addWidget(box);
		return box;
	};
	checkbox(IDC_CHECK_SMOOTHFONT, smoothFontKey, false, "smoothFont");
	checkbox(IDC_CHECK_VIRTUALSPACE, virtualSpaceKey, false, "virtualSpace");
	checkbox(IDC_CHECK_FOLDINGTOGGLE, foldToggleableKey, false, "foldingToggle");
	checkbox(IDC_CHECK_RIGHTCLICKKEEPSSELECTION, rightClickKeepsKey, false, "rightClickKeepsSelection");
	checkbox(IDC_CHECK_LINECUTCOPYWITHOUTSELECTION, lineCopyCutKey, true, "lineCopyCutWithoutSelection");
	checkbox(IDC_CHECK_SELECTEDTEXTSINGLECOLOR, selTextSingleColorKey, false, "selectedTextSingleColor");
	checkbox(IDC_CHECK_SCROLLBEYONDLASTLINE, scrollBeyondKey, true, "scrollBeyondLastLine");
	checkbox(IDC_CHECK_DISABLEADVANCEDSCROLL, disableAdvScrollKey, false, "disableAdvancedScrolling");
	checkbox(IDC_CHECK_DISABLESELECTEDTEXTDRAGDROP, disableDragDropKey, false, "disableSelectedTextDragDrop");
	checkbox(IDC_CHECK_WORDWRAPBYDEFAULT, wrapByDefaultKey, false, "wordWrapByDefault");
	right->addStretch();
	columns->addLayout(right);
	return widget;
}
}
