#pragma once

#include <algorithm>
#include <cstring>
#include <functional>
#include <limits>
#include <utility>

#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpressionValidator>

#include "ScintillaEditBase.h"
#include "upstream-menu.h"

class NppNavigation : public QDialog
{
public:
	using ActiveEditor = std::function<ScintillaEditBase *()>;

	NppNavigation(QWidget *owner, UpstreamMenu &menus, ActiveEditor active, std::function<bool()> bracesAllowed = {}) :
		QDialog(owner), _active(std::move(active)), _bracesAllowed(std::move(bracesAllowed))
	{
		setWindowTitle(NppUiLanguage::attribute("GoToLine", "title"));
		const auto controlText = [](int id) { return NppUiLanguage::dialog("GoToLine", id); };
		setWindowFlag(Qt::WindowContextHelpButtonHint, false);
		auto *layout = new QGridLayout(this);
		_line = new QRadioButton(controlText(2007), this);
		_offset = new QRadioButton(controlText(2008), this);
		_line->setChecked(true);
		layout->addWidget(_line, 0, 0);
		layout->addWidget(_offset, 0, 1);

		_current = new QLineEdit(this);
		_current->setReadOnly(true);
		_current->setFocusPolicy(Qt::ClickFocus);
		_target = new QLineEdit(this);
		_target->setMaxLength(255);
		_target->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]*"), _target));
		_limit = new QLabel(this);
		const auto addRow = [&](int row, const QString &label, QWidget *field) {
			auto *caption = new QLabel(label, this);
			caption->setBuddy(field);
			field->setAccessibleName(NppUiLanguage::plainCaption(label));
			layout->addWidget(caption, row, 0);
			layout->addWidget(field, row, 1);
			return caption;
		};
		_rowCaptions[0] = addRow(1, controlText(2004), _current);
		_rowCaptions[1] = addRow(2, controlText(2005), _target);
		_rowCaptions[2] = addRow(3, controlText(2006), _limit);
		_go = new QPushButton(controlText(1), this);
		_cancel = new QPushButton(controlText(2), this);
		_go->setDefault(true);
		_cancel->setAutoDefault(false);
		layout->addWidget(_go, 2, 2);
		layout->addWidget(_cancel, 3, 2);
		layout->setSizeConstraint(QLayout::SetFixedSize);
		connect(_line, &QRadioButton::toggled, this, &NppNavigation::updateNumbers);
		connect(_go, &QPushButton::clicked, this, &NppNavigation::goToTarget);
		connect(_cancel, &QPushButton::clicked, this, &QDialog::reject);
		connect(menus.activate(IDM_SEARCH_GOTOLINE), &QAction::triggered, this, [this] {
			updateNumbers();
			show();
			raise();
			activateWindow();
			_target->setFocus();
		});
		_goToBrace = menus.activate(IDM_SEARCH_GOTOMATCHINGBRACE);
		_selectBraces = menus.activate(IDM_SEARCH_SELECTMATCHINGBRACES);
		connect(_goToBrace, &QAction::triggered, this, [this] { moveToBrace(false); });
		connect(_selectBraces, &QAction::triggered, this, [this] { moveToBrace(true); });
		refresh();
	}

	// changeDlgLang("GoToLine") of the original (Notepad_plus.cpp:7504): every
	// caption is re-read from the active catalog in place — the created dialog,
	// open or hidden, follows a live language switch. Only captions change:
	// the target input and its caret, the checked mode radio, the numbers and
	// all connections are runtime state and stay exactly as they are.
	void retranslate()
	{
		setWindowTitle(NppUiLanguage::attribute("GoToLine", "title"));
		const auto controlText = [](int id) { return NppUiLanguage::dialog("GoToLine", id); };
		_line->setText(controlText(2007));
		_offset->setText(controlText(2008));
		const std::pair<QLabel *, QWidget *> rows[3] = {
			{_rowCaptions[0], _current}, {_rowCaptions[1], _target}, {_rowCaptions[2], _limit}
		};
		const int ids[3] = {2004, 2005, 2006};
		for (int row = 0; row < 3; ++row)
		{
			const auto caption = controlText(ids[row]);
			rows[row].first->setText(caption);
			rows[row].second->setAccessibleName(NppUiLanguage::plainCaption(caption));
		}
		_go->setText(controlText(1));
		_cancel->setText(controlText(2));
	}

	void refresh()
	{
		auto *editor = _active();
		// Buffer::allowBraceMach of the original: the brace commands stay
		// disabled for a large file unless the user allowed the feature.
		const bool bracesPermitted = !_bracesAllowed || _bracesAllowed();
		const bool matched = editor && bracesPermitted && bracePair(*editor).second >= 0;
		_goToBrace->setEnabled(matched);
		_selectBraces->setEnabled(matched);
		if (isVisible())
			updateNumbers();
	}

