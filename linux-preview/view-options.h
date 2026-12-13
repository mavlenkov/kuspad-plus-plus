#pragma once

#include <algorithm>
#include <iterator>

#include <QEvent>
#include <QSettings>
#include <QTabWidget>

#include "ScintillaEditBase.h"
#include "SciLexer.h"
#include "upstream-menu.h"
#include "style-theme.h"

class ViewOptions final : public QObject
{
public:
	ViewOptions(UpstreamMenu &menus, QSettings &settings, QTabWidget &tabs, QTabWidget *other = nullptr) :
		QObject(&tabs), _menus(menus), _settings(settings), _views{&tabs}
	{
		if (other)
			_views.append(other);
		for (const auto &option : options)
		{
			auto *action = menus.activate(option.id);
			action->setCheckable(true);
			action->setChecked(settings.value(option.key, option.initial).toBool());
			connect(action, &QAction::triggered, this, [this, option](bool show) {
				setOption(option, show);
				updateAllChecked();
			});
		}
		auto *all = menus.activate(IDM_VIEW_ALL_CHARACTERS);
		all->setCheckable(true);
		updateAllChecked();
		connect(all, &QAction::triggered, this, [this](bool show) {
			for (const auto &option : options)
				if (option.symbol)
					setOption(option, show);
		});
		for (auto *view : _views)
			for (int i = 0; i < view->count(); ++i)
				attach(*static_cast<ScintillaEditBase *>(view->widget(i)));
	}

	void attach(ScintillaEditBase &editor)
	{
		for (const auto &option : options)
			apply(editor, option.id, _menus.command(option.id)->isChecked());
		applyCrlf(editor);
		applyNpcAppearance(editor);
		applyColours(editor);
		editor.installEventFilter(this);
		connect(&editor, &ScintillaEditBase::zoom, this, &ViewOptions::zoomChanged, Qt::UniqueConnection);
	}

	static void languageChanged(ScintillaEditBase &editor, int language)
	{
		const int previous = editor.property(languageProperty).toInt();
		if (previous != language)
		{
			// Style numbers used for hidden ANSI sequences can be tokens in the next language.
			setAnsiVisible(editor, previous, true);
			editor.setProperty(languageProperty, language);
		}
		if (editor.send(SCI_GETINDENTATIONGUIDES) != SC_IV_NONE)
			editor.send(SCI_SETINDENTATIONGUIDES, guideMode(language));
		const auto esc = reinterpret_cast<uptr_t>("\x1B");
		setAnsiVisible(editor, language, editor.send(SCI_GETREPRESENTATIONAPPEARANCE, esc) & SC_REPRESENTATION_BLOB);
	}

private:
	struct Option { int id; const char *key; bool initial, symbol; };
	static constexpr Option options[]{
		{IDM_VIEW_TAB_SPACE, "View/whiteSpaceShow", false, true},
		{IDM_VIEW_EOL, "View/eolShow", false, true},
		{IDM_VIEW_NPC, "View/npcShow", false, true},
		{IDM_VIEW_NPC_CCUNIEOL, "View/ccShow", true, true},
		{IDM_VIEW_INDENT_GUIDE, "View/indentGuideLine", true, false},
		{IDM_VIEW_WRAP_SYMBOL, "View/wrapSymbolShow", false, false}
	};
	struct Representation { const char *bytes, *abbreviation, *codepoint; };
	struct Colours { int whitespace, guideForeground, guideBackground; };

public:
	// ScintillaViewParams keys of the Editing 2 page, same xml names as the original.
	static constexpr auto eolModeKey = "Editing/eolMode";                     // 0 plain, 1 blob (default), 2 plain+colour, 3 blob+colour
	static constexpr auto npcModeKey = "Editing/npcMode";                     // 1 abbreviation (default), 2 codepoint
	static constexpr auto npcCustomColorKey = "Editing/npcCustomColor";
	static constexpr auto npcIncludeCcUniEolKey = "Editing/npcIncludeCcUniEol";
	static constexpr auto npcNoInputC0Key = "Editing/npcNoInputC0";
	static bool npcNoInputC0(QSettings &settings) { return settings.value(npcNoInputC0Key, true).toBool(); }

private:
	int eolMode() const { return qBound(0, _settings.value(eolModeKey, 1).toInt(), 3); }
	int npcMode() const { return qBound(1, _settings.value(npcModeKey, 1).toInt(), 2); }

	static int themedForeground(const QString &name, int fallback)
	{
		if (const auto *style = NppStyleTheme::Store::instance().global(name); style && style->foreground >= 0)
			return style->foreground;
		return fallback;
	}

