#pragma once

#include <functional>
#include <limits>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QColorDialog>
#include <QFontComboBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QPainter>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSet>
#include <QSlider>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QTextBlock>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include "ui-language.h"
#include "about-tools.h"
#include "user-defined-languages.h"


// The original keyword edits are ES_MULTILINE boxes whose text limit is raised
// to 128k of wchar_t on WM_INITDIALOG (UserDefineDialog.cpp:298-310). A Qt
// line edit silently truncates both setText() and pasted input at the default
// 32767 maxLength, so merely opening the panel rewrote the XML with the tail
// of every long list missing. Dictionary data must survive the panel exactly,
// hence no field carries an artificial ceiling: the int maximum stands for
// unbounded, beyond any realistic dictionary size.
static QLineEdit *uncappedLineEdit(QWidget *parent)
{
	auto *edit = new QLineEdit(parent);
	edit->setMaxLength(std::numeric_limits<int>::max());
	return edit;
}

// Multiline keyword edit mirroring ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL
// of UserDefineDialog.rc:138-170 — the exact style of all eight keyword
// groups of the original: Return inserts a newline inside the field, long
// lines wrap at the widget width (the original carries no WS_HSCROLL), the
// vertical scrollbar appears as needed and Tab moves to the next control
// like in every Windows dialog instead of inserting a character. Undo/redo
// are the native per-field stacks of QTextDocument.
// Exact internal text of the multiline document: blocks joined by the U+2029
// paragraph separator. Unlike toPlainText() — which flattens NBSP to a plain
// space and every separator to \n — the document itself keeps NBSP, U+2028,
// supplementary characters and spaces byte-exact; only the four input line
// breaks (\n, \r, \r\n and a literal U+2029) share the single internal
// U+2029 representation. UdlKeywordEdit tracks which is which, per separator,
// incrementally — no alignment pass ever runs.
static QString keywordInternalText(const QPlainTextEdit *edit)
{
	QStringList parts;
	for (auto block = edit->document()->begin(); block.isValid(); block = block.next())
		parts.append(block.text());
	return parts.join(QChar(0x2029));
}

class UdlKeywordEdit final : public QPlainTextEdit
{
public:
	// Origin of one paragraph break inside the widget. NewLF is any break the
	// user typed or pasted in this session; the Orig* kinds are the exact bytes
	// the break had in the loaded dictionary string.
	enum class SepKind : quint8 { NewLF, OrigLF, OrigCR, OrigCRLF, OrigU2029 };

	// wantReturn mirrors ES_WANTRETURN of UserDefineDialog.rc: the eight
	// keyword groups carry it (138-170 — plain Return inserts a break), the
	// eighteen direct folding/number/operator boxes do not (32-62, 183-212 —
	// plain Return is NOT content: it must neither insert a break nor fire
	// any dialog-level default action, so the key is consumed silently;
	// Ctrl+Return is the line-break chord of a no-WANTRETURN multiline edit).
	explicit UdlKeywordEdit(QWidget *parent, bool wantReturn = true, int minLines = 4) : QPlainTextEdit(parent), _wantReturn(wantReturn)
	{
		setTabChangesFocus(true);
		setLineWrapMode(QPlainTextEdit::WidgetWidth);
		setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		setMinimumHeight(fontMetrics().lineSpacing() * minLines + 10);
		connect(document(), &QTextDocument::contentsChange, this, &UdlKeywordEdit::trackChange);
	}

	// Load a dictionary string and adopt its exact separator origins. The
	// normalized internal form is deterministic — \r\n, lone \r, \n and
	// U+2029 each become one paragraph break — so the model can be built
	// positionally once and then carried incrementally.
	void loadExactText(const QString &original)
	{
		_tracking = false;
		setPlainText(original);
		document()->setModified(false);
		_sepKinds.clear();
		_history.clear();
		_originalKinds.clear();
		QString n0;
		n0.reserve(original.size());
		for (int i = 0; i < original.size(); ++i)
		{
			const QChar c = original[i];
			if (c == u'\r' || c == u'\n' || c == QChar(0x2029))
			{
				if (c == u'\r' && i + 1 < original.size() && original[i + 1] == u'\n')
				{
					_sepKinds.append(SepKind::OrigCRLF);
					++i;
				}
				else if (c == u'\r')
					_sepKinds.append(SepKind::OrigCR);
				else if (c == u'\n')
					_sepKinds.append(SepKind::OrigLF);
				else
					_sepKinds.append(SepKind::OrigU2029);
				n0 += QChar(0x2029);
			}
			else
				n0 += c;
		}
		_originalKinds = _sepKinds;
		_original = original;
		_originalNormalized = n0;
		_syncText = n0;
		document()->clearUndoRedoStacks();
		_history.append(_sepKinds);
		_lastUndoSteps = document()->availableUndoSteps();
		_tracking = true;
	}

	// Rebuild the exact dictionary string. Inherited separators are written
	// with their original bytes; consciously typed or pasted ones become \n —
	// they never resurrect former characters. One collision cannot survive a
	// round trip: a lone inherited CR immediately followed in the output by a
	// plain LF would be read back as a single CRLF pair, eating the empty
	// line the user sees in the widget. Adjacency is broken by doubling the
	// carriage return — CR then CRLF — so two visible breaks stay two breaks.
	QString exactText() const
	{
		const QString internal = keywordInternalText(this);
		if (internal == _originalNormalized && _sepKinds == _originalKinds)
			return _original;
		const QStringList blocks = internal.split(QChar(0x2029));
		QString out;
		out.reserve(internal.size() + 8);
		bool pendingCR = false;
		for (int i = 0; i < blocks.size(); ++i)
		{
			if (!blocks[i].isEmpty())
			{
				out += blocks[i];
				pendingCR = false;
			}
			// Glue protection: a short kind vector must never swallow the
			// break itself — a missing kind degrades to a plain LF, because a
			// visible line break is user content regardless of bookkeeping.
			if (i >= _sepKinds.size())
			{
				if (i + 1 < blocks.size())
					out += pendingCR ? QStringLiteral("\r\n") : QStringLiteral("\n");
				pendingCR = false;
				continue;
			}
			QString bytes;
			switch (_sepKinds[i])
			{
			case SepKind::OrigCR: bytes = QStringLiteral("\r"); break;
			case SepKind::OrigCRLF: bytes = QStringLiteral("\r\n"); break;
			case SepKind::OrigU2029: bytes = QString(QChar(0x2029)); break;
			case SepKind::OrigLF:
			case SepKind::NewLF: bytes = pendingCR ? QStringLiteral("\r\n") : QStringLiteral("\n"); break;
			}
			out += bytes;
			pendingCR = _sepKinds[i] == SepKind::OrigCR;
		}
		return out;
	}

	// Ctrl+Enter is also the window-level Word Completion accelerator of the
	// main menu (IDM_EDIT_AUTOCOMPLETE_CURRENTFILE). Inside the original
	// dialog the focused edit control owns its keys — the menu accelerator of
	// the parent frame never fires mid-typing — so a focused no-WANTRETURN
	// box claims the chord through ShortcutOverride and the shortcut stays
	// armed everywhere else in the window.
	bool event(QEvent *ev) override
	{
		if (!_wantReturn && ev->type() == QEvent::ShortcutOverride)
		{
			const auto *key = static_cast<QKeyEvent *>(ev);
			if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && key->modifiers() & Qt::ControlModifier)
			{
				ev->accept();
				return true;
			}
		}
		return QPlainTextEdit::event(ev);
	}

protected:
	void keyPressEvent(QKeyEvent *event) override
	{
		if (!_wantReturn && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter))
		{
			if (event->modifiers() & Qt::ControlModifier)
			{
				// The line-break chord: replay the press without Control so
				// the base class performs its exact ordinary Return logic.
				QKeyEvent replay(event->type(), event->key(), event->modifiers() & ~Qt::ControlModifier,
					event->text(), event->isAutoRepeat(), event->count());
				QPlainTextEdit::keyPressEvent(&replay);
			}
			// Plain Return without ES_WANTRETURN is not content. Inventing an
			// action for it (closing the panel, committing, jumping focus)
			// would destroy or publish half-typed data, so the key dies here.
			event->accept();
			return;
		}
		QPlainTextEdit::keyPressEvent(event);
	}

private:
	bool _wantReturn = true;

	static int countSeps(const QString &text)
	{
		int n = 0;
		for (const QChar c : text)
			if (c == QChar(0x2029))
				++n;
		return n;
	}

	// Incremental per-break bookkeeping driven by contentsChange, plus a
	// deterministic operation journal: after every change the full separator-
	// kind vector is snapshotted onto a stack mirroring the document's own
	// undo history. The sign of the availableUndoSteps delta identifies an
	// undo step exactly — Qt merges continuous typing into one command, which
	// shows up as a zero delta and merely refreshes the top snapshot in
	// place, while redo is indistinguishable from a fresh edit and needs no
	// special handling at all: re-applied insertions are plain new breaks,
	// re-applied removals drop whatever they drop. An undo therefore pops the
	// snapshot of the reverted operation and restores the previous one, so a
	// reverted removal of an inherited \r comes back with the exact original
	// kind — no context matching, no heuristics, no capacity cap beyond the
	// document's own undo history. The restore is applied only when the
	// snapshot size matches the live break count; a mismatch (multipart undo
	// units of exotic edit blocks) degrades to the incremental result instead
	// of corrupting the vector.
	void trackChange(int pos, int, int)
	{
		if (!_tracking)
			return;
		// The removed/added counts of contentsChange are UNRELIABLE when the
		// edit is a fragment insertion reaching the end of the document — the
		// clipboard paste of a select-all replacement counts the implicit
		// final paragraph separator in both numbers (measured: removed =
		// oldLen+1, added = newLen+1), so any cursor extraction at pos+added
		// is out of range and comes back empty — every pasted line break then
		// went unrecorded and the output glued the lines together. Length
		// arithmetic cannot be salvaged because the off-by-one depends on the
		// insertion code path (plain insertPlainText reports exact counts for
		// the same operation). The POSITION, however, is the start of the
		// changed region in either coordinate system — everything before it
		// is identical by definition — so the region is framed by the
		// reported position at the front and by content matching at the back:
		// the longest common suffix of the remainders. This is exact even for
		// a break typed adjacent to an inherited one, where a blind
		// prefix-maximal diff would misattribute the kinds. The scan is one
		// linear pass per keystroke.
		const QString internal = keywordInternalText(this);
		const QString &oldText = _syncText;
		const int prefix = qMin(pos, qMin(oldText.size(), internal.size()));
		int suffix = 0;
		const int maxSuffix = qMin(oldText.size(), internal.size()) - prefix;
		while (suffix < maxSuffix && oldText[oldText.size() - 1 - suffix] == internal[internal.size() - 1 - suffix])
			++suffix;
		const QString removedFrag = oldText.mid(prefix, oldText.size() - suffix - prefix);
		const QString addedFrag = internal.mid(prefix, internal.size() - suffix - prefix);
		const int sepIndex = countSeps(internal.left(prefix));
		const int remCount = countSeps(removedFrag);
		const int addCount = countSeps(addedFrag);
		if (sepIndex + remCount <= _sepKinds.size())
			_sepKinds.remove(sepIndex, remCount);
		else
			_sepKinds.clear();
		for (int i = 0; i < addCount; ++i)
			_sepKinds.insert(sepIndex + i, SepKind::NewLF);
		_syncText = internal;

		// The kind vector must always cover exactly the live breaks — pad or
		// trim any bookkeeping drift instead of letting exactText glue lines.
		const int liveSeps = countSeps(internal);
		while (_sepKinds.size() < liveSeps)
			_sepKinds.append(SepKind::NewLF);
		while (_sepKinds.size() > liveSeps)
			_sepKinds.removeLast();

		const int undoSteps = document()->availableUndoSteps();
		const int delta = undoSteps - _lastUndoSteps;
		_lastUndoSteps = undoSteps;
		if (delta < 0)
		{
			if (!_history.isEmpty())
				_history.removeLast();
			if (!_history.isEmpty() && _history.last().size() == liveSeps)
				_sepKinds = _history.last();
		}
		else if (delta == 0)
		{
			if (!_history.isEmpty())
				_history.last() = _sepKinds;
		}
		else
			_history.append(_sepKinds);
		if (_history.isEmpty())
			_history.append(_sepKinds);
	}

	QVector<SepKind> _sepKinds;
	QVector<SepKind> _originalKinds;
	QVector<QVector<SepKind>> _history;
	QString _syncText;
	QString _original;
	QString _originalNormalized;
	int _lastUndoSteps = 0;
	bool _tracking = false;
};

// Modeless public editor behind Language > User Defined Language > Define your
// language.  The upstream window is a docking dialog; in Qt the docking shell
// is a QDockWidget while this widget keeps the original dialog object names.
class UserDefineEditor final : public QWidget
{
public:
	using Snapshot = QVector<QPair<QString, QString>>; // ordered name/sourcePath pairs
	using Changed = std::function<void(const Snapshot &)>;
	using Preview = std::function<void(const NppUdl::Definition &)>;

