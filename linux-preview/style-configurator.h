#pragma once

#include <algorithm>
#include <functional>

#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSet>
#include <QFileDialog>
#include <QFontComboBox>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QLockFile>
#include <QPushButton>
#include <QSlider>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "languages.h"
#include "print-support.h"
#include "style-theme.h"
#include "ui-language.h"

namespace NppStyleConfigurator
{
class ColourButton final : public QPushButton
{
public:
	explicit ColourButton(QWidget *parent = nullptr) : QPushButton(parent)
	{
		connect(this, &QPushButton::clicked, this, [this] {
			const QColor chosen = QColorDialog::getColor(_colour.isValid() ? _colour : Qt::black, this);
			if (chosen.isValid())
				setColour(chosen);
		});
	}

	std::function<void(const QColor &)> colourChanged;

	void setColour(const QColor &colour)
	{
		if (colour == _colour)
			return;
		_colour = colour;
		setText(colour.name().toUpper());
		setStyleSheet(QStringLiteral("background:%1; color:%2").arg(colour.name(), colour.lightness() < 128 ? QStringLiteral("white") : QStringLiteral("black")));
		if (colourChanged)
			colourChanged(colour);
	}

	QColor colour() const { return _colour; }


private:
	QColor _colour;
};

inline QDomElement findLexer(QDomDocument &document, const QString &name)
{
	// wcscmp of the original getLexerStylerByName: lexer identity is EXACT.
	// "CPP" is a different lexer from "cpp" — casefolding here once made a
	// foreign case-variant row absorb the real language's edits and colours.
	const auto root = document.documentElement();
	const auto group = root.firstChildElement(QStringLiteral("LexerStyles"));
	for (auto lexer = group.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
		if (lexer.attribute(QStringLiteral("name")) == name)
			return lexer;
	return {};
}

inline QDomElement findStyleElement(QDomDocument &document, bool global, const QString &lexerName, const QString &styleName)
{
	const auto parent = global ? document.documentElement().firstChildElement(QStringLiteral("GlobalStyles")) : findLexer(document, lexerName);
	const auto tag = global ? QStringLiteral("WidgetStyle") : QStringLiteral("WordsStyle");
	for (auto element = parent.firstChildElement(tag); !element.isNull(); element = element.nextSiblingElement(tag))
		if (element.attribute(QStringLiteral("name")) == styleName)
			return element;
	return {};
}

class Dialog final : public QDialog
{
public:
	using Apply = std::function<void()>;

	Dialog(QWidget *parent, Apply apply, const QString &preselectGlobalStyle = QString()) : QDialog(parent), _apply(std::move(apply)), _preselectGlobalStyle(preselectGlobalStyle)
	{
		setObjectName(QStringLiteral("styleConfigurator"));
		setWindowTitle(NppUiLanguage::attribute("StyleConfig", "title", QStringLiteral("Style Configurator")));
		auto &store = NppStyleTheme::Store::instance();
		_originalPath = store.active.path;
		_originalName = store.active.name;
		_originalXml = store.active.document.toString(2).toUtf8();
		_working = store.active.document;
		if (_working.isNull() && store.active.valid)
			_working.setContent(_originalXml);

		// All visible content lives inside ONE inner widget: the uniform-fade
		// translucency of the non-xcb path is a QGraphicsOpacityEffect on
		// exactly this container — measured proof: the effect's source
		// capture includes every descendant and the backingstore alpha comes
		// out uniform at the slider's byte value, which a top-level effect
		// never achieves (children repaint past it). autoFillBackground gives
		// the container its opaque window colour inside the otherwise
		// transparent top-level window, so no custom paintEvent fill exists.
		auto *hostLayout = new QVBoxLayout(this);
		hostLayout->setContentsMargins(0, 0, 0, 0);
		hostLayout->setSpacing(0);
		_content = new QWidget(this);
		_content->setObjectName(QStringLiteral("styleConfiguratorContent"));
		_content->setAutoFillBackground(true);
		hostLayout->addWidget(_content);
		auto *layout = new QVBoxLayout(_content);
		auto *themeRow = new QGridLayout;
		auto *themeLabel = new QLabel(NppUiLanguage::dialog("StyleConfig", 2306, QStringLiteral("Select theme:")), _content);
		_theme = new QComboBox(_content);
		_theme->setObjectName(QStringLiteral("themeSelect"));
		themeLabel->setBuddy(_theme);
		themeRow->addWidget(themeLabel, 0, 0);
		themeRow->addWidget(_theme, 0, 1);
		layout->addLayout(themeRow);

		auto *split = new QGridLayout;
		layout->addLayout(split, 1);
		auto *languageLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2225, QStringLiteral("Language:")), _content);
		_languages = new QComboBox(_content);
		_languages->setObjectName(QStringLiteral("languageSelect"));
		languageLabel->setBuddy(_languages);
		split->addWidget(languageLabel, 0, 0);
		split->addWidget(_languages, 1, 0);
		auto *styleLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2211, QStringLiteral("Style:")), _content);
		_styles = new QListWidget(_content);
		_styles->setObjectName(QStringLiteral("styleList"));
		styleLabel->setBuddy(_styles);
		split->addWidget(styleLabel, 0, 1);
		split->addWidget(_styles, 1, 1);

		auto *colourGroup = new QGroupBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2212, QStringLiteral("Color Style")), _content);
		auto *colours = new QGridLayout(colourGroup);
		_fgEnable = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2206, QStringLiteral("Foreground color")), colourGroup);
		_fgEnable->setObjectName(QStringLiteral("foregroundEnabled"));
		_bgEnable = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2207, QStringLiteral("Background color")), colourGroup);
		_bgEnable->setObjectName(QStringLiteral("backgroundEnabled"));
		_fg = new ColourButton(colourGroup);
		_fg->setObjectName(QStringLiteral("foregroundColor"));
		_bg = new ColourButton(colourGroup);
		_bg->setObjectName(QStringLiteral("backgroundColor"));
		colours->addWidget(_fgEnable, 0, 0);
		colours->addWidget(_fg, 0, 1);
		colours->addWidget(_bgEnable, 1, 0);
		colours->addWidget(_bg, 1, 1);
		layout->addWidget(colourGroup);

		auto *fontGroup = new QGroupBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2213, QStringLiteral("Font Style")), _content);
		auto *fonts = new QGridLayout(fontGroup);
		auto *fontNameLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2208, QStringLiteral("Font name:")), fontGroup);
		_fontName = new QFontComboBox(fontGroup);
		_fontName->setObjectName(QStringLiteral("fontName"));
		// IDC_FONT_COMBO is CBS_DROPDOWNLIST: a choice from the list only.
		// Fonts the opened XML names but the host lacks are inserted as
		// temporary items when the row is shown, so they survive untouched.
		_fontName->setEditable(false);
		fontNameLabel->setBuddy(_fontName);
		auto *fontSizeLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2209, QStringLiteral("Font size:")), fontGroup);
		_fontSize = new QComboBox(fontGroup);
		_fontSize->setObjectName(QStringLiteral("fontSize"));
		// IDC_FONTSIZE_COMBO is CBS_DROPDOWNLIST as well. The leading empty
		// item is the deliberate inheritance choice; sizes outside the stock
		// list arrive as temporary items exactly like unknown fonts.
		_fontSize->setEditable(false);
		_fontSize->addItem(QString(), 0);
		for (int size : {5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28})
			_fontSize->addItem(QString::number(size), size);
		fontSizeLabel->setBuddy(_fontSize);
		_bold = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2204, QStringLiteral("Bold")), fontGroup);
		_bold->setObjectName(QStringLiteral("bold"));
		_italic = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2205, QStringLiteral("Italic")), fontGroup);
		_italic->setObjectName(QStringLiteral("italic"));
		_underline = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", 2218, QStringLiteral("Underline")), fontGroup);
		_underline->setObjectName(QStringLiteral("underline"));
		fonts->addWidget(fontNameLabel, 0, 0);
		fonts->addWidget(_fontName, 0, 1, 1, 3);
		fonts->addWidget(fontSizeLabel, 1, 0);
		fonts->addWidget(_fontSize, 1, 1);
		fonts->addWidget(_bold, 1, 2);
		fonts->addWidget(_italic, 2, 2);
		fonts->addWidget(_underline, 2, 3);
		layout->addWidget(fontGroup);

		// The Global override group of the original dialog (WordStyleDlg.rc):
		// seven independent force checkboxes plus the "What is Global
		// override?" help link. Like the original they exist only for the one
		// style row they belong to — visibility follows the list selection.
		_overrideBox = new QWidget(_content);
		_overrideBox->setObjectName(QStringLiteral("overrideBox"));
		auto *overrideGrid = new QGridLayout(_overrideBox);
		overrideGrid->setContentsMargins(0, 0, 0, 0);
		const auto forceCheckbox = [this](int id, const QString &fallback, const char *objectName) {
			auto *box = new QCheckBox(NppUiLanguage::dialog("StyleConfig/SubDialog", id, fallback), _overrideBox);
			box->setObjectName(QString::fromLatin1(objectName));
			return box;
		};
		_overrideFg = forceCheckbox(2226, QStringLiteral("Force foreground color for all styles"), "overrideForceForeground");
		_overrideBg = forceCheckbox(2227, QStringLiteral("Force background color for all styles"), "overrideForceBackground");
		_overrideFont = forceCheckbox(2228, QStringLiteral("Force font choice for all styles"), "overrideForceFont");
		_overrideFontSize = forceCheckbox(2229, QStringLiteral("Force font size choice for all styles"), "overrideForceFontSize");
		_overrideBold = forceCheckbox(2230, QStringLiteral("Force bold choice for all styles"), "overrideForceBold");
		_overrideItalic = forceCheckbox(2231, QStringLiteral("Force italic choice for all styles"), "overrideForceItalic");
		_overrideUnderline = forceCheckbox(2232, QStringLiteral("Force underline choice for all styles"), "overrideForceUnderline");
		_whatIsOverride = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2235, QStringLiteral("What is Global override?")), _overrideBox);
		_whatIsOverride->setObjectName(QStringLiteral("whatIsGlobalOverride"));
		// The original link carries no action — its whole behaviour is the
		// hover tooltip with the global-override-tip string of nativeLang.
		_whatIsOverride->setToolTip(NppUiLanguage::misc("global-override-tip",
			QString::fromUtf8("Enabling \u201CGlobal override\u201D here will override that parameter in all language styles. "
				"What you probably really want is to use the \u201CDefault Style\u201D settings instead")));
		_whatIsOverride->setCursor(Qt::PointingHandCursor);
		overrideGrid->addWidget(_overrideFg, 0, 0);
		overrideGrid->addWidget(_overrideFont, 0, 1);
		overrideGrid->addWidget(_overrideBg, 1, 0);
		overrideGrid->addWidget(_overrideFontSize, 1, 1);
		overrideGrid->addWidget(_whatIsOverride, 2, 0);
		overrideGrid->addWidget(_overrideBold, 2, 1);
		overrideGrid->addWidget(_overrideItalic, 3, 1);
		overrideGrid->addWidget(_overrideUnderline, 4, 1);
		overrideGrid->setColumnStretch(0, 1);
		overrideGrid->setColumnStretch(1, 1);
		layout->addWidget(_overrideBox);
		_overrideBox->hide();

		// The extension row of the original dialog: default extensions are
		// read-only, the user list is the editable ext attribute of the
		// LexerType — both visible only for a real language, never for
		// Global Styles (IDC_DEF_EXT/IDC_USER_EXT show exactly then).
		_extBox = new QWidget(_content);
		_extBox->setObjectName(QStringLiteral("extBox"));
		auto *extGrid = new QGridLayout(_extBox);
		extGrid->setContentsMargins(0, 0, 0, 0);
		auto *defExtLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2214, QStringLiteral("Default ext.:")), _extBox);
		_defExt = new QLineEdit(_extBox);
		_defExt->setObjectName(QStringLiteral("defaultExt"));
		_defExt->setReadOnly(true);
		defExtLabel->setBuddy(_defExt);
		auto *userExtLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2216, QStringLiteral("User ext.:")), _extBox);
		_userExt = new QLineEdit(_extBox);
		_userExt->setObjectName(QStringLiteral("userExt"));
		userExtLabel->setBuddy(_userExt);
		extGrid->addWidget(defExtLabel, 0, 0);
		extGrid->addWidget(_defExt, 0, 1);
		extGrid->addWidget(new QLabel(QStringLiteral("+"), _extBox), 0, 2);
		extGrid->addWidget(userExtLabel, 0, 3);
		extGrid->addWidget(_userExt, 0, 4);
		extGrid->setColumnStretch(1, 1);
		extGrid->setColumnStretch(4, 1);
		layout->addWidget(_extBox);
		_extBox->hide();

		// The keyword row: default list read-only from the immutable language
		// table, user keywords editable as the WordsStyle element text — both
		// visible only for a style row carrying a keywordClass.
		_keywordsBox = new QWidget(_content);
		_keywordsBox->setObjectName(QStringLiteral("keywordsBox"));
		auto *keywordsGrid = new QGridLayout(_keywordsBox);
		keywordsGrid->setContentsMargins(0, 0, 0, 0);
		auto *defKeywordsLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2219, QStringLiteral("Default keywords")), _keywordsBox);
		_defKeywords = new QLineEdit(_keywordsBox);
		_defKeywords->setObjectName(QStringLiteral("defaultKeywords"));
		_defKeywords->setReadOnly(true);
		defKeywordsLabel->setBuddy(_defKeywords);
		auto *userKeywordsLabel = new QLabel(NppUiLanguage::dialog("StyleConfig/SubDialog", 2221, QStringLiteral("User-defined keywords")), _keywordsBox);
		_userKeywords = new QLineEdit(_keywordsBox);
		_userKeywords->setObjectName(QStringLiteral("userKeywords"));
		userKeywordsLabel->setBuddy(_userKeywords);
		keywordsGrid->addWidget(defKeywordsLabel, 0, 0);
		keywordsGrid->addWidget(_defKeywords, 0, 1);
		keywordsGrid->addWidget(new QLabel(QStringLiteral("+"), _keywordsBox), 0, 2);
		keywordsGrid->addWidget(userKeywordsLabel, 0, 3);
		keywordsGrid->addWidget(_userKeywords, 0, 4);
		keywordsGrid->setColumnStretch(1, 1);
		keywordsGrid->setColumnStretch(4, 1);
		layout->addWidget(_keywordsBox);
		_keywordsBox->hide();

		// The transparency row of the original (IDC_SC_TRANSPARENT_CHECK and
		// IDC_SC_PERCENTAGE_SLIDER of WordStyleDlg.rc): runtime-only
		// translucency of this dialog window — the theme, the profile and the
		// dirty state are never touched, exactly like the Windows layered-
		// window original. The original dialog object lives for the whole
		// application session, so its checkbox and slider survive closing and
		// reopening; the port keeps the same session memory in statics while
		// the dialog itself is constructed per opening. A fresh process
		// always starts opaque.
		auto *transparencyRow = new QHBoxLayout;
		_transparent = new QCheckBox(NppUiLanguage::dialog("StyleConfig", 2303, QStringLiteral("Transparency")), _content);
		_transparent->setObjectName(QStringLiteral("transparencyEnabled"));
		_opacity = new QSlider(Qt::Horizontal, _content);
		_opacity->setObjectName(QStringLiteral("transparencyPercent"));
		// TBM_SETRANGE(20, 200)/TBM_SETPOS 150 of the original create(): the
		// value is passed verbatim as the layered-window alpha byte.
		_opacity->setRange(20, 200);
		_opacity->setValue(sessionPercent);
		_opacity->setAccessibleName(NppUiLanguage::plainCaption(_transparent->text()));
		_opacity->setToolTip(_transparent->text());
		transparencyRow->addWidget(_transparent);
		transparencyRow->addWidget(_opacity, 1);
		layout->addLayout(transparencyRow);

		auto *buttons = new QDialogButtonBox(_content);
		_save = buttons->addButton(NppUiLanguage::dialog("StyleConfig", 2301, QStringLiteral("Save && Close")), QDialogButtonBox::AcceptRole);
		_save->setObjectName(QStringLiteral("saveClose"));
		_cancel = buttons->addButton(NppUiLanguage::dialog("StyleConfig", 2, QStringLiteral("Cancel")), QDialogButtonBox::RejectRole);
		_cancel->setObjectName(QStringLiteral("cancel"));
		layout->addWidget(buttons);

		for (const auto &entry : store.themes())
			_theme->addItem(entry.first, entry.second);
		int current = 0;
		if (!_originalPath.isEmpty())
			for (int i = 0; i < _theme->count(); ++i)
				if (QFileInfo(_theme->itemData(i).toString()).canonicalFilePath() == QFileInfo(_originalPath).canonicalFilePath())
				{
					current = i;
					break;
				}
		_theme->setCurrentIndex(current);
		_currentThemeIndex = current;
		_currentThemeName = _theme->currentText();

		connect(_theme, &QComboBox::currentIndexChanged, this, [this](int) { switchTheme(); });
		connect(_languages, &QComboBox::currentIndexChanged, this, [this](int) { populateStyles(); });
		connect(_styles, &QListWidget::currentRowChanged, this, [this](int) { showStyle(); });
		connect(_fgEnable, &QCheckBox::toggled, this, [this](bool) { editCurrent(editForeground); });
		connect(_bgEnable, &QCheckBox::toggled, this, [this](bool) { editCurrent(editBackground); });
		_fg->colourChanged = [this](const QColor &) { editCurrent(editForeground); };
		_bg->colourChanged = [this](const QColor &) { editCurrent(editBackground); };
		connect(_fontName, &QComboBox::currentTextChanged, this, [this](const QString &) { editCurrent(editFontName); });
		connect(_fontSize, &QComboBox::currentTextChanged, this, [this](const QString &) { editCurrent(editFontSize); });
		connect(_bold, &QCheckBox::toggled, this, [this](bool) { editCurrent(editFontStyle); });
		connect(_italic, &QCheckBox::toggled, this, [this](bool) { editCurrent(editFontStyle); });
		connect(_underline, &QCheckBox::toggled, this, [this](bool) { editCurrent(editFontStyle); });
		const auto overrideToggled = [this](bool NppStyleTheme::GlobalOverride::*member, bool checked) {
			if (_loading)
				return;
			// The glo object of the original is memory until a real save: the
			// preview never touches the profile, so a concurrent instance, a
			// cancel, a close or a crash can neither see nor destroy anything.
			NppStyleTheme::liveGlobalOverride().*member = checked;
			// notifyDataModified + apply of the original: the change is live
			// in every view at once and counts as dialog modification.
			_dirty = true;
			liveApply();
		};
		connect(_overrideFg, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::fg, checked); });
		connect(_overrideBg, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::bg, checked); });
		connect(_overrideFont, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::font, checked); });
		connect(_overrideFontSize, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::fontSize, checked); });
		connect(_overrideBold, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::bold, checked); });
		connect(_overrideItalic, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::italic, checked); });
		connect(_overrideUnderline, &QCheckBox::toggled, this, [this, overrideToggled](bool checked) { overrideToggled(&NppStyleTheme::GlobalOverride::underline, checked); });
		connect(_save, &QPushButton::clicked, this, [this] { saveAndClose(); });
		connect(_cancel, &QPushButton::clicked, this, [this] { cancel(); });
		// BN_CLICKED of IDC_SC_TRANSPARENT_CHECK plus WM_HSCROLL of the
		// original: both only re-apply the window translucency. Neither is a
		// theme edit — notifyDataModified is deliberately absent, so the
		// dialog is not marked modified and nothing can be written.
		connect(_transparent, &QCheckBox::toggled, this, [this](bool) { updateTransparency(); });
		connect(_opacity, &QSlider::valueChanged, this, [this](int) { updateTransparency(); });
		// Per-pixel translucency must be decided before the window exists:
		// switching WA_TranslucentBackground on an already-realised window
		// recreates the platform surface and can flicker or drop the xdg
		// state. On wayland (and the offscreen test platform) the alpha is
		// carried by the client buffer itself — the compositor blends what
		// the application painted, so the effect is a real render property
		// rather than a compositor hint. On xcb the uniform layered-window
		// effect of the original is what _NET_WM_WINDOW_OPACITY exists for,
		// and KWin composites it; the buffer stays opaque there.
		if (QGuiApplication::platformName() != QStringLiteral("xcb"))
			setAttribute(Qt::WA_TranslucentBackground);
		connect(_userExt, &QLineEdit::textEdited, this, [this](const QString &text) {
			if (_loading)
				return;
			const QString lexerName = _languages->currentData().toString();
			if (lexerName.isEmpty())
				return;
			auto lexer = findLexer(_working, lexerName);
			if (lexer.isNull())
				return;
			// updateExtension of the original: the edit lands in the in-memory
			// lexer at once — files opened during the preview already use it —
			// but apply(NO_VISUAL_CHANGE) restyles nothing, so the active model
			// is patched in place instead of a full liveApply.
			lexer.setAttribute(QStringLiteral("ext"), text);
			NppStyleTheme::Store::instance().active.lexerExts[lexerName] = text;
			_dirty = true;
		});
		connect(_userKeywords, &QLineEdit::textEdited, this, [this](const QString &text) {
			if (_loading)
				return;
			auto element = currentElement();
			if (element.isNull())
				return;
			// updateUserKeywords of the original: the WordsStyle element text
			// IS the user keyword list — replaced wholesale, whitespace exactly
			// as typed, and the change is a GENERAL_CHANGE restyle of every
			// open document at once. The writeback deliberately diverges from
			// upstream where upstream would corrupt mixed content: instead of
			// reusing whatever node happens to sit inside the element, every
			// text-type node is replaced by exactly one fresh text node and
			// comments/foreign child elements are left byte-untouched.
			// Every existing text-type node goes — text AND CDATA, or a saved
			// CDATA payload would silently duplicate the typed list on the
			// next save (the row owes exactly one text payload). Foreign
			// child elements and comments, should a hand-edited XML carry
			// any, are never the keyboard row's victim.
			QList<QDomNode> texts;
			for (auto node = element.firstChild(); !node.isNull(); node = node.nextSibling())
				if (node.isText() || node.isCDATASection())
					texts.append(node);
			for (const auto &node : texts)
				element.removeChild(node);
			if (!text.isEmpty())
				element.appendChild(_working.createTextNode(text));
			_dirty = true;
			liveApply();
		});

		// _gOverride2restored of the original: the flags live in the
		// application configuration, so Cancel owes the profile their exact
		// pre-dialog state even though every toggle applies live.
		_originalOverride = NppStyleTheme::liveGlobalOverride();
		populateLanguages();
		switchTheme(true);
		// NPPM_INTERNAL_CRLFLAUNCHSTYLECONF/NPCLAUNCHSTYLECONF of the original:
		// the dialog opens at Global Styles with the style row preselected.
		if (!_preselectGlobalStyle.isEmpty())
		{
			_languages->setCurrentIndex(0);
			for (int i = 0; i < _styles->count(); ++i)
				if (_styles->item(i)->text() == _preselectGlobalStyle)
				{
					_styles->setCurrentRow(i);
					break;
				}
		}
		_transparent->setChecked(sessionTransparent);
		updateTransparency();
		resize(720, 560);
	}

	QString selectedThemeName() const { return _theme->currentText(); }