	// ScintillaEditView::setCRLF of the original: the representation colour of
	// CR/LF comes from the "EOL custom color" style row and is always written,
	// the appearance mode decides whether it is plain, blob and/or coloured.
	void applyCrlf(ScintillaEditBase &editor)
	{
		const int mode = eolMode();
		long appearance = SC_REPRESENTATION_BLOB;
		if (mode == 0)
			appearance = SC_REPRESENTATION_PLAIN;
		else if (mode == 2)
			appearance = SC_REPRESENTATION_PLAIN | SC_REPRESENTATION_COLOUR;
		else if (mode == 3)
			appearance = SC_REPRESENTATION_BLOB | SC_REPRESENTATION_COLOUR;
		const sptr_t colour = static_cast<sptr_t>(static_cast<unsigned>(themedForeground(QStringLiteral("EOL custom color"), 0xC0C0C0)) | 0xff000000u);
		for (const char *eol : {"\x0d", "\x0a"})
		{
			const auto key = reinterpret_cast<uptr_t>(eol);
			editor.send(SCI_SETREPRESENTATIONCOLOUR, key, colour);
			editor.send(SCI_SETREPRESENTATIONAPPEARANCE, key, appearance);
		}
	}

	// ScintillaEditView::setNpcAndCcUniEOL of the original: blob appearance
	// always, the custom colour joins in only with the preference — and for
	// the control/Unicode-EOL characters only when included explicitly.
	void applyNpcAppearance(ScintillaEditBase &editor)
	{
		const bool custom = _settings.value(npcCustomColorKey, false).toBool();
		const sptr_t colour = static_cast<sptr_t>(static_cast<unsigned>(themedForeground(QStringLiteral("Non-printing characters custom color"), 0xC0C0C0)) | 0xff000000u);
		const long npcAppearance = SC_REPRESENTATION_BLOB | (custom ? SC_REPRESENTATION_COLOUR : 0);
		if (_menus.command(IDM_VIEW_NPC)->isChecked())
			for (const auto &entry : nonPrinting)
			{
				const auto key = reinterpret_cast<uptr_t>(entry.bytes);
				editor.send(SCI_SETREPRESENTATIONCOLOUR, key, colour);
				editor.send(SCI_SETREPRESENTATIONAPPEARANCE, key, npcAppearance);
			}
		if (_menus.command(IDM_VIEW_NPC_CCUNIEOL)->isChecked())
			for (const auto &entry : controlCharacters)
			{
				const auto key = reinterpret_cast<uptr_t>(entry.bytes);
				editor.send(SCI_SETREPRESENTATIONCOLOUR, key, colour);
				// the colour joins the blob only when the include checkbox says
				// so; the blob itself must be restored because hiding switched
				// the representation to the plain zero-width-space form.
				editor.send(SCI_SETREPRESENTATIONAPPEARANCE, key, SC_REPRESENTATION_BLOB
					| ((custom && _settings.value(npcIncludeCcUniEolKey, false).toBool()) ? SC_REPRESENTATION_COLOUR : 0));
			}
	}

#include "view-data.inc"
	static constexpr auto languageProperty = "nppViewLanguage";
	UpstreamMenu &_menus;
	QSettings &_settings;
	QList<QTabWidget *> _views;

	void setOption(const Option &option, bool show)
	{
		_menus.command(option.id)->setChecked(show);
		_settings.setValue(option.key, show);
		for (auto *view : _views)
			for (int i = 0; i < view->count(); ++i)
				apply(*static_cast<ScintillaEditBase *>(view->widget(i)), option.id, show);
	}

	void updateAllChecked()
	{
		const bool all = std::all_of(std::begin(options), std::end(options), [this](const Option &option) {
			return !option.symbol || _menus.command(option.id)->isChecked();
		});
		_menus.command(IDM_VIEW_ALL_CHARACTERS)->setChecked(all);
	}

	static void applyColours(ScintillaEditBase &editor)
	{
		if (NppStyleTheme::Store::instance().active.valid)
		{
			NppStyleTheme::applyGlobalFrame(editor, false);
			return;
		}
		const auto &theme = colours[editor.palette().color(QPalette::Base).lightness() < 128];
		editor.send(SCI_SETWHITESPACEFORE, true, theme.whitespace);
		editor.send(SCI_STYLESETFORE, STYLE_INDENTGUIDE, theme.guideForeground);
		editor.send(SCI_STYLESETBACK, STYLE_INDENTGUIDE, theme.guideBackground);
	}

	bool eventFilter(QObject *object, QEvent *event) override
	{
		if (event->type() == QEvent::PaletteChange)
			applyColours(*static_cast<ScintillaEditBase *>(object));
		return QObject::eventFilter(object, event);
	}

	static int guideMode(int language)
	{
		// ScintillaEditView::isPythonStyleIndentation selects these document types.
		static constexpr int forward[]{IDM_LANG_PYTHON, IDM_LANG_COFFEESCRIPT, IDM_LANG_HASKELL, IDM_LANG_C,
			IDM_LANG_CPP, IDM_LANG_OBJC, IDM_LANG_CS, IDM_LANG_JAVA, IDM_LANG_PHP, IDM_LANG_JS,
			IDM_LANG_MAKEFILE, IDM_LANG_ASN1, IDM_LANG_GDSCRIPT};
		return std::find(std::begin(forward), std::end(forward), language) == std::end(forward)
			? SC_IV_LOOKBOTH : SC_IV_LOOKFORWARD;
	}

