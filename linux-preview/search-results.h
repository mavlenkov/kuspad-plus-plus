#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDockWidget>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QScrollBar>
#include <QShortcut>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTreeView>

#include "ui-language.h"

// Shared with search_results.rs. All source positions are UTF-8 byte offsets.
struct SearchHit
{
	intptr_t start, end, line;
	const char *text;
	size_t textSize, markStart, markEnd;
	unsigned clipped;  // left and right excerpt boundaries, respectively
};

enum class MatchDetails : bool { Offsets, LineExcerpt };
using FindMatches = const char *(*)(void *, unsigned, unsigned, const char *, MatchDetails, void *, void (*)(void *, const SearchHit *));

namespace SearchResultData
{
struct Hit
{
	qintptr line;
	QString snippet;
	// Every occurrence merged into this row: the document byte offsets and
	// the matching snippet highlights, like the appended _ranges of the
	// original one-entry-per-found-line mode.
	std::vector<std::pair<qintptr, qintptr>> ranges;
	std::vector<std::pair<qsizetype, qsizetype>> marks;
};

struct Group;
struct File;

struct Node
{
	enum class Kind { Group, File };
	Kind kind;
};

struct File : Node
{
	Group *group;
	int row;
	QPointer<QWidget> document;
	QString name, path;
	std::vector<Hit> hits;
	qsizetype occurrences = 0;
};

struct Group : Node
{
	int row = 0;
	QString pattern;
	qsizetype scanned = 0, matches = 0;
	std::vector<std::unique_ptr<File>> files;
	explicit Group(const QString &value) : Node{Kind::Group}, pattern(value) {}
};

class Model final : public QAbstractItemModel
{
public:
	using QAbstractItemModel::QAbstractItemModel;

	int columnCount(const QModelIndex & = {}) const override { return 1; }
	int rowCount(const QModelIndex &parent = {}) const override
	{
		if (!parent.isValid())
			return static_cast<int>(_groups.size());
		if (parent.column() != 0)
			return 0;
		const auto *node = parentNode(parent);
		if (!node)
			return static_cast<int>(_groups[parent.row()]->files.size());
		if (node->kind == Node::Kind::Group)
			return static_cast<int>(static_cast<const Group *>(node)->files[parent.row()]->hits.size());
		return 0;
	}

	QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override
	{
		if (!hasIndex(row, column, parent))
			return {};
		const Node *node = nullptr;
		if (parent.isValid())
		{
			const auto *owner = parentNode(parent);
			if (owner)
				node = static_cast<const Group *>(owner)->files[parent.row()].get();
			else
				node = _groups[parent.row()].get();
		}
		return createIndex(row, column, node);
	}

	QModelIndex parent(const QModelIndex &index) const override
	{
		auto *node = parentNode(index);
		if (!node)
			return {};
		if (node->kind == Node::Kind::Group)
			return createIndex(static_cast<const Group *>(node)->row, 0, nullptr);
		const auto *file = static_cast<const File *>(node);
		return createIndex(file->row, 0, file->group);
	}

	static QString prefix(const Hit &hit) { return NppUiLanguage::misc("find-result-line-prefix") + u' ' + QString::number(hit.line) + ": "; }

	const File *fileForHit(const QModelIndex &index) const
	{
		const auto *owner = parentNode(index);
		return owner && owner->kind == Node::Kind::File ? static_cast<const File *>(owner) : nullptr;
	}

	QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override
	{
		if (!index.isValid())
			return {};
		const auto *owner = parentNode(index);
		if (role == Qt::FontRole && !fileForHit(index))
		{
			QFont font;
			font.setBold(true);
			return font;
		}
		if (role != Qt::DisplayRole && role != Qt::ToolTipRole)
			return {};
		if (!owner)
		{
			const auto &group = *_groups[index.row()];
			auto info = NppUiLanguage::misc("find-result-title-info");
			info.replace("$INT_REPLACE1$", QString::number(group.matches))
				.replace("$INT_REPLACE2$", QString::number(group.files.size()))
				.replace("$INT_REPLACE3$", QString::number(group.scanned));
			return NppUiLanguage::misc("find-result-title") + " \"" + group.pattern + "\" " + info;
		}
		if (owner->kind == Node::Kind::Group)
		{
			const auto &file = *static_cast<const Group *>(owner)->files[index.row()];
			if (role == Qt::ToolTipRole && !file.path.isEmpty())
				return file.path;
			return file.name + u' ' + NppUiLanguage::misc("find-result-hits").replace("$INT_REPLACE$", QString::number(file.occurrences));
		}
		const auto &hit = static_cast<const File *>(owner)->hits[index.row()];
		return prefix(hit) + hit.snippet;
	}

	void prepend(std::unique_ptr<Group> group)
	{
		beginInsertRows({}, 0, 0);
		for (auto &old : _groups)
			++old->row;
		_groups.insert(_groups.begin(), std::move(group));
		endInsertRows();
	}

	void clear()
	{
		beginResetModel();
		_groups.clear();
		endResetModel();
	}

	void rebindDocument(QWidget *previous, QWidget *next)
	{
		for (auto &group : _groups)
			for (auto &file : group->files)
				if (file->document == previous)
					file->document = next;
	}