private:
	static NppStyleTheme::Theme parse(const QDomDocument &document, const QString &path, const QString &name)
	{
		NppStyleTheme::Theme theme;
		if (NppStyleTheme::parseDocument(document, theme))
		{
			theme.path = path;
			theme.name = name;
		}
		return theme;
	}

	static void showSaveFailure(QWidget *parent, const QString &themeName, const QString &error, NppStyleTheme::Store::SaveFailure failure)
	{
		const auto &store = NppStyleTheme::Store::instance();
		const QString target = store.saveTargetFor(themeName);
		QString text;
		if (failure == NppStyleTheme::Store::SaveFailure::iniRefused)
		{
			// No QSettings here either: this handler runs inside the very
			// window where even a constructor would hollow the shared cache.
			text = NppUiLanguage::port("style.write-ini-message").arg(NppStyleTheme::settingsFilePath(), error);
		}
		else if (failure == NppStyleTheme::Store::SaveFailure::selection)
			text = NppUiLanguage::port("style.write-selection-message").arg(target);
		else if (failure == NppStyleTheme::Store::SaveFailure::conflict)
			text = NppUiLanguage::port("style.write-refusal-message").arg(target);
		else if (failure == NppStyleTheme::Store::SaveFailure::locked)
			text = NppUiLanguage::port("style.write-locked-message").arg(target);
		else
			text = NppUiLanguage::port("style.write-error-message").arg(target, error.isEmpty() ? QStringLiteral("unknown error") : error);
		if (text.isEmpty())
			text = error.isEmpty() ? QStringLiteral("Cannot write the user theme XML.") : error;
		QMessageBox::warning(parent, NppUiLanguage::message("FileLockedWarning", "title", QStringLiteral("Save failed")), text);
	}

	void liveApply()
	{
		auto &store = NppStyleTheme::Store::instance();
		auto theme = parse(_working, _theme->currentData().toString(), _theme->currentText());
		if (!theme.valid)
			return;
		theme.path = _themePath;
		theme.name = _theme->currentText();
		store.replaceActive(theme);
		if (_apply)
			_apply();
	}

	void switchTheme(bool first = false)
	{
		if (_loading)
			return;
		const QString path = _theme->currentData().toString();
		const QString name = _theme->currentText();
		if (!first && _dirty)
		{
			const QString message = NppUiLanguage::message("SwitchUnsavedThemeWarning", "message",
				QStringLiteral("Unsaved changes are about to be discarded!\nDo you want to save your changes before switching themes?"));
			const auto answer = QMessageBox::question(this, _currentThemeName, message, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
			if (answer == QMessageBox::Yes)
			{
				// Same ordering as Save & Close: restyling reads settings, and
				// under a refused ini that read would hollow the shared cache
				// before saveActive ever reaches its preflight.
				QString earlyIniReason;
				if (NppStyleTheme::preflightIniUsable(&earlyIniReason))
					liveApply();
				QString error;
				NppStyleTheme::Store::SaveFailure failure = NppStyleTheme::Store::SaveFailure::none;
				if (!NppStyleTheme::Store::instance().saveActive(_currentThemeName, &error, &failure))
				{
					showSaveFailure(this, _currentThemeName, error, failure);
					{
						const QSignalBlocker block(_theme);
						_theme->setCurrentIndex(_currentThemeIndex);
					}
					return;
				}
			}
		}
		NppStyleTheme::Theme loaded;
		QString actual = path;
		if (name == QString::fromLatin1(NppStyleTheme::defaultThemeName) && !QFileInfo::exists(path))
			actual = NppStyleTheme::Store::instance().installedDefaultPath();
		// Capture before opening the source. The baseline is then the exact
		// user-visible state this instance started from; a replacement racing even
		// the load itself remains a later conflict instead of becoming trusted.
		NppStyleTheme::Store::instance().captureSaveTarget(name);
		if (!NppStyleTheme::loadFile(actual, loaded))
		{
			if (!first)
			{
				const QString message = NppUiLanguage::message("LoadStylersFailed", "message", QStringLiteral("Load \"$STR_REPLACE$\" failed!"));
				QMessageBox::warning(this, NppUiLanguage::message("LoadStylersFailed", "title", QStringLiteral("Load stylers.xml failed")),
					QString(message).replace(QStringLiteral("$STR_REPLACE$"), actual));
				const QSignalBlocker block(_theme);
				_theme->setCurrentIndex(_currentThemeIndex);
			}
			return;
		}
		// The trusted baseline belongs to the user-writable target, not to a
		// read-only installed source. For a bank theme this may be "absent";
		// an externally appearing profile file is then a conflict rather than
		// an overwrite victim.
		QDomDocument copy;
		copy.setContent(loaded.document.toString(2).toUtf8());
		_working = copy;
		_themePath = actual;
		_currentThemeIndex = _theme->currentIndex();
		_currentThemeName = name;
		_dirty = false;
		_loading = true;
		populateLanguages();
		_loading = false;
		// Language-change signals are intentionally suppressed while the new XML
		// is installed. Repopulate explicitly afterwards: otherwise the old
		// theme's style list and checkbox state leak into the newly loaded one.
		populateStyles();
		liveApply();
	}

	void populateLanguages()
	{
		const QString previous = _languages ? _languages->currentData().toString() : QString();
		const bool wasLoading = _loading;
		_loading = true;
		_languages->clear();
		_languages->addItem(QStringLiteral("Global Styles"), QString());
		struct LanguageRow { QString description, name; };
		QList<LanguageRow> rows;
		const auto root = _working.documentElement().firstChildElement(QStringLiteral("LexerStyles"));
		QSet<QString> seenLexers;
		for (auto lexer = root.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
		{
			const QString name = lexer.attribute(QStringLiteral("name"));
			// An empty name is no language at all: the empty data would
			// alias the Global Styles entry and risk writes into global
			// rows. The element itself stays in the XML untouched.
			if (name.isEmpty())
				continue;
			// Exact-name duplicates collapse to their first occurrence —
			// the single row findLexer will edit and parseDocument will
			// model — while case variants are different lexers entirely
			// (wcscmp identity of the original) and keep their own listing.
			// Shadowed exact duplicates stay in the XML unharmed.
			if (seenLexers.contains(name))
				continue;
			seenLexers.insert(name);
			QString description = lexer.attribute(QStringLiteral("desc"));
			if (description.isEmpty())
				description = name;
			// Never an empty item: a row with neither desc nor name carries
			// nothing addressable at all.
			if (description.isEmpty())
				continue;
			rows.append({description, name});
		}
		// LexerStylerArray::sort upstream orders the friendly descriptions and
		// keeps Search result last; item data remains the XML lexer key.
		std::sort(rows.begin(), rows.end(), [](const LanguageRow &a, const LanguageRow &b) {
			const bool searchA = a.description == QLatin1String("Search result");
			const bool searchB = b.description == QLatin1String("Search result");
			if (searchA != searchB)
				return searchB;
			return QString::compare(a.description, b.description, Qt::CaseSensitive) < 0;
		});
		for (const auto &row : rows)
			_languages->addItem(row.description, row.name);
		const int restore = _languages->findData(previous);
		_languages->setCurrentIndex(restore >= 0 ? restore : 0);
		_loading = wasLoading;
		populateStyles();
	}

	void populateStyles()
	{
		if (_loading)
			return;
		const int previous = _styles->currentRow();
		_loading = true;
		_styles->clear();
		const bool global = _languages->currentData().toString().isEmpty();
		if (global)
		{
			const auto group = _working.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
			int position = 0;
			for (auto element = group.firstChildElement(QStringLiteral("WidgetStyle")); !element.isNull(); element = element.nextSiblingElement(QStringLiteral("WidgetStyle")))
			{
				auto *item = new QListWidgetItem(element.attribute(QStringLiteral("name")), _styles);
				item->setData(Qt::UserRole, true);
				item->setData(Qt::UserRole + 1, position++);
			}
		}
		else
		{
			const auto lexer = findLexer(_working, _languages->currentData().toString());
			int position = 0;
			for (auto element = lexer.firstChildElement(QStringLiteral("WordsStyle")); !element.isNull(); element = element.nextSiblingElement(QStringLiteral("WordsStyle")))
			{
				auto *item = new QListWidgetItem(element.attribute(QStringLiteral("name")), _styles);
				item->setData(Qt::UserRole, false);
				item->setData(Qt::UserRole + 1, position++);
			}
		}
		_loading = false;
		if (_styles->count())
			_styles->setCurrentRow(qBound(0, previous, _styles->count() - 1));
	}

	void showStyle()
	{
		if (_loading || !_styles->currentItem())
			return;
		const auto element = currentElement();
		if (element.isNull())
			return;
		// showGlobalOverrideCtrls of the original: only the one row.
		const bool isOverride = _styles->currentItem()->text() == QLatin1String("Global override");
		_overrideBox->setVisible(isOverride);
		if (isOverride)
		{
			const auto flags = NppStyleTheme::globalOverrideFlags();
			const QSignalBlocker blockers[] = {QSignalBlocker(_overrideFg), QSignalBlocker(_overrideBg), QSignalBlocker(_overrideFont),
				QSignalBlocker(_overrideFontSize), QSignalBlocker(_overrideBold), QSignalBlocker(_overrideItalic), QSignalBlocker(_overrideUnderline)};
			_overrideFg->setChecked(flags.fg);
			_overrideBg->setChecked(flags.bg);
			_overrideFont->setChecked(flags.font);
			_overrideFontSize->setChecked(flags.fontSize);
			_overrideBold->setChecked(flags.bold);
			_overrideItalic->setChecked(flags.italic);
			_overrideUnderline->setChecked(flags.underline);
		}
		NppStyleTheme::XmlStyle value;
		NppStyleTheme::readStyle(value, element);
		_loading = true;
		_fgEnable->setChecked((value.colorStyle & 1) != 0);
		_bgEnable->setChecked((value.colorStyle & 2) != 0);
		if (value.foreground >= 0)
			_fg->setColour(NppPrint::sciColour(value.foreground));
		if (value.background >= 0)
			_bg->setColour(NppPrint::sciColour(value.background));
		const auto selectComboValue = [](QComboBox *combo, const QString &text) {
			// Purge the temporary foreign entries of the previously shown row;
			// the stock items and the inheritance entry are permanent.
			for (int i = combo->count() - 1; i >= 0; --i)
				if (combo->itemData(i, Qt::UserRole + 1).toBool())
					combo->removeItem(i);
			int index = combo->findText(text);
			if (index < 0 && !text.isEmpty())
			{
				// A foreign value of the opened XML: visible, selectable and
				// preserved until the user deliberately picks another entry.
				combo->insertItem(0, text);
				combo->setItemData(0, true, Qt::UserRole + 1);
				index = 0;
			}
			if (index >= 0)
				combo->setCurrentIndex(index);
		};
		selectComboValue(_fontName, value.fontName);
		selectComboValue(_fontSize, value.fontSize > 0 ? QString::number(value.fontSize) : QString());
		const int fontStyle = value.fontStyle >= 0 ? value.fontStyle : 0;
		_bold->setChecked((fontStyle & NppStyleTheme::fontBold) != 0);
		_italic->setChecked((fontStyle & NppStyleTheme::fontItalic) != 0);
		_underline->setChecked((fontStyle & NppStyleTheme::fontUnderline) != 0);
		_fontName->setEnabled(value.fontEnabled);
		_fontSize->setEnabled(value.fontEnabled);
		_bold->setEnabled(value.fontEnabled);
		_italic->setEnabled(value.fontEnabled);
		_underline->setEnabled(value.fontEnabled);

		// setStyleListFromLexer/setVisualStyle of the original: the extension
		// row belongs to the LANGUAGE — visible for every lexer row, hidden
		// for Global Styles — while the keyword row belongs to the STYLE and
		// appears exactly when the row carries a keyword class.
		const QString lexerName = _languages->currentData().toString();
		_extBox->setVisible(!lexerName.isEmpty());
		if (!lexerName.isEmpty())
		{
			QString defaults;
			for (const auto &language : Languages::Detail::definitions)
				if (lexerName == QLatin1String(language.name))
				{
					defaults = QString::fromLatin1(language.extensions);
					break;
				}
			_defExt->setText(defaults);
			_userExt->setText(findLexer(_working, lexerName).attribute(QStringLiteral("ext")));
		}
		const int keywordClass = NppStyleTheme::keywordClassIndex(element.attribute(QStringLiteral("keywordClass")));
		const bool hasKeywords = keywordClass >= 0 && !lexerName.isEmpty();
		_keywordsBox->setVisible(hasKeywords);
		if (hasKeywords)
		{
			QString defaults;
			for (const auto &language : Languages::Detail::definitions)
				if (lexerName == QLatin1String(language.name))
				{
					for (const auto &list : language.keywords.in(Languages::Detail::wordLists))
						if (NppStyleTheme::keywordClassIndex(QString::fromLatin1(list.keywordClass)) == keywordClass)
						{
							defaults = QString::fromLatin1(list.words);
							break;
						}
					break;
				}
			_defKeywords->setText(defaults);
			_userKeywords->setText(NppStyleTheme::wordsStyleText(element));
		}
		_loading = false;
	}

	QDomElement currentElement()
	{
		if (!_styles->currentItem())
			return {};
		// Address the row by its POSITION among the same-tag siblings, never
		// by name: a hand-written theme may carry two WordsStyle rows of one
		// name, and the original edits exactly the row the user selected.
		const bool global = _styles->currentItem()->data(Qt::UserRole).toBool();
		int position = _styles->currentItem()->data(Qt::UserRole + 1).toInt();
		const auto parent = global ? _working.documentElement().firstChildElement(QStringLiteral("GlobalStyles")) : findLexer(_working, _languages->currentData().toString());
		const auto tag = global ? QStringLiteral("WidgetStyle") : QStringLiteral("WordsStyle");
		for (auto element = parent.firstChildElement(tag); !element.isNull(); element = element.nextSiblingElement(tag))
			if (position-- == 0)
				return element;
		return {};
	}

	enum EditPart { editForeground = 1, editBackground = 2, editFontName = 4, editFontSize = 8, editFontStyle = 16 };

	void editCurrent(int parts)
	{
		if (_loading)
			return;
		auto element = currentElement();
		if (element.isNull())
			return;
		if (parts & (editForeground | editBackground))
		{
			int colorStyle = NppStyleTheme::xmlIntAttributeOrZero(element, QStringLiteral("colorStyle"), 3);
			if (parts & editForeground)
			{
				colorStyle = (colorStyle & ~1) | (_fgEnable->isChecked() ? 1 : 0);
				if (_fg->colour().isValid())
					element.setAttribute(QStringLiteral("fgColor"), NppStyleTheme::colourXml((_fg->colour().blue() << 16) | (_fg->colour().green() << 8) | _fg->colour().red()));
			}
			if (parts & editBackground)
			{
				colorStyle = (colorStyle & ~2) | (_bgEnable->isChecked() ? 2 : 0);
				if (_bg->colour().isValid())
					element.setAttribute(QStringLiteral("bgColor"), NppStyleTheme::colourXml((_bg->colour().blue() << 16) | (_bg->colour().green() << 8) | _bg->colour().red()));
			}
			if (colorStyle == 3)
				element.removeAttribute(QStringLiteral("colorStyle"));
			else
				element.setAttribute(QStringLiteral("colorStyle"), colorStyle);
		}
		if (parts & editFontStyle)
		{
			int fontStyle = NppStyleTheme::xmlIntAttributeOrZero(element, QStringLiteral("fontStyle"), 0);
			fontStyle = (fontStyle & ~NppStyleTheme::fontBold) | (_bold->isChecked() ? NppStyleTheme::fontBold : 0);
			fontStyle = (fontStyle & ~NppStyleTheme::fontItalic) | (_italic->isChecked() ? NppStyleTheme::fontItalic : 0);
			fontStyle = (fontStyle & ~NppStyleTheme::fontUnderline) | (_underline->isChecked() ? NppStyleTheme::fontUnderline : 0);
			element.setAttribute(QStringLiteral("fontStyle"), fontStyle);
		}
		if (parts & editFontName)
		{
			const auto fontName = _fontName->currentText().trimmed();
			if (fontName.isEmpty() && !element.hasAttribute(QStringLiteral("fontName")))
				element.removeAttribute(QStringLiteral("fontName"));
			else
				element.setAttribute(QStringLiteral("fontName"), fontName);
		}
		if (parts & editFontSize)
		{
			bool validSize = false;
			const int size = _fontSize->currentText().trimmed().toInt(&validSize);
			if (validSize && size > 0)
				element.setAttribute(QStringLiteral("fontSize"), size);
			else if (element.hasAttribute(QStringLiteral("fontSize")))
				element.setAttribute(QStringLiteral("fontSize"), QString());
		}
		_dirty = true;
		liveApply();
	}

	void saveAndClose()
	{
		// The live reapply restyles every editor, and restyling itself reads
		// settings. While the ini is refused that very first read reloads the
		// unreadable file and thereby hollows the SHARED cache — foreign typed
		// values included — before the preflight even runs. So the flush waits
		// until the profile proves usable; the refusal path never touches the
		// settings at all, and the cache survives the blocked window intact.
		QString earlyIniReason;
		if (NppStyleTheme::preflightIniUsable(&earlyIniReason))
			liveApply();
		// Only the keys the user ACTUALLY changed inside this dialog — the diff
		// against the dialog's own opening snapshot, never against the disk.
		// Values a parallel instance committed in keys the user did not touch
		// are not ours to write in either direction: they survive intact.
		const auto &live = NppStyleTheme::liveGlobalOverride();
		const auto mask = NppStyleTheme::globalOverrideDiffMask(live, _originalOverride);
		const bool flagsDirty = NppStyleTheme::globalOverrideMaskAny(mask);
		auto &store = NppStyleTheme::Store::instance();

		// ONE critical section for the whole user intent: the conflict
		// preflight, the flag write with its verification, the theme publish
		// and any rollback — serialized against every other writer by the
		// single profile lock. saveActiveLocked inside never re-acquires it
		// (QLockFile fails even in-process re-entry), and the lock is always
		// released BEFORE any user-facing message.
		QLockFile lock(store.lockFilePath());
		if (!lock.tryLock(500))
		{
			const bool permission = lock.error() == QLockFile::PermissionError;
			const auto kind = permission ? NppStyleTheme::Store::SaveFailure::write : NppStyleTheme::Store::SaveFailure::locked;
			showSaveFailure(this, _theme->currentText(), permission
				? QStringLiteral("theme profile is not writable")
				: QStringLiteral("another style theme writer is active"), kind);
			return;
		}

		QString error;
		NppStyleTheme::Store::SaveFailure failure = NppStyleTheme::Store::SaveFailure::none;
		// The ini preflight precedes even the flags write: when the profile
		// cannot take the selection, the whole intent is refused before ANY
		// settings write — a half-failed write would poison the shared cache
		// into dropping foreign values at the next flush, and this operation
		// must never be that contaminant.
		QString iniReason;
		if (!NppStyleTheme::preflightIniUsable(&iniReason))
		{
			lock.unlock();
			failure = NppStyleTheme::Store::SaveFailure::iniRefused;
			showSaveFailure(this, _theme->currentText(), iniReason, failure);
			return;
		}
		// The conflict preflight runs before the ini is touched AT ALL: a
		// refused publication leaves the profile byte-identical — including
		// foreign boolean spellings a rewrite could never reproduce — and no
		// rollback is ever needed.
		if (!store.checkSaveBaseline(_theme->currentText(), &error, &failure))
		{
			lock.unlock();
			showSaveFailure(this, _theme->currentText(), error, failure);
			return;
		}

		NppStyleTheme::GlobalOverrideIniState priorIni;
		bool flagsPersisted = false;
		const auto rollbackError = [this] {
			QString text = NppUiLanguage::port("style.override-rollback-error");
			if (text.isEmpty())
				text = QStringLiteral("The save failed and the override flags could not be rolled back completely. The profile may hold a partially accepted edit.");
			QMessageBox::warning(this, NppUiLanguage::message("FileLockedWarning", "title", QStringLiteral("Save failed")), text);
		};
		if (flagsDirty)
		{
			// A capture failure is a read error of a file the preflight just
			// proved readable — the disk worsened in between, so the save is
			// refused exactly like the preflight refusal: nothing was written
			// yet, the absence of keys is never fabricated from a read error.
			if (!NppStyleTheme::captureGlobalOverrideIni(&priorIni))
			{
				lock.unlock();
				failure = NppStyleTheme::Store::SaveFailure::iniRefused;
				showSaveFailure(this, _theme->currentText(), QStringLiteral("the profile file cannot be read"), failure);
				return;
			}
			if (!NppStyleTheme::writeGlobalOverrideKeys(live, mask)
				|| !NppStyleTheme::verifyGlobalOverrideOnDisk(live, mask))
			{
				// The disk proof failed even if the status claimed otherwise:
				// rollback now — the next flush of anything else must serialize
				// the prior state, not the rejected values.
				const bool rollbackOk = NppStyleTheme::restoreGlobalOverrideKeys(priorIni, mask);
				lock.unlock();
				if (!rollbackOk)
				{
					rollbackError();
					return;
				}
				QString text = NppUiLanguage::port("style.override-write-error").arg(NppStyleTheme::settingsFilePath());
				if (text.isEmpty() || text == NppStyleTheme::settingsFilePath())
					text = QStringLiteral("The global override flags could not be written to %1. Nothing was saved.").arg(NppStyleTheme::settingsFilePath());
				QMessageBox::warning(this, NppUiLanguage::message("FileLockedWarning", "title", QStringLiteral("Save failed")), text);
				return;
			}
			flagsPersisted = true;
		}
		if (!store.saveActiveLocked(_theme->currentText(), &error, &failure))
		{
			// The theme half refused: the user intent is aborted as a whole,
			// so the flags return to the exact pre-save state as well —
			// Cancel afterwards owes nothing and undoes nothing foreign.
			// The LATE selection refusal is the deliberate exception: the
			// theme XML is already published — it is the user's work and is
			// never destroyed — and the flags belong with it exactly as
			// written. What is missing is only the restart selection, and the
			// error says so.
			const bool lateSelection = failure == NppStyleTheme::Store::SaveFailure::selection;
			bool rollbackOk = true;
			if (flagsPersisted && !lateSelection)
				rollbackOk = NppStyleTheme::restoreGlobalOverrideKeys(priorIni, mask);
			lock.unlock();
			if (!rollbackOk)
			{
				rollbackError();
				return;
			}
			showSaveFailure(this, _theme->currentText(), error, failure);
			return;
		}
		lock.unlock();
		_dirty = false;
		accept();
	}

	void cancel()
	{
		reject();
	}

	void reject() override
	{
		// restoreGlobalOverrideValues of the original — memory only. Nothing
		// was written during preview, so nothing is owed to the profile and a
		// concurrent instance's saved flags are never clobbered by a cancel.
		NppStyleTheme::liveGlobalOverride() = _originalOverride;
		QDomDocument document;
		document.setContent(_originalXml);
		auto theme = parse(document, _originalPath, _originalName);
		if (theme.valid)
		{
			theme.path = _originalPath;
			theme.name = _originalName;
			NppStyleTheme::Store::instance().replaceActive(theme);
			if (_apply)
				_apply();
		}
		QDialog::reject();
	}

	// SetLayeredWindowAttributes/removeTransparent of the original for the
	// dialog window itself. Runtime-only: the checkbox and the slider are
	// remembered for the session exactly because the original dialog object
	// is never recreated, but nothing is persisted anywhere and the dirty
	// flag of theme editing is never set by this control.
	void updateTransparency()
	{
		if (!_transparent || !_opacity)
			return;
		const bool on = _transparent->isChecked();
		_opacity->setEnabled(on);
		sessionTransparent = on;
		sessionPercent = _opacity->value();
		if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		{
			// X11 compositors honour the opacity property with a uniform
			// fade of the whole window — the visual match of the Windows
			// layered window. Without a compositor the property is simply
			// inert; the interface stays fully usable either way.
			setWindowOpacity(on ? sessionPercent / 255.0 : 1.0);
		}
		else
		{
			// Wayland has no client window-opacity request in this Qt build
			// at all — verified: libQt6WaylandClient carries no alpha-modifier
			// support, so setWindowOpacity is silently a no-op there. The
			// uniform fade is instead real per-pixel alpha of the submitted
			// buffer: ONE QGraphicsOpacityEffect on the single content
			// container. Measured proof of the mechanism: the effect source
			// capture covers every descendant and the composited alpha comes
			// out uniform at the slider byte, while a top-level effect lets
			// children repaint past it and a per-widget palette fade can
			// never be uniform. Text and controls fade together with the
			// surfaces — the visual match of the Windows layered window.
			// Removing the effect restores the opaque rendering with no
			// leftover state: no palettes are ever mutated, no raw widget
			// pointers are retained, child popups and modal dialogs are
			// separate windows and stay fully opaque either way.
			//
			// The mid-life attachment hazard — measured on real kwin_wayland
			// captures: QWidget::update() of the container damages ONLY the
			// container's own exposed strips, never the areas covered by
			// child widgets, so when the effect attaches to an already
			// painted tree (the checkbox click) the effect pass is clipped
			// to those strips and every child region keeps its stale opaque
			// backingstore pixels — a QListWidget viewport stays fully
			// opaque while the margins fade. The proven fix is to damage
			// every descendant explicitly after ANY effect transition:
			// attachment, removal and every opacity change of the slider.
			setWindowOpacity(1.0);
			if (on)
			{
				if (!_opacityEffect)
				{
					_opacityEffect = new QGraphicsOpacityEffect(_content);
					_content->setGraphicsEffect(_opacityEffect);
				}
				_opacityEffect->setOpacity(sessionPercent / 255.0);
			}
			else if (_opacityEffect)
			{
				delete _opacityEffect;
				_opacityEffect = nullptr;
			}
		}
		// The recursive damage matters on both paths: on xcb it is a cheap
		// no-op repaint of an already-dirty window, on wayland it is what
		// makes the per-pixel alpha uniform — see the comment above.
		update();
		if (_content)
		{
			_content->update();
			for (auto *child : _content->findChildren<QWidget *>())
				child->update();
		}
	}

private:
	QString _preselectGlobalStyle;
	QComboBox *_theme = nullptr, *_languages = nullptr, *_fontSize = nullptr;
	QListWidget *_styles = nullptr;
	QCheckBox *_fgEnable = nullptr, *_bgEnable = nullptr, *_bold = nullptr, *_italic = nullptr, *_underline = nullptr;
	ColourButton *_fg = nullptr, *_bg = nullptr;
	QFontComboBox *_fontName = nullptr;
	QLineEdit *_defExt = nullptr, *_userExt = nullptr, *_defKeywords = nullptr, *_userKeywords = nullptr;
	QWidget *_extBox = nullptr, *_keywordsBox = nullptr;
	QPushButton *_save = nullptr, *_cancel = nullptr;
	QWidget *_content = nullptr;
	QCheckBox *_transparent = nullptr;
	QSlider *_opacity = nullptr;
	QGraphicsOpacityEffect *_opacityEffect = nullptr;
	inline static bool sessionTransparent = false;
	inline static int sessionPercent = 150;
	QWidget *_overrideBox = nullptr;
	QCheckBox *_overrideFg = nullptr, *_overrideBg = nullptr, *_overrideFont = nullptr, *_overrideFontSize = nullptr;
	QCheckBox *_overrideBold = nullptr, *_overrideItalic = nullptr, *_overrideUnderline = nullptr;
	QLabel *_whatIsOverride = nullptr;
	NppStyleTheme::GlobalOverride _originalOverride;
	Apply _apply;
	QDomDocument _working;
	QByteArray _originalXml;
	QString _originalPath, _originalName, _themePath, _currentThemeName;
	int _currentThemeIndex = 0;
	bool _loading = false, _dirty = false;
};

inline int importThemes(QWidget *parent)
{
	auto &store = NppStyleTheme::Store::instance();
	QFileDialog dialog(parent, NppUiLanguage::commandCaption(48006));
	dialog.setObjectName(QStringLiteral("styleThemeImportDialog"));
	dialog.setOption(QFileDialog::DontUseNativeDialog);
	dialog.setFileMode(QFileDialog::ExistingFiles);
	dialog.setNameFilter(QStringLiteral("Notepad++ style themes (*.xml)"));
	if (dialog.exec() != QDialog::Accepted)
		return 0;
	int imported = 0;
	for (const auto &source : dialog.selectedFiles())
	{
		// addNppComponents upstream performs no XML validation: every selected
		// .xml file is copied with CopyFile(..., FALSE), which permits overwriting
		// an existing target on Windows. This port deliberately refuses existing
		// user targets instead: import must not destroy user-owned theme files.
		// Malformed content is still copied byte-for-byte and only fails if the
		// user later tries to load that theme.
		const QString name = QFileInfo(source).completeBaseName();
		if (name.isEmpty() || store.themeNameExists(name))
			continue;
		QDir().mkpath(store.userThemeDir());
		const QString target = store.userThemeDir() + QLatin1Char('/') + QFileInfo(source).fileName();
		if (!QFileInfo::exists(target) && QFile::copy(source, target))
			++imported;
	}
	return imported;
}
}