	UserDefineEditor(QWidget *parent, Changed changed, Preview preview) :
		QWidget(parent), _changed(std::move(changed)), _preview(std::move(preview))
	{
		setObjectName(QStringLiteral("userDefineDialog"));
		auto *layout = new QVBoxLayout(this);
		auto *top = new QGridLayout;
		layout->addLayout(top);

		const auto label = [](int id) { return NppUiLanguage::dialog("UserDefine", id); };
		_combo = new QComboBox(this);
		_combo->setObjectName(QStringLiteral("udlLanguageCombo"));
		_langLabel = new QLabel(label(20007), this);
		top->addWidget(_langLabel, 0, 0);
		track(_langLabel, "UserDefine", 20007);
		top->addWidget(_combo, 0, 1, 1, 3);
		_ext = uncappedLineEdit(this);
		_ext->setObjectName(QStringLiteral("udlExtensions"));
		_extLabel = new QLabel(label(20009), this);
		track(_extLabel, "UserDefine", 20009);
		top->addWidget(_extLabel, 1, 0);
		top->addWidget(_ext, 1, 1);
		_caseIgnored = new QCheckBox(label(20012), this);
		_caseIgnored->setObjectName(QStringLiteral("udlCaseIgnored"));
		track(_caseIgnored, "UserDefine", 20012);
		top->addWidget(_caseIgnored, 1, 2, 1, 2);

		// IDC_UD_TRANSPARENT_CHECK/IDC_UD_PERCENTAGE_SLIDER of the original
		// (UserDefineDialog.rc:239-240): the floating language-panel window
		// fades like the Windows layered window — never the main window,
		// never a docked panel. Same verified two-platform mechanism as the
		// Style Configurator transparency: xcb honours setWindowOpacity on
		// the top-level dock window, wayland needs the per-pixel alpha of a
		// single QGraphicsOpacityEffect on the content with explicit damage
		// of every descendant. Session-only like the original dialog object:
		// nothing is persisted, nothing marks the definition edited.
		_transparency = new QCheckBox(label(20011), this);
		_transparency->setObjectName(QStringLiteral("udlTransparency"));
		track(_transparency, "UserDefine", 20011);
		top->addWidget(_transparency, 0, 4);
		_opacity = new QSlider(Qt::Horizontal, this);
		_opacity->setObjectName(QStringLiteral("udlTransparencyPercent"));
		// TBM_SETRANGE(20, 200)/TBM_SETPOS 150 of the original create(): the
		// value is passed verbatim as the layered-window alpha byte.
		_opacity->setRange(20, 200);
		_opacity->setValue(150);
		_opacity->setEnabled(false);
		_opacity->setAccessibleName(NppUiLanguage::plainCaption(_transparency->text()));
		_opacity->setToolTip(_transparency->text());
		top->addWidget(_opacity, 1, 4);
		// The original shows the pair whenever transparency is available, but
		// the dock/undock toggle then hides it in the docked state and shows
		// it undocked — the floating panel is the only place the control can
		// mean anything, so the pair simply follows the floating state.
		_transparency->hide();
		_opacity->hide();
		// Per-pixel translucency must be decided before the native float
		// window exists — measured on real kwin_wayland: setting the
		// attribute inside the topLevelChanged notification is already too
		// late and corrupts the surface (black unrendered strips), while the
		// docked rendering with the attribute present from construction is
		// pixel-identical to the ordinary one (the main window behind fills
		// the same window colour). xcb keeps the buffer opaque — the uniform
		// fade there is the compositor-honoured window opacity property.
		if (QGuiApplication::platformName() != QStringLiteral("xcb"))
			if (auto *dock = qobject_cast<QDockWidget *>(parentWidget()))
			{
				dock->setAttribute(Qt::WA_TranslucentBackground);
				// The translucent attribute stops the backing surface from
				// being pre-filled — and a real panel is full of margins, gaps
				// and a title zone no child widget paints (measured on
				// kwin_wayland: black holes across the panel even with the
				// checkbox OFF, and autoFillBackground changes nothing). One
				// paint-filter fills the dock's whole rect with the uniform
				// window colour BEFORE the frame, title and children paint —
				// measured pixel-perfect: an opaque uniform surface exactly
				// like the pre-filled one, including the painted title strip.
				dock->installEventFilter(this);
			}

		_tabs = new QTabWidget(this);
		_tabs->setObjectName(QStringLiteral("udlTabs"));
		layout->addWidget(_tabs, 1);
		buildFolderTab();
		buildKeywordsTab();
		buildCommentTab();
		buildOperatorsTab();
		buildStylesTab();

		auto *buttons = new QGridLayout;
		layout->addLayout(buttons);
		auto addButton = [&](const QString &object, int id, int row, int column) {
			auto *button = new QPushButton(label(id), this);
			button->setObjectName(object);
			track(button, "UserDefine", id);
			buttons->addWidget(button, row, column);
			return button;
		};
		_create = addButton(QStringLiteral("udlCreate"), 20003, 0, 0);
		_saveAs = addButton(QStringLiteral("udlSaveAs"), 20005, 0, 1);
		_rename = addButton(QStringLiteral("udlRename"), 20002, 0, 2);
		_remove = addButton(QStringLiteral("udlRemove"), 20004, 0, 3);
		_import = addButton(QStringLiteral("udlImport"), 20015, 1, 0);
		_export = addButton(QStringLiteral("udlExport"), 20016, 1, 1);
		_dock = new QPushButton(this);
		_dock->setObjectName(QStringLiteral("udlDock"));
		buttons->addWidget(_dock, 1, 2);
		_close = new QPushButton(NppUiLanguage::dialog("Preference", 6001, QStringLiteral("Close")), this);
		_close->setObjectName(QStringLiteral("udlClose"));
		track(_close, "Preference", 6001, QStringLiteral("Close"));
		buttons->addWidget(_close, 1, 3);
		updateDockText();

		connect(_combo, &QComboBox::currentIndexChanged, this, [this](int row) { selectRow(row); });
		connect(_caseIgnored, &QCheckBox::toggled, this, [this] { edited(); });
		connect(_ext, &QLineEdit::textChanged, this, [this] { edited(); });
		connect(_create, &QPushButton::clicked, this, [this] { createLanguage(false); });
		connect(_saveAs, &QPushButton::clicked, this, [this] { createLanguage(true); });
		connect(_rename, &QPushButton::clicked, this, [this] { renameLanguage(); });
		connect(_remove, &QPushButton::clicked, this, [this] { removeLanguage(); });
		connect(_import, &QPushButton::clicked, this, [this] { importLanguage(); });
		connect(_export, &QPushButton::clicked, this, [this] { exportLanguage(); });
		connect(_dock, &QPushButton::clicked, this, [this] {
			if (auto *dock = qobject_cast<QDockWidget *>(parentWidget()))
			{
				dock->setFloating(!dock->isFloating());
				updateDockText();
			}
		});
		if (auto *dock = qobject_cast<QDockWidget *>(parentWidget()))
			connect(dock, &QDockWidget::topLevelChanged, this, [this](bool floating) { floatingChanged(floating); });
		connect(_transparency, &QCheckBox::toggled, this, [this] { updateTransparency(); });
		connect(_opacity, &QSlider::valueChanged, this, [this] { updateTransparency(); });
		connect(_close, &QPushButton::clicked, this, [this] {
			if (commit())
				closeShell();
		});
		reload();
	}

	bool dirty() const { return _dirty; }

	void reload()
	{
		const QString selected = currentName();
		reloadNames(selected.isEmpty() ? 0 : -1);
		if (!selected.isEmpty())
		{
			const int row = _combo->findText(selected, Qt::MatchFixedString);
			if (row > 0)
				setRow(row);
		}
	}

	QString currentName() const
	{
		const int index = languageIndex();
		const auto *def = NppUdl::Store::instance().at(index);
		return def ? def->name : QString();
	}

	// Merge the visible state into the selected stored definition. No semantic
	// difference means no file write. A freshness/write refusal never overwrites
	// the target XML: the user may keep editing, or explicitly discard the
	// uncommitted panel state and adopt the external on-disk truth.
	bool commit(int overrideIndex = -2)
	{
		ensureStoreSync();
		const int index = overrideIndex == -2 ? languageIndex() : overrideIndex;
		if (index < 0)
		{
			NppUdl::Definition candidate;
			if (!collectCandidate(candidate, NppUdl::scratch()))
			{
				if (!ambiguityRefusal())
					return false;
			}
			else
				NppUdl::scratch() = candidate;
			_dirty = false;
			return true;
		}
		const auto &store = NppUdl::Store::instance();
		const auto *old = store.at(index);
		if (!old)
		{
			_dirty = false;
			return true;
		}
		// The write target is an identity, never a position: the collection and
		// the refusals below may cross modal boundaries, and the position that
		// was correct at entry can belong to another language by the time the
		// write happens. The base definition is copied out of the store — no
		// store pointer is ever held across a boundary.
		const QString targetName = old->name;
		const NppUdl::Definition base = *old;
		NppUdl::Definition def;
		if (!collectCandidate(def, base))
			return ambiguityRefusal();
		ensureStoreSync();
		const int resolved = resolveIndexByName(targetName);
		if (resolved < 0)
		{
			// The language itself is gone — writing anywhere would touch
			// whichever neighbour inherited the position. The draft stays in
			// the fields; the user may keep editing or explicitly discard.
			return writeRefusalBox(QStringLiteral("target language no longer exists; nothing was written"));
		}
		const auto *current = store.at(resolved);
		// Silent-adoption conflict: the stored truth moved away from the
		// baseline the visible fields were loaded from — an external edit was
		// picked up by a reload with the live panel, and the freshness digest
		// moved with it. Writing the stale fields now would overwrite the
		// external edit with no refusal at all, so refuse exactly like the
		// freshness conflict does: the draft stays editable, Discard adopts
		// the new truth.
		if (_loadedBaseValid && _loadedBaseName.compare(targetName, Qt::CaseInsensitive) == 0
			&& !NppUdl::sameDefinition(*current, _loadedBase))
		{
			if (!writeRefusalBox(QStringLiteral("UDL XML changed externally; it was left unchanged")))
				return false;
			// Discarded: the reload reloaded everything, the panel adopted the
			// disk truth — nothing left to write.
			ensureStoreSync();
			_dirty = false;
			return true;
		}
		if (!NppUdl::sameDefinition(def, *current))
		{
			const auto before = snapshot();
			QString error;
			if (!NppUdl::Store::instance().replace(resolved, def, &error, targetName))
				return writeRefusalBox(error);
			afterMutation(before);
		}
		// The baseline follows the accepted truth: a successful write makes
		// the collected candidate the new store content, and a no-write commit
		// means the fields already matched it — either way the next edit must
		// be measured from here, never re-refused by its own last write.
		const auto *accepted = store.byName(targetName);
		if (accepted)
		{
			_loadedBase = *accepted;
			_loadedBaseName = accepted->name;
			_loadedBaseValid = true;
		}
		_dirty = false;
		return true;
	}

	void discardChanges()
	{
		const auto before = snapshot();
		const QString selected = currentName();
		NppUdl::Store::instance().reload();
		if (_changed)
			_changed(before);
		reloadNames(0);
		if (!selected.isEmpty())
		{
			const int found = _combo->findText(selected, Qt::MatchFixedString);
			if (found >= 0)
				setRow(found);
		}
		_dirty = false;
	}

	bool closeShell()
	{
		if (auto *dock = qobject_cast<QDockWidget *>(parentWidget()))
		{
			dock->hide();
			return true;
		}
		hide();
		return true;
	}

	void updateDockText()
	{
		const bool floating = qobject_cast<QDockWidget *>(parentWidget()) && qobject_cast<QDockWidget *>(parentWidget())->isFloating();
		_dock->setText(NppUiLanguage::dialog("UserDefine", floating ? 20001 : 20017));
	}

	// changeUserDefineLang of the original (localization.cpp:768): every caption
	// of the already created panel — open or hidden, docked or floating — re-reads
	// the new catalog in place. Only chrome is touched: user language names,
	// keywords, field contents, check states, the selected row and tab, the
	// scroll positions and the docking state are runtime data and stay exactly
	// as they are; nothing here writes, imports, exports or re-applies a file.
	void retranslate()
	{
		for (const auto &entry : std::as_const(_texts))
		{
			if (!entry.widget)
				continue;
			const QString text = NppUiLanguage::dialog(entry.section.constData(), entry.id, entry.fallback);
			if (auto *box = qobject_cast<QGroupBox *>(entry.widget))
				box->setTitle(text);
			else if (auto *button = qobject_cast<QAbstractButton *>(entry.widget))
				button->setText(text);
			else if (auto *label = qobject_cast<QLabel *>(entry.widget))
			{
				label->setText(text);
				if (auto *buddy = label->buddy())
					buddy->setAccessibleName(NppUiLanguage::plainCaption(text));
			}
		}
		static const char *sections[5] = {"Folder", "Keywords", "Comment", "Operator", "StylerDialog"};
		static const char *fallbacks[5] = {"Folder && Default", "Keywords Lists", "Comment && Number", "Operators && Delimiter", "Styler Dialog"};
		for (int i = 0; i < 5; ++i)
			_tabs->setTabText(i, NppUiLanguage::attribute((QStringLiteral("UserDefine/") + QLatin1String(sections[i])).toLatin1().constData(), "title", QString::fromLatin1(fallbacks[i])));
		_styles->setHorizontalHeaderLabels({
			sectionLabel("StylerDialog", 25006), sectionLabel("StylerDialog", 25007), sectionLabel("StylerDialog", 25030),
			sectionLabel("StylerDialog", 25032), sectionLabel("StylerDialog", 25029), sectionLabel("StylerDialog", 25031), NppUiLanguage::port("udl.color-style")});
		// The generic walk rewrites the link caption as plain catalog text;
		// wrap it back into its anchor whatever language it now carries.
		relinkOnlineHelp();
		// The slider has no visible caption of its own — its accessible name
		// and tooltip mirror the checkbox caption and must follow the live
		// language switch exactly like it.
		if (_opacity && _transparency)
		{
			_opacity->setAccessibleName(NppUiLanguage::plainCaption(_transparency->text()));
			_opacity->setToolTip(_transparency->text());
		}
		updateDockText();
	}

private:
	// Every catalog-fed caption registered at construction: widget, catalog
	// section and item id. retranslate() walks this list — a caption added to
	// the panel without registration simply never follows a language switch.
	struct TrackedText
	{
		QPointer<QWidget> widget;
		QByteArray section;
		int id = 0;
		QString fallback;
	};
	QVector<TrackedText> _texts;