	QModelIndex adjacent(const QModelIndex &from, bool backwards) const
	{
		const int count = rowCount();
		if (!count)
			return {};
		const auto fileIndex = parent(from);
		const bool atHit = fileForHit(from);
		const auto groupIndex = atHit ? parent(fileIndex) : (fileIndex.isValid() ? fileIndex : from);
		int g = groupIndex.isValid() ? groupIndex.row() : 0;
		int f = atHit ? fileIndex.row() : (fileIndex.isValid() ? from.row() : (backwards ? -1 : 0));
		const int step = backwards ? -1 : 1;
		if (atHit)
		{
			const int r = from.row() + step;
			if (r >= 0 && r < rowCount(fileIndex))
				return index(r, 0, fileIndex);
			f += step;
			if (backwards && f < 0)
			{
				g = (g - 1 + count) % count;
				f = -1;
			}
		}
		for (int i = 0; i <= count; ++i)
		{
			const auto group = index(g, 0);
			const int files = rowCount(group);
			if (backwards && f < 0)
				f = files - 1;
			if (f >= 0 && f < files)
			{
				const auto file = index(f, 0, group);
				return index(backwards ? rowCount(file) - 1 : 0, 0, file);
			}
			g = (g + step + count) % count;
			f = backwards ? -1 : 0;
		}
		return {};
	}
	// Display text of a non-hit row for the content width account.
	QString rowText(const QModelIndex &index) const { return data(index).toString(); }
private:
	std::vector<std::unique_ptr<Group>> _groups;
	static const Node *parentNode(const QModelIndex &index) { return static_cast<const Node *>(index.internalPointer()); }
};

// A tree row only paints the visible excerpt. No widget is allocated per match.
class Delegate final : public QStyledItemDelegate
{
public:
	using QStyledItemDelegate::QStyledItemDelegate;
	// Finder::gotoFoundLine of the original picks the occurrence by the click
	// position inside the displayed line: the first marked segment containing
	// the position wins, and a click outside every segment leads to the first
	// range of the entry. The column lookup reuses the exact layout geometry
	// of the painting below, so the font, the prefix, the excerpt ellipses and
	// the horizontal scrolling are all accounted for.
	qsizetype occurrenceAtX(const QModelIndex &index, int xPos, const QRect &visualRect) const
	{
		const auto *file = static_cast<const Model *>(index.model())->fileForHit(index);
		if (!file)
			return 0;
		const auto &hit = file->hits[index.row()];
		const QString prefix = Model::prefix(hit);
		QStyleOptionViewItem background;
		background.rect = visualRect;
		background.widget = static_cast<QWidget *>(parent());
		initStyleOption(&background, index);
		background.text.clear();
		const auto *style = background.widget ? background.widget->style() : QApplication::style();
		const QRect area = style->subElementRect(QStyle::SE_ItemViewItemText, &background, background.widget).adjusted(2, 0, -2, 0);
		QTextLayout layout(prefix + hit.snippet, background.font);
		layout.beginLayout();
		const auto line = layout.createLine();
		layout.endLayout();
		if (!line.isValid())
			return 0;
		const int column = line.xToCursor(xPos - area.left());
		for (qsizetype at = 0; at < static_cast<qsizetype>(hit.marks.size()); ++at)
		{
			const auto &[markStart, markLength] = hit.marks[at];
			const qsizetype first = prefix.size() + markStart;
			if (first <= column && column <= first + markLength)
				return at;
		}
		return 0;
	}
	void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
	{
		const auto *file = static_cast<const Model *>(index.model())->fileForHit(index);
		if (!file)
		{
			QStyledItemDelegate::paint(painter, option, index);
			return;
		}
		const auto &hit = file->hits[index.row()];
		const QString prefix = Model::prefix(hit);
		QStyleOptionViewItem background(option);
		initStyleOption(&background, index);
		background.text.clear();
		const auto *style = background.widget ? background.widget->style() : QApplication::style();
		style->drawControl(QStyle::CE_ItemViewItem, &background, painter, background.widget);
		const QRect area = style->subElementRect(QStyle::SE_ItemViewItemText, &background, background.widget).adjusted(2, 0, -2, 0);
		const bool selected = option.state & QStyle::State_Selected;
		const auto ink = option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
		const auto paper = option.palette.color(selected ? QPalette::Base : QPalette::Highlight);
		QTextLayout layout(prefix + hit.snippet, background.font);
		QTextCharFormat highlight;
		highlight.setBackground(paper);
		highlight.setForeground(option.palette.color(selected ? QPalette::Text : QPalette::HighlightedText));
		QList<QTextLayout::FormatRange> formats;
		for (const auto &[markStart, markLength] : hit.marks)
			formats.append({static_cast<int>(prefix.size() + markStart), static_cast<int>(markLength), highlight});
		layout.setFormats(formats);
		layout.beginLayout();
		const auto line = layout.createLine();
		layout.endLayout();
		if (!line.isValid())
			return;
		const QPointF pos(area.left(), area.top() + (area.height() - line.height()) / 2.0);
		painter->save();
		painter->setClipRect(area);
		painter->setPen(ink);
		layout.draw(painter, pos);
		if (hit.marks.size() == 1 && !hit.marks.front().second)
			painter->fillRect(QRectF(pos.x() + line.cursorToX(static_cast<int>(prefix.size() + hit.marks.front().first)), pos.y(), 2, line.height()), paper);
		painter->restore();
	}
};

// Double-clicks on hit rows are routed to the occurrence picking of the dock
// with their viewport coordinates; other rows keep the tree behaviour. Hit
// rows never reach the base implementation so a single activation is issued.
class Tree final : public QTreeView
{
public:
	using QTreeView::QTreeView;
	std::function<bool(const QModelIndex &, const QPoint &)> hitDoubleClick;
	std::function<void()> resized;
protected:
	void mouseDoubleClickEvent(QMouseEvent *event) override
	{
		const auto row = indexAt(event->pos());
		if (row.isValid() && hitDoubleClick && hitDoubleClick(row, event->pos()))
			return;
		QTreeView::mouseDoubleClickEvent(event);
	}
	void resizeEvent(QResizeEvent *event) override
	{
		QTreeView::resizeEvent(event);
		if (resized)
			resized();
	}
	// Activating a hit row moves the focus into the editor, and the selection
	// scrollTo of the row — sometimes deferred past the activation — would
	// otherwise align the oversized row back to its left edge, throwing the
	// user-adjusted horizontal position away. Rows are always activated from
	// what is already on the screen, so no horizontal correction is ever
	// needed here: vertical scrolling keeps working exactly as before, the
	// horizontal position belongs to the user's scrollbar and wheel alone.
	void scrollTo(const QModelIndex &index, ScrollHint hint) override
	{
		const int horizontal = horizontalScrollBar()->value();
		QTreeView::scrollTo(index, hint);
		if (horizontalScrollBar()->value() != horizontal)
			horizontalScrollBar()->setValue(horizontal);
	}
};
}