	static void setAnsiVisible(ScintillaEditBase &editor, int language, bool show)
	{
		if (language == IDM_LANG_ERRORLIST)
		{
			editor.send(SCI_STYLESETVISIBLE, SCE_ERR_ESCSEQ, show);
			editor.send(SCI_STYLESETVISIBLE, SCE_ERR_ESCSEQ_UNKNOWN, show);
		}
		else if (language == IDM_LANG_ESCSEQ)
		{
			editor.send(SCI_STYLESETVISIBLE, SCE_ESCSEQ_IDENTIFIER, show);
			editor.send(SCI_STYLESETVISIBLE, SCE_ESCSEQ_UNKNOWN, show);
		}
	}

	static void whitespaceSize(ScintillaEditBase &editor)
	{
		if (editor.send(SCI_GETVIEWWS) != SCWS_INVISIBLE)
		{
			const int scale = qRound(2 * editor.logicalDpiX() / 96.0);
			const int zoom = static_cast<int>(editor.send(SCI_GETZOOM)) / 2;
			const int size = std::max(3, scale + zoom);
			editor.send(SCI_SETWHITESPACESIZE, std::max(2, (size + 1) / 2));
		}
	}

	void zoomChanged() { whitespaceSize(*static_cast<ScintillaEditBase *>(sender())); }

	void apply(ScintillaEditBase &editor, int id, bool show)
	{
		const int language = editor.property(languageProperty).toInt();
		switch (id)
		{
			case IDM_VIEW_TAB_SPACE:
				editor.send(SCI_SETVIEWWS, show ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
				whitespaceSize(editor);
				return;
			case IDM_VIEW_EOL:
				editor.send(SCI_SETVIEWEOL, show);
				return;
			case IDM_VIEW_INDENT_GUIDE:
				editor.send(SCI_SETINDENTATIONGUIDES, show ? guideMode(language) : SC_IV_NONE);
				return;
			case IDM_VIEW_WRAP_SYMBOL:
				editor.send(SCI_SETWRAPVISUALFLAGSLOCATION, SC_WRAPVISUALFLAGLOC_DEFAULT);
				editor.send(SCI_SETWRAPVISUALFLAGS, show ? SC_WRAPVISUALFLAG_END : SC_WRAPVISUALFLAG_NONE);
				return;
			case IDM_VIEW_NPC:
				// ScintillaEditView::showNpc of the original: the representation
				// text follows the npcMode appearance choice.
				for (const auto &entry : nonPrinting)
				{
					const auto key = reinterpret_cast<uptr_t>(entry.bytes);
					if (show)
						editor.sends(SCI_SETREPRESENTATION, key, npcMode() == 2 ? entry.codepoint : entry.abbreviation);
					else
						editor.send(SCI_CLEARREPRESENTATION, key);
				}
				break;
			case IDM_VIEW_NPC_CCUNIEOL:
				// ScintillaEditView::showCcUniEol of the original: the mode
				// choice applies only when the include checkbox says so.
				for (const auto &entry : controlCharacters)
				{
					const auto key = reinterpret_cast<uptr_t>(entry.bytes);
					const bool coded = npcMode() == 2 && _settings.value(npcIncludeCcUniEolKey, false).toBool();
					editor.sends(SCI_SETREPRESENTATION, key, show ? (coded ? entry.codepoint : entry.abbreviation) : "\xE2\x80\x8B");
					if (!show)
						editor.send(SCI_SETREPRESENTATIONAPPEARANCE, key, SC_REPRESENTATION_PLAIN);
				}
				setAnsiVisible(editor, language, show);
				break;
		}
		applyCrlf(editor);
		applyNpcAppearance(editor);
		// Changing character representations doesn't invalidate Scintilla's cached line widths.
		const bool eol = editor.send(SCI_GETVIEWEOL);
		editor.send(SCI_SETVIEWEOL, !eol);
		editor.send(SCI_SETVIEWEOL, eol);
	}

public:
	// maintainStateForNpc/setCRLF of the original buffer activation: the theme
	// pass rewrites representation colours, so the appearance state is restored
	// afterwards for this editor.
	void restoreRepresentations(ScintillaEditBase &editor)
	{
		applyCrlf(editor);
		applyNpcAppearance(editor);
	}

	// NPPM_INTERNAL_CRLFFORMCHANGED/NPPM_INTERNAL_NPCFORMCHANGED/SETNPC of the
	// original: the representation state is reapplied to every open editor of
	// both views when the Editing 2 controls change.
	void refreshRepresentations()
	{
		for (auto *view : _views)
			for (int i = 0; i < view->count(); ++i)
			{
				auto &editor = *static_cast<ScintillaEditBase *>(view->widget(i));
				apply(editor, IDM_VIEW_NPC, _menus.command(IDM_VIEW_NPC)->isChecked());
				apply(editor, IDM_VIEW_NPC_CCUNIEOL, _menus.command(IDM_VIEW_NPC_CCUNIEOL)->isChecked());
			}
	}
};