	void track(QWidget *widget, const QByteArray &section, int id, const QString &fallback = {})
	{
		_texts.append({widget, section, id, fallback});
	}

	Changed _changed;
	Preview _preview;
	QComboBox *_combo = nullptr;
	QLabel *_langLabel = nullptr;
	QLabel *_extLabel = nullptr;
	QLineEdit *_ext = nullptr;
	QCheckBox *_caseIgnored = nullptr;
	QTabWidget *_tabs = nullptr;
	QPushButton *_create = nullptr, *_saveAs = nullptr, *_rename = nullptr, *_remove = nullptr;
	QPushButton *_import = nullptr, *_export = nullptr, *_dock = nullptr, *_close = nullptr;
	QCheckBox *_transparency = nullptr;
	QSlider *_opacity = nullptr;
	QGraphicsOpacityEffect *_opacityEffect = nullptr;
	QLabel *_onlineHelp = nullptr;
	QHash<int, UdlKeywordEdit *> _keywordEdits;
	QHash<int, QString> _loadedKeywordText;
	QSet<int> _keywordDirty;
	QVector<QCheckBox *> _prefix;
	mutable QString _spliceAmbiguity;
	QVector<UdlKeywordEdit *> _commentParts, _delimiterParts;
	QLineEdit *_rawComments = nullptr, *_rawDelimiters = nullptr;
	// Byte-exact preservation state of the two indexed lists: the raw encoded
	// original and the per-part display text at load time. An edited part is
	// detected by comparison alone — exactText() of an untouched widget is
	// byte-identical to what was loaded, and undoing all the way back lands on
	// the same bytes again — so no separate dirty flag can ever disagree.
	QHash<int, QString> _loadedIndexedRaw;
	QHash<int, QVector<QString>> _loadedIndexedDisplay;
	QCheckBox *_allowFoldComments = nullptr, *_foldCompact = nullptr;
	QRadioButton *_forceAnywhere = nullptr, *_forceBol = nullptr, *_forceWhitespace = nullptr;
	QRadioButton *_decimalDot = nullptr, *_decimalComma = nullptr, *_decimalBoth = nullptr;
	QTableWidget *_styles = nullptr;
	QComboBox *_styleSelect = nullptr;
	bool _loading = false, _dirty = false, _colourEditGuard = false;
	int _row = 0;
	quint64 _syncedSerial = 0;
	NppUdl::Definition _loadedBase;
	QString _loadedBaseName;
	bool _loadedBaseValid = false;

	static QString sectionLabel(const char *section, int id)
	{
		return NppUiLanguage::dialog((QStringLiteral("UserDefine/") + QLatin1String(section)).toLatin1().constData(), id);
	}

	int languageIndex() const { return _combo ? _combo->currentIndex() - 1 : -1; }

	// The store can be rebuilt by actors outside the panel — the language-menu
	// refresh reloads it whenever the menu opens, a genuine external edit then
	// shifts every position under the live panel. The reload serial is the
	// systemic detector: any rebuild from any source is caught here before the
	// next positional access, while no-op reloads (unchanged inputs) never
	// disturb the panel at all.
	void ensureStoreSync()
	{
		if (_syncedSerial != NppUdl::Store::instance().reloadSerial())
			resyncComboToStore();
	}

	// Positional indices and store pointers never survive a modal boundary:
	// a discard inside any refusal rebuilds the store from disk, and external
	// edits in between may have inserted, removed or replaced whole languages,
	// shifting every position. The only stable identity of a language is its
	// name. Re-resolution returns the post-reload index of the ORIGINAL
	// target, or -1 when it no longer exists under that name — externally
	// removed, renamed or replaced — in which case the caller must abort the
	// command rather than touch whichever language now occupies the position.
	int resolveIndexByName(const QString &name) const
	{
		if (name.isEmpty())
			return -1;
		return NppUdl::Store::instance().indexOfName(name);
	}

	Snapshot snapshot() const
	{
		Snapshot before;
		const auto &store = NppUdl::Store::instance();
		for (int i = 0; i < store.count(); ++i)
			before.append({store.at(i)->name, store.at(i)->sourcePath});
		return before;
	}

	void afterMutation(const Snapshot &before)
	{
		NppUdl::Store::instance().reload();
		resyncComboToStore();
		if (_changed)
			_changed(before);
	}

	// Hard invariant of the panel: combo row N+1 always means store definition N.
	// Every Store::reload — a successful mutation above, an external addition or
	// removal pulled in by it — can shift or erase positions, and a stale combo
	// then silently aliases rows to the wrong languages: the reviewed case wrote
	// the follow-up edit into the neighbour's XML with no refusal at all. The
	// resync rebuilds the rows from the actual store and re-selects by identity
	// (the visible text of the current row); a vanished selection lands on the
	// scratch row rather than on whichever neighbour inherited the position.
	void resyncComboToStore()
	{
		const auto &store = NppUdl::Store::instance();
		bool diverged = _combo->count() != store.count() + 1;
		for (int i = 0; !diverged && i < store.count(); ++i)
			if (_combo->itemText(i + 1) != store.at(i)->name)
				diverged = true;
		_syncedSerial = store.reloadSerial();
		if (!diverged)
			return;
		const bool wasLoading = _loading;
		_loading = true;
		const int curRow = _combo->currentIndex();
		const QString curText = curRow > 0 ? _combo->itemText(curRow) : QString();
		_combo->clear();
		_combo->addItem(QStringLiteral("User Defined Language"));
		for (const auto &def : store.definitions())
			_combo->addItem(def.name);
		int row = 0;
		if (!curText.isEmpty())
		{
			const int found = _combo->findText(curText, Qt::MatchFixedString);
			if (found >= 0)
				row = found;
		}
		_combo->setCurrentIndex(row);
		_row = row;
		_loading = wasLoading;
	}

	// One factory for every direct-storage box of the panel: the eight
	// ES_WANTRETURN keyword groups (wantReturn, four lines tall like the
	// 50-dialog-unit originals) and the eighteen folding/number/operator
	// boxes without ES_WANTRETURN (two lines — the originals are 12-22
	// dialog units — with vertical scrolling instead of clipping). All of
	// them read verbatim in the original (UserDefineDialog.cpp:232-253,
	// 529-644, 694 — GetDlgItemText straight into the keyword list), so all
	// of them share the exact-separator machinery and the dirty tracking.
	UdlKeywordEdit *multilineEdit(int id, bool wantReturn, int minLines)
	{
		if (!_keywordEdits.contains(id))
		{
			auto *edit = new UdlKeywordEdit(this, wantReturn, minLines);
			edit->setObjectName(QStringLiteral("udlKeyword%1").arg(id));
			_keywordEdits.insert(id, edit);
			connect(edit, &QPlainTextEdit::textChanged, this, [this, id] {
				// Every content change is a real edit. setPlainText resets the Qt
				// document modified flag, so the flag alone cannot tell user input
				// apart from the load — this explicit dirty mark can.
				_keywordDirty.insert(id);
				edited();
			});
		}
		return _keywordEdits.value(id);
	}

	UdlKeywordEdit *field(int id)
	{
		return multilineEdit(id, false, 2);
	}

	UdlKeywordEdit *keywordEdit(int id)
	{
		return multilineEdit(id, true, 4);
	}

	void addRow(QFormLayout *form, const char *section, int labelId, int keywordId)
	{
		auto *edit = field(keywordId);
		auto *caption = new QLabel(sectionLabel(section, labelId));
		caption->setBuddy(edit);
		edit->setAccessibleName(NppUiLanguage::plainCaption(caption->text()));
		track(caption, (QStringLiteral("UserDefine/") + QLatin1String(section)).toLatin1(), labelId);
		form->addRow(caption, edit);
	}

	QWidget *scrollable(QWidget *page)
	{
		auto *scroll = new QScrollArea(this);
		scroll->setWidgetResizable(true);
		scroll->setWidget(page);
		return scroll;
	}

	// One factory for every per-group Styler button of the original. The
	// original places a "Styler" pushbutton inside each style-owning group of
	// the four tabs (UserDefineDialog.rc: IDC_DEFAULT_STYLER, the folder,
	// keyword, comment/number, operator and delimiter buttons) opening the
	// shared Styler dialog for exactly the style of that group; the captions
	// come from the group section of the catalog, never a hardcoded string.
	// The section argument is the short catalog section ("Folder" and friends)
	// exactly like the surrounding builders: sectionLabel prepends UserDefine/
	// for the lookup while track() registers the full path for retranslate().
	QPushButton *stylerButton(QWidget *parent, const char *section, int labelId, int styleId, const QString &objectName)
	{
		auto *button = new QPushButton(sectionLabel(section, labelId), parent);
		button->setObjectName(objectName);
		track(button, (QStringLiteral("UserDefine/") + QLatin1String(section)).toLatin1(), labelId);
		connect(button, &QPushButton::clicked, this, [this, styleId] {
			_styleSelect->setCurrentIndex(styleId);
			editStyle(styleId);
		});
		return button;
	}

	// The tracked catalog text of the link is plain; the anchor markup wraps
	// whatever language the last retranslation left in the label. The URL
	// itself never enters the caption — it is fixed by the activation.
	void relinkOnlineHelp()
	{
		if (!_onlineHelp)
			return;
		QString caption = _onlineHelp->text();
		if (caption.startsWith(QLatin1String("<a ")))
			return;
		_onlineHelp->setText(QString::fromUtf8("<a href='https://npp-user-manual.org/docs/user-defined-language-system/'>%1</a>")
			.arg(caption.toHtmlEscaped()));
	}

	// The dock/undock lifecycle of the original dialog: docking removes the
	// layered style and hides the pair BEFORE the panel reattaches, undocking
	// shows the pair and reapplies the fade when the checkbox is on. The Qt
	// mirror must be exact about one extra hazard the original never had:
	// a docked panel shares the MAIN window, so nothing may ever touch the
	// window opacity unless the dock genuinely is its own top-level window.
	void floatingChanged(bool floating)
	{
		if (!_transparency || !_opacity)
			return;
		if (!floating)
		{
			clearTransparency();
			_transparency->hide();
			_opacity->hide();
		}
		else
		{
			_transparency->show();
			_opacity->show();
			updateTransparency();
		}
	}

	void clearTransparency()
	{
		// Unconditional: at the topLevelChanged(false) notification the dock
		// is ALREADY not floating, so a floating guard here would never run —
		// the opacity byte is a plain widget property, resetting it can never
		// reach the main window because the dock widget is the target either
		// way, and the xcb window of a re-docked panel must not keep the
		// compositor property across the reparenting.
		if (auto *dock = qobject_cast<QDockWidget *>(parentWidget()))
			dock->setWindowOpacity(1.0);
		if (_opacityEffect)
		{
			delete _opacityEffect;
			_opacityEffect = nullptr;
			damageTree();
		}
	}

	bool eventFilter(QObject *watched, QEvent *event) override
	{
		// Fills the floating dock backing before its own painting — see the
		// constructor for why. Painting here and returning false lets the
		// dock paint its frame, title strip and every child right on top.
		if (event->type() == QEvent::Paint && watched == parentWidget())
		{
			auto *dock = static_cast<QWidget *>(watched);
			QPainter filler(dock);
			filler.fillRect(dock->rect(), dock->palette().color(QPalette::Window));
		}
		return QWidget::eventFilter(watched, event);
	}

	void damageTree()
	{
		auto *dock = qobject_cast<QDockWidget *>(parentWidget());
		QWidget *tree = dock ? static_cast<QWidget *>(dock) : this;
		tree->update();
		for (auto *child : tree->findChildren<QWidget *>())
			child->update();
	}

	// setTransparent/removeTransparent of the original for the floating panel
	// window — the verbatim port of the proven Style Configurator mechanism:
	// the slider byte is the alpha, xcb uses the window opacity property,
	// wayland the uniform per-pixel alpha of one effect on the content with
	// explicit recursive damage after every transition. Never the main
	// window: every window-level step is gated on the dock being floating.
	void updateTransparency()
	{
		if (!_transparency || !_opacity)
			return;
		_opacity->setEnabled(_transparency->isChecked());
		auto *dock = qobject_cast<QDockWidget *>(parentWidget());
		if (!dock || !dock->isFloating())
			return;
		const bool on = _transparency->isChecked();
		const double alpha = _opacity->value() / 255.0;
		if (QGuiApplication::platformName() == QStringLiteral("xcb"))
		{
			dock->setWindowOpacity(on ? alpha : 1.0);
			if (_opacityEffect)
			{
				delete _opacityEffect;
				_opacityEffect = nullptr;
			}
		}
		else
		{
			dock->setWindowOpacity(1.0);
			// One effect on the DOCK itself — the only single container whose
			// capture covers every pixel of the float window: the internal
			// title bar, the content and the frame margins alike. Measured on
			// real kwin_wayland over a magenta reference: the fade composites
			// uniformly at the slider byte through the translucent backing,
			// the docked appearance is pixel-identical, and live typing into
			// the line edits stays inside the fade — Qt redirects descendant
			// repaints through the effect-carrying ancestor. An effect on the
			// content alone can never fade the title strip; per-widget fades
			// are never uniform.
			if (on)
			{
				if (!_opacityEffect)
				{
					_opacityEffect = new QGraphicsOpacityEffect(dock);
					dock->setGraphicsEffect(_opacityEffect);
				}
				_opacityEffect->setOpacity(alpha);
			}
			else if (_opacityEffect)
			{
				delete _opacityEffect;
				_opacityEffect = nullptr;
			}
		}
		// The recursive damage matters on both paths — the mid-life effect
		// attachment otherwise leaves stale opaque child pixels, the measured
		// hazard documented at the Style Configurator original of this code.
		damageTree();
	}