class SearchResults final : public QDockWidget
{
public:
	void rebindDocument(QWidget *previous, QWidget *next) { _model.rebindDocument(previous, next); }
	void setOneEntryPerLineProbe(std::function<bool()> probe) { _oneEntryPerLine = std::move(probe); }
	using Navigate = std::function<void(QWidget *, const QString &, qintptr, qintptr)>;

	SearchResults(QWidget *parent, Navigate navigate) :
		QDockWidget(NppUiLanguage::misc("find-result-caption"), parent), _navigate(std::move(navigate))
	{
		setObjectName("searchResults");
		auto *tree = new SearchResultData::Tree(this);
		_tree = tree;
		_tree->setAccessibleName(windowTitle());
		_tree->setHeaderHidden(true);
		_tree->setUniformRowHeights(true);
		_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
		_tree->setModel(&_model);
		_tree->setItemDelegate(new SearchResultData::Delegate(_tree));
		tree->hitDoubleClick = [this](const QModelIndex &row, const QPoint &pos) {
			if (!_model.fileForHit(row))
				return false;
			visitAt(row, pos);
			return true;
		};
		tree->resized = [this] { applyColumnWidth(); };
		setWidget(_tree);
		setFocusProxy(_tree);
		for (const auto key : {Qt::Key_Return, Qt::Key_Enter})
		{
			auto *open = new QShortcut(QKeySequence(key), _tree);
			open->setContext(Qt::WidgetShortcut);
			connect(open, &QShortcut::activated, this, [this] { visit(_tree->currentIndex()); });
		}
		_tree->setContextMenuPolicy(Qt::ActionsContextMenu);
		auto *copy = _tree->addAction(NppUiLanguage::misc("finder-copy"));
		// No shortcut of its own: a widget-scoped Ctrl+C would stand against
		// the window-scoped menu Copy as a Qt ambiguity in which NOTHING fires.
		// The original has exactly one path — TranslateAccelerator raises
		// IDM_EDIT_COPY and the handler redirects WM_COPY into the finder — so
		// the port copies rows through the focus redirection of editCopyCut,
		// which also follows the user's own Copy binding instead of a hardcoded
		// Ctrl+C.
		connect(copy, &QAction::triggered, this, [this] { copyCurrentRow(); });
		auto *clear = _tree->addAction(NppUiLanguage::misc("finder-clear-all"));
		connect(clear, &QAction::triggered, this, [this] {
			_model.clear();
			_contentWidth = 0;
			applyColumnWidth();
		});
	}

	// The one row copy of the finder's own context action, exposed so the
	// focus-redirected IDM_EDIT_COPY of the main window performs exactly the
	// same operation (NppCommands.cpp — finder->scintillaExecute(WM_COPY)).
	void copyCurrentRow()
	{
		const auto row = _tree->currentIndex();
		if (row.isValid())
			QApplication::clipboard()->setText(row.data().toString());
	}

	void beginSearch(const QString &pattern) { _group = std::make_unique<SearchResultData::Group>(pattern); _file = nullptr; }

	void beginFile(QWidget *document, const QString &displayName, const QString &path)
	{
		_document = document;
		_name = displayName;
		_path = path;
		_file = nullptr;
	}

	static void receive(void *context, const SearchHit *hit) { static_cast<SearchResults *>(context)->append(*hit); }

	void discardSearch() { _group.reset(); _file = nullptr; }