protected:
	void done(int result) override
	{
		_target->clear();
		QDialog::done(result);
		if (auto *editor = _active())
		{
			editor->window()->activateWindow();
			editor->setFocus();
		}
	}

private:
	QRadioButton *_offset = nullptr;
	QLabel *_rowCaptions[3] = {};
	QPushButton *_go = nullptr;
	QPushButton *_cancel = nullptr;

	static std::pair<sptr_t, sptr_t> bracePair(ScintillaEditBase &editor)
	{
		const auto caret = editor.send(SCI_GETCURRENTPOS);
		const auto length = editor.send(SCI_GETLENGTH);
		// Notepad++ gives the character immediately before the caret priority.
		for (const auto position : {caret - 1, caret})
		{
			if (position < 0 || position >= length)
				continue;
			const auto ch = editor.send(SCI_GETCHARAT, position);
			if (ch > 0 && ch < 128 && std::strchr("[](){}", static_cast<int>(ch)))
				return {position, editor.send(SCI_BRACEMATCH, position)};
		}
		return {-1, -1};
	}

	void moveToBrace(bool select)
	{
		if (auto *editor = _active())
		{
			const auto [first, other] = bracePair(*editor);
			if (other >= 0)
			{
				if (select)
					editor->send(SCI_SETSEL, std::min(first, other), std::max(first, other) + 1);
				else
					editor->send(SCI_GOTOPOS, other);
				editor->send(SCI_CHOOSECARETX);
			}
		}
	}

	void updateNumbers()
	{
		if (auto *editor = _active())
		{
			const auto caret = editor->send(SCI_GETCURRENTPOS);
			const auto current = _line->isChecked() ? editor->send(SCI_LINEFROMPOSITION, caret) + 1 : caret;
			const auto limit = _line->isChecked() ? editor->send(SCI_GETLINECOUNT) :
				std::max<sptr_t>(0, editor->send(SCI_GETLENGTH) - 1);
			_current->setText(QString::number(current));
			_limit->setText(QString::number(limit));
		}
	}

	void goToTarget()
	{
		auto *editor = _active();
		if (!editor || _target->text().isEmpty())
			return;
		bool valid = false;
		const auto number = _target->text().toLongLong(&valid);
		const sptr_t value = valid ? number : std::numeric_limits<sptr_t>::max();
		if (_line->isChecked())
		{
			const auto line = std::clamp<sptr_t>(value - 1, 0, editor->send(SCI_GETLINECOUNT));
			editor->send(SCI_ENSUREVISIBLE, line);
			editor->send(SCI_GOTOLINE, line);
		}
		else
		{
			const auto offset = std::min(value, editor->send(SCI_GETLENGTH));
			const auto position = offset > 0 ? editor->send(SCI_POSITIONAFTER, editor->send(SCI_POSITIONBEFORE, offset)) : 0;
			editor->send(SCI_ENSUREVISIBLE, editor->send(SCI_LINEFROMPOSITION, position));
			editor->send(SCI_GOTOPOS, position);
		}
		accept();
	}

	ActiveEditor _active;
	std::function<bool()> _bracesAllowed;
	QRadioButton *_line;
	QLineEdit *_current;
	QLineEdit *_target;
	QLabel *_limit;
	QAction *_goToBrace;
	QAction *_selectBraces;
};