	void buildFolderTab()
	{
		auto *page = new QWidget(this);
		auto *grid = new QGridLayout(page);
		// The Default-style group of the original (UserDefineDialog.rc
		// IDC_DEFAULT_DESCGROUP_STATIC) owns nothing but its Styler button.
		// IDC_WEB_HELP_DESCGROUP_STATIC/IDC_WEB_HELP_LINK of the original
		// (UserDefineDialog.rc:26-27): the Documentation group sits at the top
		// of the Folder tab and carries the one clickable static text — the
		// exact upstream URL, opened through the desktop services of the port.
		auto *documentation = new QGroupBox(sectionLabel("Folder", 21105), page);
		documentation->setObjectName(QStringLiteral("udlDocumentation"));
		track(documentation, "UserDefine/Folder", 21105);
		auto *docLayout = new QVBoxLayout(documentation);
		_onlineHelp = new QLabel(page);
		_onlineHelp->setObjectName(QStringLiteral("udlOnlineHelp"));
		_onlineHelp->setTextFormat(Qt::RichText);
		_onlineHelp->setTextInteractionFlags(Qt::TextBrowserInteraction);
		_onlineHelp->setText(sectionLabel("Folder", 21103));
		track(_onlineHelp, "UserDefine/Folder", 21103);
		relinkOnlineHelp();
		connect(_onlineHelp, &QLabel::linkActivated, page, [](const QString &) {
			NppAbout::openUrl(QStringLiteral("https://npp-user-manual.org/docs/user-defined-language-system/"));
		});
		docLayout->addWidget(_onlineHelp);
		grid->addWidget(documentation, 0, 0, 1, 3);
		auto *defaults = new QGroupBox(sectionLabel("Folder", 21101), page);
		track(defaults, "UserDefine/Folder", 21101);
		auto *defaultForm = new QFormLayout(defaults);
		defaultForm->addRow(stylerButton(defaults, "Folder", 21102, SCE_USER_STYLE_DEFAULT, QStringLiteral("udlStylerDefault")));
		grid->addWidget(defaults, 1, 0, 1, 3);
		_foldCompact = new QCheckBox(sectionLabel("Folder", 21106), page);
		_foldCompact->setObjectName(QStringLiteral("udlFoldCompact"));
		track(_foldCompact, "UserDefine/Folder", 21106);
		grid->addWidget(_foldCompact, 2, 0, 1, 3);
		connect(_foldCompact, &QCheckBox::toggled, this, [this] { edited(); });
		const struct { const char *section; int group; int keyword; int row; int styleId; const char *object; } specs[] = {
			{"Folder", 21220, SCE_USER_KWLIST_FOLDERS_IN_CODE1_OPEN, 3, SCE_USER_STYLE_FOLDER_IN_CODE1, "udlStylerFolderCode1"},
			{"Folder", 21320, SCE_USER_KWLIST_FOLDERS_IN_CODE2_OPEN, 4, SCE_USER_STYLE_FOLDER_IN_CODE2, "udlStylerFolderCode2"},
			{"Folder", 21420, SCE_USER_KWLIST_FOLDERS_IN_COMMENT_OPEN, 5, SCE_USER_STYLE_FOLDER_IN_COMMENT, "udlStylerFolderComment"}
		};
		for (const auto &spec : specs)
		{
			auto *group = new QGroupBox(sectionLabel(spec.section, spec.group), page);
			track(group, "UserDefine/Folder", spec.group);
			auto *form = new QFormLayout(group);
			// The original puts the Styler button at the top of its group,
			// ahead of the open/middle/close fields (21227/21327/21427 are
			// group-base + 7 in the catalog).
			form->addRow(stylerButton(group, "Folder", spec.group + 7, spec.styleId, QString::fromLatin1(spec.object)));
			addRow(form, spec.section, spec.group + 4, spec.keyword);
			addRow(form, spec.section, spec.group + 5, spec.keyword + 1);
			addRow(form, spec.section, spec.group + 6, spec.keyword + 2);
			grid->addWidget(group, spec.row, 0, 1, 3);
		}
		_tabs->addTab(scrollable(page), NppUiLanguage::attribute("UserDefine/Folder", "title", QStringLiteral("Folder && Default")));
	}

	void buildKeywordsTab()
	{
		auto *page = new QWidget(this);
		auto *grid = new QGridLayout(page);
		static const int groupIds[8] = {22101, 22201, 22301, 22401, 22451, 22501, 22551, 22601};
		static const int prefixIds[8] = {22121, 22221, 22321, 22421, 22471, 22521, 22571, 22621};
		_prefix.resize(8);
		for (int i = 0; i < 8; ++i)
		{
			auto *group = new QGroupBox(sectionLabel("Keywords", groupIds[i]), page);
			track(group, "UserDefine/Keywords", groupIds[i]);
			auto *form = new QFormLayout(group);
			auto *edit = keywordEdit(SCE_USER_KWLIST_KEYWORDS1 + i);
			if (i == 0)
				edit->setObjectName(QStringLiteral("udlKeywords1"));
			form->addRow(edit);
			auto *prefix = new QCheckBox(sectionLabel("Keywords", prefixIds[i]), group);
			prefix->setObjectName(QStringLiteral("udlPrefix%1").arg(i + 1));
			track(prefix, "UserDefine/Keywords", prefixIds[i]);
			connect(prefix, &QCheckBox::toggled, this, [this] { edited(); });
			_prefix[i] = prefix;
			form->addRow(prefix);
			// Catalog ids of the original: keyword-group Styler is group base + 21
			// (22122 .. 22622), one per keyword style KEYWORD1..KEYWORD8.
			form->addRow(stylerButton(group, "Keywords", groupIds[i] + 21, SCE_USER_STYLE_KEYWORD1 + i,
				QStringLiteral("udlStylerKeyword%1").arg(i + 1)));
			grid->addWidget(group, i / 2, i % 2);
		}
		_tabs->addTab(scrollable(page), NppUiLanguage::attribute("UserDefine/Keywords", "title", QStringLiteral("Keywords Lists")));
	}

	void buildCommentTab()
	{
		auto *page = new QWidget(this);
		auto *grid = new QGridLayout(page);
		_allowFoldComments = new QCheckBox(sectionLabel("Comment", 23001), page);
		_allowFoldComments->setObjectName(QStringLiteral("udlAllowFoldComments"));
		track(_allowFoldComments, "UserDefine/Comment", 23001);
		connect(_allowFoldComments, &QCheckBox::toggled, this, [this] { edited(); });
		grid->addWidget(_allowFoldComments, 0, 1);

		auto *position = new QGroupBox(sectionLabel("Comment", 23003), page);
		track(position, "UserDefine/Comment", 23003);
		auto *positionBox = new QVBoxLayout(position);
		_forceAnywhere = new QRadioButton(sectionLabel("Comment", 23004), position);
		_forceBol = new QRadioButton(sectionLabel("Comment", 23005), position);
		_forceWhitespace = new QRadioButton(sectionLabel("Comment", 23006), position);
		track(_forceAnywhere, "UserDefine/Comment", 23004);
		track(_forceBol, "UserDefine/Comment", 23005);
		track(_forceWhitespace, "UserDefine/Comment", 23006);
		_forceAnywhere->setObjectName(QStringLiteral("udlLineCommentAnywhere"));
		_forceBol->setObjectName(QStringLiteral("udlLineCommentBol"));
		_forceWhitespace->setObjectName(QStringLiteral("udlLineCommentWhitespace"));
		for (auto *radio : {_forceAnywhere, _forceBol, _forceWhitespace})
		{
			positionBox->addWidget(radio);
			connect(radio, &QRadioButton::toggled, this, [this] { edited(); });
		}
		grid->addWidget(position, 0, 0);

		auto addPart = [&](QVector<UdlKeywordEdit *> &target, int index, const QString &object, QWidget *parent, QFormLayout *form, int labelId) {
			auto *edit = new UdlKeywordEdit(parent, false, 2);
			edit->setObjectName(object);
			target[index] = edit;
			auto *caption = new QLabel(sectionLabel("Comment", labelId));
			caption->setBuddy(edit);
			edit->setAccessibleName(NppUiLanguage::plainCaption(caption->text()));
			track(caption, "UserDefine/Comment", labelId);
			form->addRow(caption, edit);
			connect(edit, &QPlainTextEdit::textChanged, this, [this] { edited(); });
		};
		_commentParts.resize(5);
		auto *line = new QGroupBox(sectionLabel("Comment", 23301), page);
		track(line, "UserDefine/Comment", 23301);
		auto *lineForm = new QFormLayout(line);
		addPart(_commentParts, 0, QStringLiteral("udlCommentLineOpen"), line, lineForm, 23323);
		addPart(_commentParts, 1, QStringLiteral("udlCommentLineContinue"), line, lineForm, 23324);
		addPart(_commentParts, 2, QStringLiteral("udlCommentLineClose"), line, lineForm, 23325);
		lineForm->addRow(stylerButton(line, "Comment", 23326, SCE_USER_STYLE_COMMENTLINE, QStringLiteral("udlStylerCommentLine")));
		grid->addWidget(line, 1, 0);
		auto *block = new QGroupBox(sectionLabel("Comment", 23101), page);
		track(block, "UserDefine/Comment", 23101);
		auto *blockForm = new QFormLayout(block);
		addPart(_commentParts, 3, QStringLiteral("udlCommentOpen"), block, blockForm, 23122);
		addPart(_commentParts, 4, QStringLiteral("udlCommentClose"), block, blockForm, 23123);
		blockForm->addRow(stylerButton(block, "Comment", 23124, SCE_USER_STYLE_COMMENT, QStringLiteral("udlStylerComment")));
		grid->addWidget(block, 1, 1);

		auto *numbers = new QGroupBox(sectionLabel("Comment", 23201), page);
		track(numbers, "UserDefine/Comment", 23201);
		auto *numberForm = new QFormLayout(numbers);
		addRow(numberForm, "Comment", 23230, SCE_USER_KWLIST_NUMBER_PREFIX1);
		addRow(numberForm, "Comment", 23232, SCE_USER_KWLIST_NUMBER_PREFIX2);
		addRow(numberForm, "Comment", 23234, SCE_USER_KWLIST_NUMBER_EXTRAS1);
		addRow(numberForm, "Comment", 23236, SCE_USER_KWLIST_NUMBER_EXTRAS2);
		addRow(numberForm, "Comment", 23238, SCE_USER_KWLIST_NUMBER_SUFFIX1);
		addRow(numberForm, "Comment", 23240, SCE_USER_KWLIST_NUMBER_SUFFIX2);
		addRow(numberForm, "Comment", 23242, SCE_USER_KWLIST_NUMBER_RANGE);
		auto *decimal = new QGroupBox(sectionLabel("Comment", 23244), numbers);
		track(decimal, "UserDefine/Comment", 23244);
		auto *decimalBox = new QHBoxLayout(decimal);
		_decimalDot = new QRadioButton(sectionLabel("Comment", 23245), decimal);
		_decimalComma = new QRadioButton(sectionLabel("Comment", 23246), decimal);
		_decimalBoth = new QRadioButton(sectionLabel("Comment", 23247), decimal);
		track(_decimalDot, "UserDefine/Comment", 23245);
		track(_decimalComma, "UserDefine/Comment", 23246);
		track(_decimalBoth, "UserDefine/Comment", 23247);
		_decimalDot->setObjectName(QStringLiteral("udlDecimalDot"));
		_decimalComma->setObjectName(QStringLiteral("udlDecimalComma"));
		_decimalBoth->setObjectName(QStringLiteral("udlDecimalBoth"));
		for (auto *radio : {_decimalDot, _decimalComma, _decimalBoth})
		{
			decimalBox->addWidget(radio);
			connect(radio, &QRadioButton::toggled, this, [this] { edited(); });
		}
		numberForm->addRow(decimal);
		numberForm->addRow(stylerButton(numbers, "Comment", 23220, SCE_USER_STYLE_NUMBER, QStringLiteral("udlStylerNumber")));
		grid->addWidget(numbers, 2, 0, 1, 2);

		_rawComments = uncappedLineEdit(this);
		_rawComments->setObjectName(QStringLiteral("udlComments"));
		_rawComments->hide();
		connect(_rawComments, &QLineEdit::textChanged, this, [this] {
			if (_loading)
				return;
			loadIndexedParts(_rawComments->text(), _commentParts);
			edited();
		});
		_tabs->addTab(scrollable(page), NppUiLanguage::attribute("UserDefine/Comment", "title", QStringLiteral("Comment && Number")));
	}