	qsizetype finishSearch(qsizetype filesSearched)
	{
		if (!_group)
			return 0;
		const auto matches = _group->matches;
		_group->scanned = filesSearched;
		_file = nullptr;
		_tree->collapseAll();
		_model.prepend(std::move(_group));
		const auto group = _model.index(0, 0);
		_tree->expand(group);
		// Large searches remain navigable by file without laying out every hit on opening.
		if (matches <= 5000)
			for (int i = 0; i < _model.rowCount(group); ++i)
				_tree->expand(_model.index(i, 0, group));
		_tree->setCurrentIndex(group);
		_tree->scrollTo(group);
		// The group and file rows join the hit excerpts in the content width.
		accountRow(widthOf(_model.rowText(group), 0));
		for (int i = 0; i < _model.rowCount(group); ++i)
			accountRow(widthOf(_model.rowText(_model.index(i, 0, group)), 1));
		applyColumnWidth();
		show();
		raise();
		return matches;
	}

	void focusResults() { show(); raise(); _tree->setFocus(); }

	bool nextHit(bool backwards)
	{
		const auto current = _tree->currentIndex();
		// Within a merged row the occurrences are stepped one by one before
		// the next entry, like gotoNextFoundResult walking the segments of a
		// multiplied found line of the original.
		if (const auto *file = _model.fileForHit(current))
		{
			const auto &hit = file->hits[current.row()];
			const auto count = static_cast<qsizetype>(hit.ranges.size());
			const qsizetype at = (_lastHitRow == current) ? _lastOccurrence : -1;
			if (!backwards && at >= 0 && at + 1 < count)
			{
				++_lastOccurrence;
				const auto [start, end] = hit.ranges[_lastOccurrence];
				_navigate(file->document.data(), file->path, start, end);
				return true;
			}
			if (backwards && at > 0)
			{
				--_lastOccurrence;
				const auto [start, end] = hit.ranges[_lastOccurrence];
				_navigate(file->document.data(), file->path, start, end);
				return true;
			}
		}
		const auto row = _model.adjacent(current, backwards);
		if (!row.isValid())
			return false;
		_tree->setCurrentIndex(row);
		_tree->scrollTo(row);
		if (const auto *file = _model.fileForHit(row))
		{
			const auto &hit = file->hits[row.row()];
			if (!hit.ranges.empty())
			{
				_lastHitRow = row;
				_lastOccurrence = backwards ? static_cast<qsizetype>(hit.ranges.size()) - 1 : 0;
				const auto [start, end] = hit.ranges[_lastOccurrence];
				_navigate(file->document.data(), file->path, start, end);
				return true;
			}
		}
		visit(row);
		return true;
	}

private:
	SearchResultData::Model _model;
	QTreeView *_tree;
	Navigate _navigate;
	std::unique_ptr<SearchResultData::Group> _group;
	SearchResultData::File *_file = nullptr;
	QPointer<QWidget> _document;
	QString _name, _path;
	std::function<bool()> _oneEntryPerLine;
	QPersistentModelIndex _lastHitRow;
	qsizetype _lastOccurrence = 0;
	int _contentWidth = 0;

	// The single column never shrinks below the viewport, like the stretched
	// column before, and grows to the widest entry so the horizontal scroll
	// bar appears exactly when an excerpt or a file row overflows — the
	// natural scrolling the Scintilla finder of the original always has.
	int widthOf(const QString &text, int depth) const
	{
		return _tree->indentation() * (depth + 1) + 12 + QFontMetrics(_tree->font()).horizontalAdvance(text);
	}
	void accountRow(int width)
	{
		if (width > _contentWidth)
			_contentWidth = width;
	}
	void applyColumnWidth()
	{
		if (!_tree)
			return;
		const int width = std::max(_tree->viewport()->width(), _contentWidth);
		if (_tree->header()->sectionSize(0) != width)
			_tree->header()->resizeSection(0, width);
	}