	void buildOperatorsTab()
	{
		auto *page = new QWidget(this);
		auto *grid = new QGridLayout(page);
		auto *operators = new QGroupBox(sectionLabel("Operator", 24101), page);
		track(operators, "UserDefine/Operator", 24101);
		auto *operatorForm = new QFormLayout(operators);
		addRow(operatorForm, "Operator", 24116, SCE_USER_KWLIST_OPERATORS1);
		addRow(operatorForm, "Operator", 24117, SCE_USER_KWLIST_OPERATORS2);
		operatorForm->addRow(stylerButton(operators, "Operator", 24113, SCE_USER_STYLE_OPERATOR, QStringLiteral("udlStylerOperator")));
		grid->addWidget(operators, 0, 0, 1, 2);
		_delimiterParts.resize(24);
		static const int base[8] = {24201, 24301, 24401, 24451, 24501, 24551, 24601, 24651};
		for (int i = 0; i < 8; ++i)
		{
			auto *group = new QGroupBox(sectionLabel("Operator", base[i]), page);
			track(group, "UserDefine/Operator", base[i]);
			auto *form = new QFormLayout(group);
			const int labelBase = base[i] + 19;
			const int part = i * 3;
			auto make = [&](int offset, const QString &kind, int labelId) {
				auto *edit = new UdlKeywordEdit(group, false, 2);
				edit->setObjectName(QStringLiteral("udlDelimiter%1%2").arg(i + 1).arg(kind));
				_delimiterParts[part + offset] = edit;
				auto *caption = new QLabel(sectionLabel("Operator", labelId));
				caption->setBuddy(edit);
				edit->setAccessibleName(NppUiLanguage::plainCaption(caption->text()));
				track(caption, "UserDefine/Operator", labelId);
				form->addRow(caption, edit);
				connect(edit, &QPlainTextEdit::textChanged, this, [this] { edited(); });
			};
			make(0, QStringLiteral("Open"), labelBase);
			make(1, QStringLiteral("Escape"), labelBase + 1);
			make(2, QStringLiteral("Close"), labelBase + 2);
			// Delimiter Styler is group base + 22 in the catalog (24223 .. 24673),
			// matching SCE_USER_STYLE_DELIMITER1..8 of the original handlers.
			form->addRow(stylerButton(group, "Operator", base[i] + 22, SCE_USER_STYLE_DELIMITER1 + i,
				QStringLiteral("udlStylerDelimiter%1").arg(i + 1)));
			grid->addWidget(group, 1 + i / 2, i % 2);
		}
		_rawDelimiters = uncappedLineEdit(this);
		_rawDelimiters->setObjectName(QStringLiteral("udlDelimiters"));
		_rawDelimiters->hide();
		connect(_rawDelimiters, &QLineEdit::textChanged, this, [this] {
			if (_loading)
				return;
			loadIndexedParts(_rawDelimiters->text(), _delimiterParts);
			edited();
		});
		_tabs->addTab(scrollable(page), NppUiLanguage::attribute("UserDefine/Operator", "title", QStringLiteral("Operators && Delimiter")));
	}

	void buildStylesTab()
	{
		auto *page = new QWidget(this);
		auto *layout = new QVBoxLayout(page);
		auto *top = new QHBoxLayout;
		_styleSelect = new QComboBox(page);
		_styleSelect->setObjectName(QStringLiteral("udlStyleSelect"));
		for (int i = 0; i < 24; ++i)
			_styleSelect->addItem(QString::fromLatin1(NppUdl::styleName(i)));
		top->addWidget(_styleSelect, 1);
		auto *styler = new QPushButton(sectionLabel("Folder", 21102), page);
		styler->setObjectName(QStringLiteral("udlStyler"));
		track(styler, "UserDefine/Folder", 21102);
		top->addWidget(styler);
		layout->addLayout(top);
		_styles = new QTableWidget(24, 7, page);
		_styles->setObjectName(QStringLiteral("udlStyleTable"));
		_styles->setHorizontalHeaderLabels({
			sectionLabel("StylerDialog", 25006), sectionLabel("StylerDialog", 25007), sectionLabel("StylerDialog", 25030),
			sectionLabel("StylerDialog", 25032), sectionLabel("StylerDialog", 25029), sectionLabel("StylerDialog", 25031), NppUiLanguage::port("udl.color-style")});
		for (int i = 0; i < 24; ++i)
			_styles->setVerticalHeaderItem(i, new QTableWidgetItem(QString::fromLatin1(NppUdl::styleName(i))));
		layout->addWidget(_styles, 1);
		_tabs->addTab(page, NppUiLanguage::attribute("UserDefine/StylerDialog", "title", QStringLiteral("Styler Dialog")));
		connect(_styles, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
			if (_loading || !item)
			{
				edited();
				return;
			}
			if (_colourEditGuard)
				return;
			const int column = item->column();
			if (column == 0 || column == 1)
			{
				const QString text = item->text();
				const QVariant foreign = item->data(foreignColourRole);
				// Empty is never "foreign verbatim": an untouched empty attribute
				// (the fgColor="" black) never raises an edit event, so an empty
				// text arriving here IS a deliberate clearing — inheritance.
				const bool foreignVerbatim = foreign.isValid() && !text.isEmpty() && text == foreign.toString();
				// A user rewrite of the cell always drops the foreign presence
				// marker — only byte-identical foreign text keeps it. This is
				// what makes clearing a foreign lowercase inheritance instead
				// of a stale-marker black.
				const bool valid = text.isEmpty() || strictUdlHexText(text) || foreignVerbatim;
				if (!valid)
				{
					// Refused exactly like the styler OK refusal: the cell goes
					// back to the last accepted text and nothing is committed.
					const QString prior = item->data(priorColourTextRole).toString();
					_colourEditGuard = true;
					item->setText(prior);
					_colourEditGuard = false;
					QMessageBox::warning(this, NppUiLanguage::port("udl.invalid-color-title"), NppUiLanguage::port("udl.invalid-color-message"));
					return;
				}
				if (!foreignVerbatim)
					item->setData(foreignColourRole, QVariant());
				// Fresh accepted input is stored normalized exactly like the
				// styler commit does — trimmed uppercase — so " 12AB34 " does
				// not reach the XML with its padding and fall out of the
				// strict parse into inheritance. The foreign verbatim path is
				// never normalized, and the re-entrant setText is swallowed by
				// the guard instead of recursing the validation.
				const QString normalized = text.trimmed().toUpper();
				if (!foreignVerbatim && !text.isEmpty() && text != normalized)
				{
					_colourEditGuard = true;
					item->setText(normalized);
					_colourEditGuard = false;
					item->setData(priorColourTextRole, normalized);
				}
				else
					item->setData(priorColourTextRole, text);
			}
			edited();
		});
		connect(_styles, &QTableWidget::currentCellChanged, _styleSelect, [this](int row, int, int, int) {
			if (row >= 0)
				_styleSelect->setCurrentIndex(row);
		});
		connect(_styleSelect, &QComboBox::currentIndexChanged, _styles, [this](int row) {
			if (row >= 0)
				_styles->setCurrentCell(row, 0);
		});
		connect(styler, &QPushButton::clicked, this, [this] { editStyle(_styleSelect->currentIndex()); });
	}

	void loadIndexedParts(const QString &encoded, const QVector<UdlKeywordEdit *> &parts)
	{
		for (int i = 0; i < parts.size(); ++i)
			if (parts[i])
				parts[i]->loadExactText(NppUdl::decodeIndexedPart(encoded, i));
	}

	// The indexed lists never rebuild wholesale. Without any real edit the
	// raw encoded original is authoritative byte-exact; with one, only the
	// edited parts canonicalize (convertTo of the original) and splice into
	// the preserved layout — other parts, alien tokens, unknown indices,
	// group whitespace, tabs and line breaks inside tokens all survive.
	QString indexedText(int list, const QVector<UdlKeywordEdit *> &parts) const
	{
		const QString raw = _loadedIndexedRaw.value(list);
		const QVector<QString> loaded = _loadedIndexedDisplay.value(list);
		QHash<int, QString> canonical;
		QHash<int, QString> editedDisplays;
		for (int i = 0; i < parts.size(); ++i)
		{
			if (!parts[i])
				continue;
			const QString current = parts[i]->exactText();
			if (i >= loaded.size() || current != loaded[i])
			{
				canonical.insert(i, NppUdl::canonicalIndexedPart(i, current));
				editedDisplays.insert(i, current);
			}
		}
		if (canonical.isEmpty())
			return raw;
		const QString result = NppUdl::spliceIndexedParts(raw, canonical);
		// The reparse oracle is the write gate for the indexed lists: when
		// the overlap of nested restarts makes the panel state genuinely
		// unrepresentable without silent loss, the divergence is reported
		// here and every write path (commit, export, switch, save-as, exit)
		// refuses with the conflict dialog instead of persisting corruption.
		const QString divergence = NppUdl::verifyIndexedSplice(raw, result, editedDisplays, parts.size());
		if (!divergence.isEmpty())
			_spliceAmbiguity = (list == SCE_USER_KWLIST_COMMENTS ? QStringLiteral("Comments ") : QStringLiteral("Delimiters ")) + divergence;
		return result;
	}

	void setRow(int row)
	{
		QSignalBlocker blocker(_combo);
		_combo->setCurrentIndex(row);
		_row = row;
		loadRow();
	}

	void reloadNames(int preferredRow)
	{
		_loading = true;
		const QString selected = currentName();
		_combo->clear();
		_combo->addItem(QStringLiteral("User Defined Language"));
		for (const auto &def : NppUdl::Store::instance().definitions())
			_combo->addItem(def.name);
		int row = preferredRow;
		if (row < 0 && !selected.isEmpty())
			row = _combo->findText(selected, Qt::MatchFixedString);
		if (row < 0 || row >= _combo->count())
			row = 0;
		_combo->setCurrentIndex(row);
		_row = row;
		_loading = false;
		loadRow();
	}

	void selectRow(int row)
	{
		if (!_loading)
			ensureStoreSync();
		if (_loading || row == _row)
			return;
		const int oldRow = _row;
		// The click target is an identity, not a position: a discard inside
		// the validations below rebuilds the combo from the reloaded store
		// and the same position may then belong to a different language.
		const QString targetName = row > 0 ? _combo->itemText(row) : QString();
		const QString oldRowName = oldRow > 0 ? _combo->itemText(oldRow) : QString();
		// Scratch values are not profile data, but they must survive a round trip
		// through another language just like the original generic UDL selection.
		// The round trip is validated like every other mutation: an
		// unrepresentable draft refuses the switch (Keep editing leaves the
		// active row unchanged), while Discard abandons the draft and lets the
		// switch proceed — the accepted scratch memory was never polluted, so
		// it still holds the last valid state for the way back.
		if (oldRow == 0)
		{
			NppUdl::Definition candidate;
			if (!collectCandidate(candidate, NppUdl::scratch()))
			{
				if (!ambiguityRefusal())
				{
					QSignalBlocker blocker(_combo);
					_combo->setCurrentIndex(oldRow);
					return;
				}
			}
			else
				NppUdl::scratch() = candidate;
		}
		else if (_dirty && !commit(oldRow - 1))
		{
			QSignalBlocker blocker(_combo);
			_combo->setCurrentIndex(oldRow);
			return;
		}
		// Positions mean nothing across the validation boundary: a successful
		// commit reloads the store and pulls in external additions/removals,
		// a discard rebuilds everything. The combo is resynced with the actual
		// store first — so row N+1 is guaranteed to be definition N again —
		// and only then is the click target resolved, strictly by identity.
		resyncComboToStore();
		int target = 0;
		if (row > 0)
		{
			target = _combo->findText(targetName, Qt::MatchFixedString);
			if (target < 0)
			{
				// The click target itself is gone externally. Falling back to
				// any position would write the user's next edit into whichever
				// language inherited it — the exact reviewed data loss. The
				// safe consistent state is the row the user actually came
				// from (now committed), or scratch when even that is gone.
				target = oldRowName.isEmpty() ? 0 : _combo->findText(oldRowName, Qt::MatchFixedString);
				if (target < 0)
					target = 0;
			}
		}
		_row = target;
		if (_combo->currentIndex() != target)
		{
			QSignalBlocker blocker(_combo);
			_combo->setCurrentIndex(target);
		}
		loadRow();
	}

	void loadRow()
	{
		_loading = true;
		NppUdl::Definition def;
		const int index = languageIndex();
		bool storedRow = false;
		if (const auto *stored = NppUdl::Store::instance().at(index))
		{
			def = *stored;
			storedRow = true;
		}
		else
			def = NppUdl::scratch();
		// The baseline the visible fields were loaded from. A store reload
		// with a live panel — a genuine external change picked up by the menu
		// refresh or a mutation of another language — adopts the new on-disk
		// truth into the store AND into the freshness digests while the fields
		// still show the old content. Comparing against this baseline at
		// commit time is what detects that silent adoption; without it the
		// next write would overwrite the external edit with stale fields and
		// the freshness check would not even fire, its baseline already moved.
		_loadedBaseValid = storedRow;
		if (storedRow)
		{
			_loadedBase = def;
			_loadedBaseName = def.name;
		}
		_ext->setText(def.extensions);
		_caseIgnored->setChecked(def.caseIgnored);
		_foldCompact->setChecked(def.foldCompact);
		_allowFoldComments->setChecked(def.allowFoldOfComments);
		_forceAnywhere->setChecked(def.forcePureLC == 0);
		_forceBol->setChecked(def.forcePureLC == 1);
		_forceWhitespace->setChecked(def.forcePureLC == 2);
		_decimalDot->setChecked(def.decimalSeparator == 0);
		_decimalComma->setChecked(def.decimalSeparator == 1);
		_decimalBoth->setChecked(def.decimalSeparator == 2);
		for (int i = 0; i < 8; ++i)
			_prefix[i]->setChecked(def.prefix[i]);
		for (auto it = _keywordEdits.begin(); it != _keywordEdits.end(); ++it)
		{
			const QString text = def.keywords[it.key()];
			it.value()->loadExactText(text);
			_loadedKeywordText[it.key()] = text;
			_keywordDirty.remove(it.key());
		}
		loadIndexedParts(def.keywords[SCE_USER_KWLIST_COMMENTS], _commentParts);
		loadIndexedParts(def.keywords[SCE_USER_KWLIST_DELIMITERS], _delimiterParts);
		for (const int list : {SCE_USER_KWLIST_COMMENTS, SCE_USER_KWLIST_DELIMITERS})
		{
			_loadedIndexedRaw[list] = def.keywords[list];
			const auto &parts = list == SCE_USER_KWLIST_COMMENTS ? _commentParts : _delimiterParts;
			QVector<QString> display(parts.size());
			for (int i = 0; i < parts.size(); ++i)
				display[i] = parts[i] ? parts[i]->exactText() : QString();
			_loadedIndexedDisplay[list] = display;
		}
		_rawComments->setText(def.keywords[SCE_USER_KWLIST_COMMENTS]);
		_rawDelimiters->setText(def.keywords[SCE_USER_KWLIST_DELIMITERS]);
		for (int row = 0; row < 24; ++row)
		{
			const auto &style = def.styles[row];
			const QStringList values{!style.foregroundRaw.isNull() ? style.foregroundRaw : NppUdl::hexColour(style.foreground),
				!style.backgroundRaw.isNull() ? style.backgroundRaw : NppUdl::hexColour(style.background),
				QString::number(style.fontStyle), style.fontSize ? QString::number(style.fontSize) : QString(), QString::number(style.nesting),
				style.fontName, QString::number(style.colorStyle)};
			for (int column = 0; column < values.size(); ++column)
			{
				auto *item = _styles->item(row, column);
				if (!item)
				{
					item = new QTableWidgetItem;
					_styles->setItem(row, column, item);
				}
				item->setText(values[column]);
				if (column == 0 || column == 1)
				{
					const QString raw = column == 0 ? style.foregroundRaw : style.backgroundRaw;
					item->setData(foreignColourRole, raw.isNull() ? QVariant() : QVariant(raw));
					item->setData(priorColourTextRole, values[column]);
				}
			}
		}
		const bool named = index >= 0;
		_ext->setVisible(named);
		_extLabel->setVisible(named);
		_rename->setVisible(named);
		_remove->setVisible(named);
		_dirty = false;
		_loading = false;
	}

	QString itemText(int row, int column) const
	{
		return _styles->item(row, column) ? _styles->item(row, column)->text() : QString();
	}

	void collect(NppUdl::Definition &def)
	{
		_spliceAmbiguity.clear();
		def.extensions = _ext->text().trimmed();
		def.caseIgnored = _caseIgnored->isChecked();
		def.foldCompact = _foldCompact->isChecked();
		def.allowFoldOfComments = _allowFoldComments->isChecked();
		def.forcePureLC = _forceBol->isChecked() ? 1 : _forceWhitespace->isChecked() ? 2 : 0;
		def.decimalSeparator = _decimalComma->isChecked() ? 1 : _decimalBoth->isChecked() ? 2 : 0;
		for (int i = 0; i < 8; ++i)
			def.prefix[i] = _prefix[i]->isChecked();
		for (auto it = _keywordEdits.begin(); it != _keywordEdits.end(); ++it)
		{
			// Byte-exact preservation of values the user never edited: the
			// multiline widget normalizes lone CR/CRLF and unicode line
			// separators into \n paragraphs (carriage returns enter the XML
			// only through character references like &#xD;), so re-reading an
			// untouched field would silently alter the stored list even when a
			// completely different setting was the only edit. The loaded
			// original is authoritative while the field carries no real edit;
			// editing and undoing all the way back is free as well, because the
			// visible bytes then match the original again.
			if (!_keywordDirty.contains(it.key()))
				def.keywords[it.key()] = _loadedKeywordText.value(it.key());
			else
				def.keywords[it.key()] = it.value()->exactText();
		}
		def.keywords[SCE_USER_KWLIST_COMMENTS] = indexedText(SCE_USER_KWLIST_COMMENTS, _commentParts);
		def.keywords[SCE_USER_KWLIST_DELIMITERS] = indexedText(SCE_USER_KWLIST_DELIMITERS, _delimiterParts);
		{
			QSignalBlocker blockComments(_rawComments), blockDelimiters(_rawDelimiters);
			_rawComments->setText(def.keywords[SCE_USER_KWLIST_COMMENTS]);
			_rawDelimiters->setText(def.keywords[SCE_USER_KWLIST_DELIMITERS]);
		}
		for (int row = 0; row < 24; ++row)
		{
			auto &style = def.styles[row];
			style.present = true;
			// The empty cell is ambiguous on its own: foreign fgColor="" is
			// black while a truly absent colour inherits. The presence marker
			// stored with the cell at load time decides; a user edit rewrites
			// the cell wholesale and drops the marker, so cleared-by-hand is
			// always inheritance.
			for (int colourColumn = 0; colourColumn < 2; ++colourColumn)
			{
				const QString text = itemText(row, colourColumn);
				auto *cell = _styles->item(row, colourColumn);
				const QVariant foreign = cell ? cell->data(foreignColourRole) : QVariant();
				int &target = colourColumn == 0 ? style.foreground : style.background;
				QString &raw = colourColumn == 0 ? style.foregroundRaw : style.backgroundRaw;
				raw = QString();
				if (text.isEmpty())
				{
					if (foreign.isValid())
					{
						target = 0;
						raw = QStringLiteral("");
					}
					else
						target = -1;
					continue;
				}
				target = NppUdl::colour(text);
				const QString canonical = target >= 0 ? NppUdl::hexColour(target) : QString();
				if (text != canonical)
					raw = text;
			}
			style.fontStyle = itemText(row, 2).toInt();
			style.fontSize = itemText(row, 3).toInt();
			style.nesting = itemText(row, 4).toInt();
			style.fontName = itemText(row, 5);
			style.colorStyle = itemText(row, 6).isEmpty() ? 3 : itemText(row, 6).toInt();
		}
	}

	// The single validation gate of every mutation path: collect the visible
	// state into a COPY of base — never directly into the accepted model —
	// and verify the indexed splice by reparse. True means the candidate is
	// representable and may be adopted (scratch memory, store write, export,
	// preview); false leaves the divergence in _spliceAmbiguity with no
	// accepted state touched, so the last valid model stays authoritative
	// while the draft remains in the widgets for correction.
	bool collectCandidate(NppUdl::Definition &def, const NppUdl::Definition &base)
	{
		def = base;
		collect(def);
		return _spliceAmbiguity.isEmpty();
	}

	bool ambiguityRefusal()
	{
		return writeRefusalBox(_spliceAmbiguity, NppUiLanguage::port("udl.ambiguous-write-message"));
	}

	void edited()
	{
		if (_loading)
			return;
		ensureStoreSync();
		_dirty = true;
		if (_row == 0)
		{
			// Live scratch updates keep their upstream behaviour for every
			// representable state. An unrepresentable intermediate state is
			// neither written into the accepted scratch model nor fed to the
			// preview — redecoding it would mix foreign bytes into other
			// parts — the widgets simply keep the draft until the user
			// resolves it or a decision point refuses.
			NppUdl::Definition candidate;
			if (collectCandidate(candidate, NppUdl::scratch()))
			{
				NppUdl::scratch() = candidate;
				if (_preview)
					_preview(NppUdl::scratch());
			}
			return;
		}
		if (_preview)
		{
			const int index = languageIndex();
			const auto *stored = NppUdl::Store::instance().at(index);
			if (stored)
			{
				NppUdl::Definition candidate;
				if (collectCandidate(candidate, *stored))
					_preview(candidate);
			}
		}
	}

	void errorBox(const QString &error)
	{
		QMessageBox::warning(this, NppUiLanguage::message("UDLNewNameError", "title", QStringLiteral("UDL Error")),
			error.isEmpty() ? NppUiLanguage::message("UDLNewNameError", "message") : error);
	}

	bool writeRefusalBox(const QString &error, const QString &message = QString())
	{
		QMessageBox box(QMessageBox::Warning, NppUiLanguage::message("UDLNewNameError", "title", QStringLiteral("UDL Error")),
			message.isEmpty() ? NppUiLanguage::port("udl.write-refusal-message") : message, QMessageBox::NoButton, this);
		box.setObjectName(QStringLiteral("udlWriteRefusal"));
		if (!error.isEmpty())
			box.setInformativeText(error);
		auto *keep = box.addButton(NppUiLanguage::port("udl.write-refusal-keep"), QMessageBox::AcceptRole);
		auto *discard = box.addButton(NppUiLanguage::port("udl.write-refusal-discard"), QMessageBox::DestructiveRole);
		box.setDefaultButton(qobject_cast<QPushButton *>(keep));
		box.setEscapeButton(qobject_cast<QPushButton *>(keep));
		box.exec();
		if (box.clickedButton() != discard)
			return false;
		discardChanges();
		return true;
	}

	void duplicateNameBox()
	{
		QMessageBox::warning(this, NppUiLanguage::message("UDLNewNameError", "title"), NppUiLanguage::message("UDLNewNameError", "message"));
	}

	QString askName(const QString &titleKey, const QString &initial)
	{
		QDialog dialog(this);
		dialog.setObjectName(QStringLiteral("udlNameDialog"));
		dialog.setWindowTitle(NppUiLanguage::misc(titleKey.toLatin1().constData()));
		dialog.setModal(true);
		auto *layout = new QVBoxLayout(&dialog);
		auto *form = new QFormLayout;
		auto *edit = uncappedLineEdit(&dialog);
		edit->setText(initial);
		edit->setObjectName(QStringLiteral("udlNameEdit"));
		edit->selectAll();
		form->addRow(NppUiLanguage::misc("common-name"), edit);
		layout->addLayout(form);
		auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
		buttons->button(QDialogButtonBox::Ok)->setText(NppUiLanguage::misc("common-ok"));
		buttons->button(QDialogButtonBox::Cancel)->setText(NppUiLanguage::misc("common-cancel"));
		layout->addWidget(buttons);
		connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
		if (dialog.exec() != QDialog::Accepted)
			return {};
		return edit->text().trimmed();
	}

	bool validNewName(const QString &name)
	{
		if (name.isEmpty())
			return false;
		if (NppUdl::Store::instance().byName(name))
		{
			duplicateNameBox();
			return false;
		}
		return true;
	}

	void createLanguage(bool saveAs)
	{
		ensureStoreSync();
		const int index = languageIndex();
		if (saveAs && index < 0)
			saveAs = false;
		// Capture the source identity before commit(): its refusal dialogs may
		// discard and reload the store, invalidating every position.
		QString sourceName;
		if (saveAs)
			if (const auto *stored = NppUdl::Store::instance().at(index))
				sourceName = stored->name;
		if (index >= 0 && _dirty && !commit())
			return;
		if (index < 0)
		{
			NppUdl::Definition candidate;
			if (!collectCandidate(candidate, NppUdl::scratch()))
			{
				if (!ambiguityRefusal())
					return;
			}
			else
				NppUdl::scratch() = candidate;
		}
		const QString name = askName(saveAs ? QStringLiteral("userdefined-title-save") : QStringLiteral("userdefined-title-new"), QString());
		if (!validNewName(name))
			return;
		const auto before = snapshot();
		NppUdl::Definition def;
		if (saveAs)
		{
			// Re-resolve the source by identity: the position captured before
			// the commit and the name dialog proves nothing after a reload,
			// and a missing original must not clone whichever neighbour now
			// occupies its slot.
			const int source = resolveIndexByName(sourceName);
			if (source < 0)
				return;
			def = *NppUdl::Store::instance().at(source);
		}
		else
			def = NppUdl::scratch();
		def.name = name;
		def.sourcePath = NppUdl::Store::instance().defaultPath();
		QString error;
		if (!NppUdl::Store::instance().add(def, &error))
		{
			errorBox(error);
			return;
		}
		afterMutation(before);
		reloadNames(0);
		const int row = _combo->findText(name, Qt::MatchFixedString);
		if (row >= 0)
			setRow(row);
	}

	void renameLanguage()
	{
		ensureStoreSync();
		const int index = languageIndex();
		const auto *old = NppUdl::Store::instance().at(index);
		if (!old)
			return;
		// Capture the identity before the first modal boundary; neither the
		// index nor the pointer is usable after any discard-triggered reload.
		// The base is copied out of the store — no store pointer is ever
		// dereferenced after the modal name dialog.
		const QString originalName = old->name;
		const NppUdl::Definition baseCopy = *old;
		const QString name = askName(QStringLiteral("userdefined-title-rename"), baseCopy.name);
		if (name.isEmpty() || name == originalName)
			return;
		if (!validNewName(name))
			return;
		NppUdl::Definition def;
		if (!collectCandidate(def, baseCopy))
		{
			if (!ambiguityRefusal())
				return;
			// Discarded: the panel adopted the on-disk truth again, so the
			// rename proceeds from the reloaded state rather than the draft —
			// but only if the original language still exists under its name.
			// An externally inserted neighbour must never be renamed instead,
			// and an externally removed or replaced target aborts the command.
			const int fresh = resolveIndexByName(originalName);
			if (fresh < 0)
				return;
			def = *NppUdl::Store::instance().at(fresh);
		}
		// Re-resolve the write target by identity even on the direct path:
		// the position captured before the modals is not proof of anything.
		const int target = resolveIndexByName(originalName);
		if (target < 0)
			return;
		def.name = name;
		const auto before = snapshot();
		QString error;
		if (!NppUdl::Store::instance().replace(target, def, &error, originalName))
		{
			errorBox(error);
			return;
		}
		afterMutation(before);
		reloadNames(0);
		const int row = _combo->findText(name, Qt::MatchFixedString);
		if (row >= 0)
			setRow(row);
		_dirty = false;
	}

	void removeLanguage()
	{
		ensureStoreSync();
		const int index = languageIndex();
		const auto *old = NppUdl::Store::instance().at(index);
		if (!old)
			return;
		const QString victimName = old->name;
		if (QMessageBox::question(this, NppUiLanguage::message("UDLRemoveCurrentLang", "title"),
			NppUiLanguage::message("UDLRemoveCurrentLang", "message"), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
			return;
		// Re-resolve the victim by identity after the modal: only the exact
		// language the user confirmed may be removed, never a positional
		// neighbour of a shifted store.
		const int victim = resolveIndexByName(victimName);
		if (victim < 0)
			return;
		const auto before = snapshot();
		QString error;
		if (!NppUdl::Store::instance().remove(victim, &error))
		{
			errorBox(error);
			return;
		}
		afterMutation(before);
		reloadNames(qMin(victim + 1, _combo->count() - 1));
		_dirty = false;
	}

	void importLanguage()
	{
		ensureStoreSync();
		if (_dirty && !commit())
			return;
		const QString path = QFileDialog::getOpenFileName(this, NppUiLanguage::dialog("UserDefine", 20015), QString(), QStringLiteral("UDL (*.xml);;All files (*)"));
		if (path.isEmpty())
			return;
		const auto before = snapshot();
		int added = 0;
		QString error;
		if (!NppUdl::Store::instance().importFile(path, &added, &error) || added == 0)
		{
			// Capacity refusal carries a precise reason: a package that does
			// not fit would otherwise surface as an unexplained generic
			// failure, indistinguishable from malformed XML.
			const QString message = error == QLatin1String("language limit")
				? NppUiLanguage::port("udl.import-limit-message").arg(NppUdl::maxCount)
				: NppUiLanguage::message("UDL_importFails", "message");
			QMessageBox box(QMessageBox::Warning, NppUiLanguage::message("UDL_importFails", "title"), message, QMessageBox::Ok, this);
			box.setObjectName(QStringLiteral("udlImportFailed"));
			box.exec();
			return;
		}
		afterMutation(before);
		QMessageBox::information(this, NppUiLanguage::message("UDL_importSuccessful", "title"), NppUiLanguage::message("UDL_importSuccessful", "message"));
		reloadNames(_row < _combo->count() ? _row : 0);
	}

	QString chooseExportPath(const QString &suggestedName)
	{
		// Start in the user's document area rather than beside the executable:
		// export is a user-document operation and must never write profile data.
		QString directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
		if (directory.isEmpty())
			directory = QDir::homePath();
		QFileDialog picker(this, NppUiLanguage::dialog("UserDefine", 20016), directory, QStringLiteral("UDL (*.xml);;All files (*)"));
		picker.setObjectName(QStringLiteral("udlExportFileDialog"));
		picker.selectFile(QDir(directory).absoluteFilePath(suggestedName));
		picker.setAcceptMode(QFileDialog::AcceptSave);
		picker.setFileMode(QFileDialog::AnyFile);
		picker.setDefaultSuffix(QStringLiteral("xml"));
		picker.setOption(QFileDialog::DontConfirmOverwrite, true);
		if (picker.exec() != QDialog::Accepted || picker.selectedFiles().isEmpty())
			return {};
		const QString path = picker.selectedFiles().constFirst();
		if (!QFileInfo::exists(path))
			return path;
		QMessageBox confirm(QMessageBox::Warning, NppUiLanguage::port("project.confirm-overwrite-title"),
			NppUiLanguage::port("project.confirm-overwrite-message").replace("%1", QFileInfo(path).fileName()), QMessageBox::NoButton, this);
		confirm.setObjectName(QStringLiteral("udlOverwriteConfirm"));
		auto *overwrite = confirm.addButton(NppUiLanguage::port("project.confirm-overwrite-overwrite"), QMessageBox::AcceptRole);
		confirm.addButton(NppUiLanguage::port("project.confirm-overwrite-cancel"), QMessageBox::RejectRole);
		confirm.exec();
		return confirm.clickedButton() == overwrite ? path : QString();
	}

	void exportLanguage()
	{
		ensureStoreSync();
		const int index = languageIndex();
		const auto *stored = NppUdl::Store::instance().at(index);
		if (!stored)
		{
			QMessageBox::information(this, NppUiLanguage::message("UDL_saveBeforeImport", "title"), NppUiLanguage::message("UDL_saveBeforeImport", "message"));
			return;
		}
		auto def = *stored;
		collect(def);
		if (!_spliceAmbiguity.isEmpty())
		{
			writeRefusalBox(_spliceAmbiguity, NppUiLanguage::port("udl.ambiguous-write-message"));
			return;
		}
		const QString path = chooseExportPath(def.name + QStringLiteral(".xml"));
		if (path.isEmpty())
			return;
		QString error;
		if (!NppUdl::Store::instance().exportDefinition(def, path, &error))
		{
			QMessageBox::warning(this, NppUiLanguage::message("UDL_exportFails", "title"), NppUiLanguage::message("UDL_exportFails", "message"));
			return;
		}
		QMessageBox::information(this, NppUiLanguage::message("UDL_exportSuccessful", "title"), NppUiLanguage::message("UDL_exportSuccessful", "message"));
	}

	static int maskForObject(const QString &object, bool *ok)
	{
		static const QHash<QString, int> masks = {
			{QStringLiteral("Delimiter1"), SCE_USER_MASK_NESTING_DELIMITER1}, {QStringLiteral("Delimiter2"), SCE_USER_MASK_NESTING_DELIMITER2},
			{QStringLiteral("Delimiter3"), SCE_USER_MASK_NESTING_DELIMITER3}, {QStringLiteral("Delimiter4"), SCE_USER_MASK_NESTING_DELIMITER4},
			{QStringLiteral("Delimiter5"), SCE_USER_MASK_NESTING_DELIMITER5}, {QStringLiteral("Delimiter6"), SCE_USER_MASK_NESTING_DELIMITER6},
			{QStringLiteral("Delimiter7"), SCE_USER_MASK_NESTING_DELIMITER7}, {QStringLiteral("Delimiter8"), SCE_USER_MASK_NESTING_DELIMITER8},
			{QStringLiteral("Comment"), SCE_USER_MASK_NESTING_COMMENT}, {QStringLiteral("CommentLine"), SCE_USER_MASK_NESTING_COMMENT_LINE},
			{QStringLiteral("Keyword1"), SCE_USER_MASK_NESTING_KEYWORD1}, {QStringLiteral("Keyword2"), SCE_USER_MASK_NESTING_KEYWORD2},
			{QStringLiteral("Keyword3"), SCE_USER_MASK_NESTING_KEYWORD3}, {QStringLiteral("Keyword4"), SCE_USER_MASK_NESTING_KEYWORD4},
			{QStringLiteral("Keyword5"), SCE_USER_MASK_NESTING_KEYWORD5}, {QStringLiteral("Keyword6"), SCE_USER_MASK_NESTING_KEYWORD6},
			{QStringLiteral("Keyword7"), SCE_USER_MASK_NESTING_KEYWORD7}, {QStringLiteral("Keyword8"), SCE_USER_MASK_NESTING_KEYWORD8},
			{QStringLiteral("Operator1"), SCE_USER_MASK_NESTING_OPERATORS1}, {QStringLiteral("Operator2"), SCE_USER_MASK_NESTING_OPERATORS2},
			{QStringLiteral("Numbers"), SCE_USER_MASK_NESTING_NUMBERS}
		};
		*ok = masks.contains(object);
		return masks.value(object);
	}

	// Qt::UserRole marker on the colour cells: valid QVariant (even an empty
	// string) means the loaded foreign text was non-canonical — including the
	// fgColor="" black — and the cell text is verbatim foreign data.
	static constexpr int foreignColourRole = Qt::UserRole + 7;
	// The last accepted text of the colour cell — the restore target when a
	// direct table edit fails the strict validation. Updated on load and on
	// every accepted edit, never on a refused one.
	static constexpr int priorColourTextRole = Qt::UserRole + 8;

	// Manual colour input is strict everywhere — exactly six ASCII hex digits
	// after trim or explicit clearing for inheritance — in the styler dialog
	// and in direct table edits alike. Reading the XML stays the lenient
	// strtol parse; this predicate governs only what the USER types.
	static bool strictUdlHexText(const QString &text)
	{
		const QString trimmed = text.trimmed();
		if (trimmed.size() != 6)
			return false;
		for (const QChar c : trimmed)
			if (!((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('a') && c <= QLatin1Char('f')) || (c >= QLatin1Char('A') && c <= QLatin1Char('F'))))
				return false;
		return true;
	}

	void editStyle(int row)
	{
		if (row < 0 || row >= 24)
			return;
		QDialog dialog(this);
		dialog.setObjectName(QStringLiteral("udlStylerDialog"));
		dialog.setWindowTitle(NppUiLanguage::attribute("UserDefine/StylerDialog", "title", QStringLiteral("Styler Dialog")));
		dialog.setModal(true);
		auto *layout = new QVBoxLayout(&dialog);
		auto *form = new QFormLayout;
		layout->addLayout(form);
		// IDC_STYLER_COMBO_FONT_NAME/IDC_STYLER_COMBO_FONT_SIZE of the original
		// (UserDefineDialog.rc:263-264) are both CBS_DROPDOWNLIST — a choice
		// from the list only, never free text. The font list of the original
		// opens with the empty inheritance entry followed by the enumerated
		// families (Parameters.cpp:2128-2142); the size list is exactly the
		// stock fontSizeStrs table (NppConstants.h:302). A family or size the
		// host does not offer — a missing font, an arbitrary XML size — is
		// inserted as a temporary item exactly like the style configurator
		// does: visible, selectable and preserved verbatim until the user
		// deliberately picks another entry. Because activation is the only
		// user-driven signal, nothing the popup mechanics or Qt autoselection
		// does can rewrite the loaded value behind the user's back.
		const QString fontNameText = itemText(row, 5);
		const QString fontSizeText = itemText(row, 3);
		auto selectComboValue = [](QComboBox *combo, const QString &text) {
			int index = combo->findText(text);
			if (index < 0 && !text.isEmpty())
			{
				combo->insertItem(0, text);
				combo->setItemData(0, true, Qt::UserRole + 1);
				index = 0;
			}
			combo->setCurrentIndex(index >= 0 ? index : 0);
		};
		auto *fontName = new QFontComboBox(&dialog);
		fontName->setObjectName(QStringLiteral("udlStyleFontName"));
		fontName->setEditable(false);
		fontName->insertItem(0, QString());
		selectComboValue(fontName, fontNameText);
		form->addRow(sectionLabel("StylerDialog", 25031), fontName);
		auto *fontSize = new QComboBox(&dialog);
		fontSize->setObjectName(QStringLiteral("udlStyleFontSize"));
		fontSize->setEditable(false);
		fontSize->addItem(QString());
		for (int size : {5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28})
			fontSize->addItem(QString::number(size));
		selectComboValue(fontSize, fontSizeText);
		form->addRow(sectionLabel("StylerDialog", 25032), fontSize);
		bool fontNameTouched = false, fontSizeTouched = false;
		connect(fontName, &QComboBox::activated, &dialog, [&fontNameTouched](int) { fontNameTouched = true; });
		connect(fontSize, &QComboBox::activated, &dialog, [&fontSizeTouched](int) { fontSizeTouched = true; });
		// The ColourPicker swatches of the original (UserDefineDialog.cpp:1877-1896):
		// a colour-filled button beside each colour row opens the colour picker
		// dialog; a cancelled picker changes nothing. The port keeps the exact
		// manual hex input as well — both views stay synchronized: typing a
		// valid hex repaints the swatch, picking a colour writes the uppercase
		// hex. An unparseable or empty value paints no swatch and is NEVER
		// silently replaced by another colour.
		// Manual input is STRICT — exactly six ASCII hex digits after trim or
		// explicit clearing for inheritance — even though reading the XML is
		// the lenient strtol parse of the original: 0x1234 or +12345 must
		// never slip through as if they were colours. One shared predicate
		// drives both the swatch preview and the OK validation of both rows.
		auto strictHexText = [](const QString &text) { return strictUdlHexText(text); };
		// The display colour of the STORED bytes is the lenient strtol parse of
		// the original — the same value the lexer applies — so the swatch and
		// the picker start position always match the real effective colour:
		// fgColor="" paints black, an extended 01010203 paints its low RGB.
		// Fresh user input stays strict — exactly six ASCII hex digits or a
		// deliberate clear for inheritance — and never repaints on garbage.
		auto colourRefToQColor = [](int cr) -> QColor {
			// No sign test: the caller gates on parseColour validity, so the
			// exact bits of a valid negative XML colour (-1 white, -2 #FFFFFE)
			// reach the swatch and the picker exactly like the lexer.
			return QColor::fromRgb(0xff000000u | quint32((cr & 0xff) << 16) | quint32(cr & 0xff00) | quint32((cr >> 16) & 0xff));
		};
		auto effectiveColour = [strictHexText, colourRefToQColor](const QString &text, const QString &loaded, bool emptyIsBlack) -> QColor {
			if (text.isEmpty())
			{
				if (text == loaded && emptyIsBlack)
					return QColor(Qt::black);
				return QColor();
			}
			if (text == loaded)
			{
				int parsed = 0;
				if (NppUdl::parseColour(text, parsed))
					return colourRefToQColor(parsed);
				return QColor();
			}
			if (!strictHexText(text))
				return QColor();
			return QColor::fromRgb(0xff000000u | text.trimmed().toUInt(nullptr, 16));
		};
		auto paintSwatch = [](QPushButton *swatch, const QColor &colour) {
			if (colour.isValid())
				swatch->setStyleSheet(QStringLiteral("background:%1").arg(colour.name()));
			else
				swatch->setStyleSheet(QString());
		};
		auto addColourRow = [&](int column, const QString &hexObject, const QString &swatchObject, int labelId, QLineEdit **hexOut, QPushButton **swatchOut) {
			auto *hex = uncappedLineEdit(&dialog);
			hex->setText(itemText(row, column));
			hex->setObjectName(hexObject);
			const QString loaded = itemText(row, column);
			// The empty-attribute black of the XML arrives through the foreign
			// presence marker of the cell: carrier valid + empty text is black,
			// carrier absent + empty text is inheritance.
			auto *cell = _styles->item(row, column);
			const bool emptyIsBlack = cell && cell->data(foreignColourRole).isValid() && loaded.isEmpty();
			auto displayColour = [effectiveColour, loaded, emptyIsBlack](const QString &text) {
				return effectiveColour(text, loaded, emptyIsBlack);
			};
			auto *swatch = new QPushButton(&dialog);
			swatch->setObjectName(swatchObject);
			swatch->setAccessibleName(sectionLabel("StylerDialog", labelId));
			swatch->setFixedSize(28, 24);
			paintSwatch(swatch, displayColour(hex->text()));
			connect(hex, &QLineEdit::textChanged, &dialog, [swatch, displayColour, paintSwatch](const QString &text) {
				paintSwatch(swatch, displayColour(text));
			});
			connect(swatch, &QPushButton::clicked, &dialog, [hex, swatch, displayColour] {
				const QColor current = displayColour(hex->text());
				const QColor chosen = QColorDialog::getColor(current.isValid() ? current : QColor(Qt::black), swatch);
				if (!chosen.isValid())
					return;
				hex->setText(QStringLiteral("%1").arg(chosen.rgb() & 0xffffff, 6, 16, QLatin1Char('0')).toUpper());
			});
			auto *rowLayout = new QHBoxLayout;
			rowLayout->addWidget(hex, 1);
			rowLayout->addWidget(swatch, 0);
			form->addRow(sectionLabel("StylerDialog", labelId), rowLayout);
			*hexOut = hex;
			*swatchOut = swatch;
		};
		const QString fgLoaded = itemText(row, 0);
		const QString bgLoaded = itemText(row, 1);
		QLineEdit *fg = nullptr, *bg = nullptr;
		QPushButton *fgSwatch = nullptr, *bgSwatch = nullptr;
		addColourRow(0, QStringLiteral("udlStyleFgColor"), QStringLiteral("udlStyleFgSwatch"), 25006, &fg, &fgSwatch);
		addColourRow(1, QStringLiteral("udlStyleBgColor"), QStringLiteral("udlStyleBgSwatch"), 25007, &bg, &bgSwatch);
		const QString fontStyleText = itemText(row, 2);
		const int fontStyle = fontStyleText.toInt();
		// STYLE_NOT_USED neutralization of the original (UserDefineDialog.cpp:1846):
		// -1 means "inherit the default", it is NOT a bit set — every bit of -1
		// reads as set in two's complement, so the checkboxes must be computed
		// from FONTSTYLE_NONE instead of lighting bold+italic+underline.
		const int fontStyleDisplay = fontStyle < 0 ? 0 : fontStyle;
		auto *bold = new QCheckBox(sectionLabel("StylerDialog", 25001), &dialog);
		auto *italic = new QCheckBox(sectionLabel("StylerDialog", 25002), &dialog);
		auto *underline = new QCheckBox(sectionLabel("StylerDialog", 25003), &dialog);
		bold->setObjectName(QStringLiteral("udlStyleBold"));
		italic->setObjectName(QStringLiteral("udlStyleItalic"));
		underline->setObjectName(QStringLiteral("udlStyleUnderline"));
		bold->setChecked(fontStyleDisplay & 1);
		italic->setChecked(fontStyleDisplay & 2);
		underline->setChecked(fontStyleDisplay & 4);
		// Inheritance has no checkbox of its own, so the original -1 survives
		// only as long as the user never touches the three boxes: the first
		// toggle — even an exploratory check/uncheck of the same box — commits
		// the style to the explicit bit set shown at that moment. Untouched
		// boxes keep the stored value verbatim through any other edit.
		bool fontStyleTouched = false;
		for (auto *box : {bold, italic, underline})
			connect(box, &QCheckBox::toggled, &dialog, [&fontStyleTouched] { fontStyleTouched = true; });
		auto *flags = new QHBoxLayout;
		flags->addWidget(bold);
		flags->addWidget(italic);
		flags->addWidget(underline);
		form->addRow(flags);
		const int colorStyle = itemText(row, 6).isEmpty() ? 3 : itemText(row, 6).toInt();
		auto *fgTransparent = new QCheckBox(sectionLabel("StylerDialog", 25033), &dialog);
		auto *bgTransparent = new QCheckBox(sectionLabel("StylerDialog", 25034), &dialog);
		fgTransparent->setObjectName(QStringLiteral("udlStyleFgTransparent"));
		bgTransparent->setObjectName(QStringLiteral("udlStyleBgTransparent"));
		fgTransparent->setChecked(!(colorStyle & 1));
		bgTransparent->setChecked(!(colorStyle & 2));
		auto syncColourEnabled = [](QCheckBox *transparent, QLineEdit *hex, QPushButton *swatch) {
			const bool enabled = !transparent->isChecked();
			hex->setEnabled(enabled);
			swatch->setEnabled(enabled);
		};
		syncColourEnabled(fgTransparent, fg, fgSwatch);
		syncColourEnabled(bgTransparent, bg, bgSwatch);
		connect(fgTransparent, &QCheckBox::toggled, &dialog, [=] { syncColourEnabled(fgTransparent, fg, fgSwatch); });
		connect(bgTransparent, &QCheckBox::toggled, &dialog, [=] { syncColourEnabled(bgTransparent, bg, bgSwatch); });
		form->addRow(sectionLabel("StylerDialog", 25006), fgTransparent);
		form->addRow(sectionLabel("StylerDialog", 25007), bgTransparent);

		auto *nestingGroup = new QGroupBox(sectionLabel("StylerDialog", 25029), &dialog);
		auto *nestingGrid = new QGridLayout(nestingGroup);
		const QStringList names = {"Delimiter1", "Delimiter2", "Delimiter3", "Delimiter4", "Delimiter5", "Delimiter6", "Delimiter7", "Delimiter8",
			"Comment", "CommentLine", "Keyword1", "Keyword2", "Keyword3", "Keyword4", "Keyword5", "Keyword6", "Keyword7", "Keyword8",
			"Operator1", "Operator2", "Numbers"};
		static const QHash<QString, int> labelIds = {
			{QStringLiteral("Delimiter1"), 25008}, {QStringLiteral("Delimiter2"), 25009}, {QStringLiteral("Delimiter3"), 25010}, {QStringLiteral("Delimiter4"), 25011},
			{QStringLiteral("Delimiter5"), 25012}, {QStringLiteral("Delimiter6"), 25013}, {QStringLiteral("Delimiter7"), 25014}, {QStringLiteral("Delimiter8"), 25015},
			{QStringLiteral("Comment"), 25016}, {QStringLiteral("CommentLine"), 25017},
			{QStringLiteral("Keyword1"), 25018}, {QStringLiteral("Keyword2"), 25019}, {QStringLiteral("Keyword3"), 25020}, {QStringLiteral("Keyword4"), 25021},
			{QStringLiteral("Keyword5"), 25022}, {QStringLiteral("Keyword6"), 25023}, {QStringLiteral("Keyword7"), 25024}, {QStringLiteral("Keyword8"), 25025},
			{QStringLiteral("Operator1"), 25026}, {QStringLiteral("Operator2"), 25027}, {QStringLiteral("Numbers"), 25028}
		};
		const int nesting = itemText(row, 4).toInt();
		// The original enables the nesting checkboxes only for the styles whose
		// StylerDlg was opened with the default mask -1: COMMENT, COMMENTLINE
		// and DELIMITER1..8 (UserDefineDialog.cpp — every other IDC_*_STYLER
		// passes SCE_USER_MASK_NESTING_NONE, greying them out).
		const bool nestingEnabled = row == SCE_USER_STYLE_COMMENT || row == SCE_USER_STYLE_COMMENTLINE
			|| (row >= SCE_USER_STYLE_DELIMITER1 && row <= SCE_USER_STYLE_DELIMITER8);
		QVector<QPair<QCheckBox *, int>> checks;
		for (int i = 0; i < names.size(); ++i)
		{
			bool ok = false;
			const int mask = maskForObject(names[i], &ok);
			if (!ok)
				continue;
			auto *check = new QCheckBox(sectionLabel("StylerDialog", labelIds.value(names[i])), nestingGroup);
			check->setObjectName(QStringLiteral("udlNesting") + names[i]);
			check->setChecked(nesting & mask);
			check->setEnabled(nestingEnabled);
			nestingGrid->addWidget(check, i / 3, i % 3);
			checks.append({check, mask});
		}
		layout->addWidget(nestingGroup);
		auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
		buttons->button(QDialogButtonBox::Ok)->setText(sectionLabel("StylerDialog", 1));
		buttons->button(QDialogButtonBox::Cancel)->setText(sectionLabel("StylerDialog", 2));
		layout->addWidget(buttons);
		connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
			// Invalid hex the USER entered can never commit silently: the OK
			// is refused with an explanation and the dialog stays open. A
			// foreign value the user never touched is not theirs — it passes
			// through verbatim exactly like the font name does.
			auto invalidUserHex = [strictHexText](QLineEdit *hex, const QString &loaded) {
				if (hex->text() == loaded)
					return false;
				const QString trimmed = hex->text().trimmed();
				if (trimmed.isEmpty())
					return false;
				return !strictHexText(trimmed);
			};
			if (invalidUserHex(fg, fgLoaded) || invalidUserHex(bg, bgLoaded))
			{
				QMessageBox::warning(&dialog, NppUiLanguage::port("udl.invalid-color-title"), NppUiLanguage::port("udl.invalid-color-message"));
				return;
			}
			dialog.accept();
		});
		connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
		if (dialog.exec() != QDialog::Accepted)
			return;
		// The checkbox set covers only the 21 nesting bits of the original
		// mapper — bits 0-17 contiguous, then operators1/2 and numbers at
		// 0x1000000-0x4000000 with the folder bits 18-23 between them; any
		// other bits stored in the value are not represented by the dialog
		// and must round-trip verbatim — same for the high bits of
		// fontStyle/colorStyle the three/four checkboxes do not own.
		const int nestingStored = itemText(row, 4).toInt();
		int knownBits = 0, checkedBits = 0;
		for (const auto &[check, bit] : checks)
		{
			knownBits |= bit;
			if (check->isChecked())
				checkedBits |= bit;
		}
		const int mask = (nestingStored & ~knownBits) | checkedBits;
		// A negative fontStyle is the STYLE_NOT_USED sentinel, not a bit set —
		// once the user touches the boxes the inheritance is abandoned and the
		// new value is exactly the checked bits; only for a real bit set are
		// the unrepresented high bits carried over.
		const int styleBits = fontStyleTouched
			? (fontStyle >= 0 ? fontStyle & ~7 : 0) | (bold->isChecked() ? 1 : 0) | (italic->isChecked() ? 2 : 0) | (underline->isChecked() ? 4 : 0)
			: fontStyle;
		const int colorStyleStored = itemText(row, 6).isEmpty() ? 3 : itemText(row, 6).toInt();
		const int colourBits = (colorStyleStored & ~3) | (fgTransparent->isChecked() ? 0 : 1) | (bgTransparent->isChecked() ? 0 : 2);
		// The font name is verbatim data — font families with meaningful
		// spacing must round-trip byte-exact. Both combos keep the loaded
		// value unless the user deliberately picked an entry: programmatic
		// selection and popup mechanics never rewrite it.
		// Colours keep the loaded bytes unless the user actually edited or
		// picked: lowercase or whitespace-significant foreign hex round-trips
		// verbatim through OK-without-changes exactly like the font name.
		QStringList values{fg->text() == fgLoaded ? fgLoaded : fg->text().trimmed().toUpper(),
			bg->text() == bgLoaded ? bgLoaded : bg->text().trimmed().toUpper(), QString::number(styleBits),
			fontSizeTouched ? fontSize->currentText() : fontSizeText,
			QString::number(mask), fontNameTouched ? fontName->currentText() : fontNameText, QString::number(colourBits)};
		if (!fontStyleTouched)
			values[2] = fontStyleText;
		// OK without changes writes nothing and does not dirty the panel —
		// only columns whose value actually moved are rewritten.
		bool anyChange = false;
		for (int column = 0; column < values.size(); ++column)
		{
			if (itemText(row, column) == values[column])
				continue;
			auto *item = _styles->item(row, column);
			if (!item)
			{
				item = new QTableWidgetItem;
				_styles->setItem(row, column, item);
			}
			item->setText(values[column]);
			// A user-rewritten colour cell is fresh canonical input — the
			// foreign presence marker of the loaded bytes must not outlive it.
			if (column == 0 || column == 1)
				item->setData(foreignColourRole, QVariant());
			anyChange = true;
		}
		if (anyChange)
			edited();
	}
};