	void append(const SearchHit &data)
	{
		using namespace SearchResultData;
		if (!_group)
			return;
		if (!_file)
		{
			auto file = std::make_unique<File>(File{{Node::Kind::File}, _group.get(), static_cast<int>(_group->files.size()),
				_document, _name, _path, {}});
			_file = file.get();
			_group->files.push_back(std::move(file));
		}
		const bool left = data.clipped & 1;
		QString snippet = QString::fromUtf8(data.text, static_cast<qsizetype>(data.textSize));
		// These replacements preserve the number of UTF-16 units used by QTextLayout.
		snippet.replace(QChar::Null, QChar(0x2400)).replace('\t', ' ');
		if (left)
			snippet.prepend(QChar(0x2026));
		if (data.clipped & 2)
			snippet.append(QChar(0x2026));
		auto &hits = _file->hits;
		if (!hits.empty() && hits.back().line == data.line && hits.back().snippet == snippet)
			snippet = hits.back().snippet;
		const auto start = QString::fromUtf8(data.text, static_cast<qsizetype>(data.markStart)).size() + left;
		const auto markLength = QString::fromUtf8(data.text + data.markStart, static_cast<qsizetype>(data.markEnd - data.markStart)).size();
		// Finder::foundLine of the original: with the one-entry-per-found-line
		// setting a repeated hit of the same displayed line merges into the
		// previous entry and only appends its range and marking there. The
		// excerpt rows of the port can only merge hits that share the exact
		// excerpt — the "if possible" of the checkbox text.
		if (_oneEntryPerLine && _oneEntryPerLine() && !hits.empty() && hits.back().line == data.line && hits.back().snippet == snippet)
		{
			hits.back().ranges.emplace_back(data.start, data.end);
			hits.back().marks.emplace_back(start, markLength);
		}
		else
		{
			Hit hit{data.line, std::move(snippet), {}, {}};
			// The widest excerpt decides the content width: one advance pass per
			// new row, never a model sweep per append or per paint.
			accountRow(widthOf(Model::prefix(hit) + hit.snippet, 2));
			hit.ranges.emplace_back(data.start, data.end);
			hit.marks.emplace_back(start, markLength);
			hits.push_back(std::move(hit));
		}
		++_file->occurrences;
		++_group->matches;
	}

	// A mouse activation leads to the occurrence under the cursor: the click
	// position inside the painted excerpt selects the marked segment there,
	// exactly like gotoFoundLine maps the position in the results line of the
	// original. Clicking outside every segment — the line prefix included —
	// leads to the first range of the entry, and repeating the same click
	// visits the same occurrence again.
	void visitAt(const QModelIndex &row, const QPoint &pos)
	{
		if (const auto *file = _model.fileForHit(row))
		{
			const auto &hit = file->hits[row.row()];
			if (hit.ranges.empty())
				return;
			auto *delegate = static_cast<SearchResultData::Delegate *>(_tree->itemDelegate());
			qsizetype occurrence = delegate->occurrenceAtX(row, pos.x(), _tree->visualRect(row));
			if (occurrence >= static_cast<qsizetype>(hit.ranges.size()))
				occurrence = 0;
			_lastHitRow = row;
			_lastOccurrence = occurrence;
			const auto [start, end] = hit.ranges[occurrence];
			_navigate(file->document.data(), file->path, start, end);
		}
	}

	void visit(const QModelIndex &row)
	{
		if (const auto *file = _model.fileForHit(row))
		{
			const auto &hit = file->hits[row.row()];
			if (hit.ranges.empty())
				return;
			// A merged row leads to each of its occurrences: activating the
			// row again by keyboard advances to the next one, like the
			// occurrence lookup of the original inside a multiplied line entry.
			qsizetype occurrence = 0;
			if (_lastHitRow == row && _lastOccurrence + 1 < static_cast<qsizetype>(hit.ranges.size()))
				occurrence = _lastOccurrence + 1;
			_lastHitRow = row;
			_lastOccurrence = occurrence;
			const auto [start, end] = hit.ranges[occurrence];
			_navigate(file->document.data(), file->path, start, end);
		}
	}
};
