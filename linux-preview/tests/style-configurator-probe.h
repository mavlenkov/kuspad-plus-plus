#pragma once

#include "ScintillaEditBase.h"
#include "menuCmdID.h"
#include "../port-languages.h"
#include "../style-configurator.h"
#include "../tab-colours.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QGraphicsOpacityEffect>
#include <sys/stat.h>
#include <unistd.h>
#include <QTabBar>
#include <QTabWidget>
#include <QTest>
#include <QThread>
#include <QTimer>

#include <cstdio>


namespace StyleProbe
{
inline void check(bool condition, const QString &reason)
{
	if (!condition)
		qFatal("Style Configurator [%s]: %s", qgetenv("PREVIEW_STYLE_STAGE").constData(), qPrintable(reason));
}

template <typename Condition>
void waitUntil(Condition done, const QString &reason)
{
	QElapsedTimer clock;
	clock.start();
	while (!done())
	{
		check(clock.elapsed() < 10000, reason);
		QEventLoop turn;
		QTimer::singleShot(10, &turn, &QEventLoop::quit);
		turn.exec();
	}
}

inline int xmlColour(const char *rgb)
{
	const QString text = QString::fromLatin1(rgb);
	bool ok = false;
	const unsigned value = text.toUInt(&ok, 16);
	check(ok && text.size() == 6, "test colour parses");
	return int((value >> 16) & 0xff) | (int((value >> 8) & 0xff) << 8) | (int(value & 0xff) << 16);
}

inline QByteArray contents(ScintillaEditBase &editor)
{
	return {reinterpret_cast<const char *>(editor.send(SCI_GETCHARACTERPOINTER)), editor.send(SCI_GETLENGTH)};
}

inline QByteArray fontOf(ScintillaEditBase &editor, int style)
{
	QByteArray font(int(editor.send(SCI_STYLEGETFONT, style, 0)) + 1, '\0');
	editor.send(SCI_STYLEGETFONT, style, reinterpret_cast<sptr_t>(font.data()));
	while (!font.isEmpty() && font.back() == '\0')
		font.chop(1);
	return font;
}

inline QAction *command(QMainWindow &window, int id)
{
	for (auto *action : window.menuBar()->findChildren<QAction *>())
		if (action->data().toInt() == id)
			return action;
	return nullptr;
}

inline ScintillaEditBase &editor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs && tabs->currentWidget(), "document tab exists");
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

inline ScintillaEditBase *subEditor(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
	return tabs ? static_cast<ScintillaEditBase *>(tabs->currentWidget()) : nullptr;
}

inline ScintillaEditBase &activeEditor(QMainWindow &window)
{
	// Commands are bound to the active splitter view, not always to the first
	// pane. DocumentTabs mirrors that state in nppInactiveView for tab styling.
	auto *main = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	auto *sub = window.findChild<QTabWidget *>(QStringLiteral("subDocumentTabs"));
	check(main && main->currentWidget(), "active document tab exists");
	QTabWidget *tabs = main;
	if (sub && sub->currentWidget() && !sub->tabBar()->property("nppInactiveView").toBool())
		tabs = sub;
	return *static_cast<ScintillaEditBase *>(tabs->currentWidget());
}

inline QByteArray fileBytes(const QString &path)
{
	QFile file(path);
	check(file.open(QIODevice::ReadOnly), "read file: " + path);
	return file.readAll();
}

inline void writeFile(const QString &path, const QByteArray &bytes)
{
	QFile file(path);
	check(file.open(QIODevice::WriteOnly), "write file: " + path);
	check(file.write(bytes) == bytes.size(), "write complete file: " + path);
}

inline QString profileDir()
{
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return QFileInfo(settings.fileName()).absolutePath();
}

inline void runImport(QMainWindow &window, const QStringList &paths)
{
	bool usedChooser = false;
	QTimer::singleShot(0, [&] {
		auto *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
		check(chooser && chooser->objectName() == QStringLiteral("styleThemeImportDialog"), "import uses the XML theme chooser");
		check(!paths.isEmpty(), "import fixture has paths");
		chooser->setDirectory(QFileInfo(paths.first()).absolutePath());
		for (const auto &path : paths)
			chooser->selectFile(QFileInfo(path).fileName());
		if (chooser->selectedFiles().size() != paths.size())
		{
			auto *field = chooser->findChild<QLineEdit *>(QStringLiteral("fileNameEdit"));
			check(field, "import chooser filename field exists");
			QStringList quoted;
			for (const auto &path : paths)
				quoted.append(QStringLiteral("\"%1\"").arg(QFileInfo(path).fileName()));
			field->setText(quoted.join(QLatin1Char(' ')));
		}
		check(chooser->selectedFiles().size() == paths.size(), QStringLiteral("import files selected, got %1").arg(chooser->selectedFiles().size()));
		usedChooser = true;
		QMetaObject::invokeMethod(chooser, "accept", Qt::DirectConnection);
	});
	auto *action = command(window, IDM_SETTING_IMPORTSTYLETHEMES);
	check(action, "Import style theme(s) menu command exists");
	action->trigger();
	QApplication::processEvents();
	check(usedChooser, "theme chooser was not driven");
}

inline void withDialog(QMainWindow &window, const std::function<void (QDialog &)> &driver)
{
	bool seen = false;
	QTimer::singleShot(0, [&seen, driver] {
		auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
		check(dialog && dialog->objectName() == QStringLiteral("styleConfigurator"), "Style Configurator dialog opens");
		seen = true;
		driver(*dialog);
	});
	auto *action = command(window, IDM_LANGSTYLE_CONFIG_DLG);
	check(action, "Style Configurator menu command exists");
	action->trigger();
	QApplication::processEvents();
	check(seen, "Style Configurator driver did not run");
}

inline void chooseTheme(QDialog &dialog, const QString &name)
{
	auto *themes = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
	check(themes, "theme selector exists");
	const int index = themes->findText(name);
	check(index >= 0, "theme listed: " + name);
	themes->setCurrentIndex(index);
	QApplication::processEvents();
}

inline void chooseStyle(QDialog &dialog, const QString &language, const QString &style)
{
	auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
	auto *styles = dialog.findChild<QListWidget *>(QStringLiteral("styleList"));
	check(languages && styles, "language and style selectors exist");
	const int languageIndex = language.isEmpty() ? 0 : languages->findData(language);
	check(languageIndex >= 0, "language listed: " + language);
	languages->setCurrentIndex(languageIndex);
	QApplication::processEvents();
	for (int row = 0; row < styles->count(); ++row)
		if (styles->item(row)->text() == style)
		{
			styles->setCurrentRow(row);
			QApplication::processEvents();
			return;
		}
	qFatal("Style Configurator: style missing %s", qPrintable(style));
}

inline QWidget *overlay(QMainWindow &window)
{
	auto *found = window.findChild<QWidget *>(QStringLiteral("documentMapOverlay"));
	check(found, "document map overlay exists");
	return found;
}

inline ScintillaEditBase *mapView(QMainWindow &window)
{
	auto *found = window.findChild<ScintillaEditBase *>(QStringLiteral("documentMapView"));
	check(found, "document map miniature exists");
	return found;
}

inline void checkMapColours(QMainWindow &window, const QColor &focus, const QColor &frost, int fg, int bg)
{
	check(overlay(window)->property("focusColor").value<QColor>() == focus, "document map focus zone colour follows Document map fgColor");
	check(overlay(window)->property("frostColor").value<QColor>() == frost, "document map frost colour follows Document map bgColor");
	check(mapView(window)->send(SCI_STYLEGETFORE, 4) == fg, "document map miniature foreground follows the lexer theme");
	check(mapView(window)->send(SCI_STYLEGETBACK, 4) == bg, "document map miniature background follows the lexer theme");
}

inline void mutateWordsStyle(QDomDocument &document, const QString &lexerName, const QString &styleName,
	const QString &foreground, const QString &background, const QString &colorStyle = QString(), const QString &fontName = QString())
{
	const auto lexers = document.documentElement().firstChildElement(QStringLiteral("LexerStyles"));
	for (auto lexer = lexers.firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
	{
		if (lexer.attribute(QStringLiteral("name")) != lexerName)
			continue;
		for (auto style = lexer.firstChildElement(QStringLiteral("WordsStyle")); !style.isNull(); style = style.nextSiblingElement(QStringLiteral("WordsStyle")))
			if (style.attribute(QStringLiteral("name")) == styleName)
			{
				style.setAttribute(QStringLiteral("fgColor"), foreground);
				style.setAttribute(QStringLiteral("bgColor"), background);
				if (!colorStyle.isEmpty())
					style.setAttribute(QStringLiteral("colorStyle"), colorStyle);
				if (!fontName.isEmpty())
					style.setAttribute(QStringLiteral("fontName"), fontName);
				return;
			}
	}
	qFatal("Style Configurator: semantic fixture style missing %s/%s", qPrintable(lexerName), qPrintable(styleName));
}

inline void prepareSemanticFixture(const QString &source, const QString &target)
{
	check(QFile::copy(source, target), "copy the semantic theme fixture");
	QFile file(target);
	check(file.open(QIODevice::ReadOnly), "read semantic theme fixture");
	QDomDocument document;
	check(static_cast<bool>(document.setContent(&file)), "parse semantic theme fixture");
	file.close();
	// colorStyle=1 applies only foreground. The stored background is still real
	// XML data and must survive the edit/save round trip rather than be erased.
	mutateWordsStyle(document, QStringLiteral("cpp"), QStringLiteral("NUMBER"), QStringLiteral("102030"), QStringLiteral("A0B0C0"), QStringLiteral("1"), QStringLiteral("Definitely Missing NPP Font"));
	// The four embedded markup groups own disjoint Scintilla ranges in the HTML
	// lexer. Distinct values expose whether every group, not just html, is read.
	mutateWordsStyle(document, QStringLiteral("html"), QStringLiteral("NUMBER"), QStringLiteral("212223"), QStringLiteral("313233"));
	mutateWordsStyle(document, QStringLiteral("javascript"), QStringLiteral("NUMBER"), QStringLiteral("010203"), QStringLiteral("111213"));
	mutateWordsStyle(document, QStringLiteral("php"), QStringLiteral("NUMBER"), QStringLiteral("040506"), QStringLiteral("141516"));
	mutateWordsStyle(document, QStringLiteral("asp"), QStringLiteral("NUMBER"), QStringLiteral("070809"), QStringLiteral("171819"));
	const auto globals = document.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
	for (auto style = globals.firstChildElement(QStringLiteral("WidgetStyle")); !style.isNull(); style = style.nextSiblingElement(QStringLiteral("WidgetStyle")))
		if (style.attribute(QStringLiteral("name")) == QStringLiteral("Document map"))
		{
			// Global widget readers upstream do not use colorStyle; even with the
			// bits off these stored colours still drive the open document map.
			style.setAttribute(QStringLiteral("fgColor"), QStringLiteral("A1A2A3"));
			style.setAttribute(QStringLiteral("bgColor"), QStringLiteral("B1B2B3"));
			style.setAttribute(QStringLiteral("colorStyle"), QStringLiteral("0"));
			break;
		}
	check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "write semantic theme fixture");
	check(file.write(document.toString(2).toUtf8()) > 0, "serialize semantic theme fixture");
}

inline void atomicWrite(const QString &path, const QByteArray &bytes)
{
	const QString temporary = path + QStringLiteral(".incoming");
	writeFile(temporary, bytes);
	check(std::rename(QFile::encodeName(temporary).constData(), QFile::encodeName(path).constData()) == 0,
		"atomically replace the external theme fixture");
}

inline void selectComboItem(QComboBox *combo, const QString &text)
{
	// CBS_DROPDOWNLIST driving: only a real listed entry can be chosen.
	const int index = combo->findText(text);
	check(index >= 0, "combo entry exists: " + text);
	combo->setCurrentIndex(index);
	QApplication::processEvents();
}

inline void chooseFontSize(QDialog &dialog, const QString &size)
{
	auto *sizes = dialog.findChild<QComboBox *>(QStringLiteral("fontSize"));
	check(sizes, "font size combo exists");
	selectComboItem(sizes, size);
}

inline void closeRefusalBox(bool russian, const QString &target)
{
	auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
	check(box, "stale theme save shows an explicit refusal");
	check(box->windowTitle() == (russian ? QStringLiteral("Сохранение не удалось") : QStringLiteral("Save failed")),
		"localized stale-save refusal title: " + box->windowTitle());
	check(box->text().contains(target), "stale-save refusal names the protected XML path");
	check(box->text().contains(russian ? QStringLiteral("не сохранены") : QStringLiteral("were not saved")),
		"localized stale-save refusal explains that edits were not saved: " + box->text());
	auto *ok = box->button(QMessageBox::Ok);
	check(ok, "stale-save refusal has OK");
	ok->click();
}

inline void clickSaveExpectingRefusal(QDialog &dialog, bool russian, const QString &target)
{
	bool answered = false;
	QTimer::singleShot(100, [&] {
		closeRefusalBox(russian, target);
		answered = true;
	});
	auto *save = dialog.findChild<QPushButton *>(QStringLiteral("saveClose"));
	check(save, "Save && Close button exists");
	save->click();
	QApplication::processEvents();
	check(answered, "Save && Close stale-write refusal was answered");
	check(dialog.isVisible(), "refused Save && Close leaves the configurator open for Cancel");
}

inline void prepareObsidianOverride(const QString &target)
{
	const QString source = QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml");
	check(QFile::copy(source, target), "seed a user theme overriding the installed Obsidian name");
	QFile file(target);
	check(file.open(QIODevice::ReadOnly), "read user Obsidian override");
	QDomDocument document;
	check(static_cast<bool>(document.setContent(&file)), "parse user Obsidian override");
	file.close();
	const auto globals = document.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
	for (auto style = globals.firstChildElement(QStringLiteral("WidgetStyle")); !style.isNull(); style = style.nextSiblingElement(QStringLiteral("WidgetStyle")))
		if (style.attribute(QStringLiteral("name")) == QStringLiteral("Edge colour"))
		{
			style.setAttribute(QStringLiteral("fgColor"), QStringLiteral("010101"));
			break;
		}
	check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "write user Obsidian override");
	check(file.write(document.toString(2).toUtf8()) > 0, "serialize user Obsidian override");
}

inline void prepareImportFixture(QMainWindow &window, QString *valid, QString *invalid, QString *duplicate)
{
	const QString dir = QDir::current().absoluteFilePath(QStringLiteral("каталог с пробелами"));
	check(QDir().mkpath(dir), "create Cyrillic import directory with spaces");
	const QString appThemes = QCoreApplication::applicationDirPath() + QStringLiteral("/themes");
	*valid = dir + QStringLiteral("/Тема Импорт.xml");
	*invalid = dir + QStringLiteral("/сломанная.xml");
	*duplicate = dir + QStringLiteral("/Obsidian.xml");
	check(QFile::copy(appThemes + QStringLiteral("/Black board.xml"), *valid), "copy an original shipped theme into the import directory");
	// Keep this valid original-format theme byte-importable while adding a
	// lexer keyword payload. Theme XML WordsStyle text is meaningful upstream
	// data: it is prepended to the immutable langs.xml keyword list.
	{
		QFile file(*valid);
		check(file.open(QIODevice::ReadOnly), "read the valid import fixture");
		QDomDocument document;
		check(static_cast<bool>(document.setContent(&file)), "parse the valid import fixture");
		file.close();
		for (auto lexer = document.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType"));
			!lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
			if (lexer.attribute(QStringLiteral("name")) == QStringLiteral("matlab"))
				for (auto style = lexer.firstChildElement(QStringLiteral("WordsStyle")); !style.isNull(); style = style.nextSiblingElement(QStringLiteral("WordsStyle")))
					if (style.attribute(QStringLiteral("name")) == QStringLiteral("INSTRUCTION WORD"))
						style.appendChild(document.createTextNode(QStringLiteral("endfunction endif")));
		check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "write the valid import fixture keyword payload");
		check(file.write(document.toString(2).toUtf8()) > 0, "serialize the valid import fixture");
	}
	check(QFile::copy(appThemes + QStringLiteral("/Obsidian.xml"), *duplicate), "copy a duplicate shipped theme");
	QFile bad(*invalid);
	check(bad.open(QIODevice::WriteOnly), "write invalid XML fixture");
	bad.write("<NotepadPlus><LexerStyles>");
	bad.close();
	(void)window;
}


inline bool iniFlag(const char *key)
{
	const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return settings.value(QString::fromLatin1(key), false).toBool();
}

inline void answerUnsavedSwitch()
{
	// The unsaved-theme question of the switch path: decline the save so the
	// roll stays a pure discard — the override flags live outside the theme.
	QTimer::singleShot(120, [] {
		auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
		check(box, "theme switch asks about the unsaved changes");
		auto *no = box->button(QMessageBox::No);
		check(no, "the question has a No button");
		no->click();
	});
}

inline void overrideStage(QMainWindow &window)
{
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	auto &page = editor(window);
	// The pass must never disturb the document itself: capture the complete
	// editing state before any override work and demand it back at the end.
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	const QByteArray originalBytes = contents(page);
	const auto originalPos = page.send(SCI_GETCURRENTPOS);
	const auto originalScroll = page.send(SCI_GETFIRSTVISIBLELINE);
	page.sends(SCI_APPENDTEXT, 3, "//x");
	const bool canUndoBefore = page.send(SCI_CANUNDO);
	const int baseFg4 = int(page.send(SCI_STYLEGETFORE, 4));
	const int baseSize4 = int(page.send(SCI_STYLEGETSIZE, 4));
	// A style that starts bold is needed for the force-OFF half; scan the cpp
	// range of the default theme instead of hardcoding one.
	int boldStyle = -1;
	for (int id = 0; id < 24; ++id)
		if (page.send(SCI_STYLEGETBOLD, id))
		{
			boldStyle = id;
			break;
		}
	check(boldStyle >= 0, "the default cpp theme has at least one bold style for the force-off check");

	auto *clone = command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	clone->trigger();
	QApplication::processEvents();
	auto *peer = subEditor(window);
	check(peer, "clone exists for the second-view override checks");
	auto *mapToggle = command(window, IDM_VIEW_DOC_MAP);
	mapToggle->trigger();
	QApplication::processEvents();
	auto *map = mapView(window);
	check(map, "document map exists for the override checks");

	const int forcedFgDefault = xmlColour("FFFF80");
	const int forcedBgDefault = xmlColour("FF8000");
	const int forcedFgObsidian = xmlColour("E0E2E4");

	withDialog(window, [&](QDialog &dialog) {
		auto *group = dialog.findChild<QWidget *>(QStringLiteral("overrideBox"));
		check(group, "the override group widget exists");
		// The group is hidden for every other style row of both lists.
		check(!group->isVisible(), "the override group starts hidden outside its row");
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		check(group->isVisible(), "the override group appears only at the Global override row");
		auto *fgBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"));
		auto *bgBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceBackground"));
		auto *fontBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceFont"));
		auto *sizeBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceFontSize"));
		auto *boldBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceBold"));
		auto *italicBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceItalic"));
		auto *underlineBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceUnderline"));
		check(fgBox && bgBox && fontBox && sizeBox && boldBox && italicBox && underlineBox, "all seven force checkboxes exist");
		const struct { QCheckBox *box; const char *en; const char *ru; } captions[] = {
			{fgBox, "Force foreground color for all styles", "Общий цвет текста"},
			{bgBox, "Force background color for all styles", "Общий цвет фона текста"},
			{fontBox, "Force font choice for all styles", "Общий шрифт"},
			{sizeBox, "Force font size choice for all styles", "Общий размер шрифта"},
			{boldBox, "Force bold choice for all styles", "Общая полужирность шрифтов"},
			{italicBox, "Force italic choice for all styles", "Общий курсив шрифтов"},
			{underlineBox, "Force underline choice for all styles", "Общее подчёркивание шрифтов"}
		};
		for (const auto &row : captions)
		{
			const QString expected = russian ? QString::fromUtf8(row.ru) : QString::fromLatin1(row.en);
			check(row.box->text() == expected, "force caption follows nativeLang by id: " + row.box->text());
			check(row.box->isVisible() && row.box->width() > 40 && row.box->height() > 8,
				"force caption keeps a usable size in the " + QString(russian ? "russian" : "english") + " layout: " + row.box->text());
		}
		auto *whatIs = dialog.findChild<QLabel *>(QStringLiteral("whatIsGlobalOverride"));
		check(whatIs, "the What is Global override help exists");
		check(whatIs->text() == (russian ? QString::fromUtf8("Что делает 'Global override'?") : QStringLiteral("What is Global override?")),
			"the help caption follows nativeLang 2235: " + whatIs->text());
		check(whatIs->toolTip().contains(QStringLiteral("Default Style")) && whatIs->toolTip().contains(QStringLiteral("Global override")),
			"the help tooltip carries the global-override-tip text: " + whatIs->toolTip());
		// A smaller dialog keeps the controls visible — no clipping away.
		dialog.resize(560, 480);
		QApplication::processEvents();
		check(fgBox->isVisible() && underlineBox->isVisible() && whatIs->isVisible(), "the group survives a small dialog");
		dialog.resize(720, 560);
		QApplication::processEvents();

		// Both combos are CBS_DROPDOWNLIST of the original: no free text can
		// ever overwrite a foreign font or size of the opened XML.
		auto *fontNameCombo = dialog.findChild<QComboBox *>(QStringLiteral("fontName"));
		auto *fontSizeCombo = dialog.findChild<QComboBox *>(QStringLiteral("fontSize"));
		check(fontNameCombo && fontSizeCombo, "the font combos exist");
		check(!fontNameCombo->isEditable() && !fontSizeCombo->isEditable(), "both font combos are dropdown-list only");
		// The bank override row carries fontSize="": the deliberate
		// inheritance entry is what the row shows.
		check(fontSizeCombo->currentText().isEmpty(), "an empty XML size shows the deliberate inheritance entry");
		// Visibility follows the selection in both directions.
		chooseStyle(dialog, QString(), QStringLiteral("Default Style"));
		check(!group->isVisible(), "the group hides again for Default Style");
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		check(!group->isVisible(), "the group hides for lexer styles too");
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		check(group->isVisible(), "the group returns with its own row");

		// Theme-following: switch to Obsidian first (clean dialog, no prompt),
		// then the forced colour must be the one of the ACTIVE theme at once.
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		fgBox->setChecked(true);
		QApplication::processEvents();
		check(!iniFlag("Style/GlobalOverride/fg"), "the preview never writes the ini — a concurrent instance sees nothing");
		check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgObsidian,
			QStringLiteral("forced fg is live and follows the active theme, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
		// Back to the default theme: discard the (nonexistent) XML edits.
		answerUnsavedSwitch();
		chooseTheme(dialog, QString::fromLatin1("Default (stylers.xml)"));
		QApplication::processEvents();
		check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the forced fg follows the theme switch back");

		// Both views, the document map and a brand-new document are forced.
		check(int(peer->send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the force reaches the clone in the second view");
		check(int(map->send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the force reaches the document map miniature");
		command(window, IDM_FILE_NEW)->trigger();
		QApplication::processEvents();
		auto &fresh = editor(window);
		check(int(fresh.send(SCI_STYLEGETFORE, 0)) == forcedFgDefault || int(fresh.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault,
			"the force reaches newly created documents");
		// The port-only 1C/BSL fallback rows are inside the same merge.
		command(window, IDM_LANG_BSL)->trigger();
		QApplication::processEvents();
		bool bslForced = false;
		for (int id = 0; id < 32; ++id)
			if (fresh.send(SCI_STYLEGETFORE, id) == forcedFgDefault)
			{
				bslForced = true;
				break;
			}
		check(bslForced, "the force reaches the port-only 1C/BSL fallback styles");
		command(window, IDM_FILE_CLOSE)->trigger();
		QApplication::processEvents();

		// UDL: the seeded mini language document carries the force as well.
		{
			auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
			int miniIndex = -1;
			for (int i = 0; i < tabs->count(); ++i)
				if (tabs->tabText(i).contains(QStringLiteral("sample.mini")))
					miniIndex = i;
			check(miniIndex >= 0, "the seeded UDL document is open");
			tabs->setCurrentIndex(miniIndex);
			QApplication::processEvents();
			check(int(editor(window).send(SCI_STYLEGETFORE, 0)) == forcedFgDefault, "the force reaches UDL styles");
			tabs->setCurrentIndex(0);
			QApplication::processEvents();
		}

		// bg/font/fontSize/bold: each flag independently applies its own half.
		bgBox->setChecked(true);
		QApplication::processEvents();
		check(!iniFlag("Style/GlobalOverride/bg"), "the bg preview stays memory-only as well");
		check(int(page.send(SCI_STYLEGETBACK, 4)) == forcedBgDefault, "forced bg is live");
		fontBox->setChecked(true);
		QApplication::processEvents();
		check(fontOf(page, 4) == "Courier New", "the forced font name reaches SCI_STYLEGETFONT");
		sizeBox->setChecked(true);
		QApplication::processEvents();
		check(int(page.send(SCI_STYLEGETSIZE, 4)) == baseSize4, "the bank override has an empty fontSize, so nothing is forced — the zero guard");
		sizeBox->setChecked(false);
		QApplication::processEvents();
		// Bold force-OFF: the override row carries fontStyle=0, so the checked
		// flag actively clears bold even in a style that has it by theme.
		boldBox->setChecked(true);
		QApplication::processEvents();
		check(!page.send(SCI_STYLEGETBOLD, boldStyle), "force-bold with an unset override bit actively clears bold");
		// Flip the override style itself bold through the normal font group:
		// the merge reads the LIVE edit, now forcing bold ON everywhere.
		auto *styleBold = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		check(styleBold, "the style-editing bold checkbox exists");
		styleBold->setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETBOLD, 4), "force-bold with a set override bit forces bold on every style");
		styleBold->setChecked(false);
		QApplication::processEvents();
		check(!page.send(SCI_STYLEGETBOLD, boldStyle), "returning the override bit restores the force-off");

		// Transparent background: clearing the override row's own bg bit turns
		// the force into transparency — every style inherits the default one.
		auto *bgEnable = dialog.findChild<QCheckBox *>(QStringLiteral("backgroundEnabled"));
		check(bgEnable, "the style-editing background enable exists");
		bgEnable->setChecked(false);
		QApplication::processEvents();
		check(int(page.send(SCI_STYLEGETBACK, 4)) == int(page.send(SCI_STYLEGETBACK, STYLE_DEFAULT)),
			"a transparent override background makes lexer styles inherit the default background");
		bgEnable->setChecked(true);
		QApplication::processEvents();
		check(int(page.send(SCI_STYLEGETBACK, 4)) == forcedBgDefault, "restoring the override bg bit forces the colour again");

		// Unchecking a flag reverts its half while the others stay forced.
		boldBox->setChecked(false);
		bgBox->setChecked(false);
		fontBox->setChecked(false);
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETBOLD, boldStyle), "releasing the force brings the theme bold back");
		check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the surviving fg force is untouched");
		// End state persisted by Save & Close: ONLY fg forced.
		auto *save = dialog.findChild<QPushButton *>(QStringLiteral("saveClose"));
		save->click();
	});
	QApplication::processEvents();
	check(iniFlag("Style/GlobalOverride/fg") && !iniFlag("Style/GlobalOverride/bg") && !iniFlag("Style/GlobalOverride/bold"),
		"Save & Close persists exactly the surviving flags");

	// Cancel owes only the memory: the ini is never rewritten — not by the
	// toggles and not by the rollback — so concurrent saved settings of
	// another instance can never be clobbered by cancelling here.
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		auto *fgBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"));
		auto *italicBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceItalic"));
		check(fgBox->isChecked(), "the saved fg flag is reflected when the dialog reopens");
		check(!italicBox->isChecked(), "the unset italic flag is reflected");
		fgBox->setChecked(false);
		italicBox->setChecked(true);
		QApplication::processEvents();
		check(iniFlag("Style/GlobalOverride/fg") && !iniFlag("Style/GlobalOverride/italic"),
			"neither toggle touches the ini during preview");
		check(int(page.send(SCI_STYLEGETFORE, 4)) != forcedFgDefault, "the memory preview still drives the live restyle");
		auto *cancel = dialog.findChild<QPushButton *>(QStringLiteral("cancel"));
		cancel->click();
	});
	QApplication::processEvents();
	check(iniFlag("Style/GlobalOverride/fg") && !iniFlag("Style/GlobalOverride/italic"),
		"the ini keeps exactly the saved flags after Cancel — nothing was ever written");
	check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the restored memory flags drive the live restyle after Cancel");

	// A refused write is no silent success: read-only profile, Save must
	// report and keep the dialog open instead of pretending.
	{
		const QSettings probe(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		// Qt persists ini atomically through the DIRECTORY, so the reliable
		// refusal surface is a read-only profile directory, not the file.
		const QString iniDir = QFileInfo(probe.fileName()).absolutePath();
		const auto dirPerms = QFile::permissions(iniDir);
		check(::chmod(iniDir.toUtf8().constData(), 0555) == 0, "make the profile directory read-only for the refusal check");
		bool refusalSeen = false;
		withDialog(window, [&](QDialog &dialog) {
			chooseStyle(dialog, QString(), QStringLiteral("Global override"));
			dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceItalic"))->setChecked(true);
			QApplication::processEvents();
			QTimer::singleShot(120, [&] {
				auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				check(box, "a refused override-flag save shows an explicit warning");
				box->button(QMessageBox::Ok)->click();
				refusalSeen = true;
			});
			dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
			QApplication::processEvents();
			check(refusalSeen, "the refusal warning was answered");
			check(dialog.isVisible(), "a refused save keeps the configurator open");
			auto *cancel = dialog.findChild<QPushButton *>(QStringLiteral("cancel"));
			cancel->click();
		});
		check(::chmod(iniDir.toUtf8().constData(), 0755) == 0, "restore the profile directory permissions");
		(void)dirPerms;
		QApplication::processEvents();
		// The honest disk check reads the bytes: QSettings keeps its own
		// in-process cache, which reflects even a write the disk refused.
		const QString iniPath = probe.fileName();
		const QByteArray iniBytes = fileBytes(iniPath);
		check(!iniBytes.contains("italic=true"), "the refused flag never reached the ini bytes");
		// Resurrection probe: with the permissions back, an unrelated write
		// flushes the whole shared QSettings cache. The rollback must have
		// scrubbed the rejected value from it — otherwise it silently lands
		// NOW, long after the user was told nothing was saved.
		{
			QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
			unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
			unrelated.sync();
			check(unrelated.status() == QSettings::NoError, "the unrelated flush itself succeeds once writable");
		}
		check(!fileBytes(iniPath).contains("italic=true"),
			"the rejected flag never resurrects through the shared cache after the permissions return");
	}

	// Nothing about the document itself ever moved.
	check(contents(page) == originalBytes + "//x", "the override pass never touches document bytes");
	check(page.send(SCI_GETMODIFY), "the document stays dirty exactly as the fixture left it");
	check(bool(page.send(SCI_CANUNDO)) == canUndoBefore, "undo state is untouched");
	check(page.send(SCI_GETCURRENTPOS) == originalPos, "the caret never moves");
	check(page.send(SCI_GETFIRSTVISIBLELINE) == originalScroll, "the scroll position never moves");
	std::fprintf(stderr, "PASS global override live, persistence fixture saved\n");
}

inline void overrideRestart(QMainWindow &window)
{
	// Second launch of the same profile: the saved fg flag alone applies at
	// startup, before any dialog — to the cpp document and to the UDL one.
	auto &page = editor(window);
	const int forcedFgDefault = xmlColour("FFFF80");
	check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault,
		QStringLiteral("the saved force applies at startup without the dialog, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	int miniIndex = -1;
	for (int i = 0; i < tabs->count(); ++i)
		if (tabs->tabText(i).contains(QStringLiteral("sample.mini")))
			miniIndex = i;
	check(miniIndex >= 0, "the UDL document reopened in the second launch");
	tabs->setCurrentIndex(miniIndex);
	QApplication::processEvents();
	auto &udl = editor(window);
	check(int(udl.send(SCI_STYLEGETFORE, 0)) == forcedFgDefault, "the saved force reaches UDL at startup");
	// The themed base underneath: KEYWORDS1 of the seeded mini language is
	// fully transparent (colorStyle=0), so its background must be the theme
	// default through SCI_STYLECLEARALL inheritance — never the palette fill.
	int keywordStyle = -1;
	for (int id = 0; id < 24; ++id)
		if (udl.send(SCI_STYLEGETBOLD, id))
		{
			keywordStyle = id;
			break;
		}
	check(keywordStyle > 0, "the seeded bold KEYWORDS1 style is present");
	check(int(udl.send(SCI_STYLEGETFORE, keywordStyle)) == forcedFgDefault, "the force covers even a transparent UDL row");
	check(udl.send(SCI_STYLEGETBACK, keywordStyle) == udl.send(SCI_STYLEGETBACK, STYLE_DEFAULT),
		"the transparent UDL row inherits the themed default background, not a palette fill");
	const QByteArray keywordFont = fontOf(udl, keywordStyle);
	// Repeated language re-application must be a fixed point: switching tabs
	// forth and back leaves fonts and colours exactly as the first pass did.
	const int backBefore = int(udl.send(SCI_STYLEGETBACK, keywordStyle));
	for (int cycle = 0; cycle < 3; ++cycle)
	{
		tabs->setCurrentIndex(0);
		QApplication::processEvents();
		tabs->setCurrentIndex(miniIndex);
		QApplication::processEvents();
	}
	check(int(udl.send(SCI_STYLEGETBACK, keywordStyle)) == backBefore && fontOf(udl, keywordStyle) == keywordFont,
		"repeated UDL application is stable — no lingering fonts, no drifting colours");
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	// The language styles in the XML itself are untouched by the flag storage:
	// the ini keys are the only persistence and the theme XML is byte-stable.
	check(iniFlag("Style/GlobalOverride/fg"), "the fg flag persisted across the restart");
	std::fprintf(stderr, "PASS global override restart persistence\n");
}

// --- 79b: the conflicted theme save must not leave the flags behind ---
// One profile, three launches. Foreign stylers.xml appears AFTER the dialog
// opened; the conflicted Save is answered and cancelled; the ini owes the
// exact prior absence of every key, the foreign bytes are untouched.

inline QString styleIniPath()
{
	const QSettings probe(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	return probe.fileName();
}

inline void overrideConflictStage(QMainWindow &window)
{
	auto &page = editor(window);
	const int normalFore = int(page.send(SCI_STYLEGETFORE, 4));
	const int forcedFgDefault = xmlColour("FFFF80");
	check(normalFore != forcedFgDefault, "the fixture starts without any forced colour");
	const QString iniPath = styleIniPath();
	const QString foreignPath = QFileInfo(iniPath).absolutePath() + QStringLiteral("/stylers.xml");
	check(!QFile::exists(foreignPath), "the fixture starts without a user stylers.xml");
	// The foreign file must be a valid full theme: the SAME path is the active
	// theme at startup, so garbage here would break the restart for the wrong
	// reason. Copy the installed default and append a legal trailing comment.
	QByteArray foreignBytes;
	{
		QFile installed(QCoreApplication::applicationDirPath() + QStringLiteral("/stylers.xml"));
		check(installed.open(QIODevice::ReadOnly), "read the installed default theme for the foreign fixture");
		foreignBytes = installed.readAll() + "\n<!-- foreign parallel bytes -->\n";
	}
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"))->setChecked(true);
		dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceBackground"))->setChecked(true);
		QApplication::processEvents();
		check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the preview forces the colour in memory");
		// The foreign write happens strictly AFTER the dialog captured its
		// baseline — the exact reported conflict.
		writeFile(foreignPath, foreignBytes);
		QTimer::singleShot(120, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the conflicted theme save shows the refusal warning");
			if (box)
				check(!box->text().isEmpty(), "the refusal warning carries the localized text: " + box->text());
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the conflict warning was answered");
		check(dialog.isVisible(), "a conflicted save keeps the configurator open — no false success");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	// The independent proof reads the bytes: not one GlobalOverride key may
	// survive — the fixture profile never had them, so presence itself is
	// the bug, regardless of values.
	const QByteArray iniBytes = fileBytes(iniPath);
	check(!iniBytes.contains("GlobalOverride"), "the conflicted save leaves not a single override key in the ini bytes");
	check(fileBytes(foreignPath) == foreignBytes, "Cancel rolls nothing foreign back — the external XML is byte-identical");
	check(int(page.send(SCI_STYLEGETFORE, 4)) == normalFore, "the in-memory preview is fully reverted by Cancel");
	std::fprintf(stderr, "PASS override conflict rollback\n");
}

inline void overrideConflictResolve(QMainWindow &window)
{
	// Second launch, foreign XML still present: the regression itself — no
	// premature colours, because the ini was never polluted.
	auto &page = editor(window);
	const int normalFore = int(page.send(SCI_STYLEGETFORE, 4));
	const int forcedFgDefault = xmlColour("FFFF80");
	check(normalFore != forcedFgDefault, "the restart after the conflicted save shows NO premature override colours");
	const QString iniPath = styleIniPath();
	check(!fileBytes(iniPath).contains("GlobalOverride"), "the ini on disk still carries no override keys at the restart");
	const QString foreignPath = QFileInfo(iniPath).absolutePath() + QStringLiteral("/stylers.xml");
	check(QFile::exists(foreignPath), "the foreign XML survived the restart");
	// Resolve the conflict the way a user would — remove the foreign file —
	// then repeat the exact same Save. It must succeed cleanly now.
	check(QFile::remove(foreignPath), "the user resolves the conflict by removing the foreign file");
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		auto *fgBox = dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"));
		check(!fgBox->isChecked(), "the reopened dialog reflects the true absence of the flags");
		fgBox->setChecked(true);
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the repeated Save after the resolution succeeds and closes the dialog");
	});
	QApplication::processEvents();
	check(fileBytes(iniPath).contains("GlobalOverride\\fg=true"), "the repeated save persists the fg flag — byte proof");
	check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the repeated save applies the force live");
	std::fprintf(stderr, "PASS override conflict resolve and repeat save\n");
}

inline void overrideConflictSaved(QMainWindow &window)
{
	// Third launch: the repeated save persisted exactly what it should —
	// the force is active at startup, no more and no less.
	auto &page = editor(window);
	const int forcedFgDefault = xmlColour("FFFF80");
	check(int(page.send(SCI_STYLEGETFORE, 4)) == forcedFgDefault, "the repeated save survives the restart as the only force");
	check(fileBytes(styleIniPath()).contains("GlobalOverride\\fg=true"), "the ini bytes still carry exactly the saved flag");
	std::fprintf(stderr, "PASS override conflict saved restart\n");
}

// --- 79c: startup with a mode slot that disagrees with Style/ThemeFile ---
// The reported crash: applyDarkModeTheme inside the constructor re-themed
// through views that are not born yet. Both directions, and the applied
// theme must still reach the documents that open afterwards.

inline void flushSettings()
{
	QSettings flush(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
	flush.sync();
	check(flush.status() == QSettings::NoError, "the forced ini flush succeeds");
}

inline void slotStartupLight(QMainWindow &window)
{
	// The exact acceptance profile: [DarkMode] LightThemeName=Obsidian.xml
	// without any Style/ThemeFile. Surviving the startup is half the proof —
	// the other half is the theme actually reaching the document.
	auto &page = editor(window);
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"),
		QStringLiteral("the light-slot Obsidian theme reaches the startup document, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
	check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("293134"), "the light-slot Obsidian background reaches the startup document");
	// The startup itself heals the inconsistency it was handed: the mode
	// application writes the selection key, so the next launch is consistent.
	flushSettings();
	const QByteArray ini = fileBytes(styleIniPath());
	check(ini.contains("ThemeFile"), "the startup wrote the effective theme selection, healing the slot disagreement");
	check(ini.contains("LightThemeName=Obsidian.xml"), "the user light slot itself is untouched by the heal");
	std::fprintf(stderr, "PASS startup light slot mismatch\n");
}

inline void slotStartupDark(QMainWindow &window)
{
	// The other direction: dark mode with a user dark slot and no selection
	// key at all — the same constructor path, the same empty-restyle answer.
	auto &page = editor(window);
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"),
		QStringLiteral("the dark-slot Obsidian theme reaches the startup document, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
	check(qApp->palette().color(QPalette::Window).lightness() < 128, "the dark mode palette is in effect at startup");
	flushSettings();
	check(fileBytes(styleIniPath()).contains("DarkThemeName=Obsidian.xml"), "the user dark slot survives the startup heal");
	std::fprintf(stderr, "PASS startup dark slot mismatch\n");
}

// --- 79c: the mode slot is not the preview's business ---
// Choosing a theme in the combo is a live preview of the FIRST instance, but
// a parallel process must not see it: neither the slot keys nor the
// selection key may reach the disk before a real Save & Close.

inline void themeSlotsStage(QMainWindow &window)
{
	auto &page = editor(window);
	const int defaultFore = int(page.send(SCI_STYLEGETFORE, 4));
	check(defaultFore != xmlColour("FFCD22"), "the fixture starts on the default theme");
	// A parallel instance reads the file — so the proof reads the bytes.
	const auto diskHas = [](const char *needle) {
		flushSettings();
		return fileBytes(styleIniPath()).contains(needle);
	};
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the theme preview is live in the first instance");
		check(!diskHas("LightThemeName=Obsidian") && !diskHas("DarkThemeName=Obsidian"),
			"the preview never writes either mode slot — a parallel instance sees nothing");
		check(!diskHas("Obsidian.xml"), "the preview never writes the theme selection key either");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	check(int(page.send(SCI_STYLEGETFORE, 4)) == defaultFore, "cancel reverts the previewed theme in memory");
	check(!diskHas("LightThemeName=Obsidian") && !diskHas("Obsidian.xml"),
		"cancel leaves the profile exactly as it was — nothing previewed reaches the disk");

	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the clean theme save succeeds and closes the dialog");
	});
	QApplication::processEvents();
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the saved theme stays live after Save & Close");
	check(diskHas("LightThemeName=Obsidian.xml"), "a real Save & Close binds the light mode slot exactly once");
	check(diskHas("Obsidian.xml"), "a real Save & Close persists the theme selection key");
	std::fprintf(stderr, "PASS theme slot preview discipline\n");
}

inline void themeSlotsRestart(QMainWindow &window)
{
	// Restart of the saved profile: the consistent pair of keys restores
	// Obsidian — the binding written at Save & Close, not the preview.
	auto &page = editor(window);
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the saved binding restores Obsidian at the restart");
	std::fprintf(stderr, "PASS theme slot restart\n");
}

// --- 79d: parallel instances and the exact write discipline ---

// Insert keys into the [Style] section of the ini bytes the way a parallel
// instance's commit would land them — preserving everything already there.
inline void seedIniStyleKeys(const QString &path, const QByteArray &keys)
{
	QByteArray bytes;
	{
		QFile file(path);
		if (file.open(QIODevice::ReadOnly))
			bytes = file.readAll();
	}
	if (bytes.contains("[Style]"))
		bytes.replace("[Style]\n", QByteArray("[Style]\n") + keys);
	else
		bytes.append("[Style]\n" + keys);
	writeFile(path, bytes);
	// Qt detects external modifications through the file metadata — give the
	// mtime a chance to differ from the writer the test emulates.
	QThread::msleep(60);
}

inline void waitEvents(int ms)
{
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
	QApplication::processEvents();
}

// Defect 1: the user never touched the flags — a parallel instance's
// committed fg/bg must survive this instance's Save byte-for-byte.
inline void flagsParallelStage(QMainWindow &window)
{
	auto &page = editor(window);
	const QString iniPath = styleIniPath();
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the previewed Obsidian is live");
		// Instance B commits both flags while this dialog is open. The user
		// here never toggled anything — the opening snapshot equals the live
		// state, so not one flag key may be written by the save below.
		seedIniStyleKeys(iniPath, "GlobalOverride\\fg=true\nGlobalOverride\\bg=true\n");
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the clean save succeeds with the parallel commit present");
	});
	QApplication::processEvents();
	flushSettings();
	const QByteArray ini = fileBytes(iniPath);
	check(ini.contains("GlobalOverride\\fg=true") && ini.contains("GlobalOverride\\bg=true"),
		"the parallel instance's fg/bg survive the untouched-flag save");
	check(!ini.contains("GlobalOverride\\fg=false") && !ini.contains("GlobalOverride\\bold"),
		"no untouched key was ever serialized — neither clobbered false nor invented presence");
	check(ini.contains("Obsidian.xml"), "the theme selection itself persisted normally");
	std::fprintf(stderr, "PASS parallel flags preserved\n");
}

// Defect 2: a conflicted save leaves the ini BYTE-IDENTICAL — including the
// foreign boolean spelling italic=1, which a rewrite could never reproduce.
inline void flagsConflictBytesStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray iniBefore = fileBytes(iniPath);
	check(iniBefore.contains("GlobalOverride\\italic=1"), "the fixture carries the foreign italic=1 spelling");
	const QString foreignPath = QFileInfo(iniPath).absolutePath() + QStringLiteral("/stylers.xml");
	QByteArray foreignBytes;
	{
		QFile installed(QCoreApplication::applicationDirPath() + QStringLiteral("/stylers.xml"));
		check(installed.open(QIODevice::ReadOnly), "read installed default theme for the foreign fixture");
		foreignBytes = installed.readAll() + "\n<!-- foreign -->\n";
	}
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"))->setChecked(true);
		QApplication::processEvents();
		writeFile(foreignPath, foreignBytes);
		QTimer::singleShot(120, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the conflicted save shows its refusal");
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the conflict warning was answered");
		check(dialog.isVisible(), "the refused save keeps the dialog open");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	const QByteArray iniAfter = fileBytes(iniPath);
	check(iniAfter == iniBefore, "the conflicted save never touched the ini at all — byte-identical profile");
	check(fileBytes(foreignPath) == foreignBytes, "the foreign XML is byte-identical after Cancel");
	std::fprintf(stderr, "PASS conflict leaves ini byte-identical\n");
}

// Defect 3: a desktop palette flip must not destroy the live theme preview
// of the modal configurator — the editor keeps the previewed theme while
// the dialog is open, and the deferred mode reapplication resolves after.
inline QPalette darkDesktopPalette()
{
	QPalette palette;
	palette.setColor(QPalette::Window, QColor(0x11, 0x11, 0x11));
	palette.setColor(QPalette::WindowText, Qt::white);
	palette.setColor(QPalette::Base, QColor(0x19, 0x19, 0x19));
	palette.setColor(QPalette::Text, Qt::white);
	palette.setColor(QPalette::Button, QColor(0x11, 0x11, 0x11));
	palette.setColor(QPalette::ButtonText, Qt::white);
	return palette;
}

inline void paletteDeferStage(QMainWindow &window)
{
	auto &page = editor(window);
	const int defaultFore = int(page.send(SCI_STYLEGETFORE, 4));
	check(defaultFore != xmlColour("FFCD22"), "the fixture starts on the default theme");
	const QPalette before = qApp->palette();
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the Obsidian preview is live");
		// The simulated desktop flip: the palette the platform would push.
		// The pinned Light mode answers by re-applying its light palette —
		// but the editor theme is the dialog's preview and must NOT move.
		qApp->setPalette(darkDesktopPalette());
		waitEvents(500);
		check(int(page.send(SCI_STYLEGETFORE, 4)) == xmlColour("FFCD22"),
			"the preview survives the desktop palette flip — no silent revert while the dialog is open");
		check(qApp->palette().color(QPalette::Window).lightness() >= 128,
			"the pinned Light palette is re-applied over the dark flip — the mode machinery still answered");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	waitEvents(200);
	check(int(page.send(SCI_STYLEGETFORE, 4)) == defaultFore, "after Cancel the deferred reapplication settles on the default theme");

	// The Save half: the same flip during a preview that is then SAVED keeps
	// the theme — the deferred reapplication finds the slot consistent.
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		qApp->setPalette(darkDesktopPalette());
		waitEvents(500);
		check(int(page.send(SCI_STYLEGETFORE, 4)) == xmlColour("FFCD22"), "the preview survives the flip on the save path too");
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the save succeeds");
	});
	waitEvents(200);
	check(int(page.send(SCI_STYLEGETFORE, 4)) == xmlColour("FFCD22"), "the saved theme stays active through the deferred reapplication");
	(void)before;
	std::fprintf(stderr, "PASS palette flip defers under the modal configurator\n");
}

// --- 79d: session restore under the mode-slot mismatch ---
inline void slotSessionSeed(QMainWindow &window)
{
	// Nothing to prove here but a clean shutdown: the session snapshot must
	// be written by the normal exit path, so the next launch restores it.
	auto &page = editor(window);
	check(page.send(SCI_GETLENGTH) > 0, "the seed document is open");
	std::fprintf(stderr, "PASS slot session seed\n");
	QTimer::singleShot(200, &window, &QWidget::close);
}

inline void slotSessionVerify(QMainWindow &window)
{
	auto &page = editor(window);
	check(page.send(SCI_GETLENGTH) > 0, "the session document was restored under the mismatched slot");
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"),
		QStringLiteral("the restored session document carries the light-slot Obsidian theme, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
	std::fprintf(stderr, "PASS slot session restore\n");
	QTimer::singleShot(200, &window, &QWidget::close);
}

// --- 79e: the selection write is part of the save, honestly ---
// The ini path is blocked alone — replaced by an empty directory while the
// profile directory stays writable, so the theme XML itself publishes fine.
// The save must NOT pretend success, the published user XML is never
// destroyed, and the rejected selection never resurrects later.

inline void selectionRefuseStage(QMainWindow &window)
{
	auto &page = editor(window);
	const QString iniPath = styleIniPath();
	const QString iniBackup = iniPath + QStringLiteral(".probe-backup");
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray iniBefore = fileBytes(iniPath);
	check(!iniBefore.contains("ThemeFile"), "the fixture starts without any persisted selection");
	const QString userTheme = QFileInfo(iniPath).absolutePath() + QStringLiteral("/themes/Obsidian.xml");
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the Obsidian preview is live");
		// Block exactly the ini: it becomes an empty directory, the profile
		// directory itself stays writable — the XML half is unaffected.
		check(QFile::rename(iniPath, iniBackup), "move the ini aside for the refusal fixture");
		check(QDir().mkpath(iniPath), "an empty directory blocks the ini path");
		QTimer::singleShot(120, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the selection refusal is reported — no false success");
			if (box)
				check(box->text().contains(QStringLiteral("selection")) || box->text().contains(QStringLiteral("выбор")),
					"the refusal text explains the selection could not be persisted: " + box->text());
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the refusal warning was answered");
		check(dialog.isVisible(), "the late refusal keeps the dialog open — no false success");
		// The preflight catches the blocked ini BEFORE anything is written:
		// the theme XML is never even published — nothing was saved at all.
		check(!QFileInfo::exists(userTheme), "the early refusal publishes nothing — the theme XML does not exist");
		// The real user flow: access is restored BEFORE cancelling — the
		// blocked window then contains no settings access at all, and the
		// shared cache is never hollowed by an unreadable reload.
		check(QDir().rmdir(iniPath), "remove the blocking directory");
		check(QFile::rename(iniBackup, iniPath), "restore the real ini before cancel");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	{
		QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
		unrelated.sync();
	}
	const QByteArray iniRestored = fileBytes(iniPath);
	check(!iniRestored.contains("ThemeFile"), "the rejected selection never resurrects after access returns — the prior absence is preserved");
	// The retry path: same choice again, access healthy — persists cleanly.
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the retry after restoring access succeeds");
	});
	QApplication::processEvents();
	flushSettings();
	check(fileBytes(iniPath).contains("Obsidian.xml"), "the retried save persists the selection honestly");
	std::fprintf(stderr, "PASS selection refusal honesty\n");
}

// --- 79f: theme names needing ini escaping round-trip exactly ---
// A comma in the theme name is legitimate; Qt quotes the value. A quote in
// the name is escaped. Hand-compared bytes misread both as write failures —
// the regression saves such themes and demands no warning at all.

inline void selectionCommaStage(QMainWindow &window)
{
	auto &page = editor(window);
	const QString iniPath = styleIniPath();
	const QString cyrillic = QString::fromUtf8("Океан, QA");
	const QString quoted = QString::fromUtf8("Океан\" QA");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, cyrillic);
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), "the comma-named theme previews live");
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "saving a comma-named theme shows NO false refusal — the dialog closes");
	});
	QApplication::processEvents();
	flushSettings();
	// The independent readback is the same throwaway-QSettings semantics:
	// the persisted value decodes to the exact target path.
	{
		QString value;
		bool present = false;
		check(NppStyleTheme::readIniValueFromDisk(QLatin1String(NppStyleTheme::settingsKey), &value, &present),
			"the independent copy read succeeds after the comma save");
		check(present && value.endsWith(cyrillic + QStringLiteral(".xml")),
			"the comma-named selection persisted exactly, got: " + value);
	}
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, quoted);
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "saving a quote-named theme shows no false refusal either");
	});
	QApplication::processEvents();
	flushSettings();
	{
		QString value;
		bool present = false;
		check(NppStyleTheme::readIniValueFromDisk(QLatin1String(NppStyleTheme::settingsKey), &value, &present)
			&& present && value.endsWith(quoted + QStringLiteral(".xml")),
			"the quote-named selection persisted exactly, got: " + value);
	}
	std::fprintf(stderr, "PASS selection escaping round-trip\n");
}

inline void selectionCommaRestart(QMainWindow &window)
{
	// The restart decodes the escaped selection with the same Qt semantics —
	// the comma/quote-named user theme is active again.
	auto &page = editor(window);
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"),
		QStringLiteral("the escaped theme selection survives the restart, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
	std::fprintf(stderr, "PASS selection escaping restart\n");
}

// The rollback keeps the exact prior VALUE — a quoted comma path — with
// active override flags already in the ini: the late refusal touches
// neither, and nothing resurrects afterwards.

inline void selectionRollbackStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString iniBackup = iniPath + QStringLiteral(".probe-backup");
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray iniBefore = fileBytes(iniPath);
	check(iniBefore.contains("ThemeFile"), "the fixture carries a prior selection value");
	{
		QString fgValue;
		bool fgPresent = false;
		check(NppStyleTheme::readIniValueFromDisk(QStringLiteral("Style/GlobalOverride/fg"), &fgValue, &fgPresent)
			&& fgPresent && fgValue == QStringLiteral("true"),
			QStringLiteral("the fixture carries an active override flag, got present=%1 value=%2").arg(fgPresent).arg(fgValue));
	}
	// The exact prior line as Qt normalized it — extracted dynamically because
	// the fixture path carries the case directory.
	QByteArray priorLine;
	for (const QByteArray &line : iniBefore.split('\n'))
		if (line.startsWith("ThemeFile="))
			priorLine = line;
	check(!priorLine.isEmpty(), "the prior value line is identifiable");
	check(priorLine.contains('\"') && priorLine.contains(", "), "the prior value uses the quoted comma form: " + priorLine);
	const QString userTheme = QFileInfo(iniPath).absolutePath() + QStringLiteral("/themes/Obsidian.xml");
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(QFile::rename(iniPath, iniBackup), "move the ini aside for the refusal fixture");
		check(QDir().mkpath(iniPath), "an empty directory blocks the ini path");
		QTimer::singleShot(120, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the late refusal is reported");
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the refusal warning was answered");
		check(dialog.isVisible(), "the dialog stays open");
		check(!QFileInfo::exists(userTheme), "the early refusal publishes no XML");
		check(QDir().rmdir(iniPath), "remove the blocking directory");
		check(QFile::rename(iniBackup, iniPath), "restore the real ini before cancel");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	{
		QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
		unrelated.sync();
	}
	const QByteArray iniAfter = fileBytes(iniPath);
	check(iniAfter.contains(priorLine), "the prior quoted value is restored exactly — re-escaping is byte-stable");
	check(!iniAfter.contains("Obsidian.xml"), "the rejected selection never lands");
	{
		QString fgValue;
		bool fgPresent = false;
		check(NppStyleTheme::readIniValueFromDisk(QStringLiteral("Style/GlobalOverride/fg"), &fgValue, &fgPresent)
			&& fgPresent && fgValue == QStringLiteral("true"),
			QStringLiteral("the pre-existing active flag is intact throughout, got present=%1 value=%2").arg(fgPresent).arg(fgValue));
	}
	std::fprintf(stderr, "PASS selection rollback prior value\n");
}

// The Yes-path: saving the outgoing theme through the unsaved-switch
// question hits the same honest refusal — no false success either.
inline void selectionYesRefuseStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString iniBackup = iniPath + QStringLiteral(".probe-backup");
	bool yesAnswered = false, refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		// Make the outgoing theme dirty, then block the ini and switch.
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		dialog.findChild<QCheckBox *>(QStringLiteral("bold"))->setChecked(true);
		QApplication::processEvents();
		check(QFile::rename(iniPath, iniBackup), "move the ini aside");
		check(QDir().mkpath(iniPath), "block the ini path");
		QTimer::singleShot(150, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the unsaved-switch question appears");
			box->button(QMessageBox::Yes)->click();
			yesAnswered = true;
			QTimer::singleShot(250, [&] {
				auto *failure = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
				check(failure, "the Yes-save refusal is reported — no false success on the switch path");
				if (failure)
					failure->button(QMessageBox::Ok)->click();
				refusalSeen = true;
			});
		});
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		waitEvents(700);
		check(yesAnswered && refusalSeen, "both the question and the refusal were answered");
		check(dialog.isVisible(), "the dialog stays open after the refused Yes-save");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	check(QDir().rmdir(iniPath), "cleanup the blocking directory");
	QFile::remove(iniBackup);
	std::fprintf(stderr, "PASS selection Yes-path refusal\n");
}

// --- 79g: foreign typed values and parallel edits are never rewrite victims ---

inline void selectionTypingStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString iniBackup = iniPath + QStringLiteral(".probe-backup");
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray iniBefore = fileBytes(iniPath);
	// The exact foreign lines as Qt normalized them — whatever spelling the
	// format uses, the refusal flow must leave it byte-identical.
	QByteArray listLine, binaryLine;
	for (const QByteArray &line : iniBefore.split('\n'))
	{
		if (line.startsWith("myList="))
			listLine = line;
		if (line.startsWith("myBinary="))
			binaryLine = line;
	}
	check(!listLine.isEmpty(), "the fixture carries the foreign list");
	check(!binaryLine.isEmpty(), "the fixture carries the foreign typed binary");
	check(binaryLine.startsWith("myBinary=@ByteArray("), "the binary keeps its ByteArray type — never a @String corruption");
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		check(QFile::rename(iniPath, iniBackup), "move the ini aside");
		check(QDir().mkpath(iniPath), "block the ini path");
		QTimer::singleShot(120, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the early refusal is reported");
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the refusal was answered");
		check(dialog.isVisible(), "the dialog stays open");
		check(QDir().rmdir(iniPath), "remove the blocking directory");
		check(QFile::rename(iniBackup, iniPath), "restore the real ini before cancel");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	{
		QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
		unrelated.sync();
	}
	const QByteArray iniAfter = fileBytes(iniPath);
	check(iniAfter.contains(listLine), "the foreign list survives the refusal byte-identically: " + listLine);
	check(iniAfter.contains(binaryLine), "the foreign typed binary survives byte-identically: " + binaryLine);
	check(!iniAfter.contains("@String"), "no type corruption anywhere in the profile");
	std::fprintf(stderr, "PASS selection foreign typing\n");
}

inline void selectionParallelStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	flushSettings();
	waitEvents(100);
	flushSettings();
	bool saved = false;
	withDialog(window, [&](QDialog &dialog) {
		// A parallel process commits a foreign key AFTER this dialog opened:
		// the save must neither lose it nor fail because of it.
		QByteArray bytes = fileBytes(iniPath);
		if (!bytes.contains("[Foreign]\n"))
			bytes += "\n[Foreign]\nparallelKey=before-dialog\n";
		else
			bytes.replace("parallelKey=before-dialog", "parallelKey=before-dialog");
		{
			QFile out(iniPath);
			check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "open the ini for the parallel edit");
			out.write(bytes);
			out.close();
		}
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the save succeeds despite the parallel foreign edit");
		saved = true;
	});
	QApplication::processEvents();
	flushSettings();
	const QByteArray iniAfter = fileBytes(iniPath);
	check(iniAfter.contains("parallelKey=before-dialog"), "the parallel foreign edit survives the save");
	check(iniAfter.contains("Obsidian.xml"), "the selection itself persisted");
	std::fprintf(stderr, "PASS selection parallel foreign edit\n");
}

// Ambient control: NO dialog, no save — just block the ini briefly, restore,
// flush. If foreign keys die even here, the contaminant is ambient activity
// rather than the save flow.
inline void selectionAmbientStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString iniBackup = iniPath + QStringLiteral(".probe-backup");
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray iniBefore = fileBytes(iniPath);
	check(iniBefore.contains("GlobalOverride"), "the ambient fixture carries foreign keys");
	check(QFile::rename(iniPath, iniBackup), "move the ini aside");
	check(QDir().mkpath(iniPath), "block the ini path");
	waitEvents(600);
	check(QDir().rmdir(iniPath), "remove the blocking directory");
	check(QFile::rename(iniBackup, iniPath), "restore the real ini");
	waitEvents(300);
	{
		QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
		unrelated.sync();
	}
	const QByteArray iniAfter = fileBytes(iniPath);
	check(iniAfter.contains("GlobalOverride"), "ambient control: foreign keys survive a blocked window with no save flow at all");
	std::fprintf(stderr, "PASS selection ambient control\n");
}

// --- 79h: a foreign QUOTED boolean spelling must survive the rollback ---
// The hand parser read the quotes as part of the value, so "false" — the
// exact spelling Qt itself parses as false — was captured as true, and the
// rollback of a refused publish wrote true back over the user's false.
inline void overrideQuotedRollbackStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString themesDir = QFileInfo(iniPath).absolutePath() + QStringLiteral("/themes");
	flushSettings();
	waitEvents(100);
	flushSettings();
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		chooseStyle(dialog, QString(), QStringLiteral("Global override"));
		dialog.findChild<QCheckBox *>(QStringLiteral("overrideForceForeground"))->setChecked(true);
		QApplication::processEvents();
		// A foreign program writes the flag with the QUOTED spelling before
		// the save — for Qt this value is exactly false.
		QByteArray bytes = fileBytes(iniPath);
		if (!bytes.contains("[Style]"))
			bytes += "\n[Style]\n";
		bytes += "GlobalOverride\\fg=\"false\"\n";
		{
			QFile out(iniPath);
			check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "open the ini for the foreign quoted edit");
			check(out.write(bytes) == bytes.size(), "write the foreign quoted false");
			out.close();
		}
		// The XML publish target refuses — the themes directory is read-only —
		// while the ini itself stays perfectly writable.
		check(QFile::setPermissions(themesDir, QFileDevice::ReadOwner | QFileDevice::ExeOwner),
			"make the themes directory read-only");
		QTimer::singleShot(150, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the publish refusal is reported");
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the refusal was answered");
		check(dialog.isVisible(), "the dialog stays open after the refused publish");
		check(QFile::setPermissions(themesDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
			"restore the themes directory permissions");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	{
		QSettings unrelated(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		unrelated.setValue(QStringLiteral("Style/probeResurrect"), 1);
		unrelated.sync();
	}
	{
		QString fgValue;
		bool fgPresent = false;
		check(NppStyleTheme::readIniValueFromDisk(QStringLiteral("Style/GlobalOverride/fg"), &fgValue, &fgPresent),
			"the independent read of the rolled-back flag succeeds");
		check(fgPresent, "the rolled-back flag keeps its prior existence");
		check(fgValue == QStringLiteral("false"),
			QStringLiteral("the foreign quoted false survives the rollback as false, got: %1").arg(fgValue));
	}
	const QByteArray iniAfter = fileBytes(iniPath);
	check(!iniAfter.contains("fg=true"), "the rejected true never lands or resurrects");
	check(!QFileInfo::exists(themesDir + QStringLiteral("/Obsidian.xml")), "the refused publish leaves no user theme XML");
	std::fprintf(stderr, "PASS override quoted false rollback\n");
}

// --- 79i: capture honesty — a read error is never a trusted absence ---
// The capture functions are exercised against the real profile ini in its
// three truthful states: unreadable (the capture MUST fail — writing or
// rolling back from it could delete the real ThemeFile), empty-but-readable
// (a success without any keys) and populated (exact values back).
inline void selectionCaptureStage(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	flushSettings();
	waitEvents(100);
	flushSettings();
	const QByteArray original = fileBytes(iniPath);
	const auto restore = [&] {
		QFile::setPermissions(iniPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
		QFile out(iniPath);
		if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
		{
			out.write(original);
			out.close();
		}
	};
	// 1. Unreadable in place of empty: both captures refuse.
	check(QFile::setPermissions(iniPath, QFileDevice::Permissions()), "make the ini unreadable");
	{
		NppStyleTheme::ThemeSelectionIniState selection;
		selection.present = true; // poison: a refused capture must not confirm anything
		check(!NppStyleTheme::captureThemeSelectionIni(&selection),
			"the selection capture REFUSES an unreadable ini — never a fabricated absence");
		check(!selection.present && selection.value.isEmpty(), "the refused capture state is nothing");
		NppStyleTheme::GlobalOverrideIniState flags;
		check(!NppStyleTheme::captureGlobalOverrideIni(&flags),
			"the override capture REFUSES an unreadable ini too");
	}
	// 2. Empty but readable: success, and no keys exist.
	restore();
	{
		QFile out(iniPath);
		check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "truncate the ini to empty");
		out.close();
	}
	{
		NppStyleTheme::ThemeSelectionIniState selection;
		check(NppStyleTheme::captureThemeSelectionIni(&selection), "an empty readable ini captures successfully");
		check(!selection.present, "an empty readable ini means NO selection key — absence is honest here");
		NppStyleTheme::GlobalOverrideIniState flags;
		check(NppStyleTheme::captureGlobalOverrideIni(&flags), "an empty readable ini captures the flags successfully");
		bool any = false;
		for (bool bit : flags.present)
			any = any || bit;
		check(!any, "an empty readable ini means NO override keys");
	}
	// 3. Populated: exact values back through Qt semantics.
	{
		QFile out(iniPath);
		check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "open the ini for the populated fixture");
		out.write("[Style]\nThemeFile=/tmp/x.xml\nGlobalOverride\\fg=false\n");
		out.close();
	}
	{
		NppStyleTheme::ThemeSelectionIniState selection;
		check(NppStyleTheme::captureThemeSelectionIni(&selection) && selection.present
			&& selection.value == QStringLiteral("/tmp/x.xml"), "the populated selection captures exactly");
		NppStyleTheme::GlobalOverrideIniState flags;
		check(NppStyleTheme::captureGlobalOverrideIni(&flags) && flags.present[0]
			&& !NppStyleTheme::globalOverrideMember(flags.values, 0), "the populated flag captures as present false");
	}
	restore();
	// 4. End-to-end on the empty available ini: the save succeeds through it.
	{
		QFile out(iniPath);
		check(out.open(QIODevice::WriteOnly | QIODevice::Truncate), "truncate the ini for the end-to-end save");
		out.close();
	}
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the save succeeds through the empty available ini");
	});
	QApplication::processEvents();
	flushSettings();
	check(fileBytes(iniPath).contains("Obsidian.xml"), "the selection persisted into the empty available ini");
	std::fprintf(stderr, "PASS selection capture honesty\n");
}

// --- 80: user extensions and user keywords of the Style Configurator ---
inline void typeLine(QLineEdit *field, const QString &text)
{
	// The production handler is connected to textEdited — programmatic
	// setText never emits it, so the edit is driven exactly like a typing
	// user: content plus the user-input signal.
	field->setText(text);
	field->textEdited(text);
	QApplication::processEvents();
}

inline sptr_t insertAndColourise(ScintillaEditBase &page, const QByteArray &word)
{
	const sptr_t at = page.send(SCI_GETLENGTH);
	page.send(SCI_INSERTTEXT, at, reinterpret_cast<sptr_t>(QByteArray("\n" + word + "\n").constData()));
	page.send(SCI_COLOURISE, 0, -1);
	QApplication::processEvents();
	return at + 2;
}

inline void extKeywordsStage(QMainWindow &window)
{
	auto &page = editor(window);
	// The styled proof word lives in the open document: plain ASCII letters,
	// not a stock keyword of any language.
	const QByteArray word = "probekeyword";
	const sptr_t pos = insertAndColourise(page, word);
	const auto wordStyle = page.send(SCI_GETSTYLEAT, pos);
	check(wordStyle != 5, QStringLiteral("the proof word starts unkeyword-styled, got %1").arg(wordStyle));
	check(Languages::detect(QStringLiteral("something.myext")) == IDM_LANG_TEXT, "myext starts unassociated");
	check(Languages::detect(QStringLiteral("something.cs")) == IDM_LANG_CS, "cs starts as C#");
	bool saved = false;
	withDialog(window, [&](QDialog &dialog) {
		// Global Styles: neither row exists.
		check(!dialog.findChild<QWidget *>(QStringLiteral("extBox"))->isVisible(), "the ext row hides for Global Styles");
		check(!dialog.findChild<QWidget *>(QStringLiteral("keywordsBox"))->isVisible(), "the keywords row hides for Global Styles");
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		auto *defExt = dialog.findChild<QLineEdit *>(QStringLiteral("defaultExt"));
		auto *userExt = dialog.findChild<QLineEdit *>(QStringLiteral("userExt"));
		auto *defKeywords = dialog.findChild<QLineEdit *>(QStringLiteral("defaultKeywords"));
		auto *userKeywords = dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords"));
		check(defExt && userExt && defKeywords && userKeywords, "all four ext/keyword fields exist");
		check(dialog.findChild<QWidget *>(QStringLiteral("extBox"))->isVisible(), "the ext row appears for a language");
		check(defExt->isReadOnly() && defKeywords->isReadOnly(), "the default fields are read-only like the original");
		check(defExt->text() == QStringLiteral("cpp cxx cc h hh hpp hxx ino"), "the default ext list is the stock cpp row, got: " + defExt->text());
		check(userExt->text().isEmpty(), "the user ext starts empty");
		// The four captions follow nativeLang 2214/2216/2219/2221 in both languages.
		const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
		const QStringList expectedCaptions = russian
			? QStringList{QString::fromUtf8("Стандартные:"), QString::fromUtf8("Польз. расширения:"), QString::fromUtf8("Стандартные ключевые слова"), QString::fromUtf8("Пользовательские")}
			: QStringList{QStringLiteral("Default ext.:"), QStringLiteral("User ext.:"), QStringLiteral("Default keywords"), QStringLiteral("User-defined keywords")};
		QStringList actualCaptions;
		for (auto *label : dialog.findChildren<QLabel *>())
			actualCaptions.append(label->text());
		for (const auto &caption : expectedCaptions)
			check(actualCaptions.contains(caption), "localized ext/keywords caption present: " + caption);
		check(dialog.findChild<QWidget *>(QStringLiteral("keywordsBox"))->isVisible(), "the keywords row appears for a keyword-class style");
		check(defKeywords->text().contains(QStringLiteral("return")), "the default keyword list is the stock instre1 row");
		check(userKeywords->text().isEmpty(), "the user keywords start empty");
		// A non-class row hides the keyword fields again.
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		check(!dialog.findChild<QWidget *>(QStringLiteral("keywordsBox"))->isVisible(), "the keywords row hides for a classless style");
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		// User ext: a private extension AND a deliberate hijack of a stock
		// extension of another language — the original priority.
		typeLine(userExt, QStringLiteral("myext cs"));
		check(Languages::detect(QStringLiteral("x.myext")) == IDM_LANG_CPP, "the previewed user ext already detects — memory semantics of the original");
		check(Languages::detect(QStringLiteral("x.cs")) == IDM_LANG_CPP, "the user list wins over the stock cs association even in preview");
		// User keywords: ASCII proof word plus a unicode entry — the live
		// restyle of every open document is the GENERAL_CHANGE of the original.
		typeLine(userKeywords, QString::fromUtf8("probekeyword \u043c\u043e\u0451\u0441\u043b\u043e\u0432\u043e"));
		check(page.send(SCI_GETSTYLEAT, pos) == 5,
			QStringLiteral("the user keyword restyles the OPEN document live, got %1").arg(page.send(SCI_GETSTYLEAT, pos)));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the ext/keywords save closes without refusal");
		saved = true;
	});
	check(saved, "the save driver ran");
	QApplication::processEvents();
	const QByteArray xml = fileBytes(profileDir() + QStringLiteral("/stylers.xml"));
	check(xml.contains("ext=\"myext cs\""), "the user ext persisted as the LexerType attribute");
	check(xml.contains("probekeyword"), "the user keywords persisted as the element text");
	check(xml.contains("\u043c\u043e\u0451\u0441\u043b\u043e\u0432\u043e"), "the unicode keyword persisted byte-exactly");
	check(Languages::detect(QStringLiteral("x.myext")) == IDM_LANG_CPP, "the saved user ext detects after the dialog");
	check(Languages::detect(QStringLiteral("x.cs")) == IDM_LANG_CPP, "the saved hijack priority survives the dialog");
	check(Languages::detect(QStringLiteral("x.myext2")) == IDM_LANG_TEXT, "a near-match extension stays unassociated");
	std::fprintf(stderr, "PASS ext keywords round-trip\n");
}

inline void extKeywordsRestart(QMainWindow &window)
{
	// After the restart the saved user bindings still drive detection, and
	// the saved user keyword still styles a freshly opened document.
	check(Languages::detect(QStringLiteral("x.myext")) == IDM_LANG_CPP, "the user ext survives the restart");
	check(Languages::detect(QStringLiteral("x.cs")) == IDM_LANG_CPP, "the user hijack priority survives the restart");
	auto &page = editor(window);
	const sptr_t pos = insertAndColourise(page, "probekeyword");
	check(page.send(SCI_GETSTYLEAT, pos) == 5,
		QStringLiteral("the user keyword styles a fresh document after the restart, got %1").arg(page.send(SCI_GETSTYLEAT, pos)));
	std::fprintf(stderr, "PASS ext keywords restart\n");
}

inline void extKeywordsCancel(QMainWindow &window)
{
	bool done = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userExt")), QStringLiteral("cancelext"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords")), QStringLiteral("cancelword"));
		check(Languages::detect(QStringLiteral("x.cancelext")) == IDM_LANG_CPP, "the preview binding exists before the cancel");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
		done = true;
	});
	check(done, "the cancel driver ran");
	QApplication::processEvents();
	check(Languages::detect(QStringLiteral("x.cancelext")) == IDM_LANG_TEXT, "Cancel rolls the user ext back — nothing persists, nothing stays in memory");
	const QString userXml = profileDir() + QStringLiteral("/stylers.xml");
	check(!QFileInfo::exists(userXml) || !fileBytes(userXml).contains("cancelext"), "Cancel never writes the user XML");
	// Clearing round-trip: a save with emptied lists persists the empty
	// state exactly — not a deleted attribute, not a phantom keyword.
	bool cleared = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userExt")), QStringLiteral("tempclearext"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords")), QStringLiteral("tempclearword"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userExt")), QString());
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords")), QString());
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the clearing save closes cleanly");
		cleared = true;
	});
	check(cleared, "the clearing driver ran");
	check(Languages::detect(QStringLiteral("x.tempclearext")) == IDM_LANG_TEXT, "the cleared ext never associates");
	const QByteArray xml = fileBytes(profileDir() + QStringLiteral("/stylers.xml"));
	check(!xml.contains("tempclearword"), "the cleared keywords leave no text behind");
	std::fprintf(stderr, "PASS ext keywords cancel clearing\n");
}

// The write-refusal half of 80: a refused publish leaves the user ext and
// keywords exactly where the refusal found them — preview reverts on the
// cancel afterwards, nothing persists, no half state.
inline void extKeywordsRefuse(QMainWindow &window)
{
	const QString iniPath = styleIniPath();
	const QString themesDir = QFileInfo(iniPath).absolutePath() + QStringLiteral("/themes");
	const QString userXml = QFileInfo(iniPath).absolutePath() + QStringLiteral("/stylers.xml");
	bool refusalSeen = false;
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userExt")), QStringLiteral("refuseext"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords")), QStringLiteral("refuseword"));
		check(Languages::detect(QStringLiteral("x.refuseext")) == IDM_LANG_CPP, "the preview binding exists before the refusal");
		check(QFile::setPermissions(themesDir, QFileDevice::ReadOwner | QFileDevice::ExeOwner),
			"make the themes directory read-only");
		QTimer::singleShot(150, [&] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "the publish refusal is reported");
			box->button(QMessageBox::Ok)->click();
			refusalSeen = true;
		});
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(refusalSeen, "the refusal was answered");
		check(dialog.isVisible(), "the dialog stays open after the refused publish");
		check(QFile::setPermissions(themesDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
			"restore the themes directory permissions");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	check(Languages::detect(QStringLiteral("x.refuseext")) == IDM_LANG_TEXT,
		"the refused user ext never survives the cancel — the pre-dialog state is restored");
	check(!QFileInfo::exists(themesDir + QStringLiteral("/Obsidian.xml")), "the refused publish leaves no user theme XML");
	check(!QFileInfo::exists(userXml) || !fileBytes(userXml).contains("refuseword"), "the refused keywords never land in the profile");
	std::fprintf(stderr, "PASS ext keywords write refusal\n");
}

// Row selection by occurrence — same-name WordsStyle rows of a hand-written
// theme are addressed positionally, so the probe must be able to pick the
// second one.
inline void chooseStyleAt(QDialog &dialog, const QString &language, const QString &style, int occurrence)
{
	auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
	auto *styles = dialog.findChild<QListWidget *>(QStringLiteral("styleList"));
	check(languages && styles, "language and style selectors exist");
	const int languageIndex = languages->findData(language);
	check(languageIndex >= 0, "language listed: " + language);
	languages->setCurrentIndex(languageIndex);
	QApplication::processEvents();
	for (int row = 0; row < styles->count(); ++row)
		if (styles->item(row)->text() == style && occurrence-- == 0)
		{
			styles->setCurrentRow(row);
			QApplication::processEvents();
			return;
		}
	qFatal("Style Configurator: style occurrence missing %s", qPrintable(style));
}

// 80-fix, harness-crafted profile: python BEFORE cpp in document order with
// BOTH naming confext, two instre1 rows orderfirst-then-ordersecond, two
// same-name DUPROW rows and a mixed-content MIXEDROW (comment + foreign
// element + CDATA + shadowed plain text).
inline void extKeyOrderStage(QMainWindow &window)
{
	// SortLexersInAlphabeticalOrder of the original: ascending desc with no
	// influence of document or hash order — cpp ("C++") beats python even
	// though python sits earlier in this XML.
	check(Languages::detect(QStringLiteral("x.confext")) == IDM_LANG_CPP,
		"the ext conflict resolves alphabetically by desc, not by XML order");
	const int instre1 = NppStyleTheme::keywordClassIndex(QStringLiteral("instre1"));
	const QString activeKeywords = NppStyleTheme::Store::instance().lexerKeywords(QStringLiteral("cpp"), instre1);
	check(activeKeywords == QStringLiteral("ordersecond"),
		"the LAST shared-keywordClass row in document order wins, got: " + activeKeywords);
	auto &page = editor(window);
	const sptr_t secondPos = insertAndColourise(page, "ordersecond");
	check(page.send(SCI_GETSTYLEAT, secondPos) == 5,
		QStringLiteral("the winning row keywords style the document, got %1").arg(page.send(SCI_GETSTYLEAT, secondPos)));
	const sptr_t firstPos = insertAndColourise(page, "orderfirst");
	check(page.send(SCI_GETSTYLEAT, firstPos) != 5,
		"the overwritten earlier row contributes no keywords — overwrite semantics of the original");
	bool saved = false;
	withDialog(window, [&](QDialog &dialog) {
		auto *userExt = dialog.findChild<QLineEdit *>(QStringLiteral("userExt"));
		auto *userKeywords = dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords"));
		// Preview-time priority: python entered first, cpp second — the
		// alphabetical desc order decides, never the order of entry.
		chooseStyle(dialog, QStringLiteral("python"), QStringLiteral("DEFAULT"));
		typeLine(userExt, QStringLiteral("confext zzc"));
		check(Languages::detect(QStringLiteral("x.zzc")) == IDM_LANG_PYTHON, "the sole python binding detects in preview");
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		typeLine(userExt, QStringLiteral("confext zzc"));
		check(Languages::detect(QStringLiteral("x.zzc")) == IDM_LANG_CPP, "cpp wins the conflict even entered second — deterministic preview");
		check(Languages::detect(QStringLiteral("x.confext")) == IDM_LANG_CPP, "the crafted conflict still resolves to cpp in preview");
		// Same-name rows edit positionally: the second row shows its own
		// payload, editing it never touches the first.
		chooseStyleAt(dialog, QStringLiteral("cpp"), QStringLiteral("DUPROW"), 1);
		check(userKeywords->text() == QStringLiteral("dupsecond"), "the second same-name row shows its OWN keywords, got: " + userKeywords->text());
		typeLine(userKeywords, QStringLiteral("dupedited"));
		chooseStyleAt(dialog, QStringLiteral("cpp"), QStringLiteral("DUPROW"), 0);
		check(userKeywords->text() == QStringLiteral("dupfirst"), "the first same-name row is not clobbered by the edit of the second");
		// Mixed content: only the first text-type child is the payload —
		// never the comment, never the foreign element descendant text.
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("MIXEDROW"));
		check(userKeywords->text() == QStringLiteral("mixedcdata"), "the mixed row payload is the first text-type child only, got: " + userKeywords->text());
		typeLine(userKeywords, QStringLiteral("mixededited"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the ordering save closes cleanly");
		saved = true;
	});
	check(saved, "the ordering driver ran");
	const QByteArray xml = fileBytes(profileDir() + QStringLiteral("/stylers.xml"));
	check(xml.count("dupfirst") == 1 && xml.count("dupedited") == 1 && !xml.contains("dupsecond"),
		"the positional edit persisted exactly on the second same-name row");
	check(xml.contains("mixed-comment"), "the comment inside the mixed row survives the edit");
	check(xml.contains("ForeignStyle") && xml.contains("foreignpayload"), "the foreign child element and its payload survive verbatim");
	check(xml.count("mixededited") == 1 && !xml.contains("mixedcdata") && !xml.contains("shadowedtext"),
		"exactly one new text payload — CDATA and shadowed text are replaced, never duplicated");
	check(Languages::detect(QStringLiteral("x.confext")) == IDM_LANG_CPP, "the conflict resolution is stable after the save");
	check(Languages::detect(QStringLiteral("x.zzc")) == IDM_LANG_CPP, "the preview priority persisted");
	std::fprintf(stderr, "PASS ext keywords ordering\n");
}

inline void extKeyOrderRestart(QMainWindow &window)
{
	check(Languages::detect(QStringLiteral("x.confext")) == IDM_LANG_CPP, "the conflict resolution survives the restart");
	check(Languages::detect(QStringLiteral("x.zzc")) == IDM_LANG_CPP, "the entered conflict survives the restart");
	const int instre1 = NppStyleTheme::keywordClassIndex(QStringLiteral("instre1"));
	check(NppStyleTheme::Store::instance().lexerKeywords(QStringLiteral("cpp"), instre1) == QStringLiteral("ordersecond"),
		"the document-order keyword winner survives the restart");
	auto &page = editor(window);
	const sptr_t pos = insertAndColourise(page, "ordersecond");
	check(page.send(SCI_GETSTYLEAT, pos) == 5,
		QStringLiteral("the winning keywords style a fresh document after the restart, got %1").arg(page.send(SCI_GETSTYLEAT, pos)));
	std::fprintf(stderr, "PASS ext keywords ordering restart\n");
}

// 80b: duplicate/case-variant lexer rows, duplicate styleID merging, strict
// styleID parsing, unknown-lexer user extensions and the UDL priority —
// all on the same crafted profile, in a fresh instance after the ordering
// saves, so every parse-time behaviour is restart-proven by construction.
inline void extKeyDuplexStage(QMainWindow &window)
{
	// Unknown lexer claiming the stock cs: the user list claims the
	// extension and the lookup returns plain text — never a fall-through
	// to the stock association (getLangIDFromStr of the original).
	check(Languages::detect(QStringLiteral("x.cs")) == IDM_LANG_TEXT,
		"an unknown lexer's user ext blocks the stock association instead of falling through");
	// UDL still wins over every lexer user list — java names udlconfext too.
	const int udlCommand = NppUdl::Store::instance().commandForName(QStringLiteral("OrderUdl"));
	check(udlCommand != 0, "the crafted UDL is loaded");
	check(Languages::detect(QStringLiteral("x.udlconfext")) == udlCommand,
		"the UDL association keeps priority over the lexer user ext");
	// The case-variant row is unknown to the language table: it still
	// claims its extension (no stock fall-through) yet refines nothing.
	check(Languages::detect(QStringLiteral("x.shadowext")) == IDM_LANG_TEXT,
		"the foreign case-variant lexer claims its extension without associating a language");
	// ...but the refinement of Buffer.cpp continues past the unknown claim:
	// a claimed extension still yields to the first-line/shebang detection.
	check(Languages::detect(QStringLiteral("script.cs"), "#!/usr/bin/env python\n") == IDM_LANG_PYTHON,
		"the shebang refinement applies even when an unknown lexer claims the extension");
	// The real cpp is intact: detection, colours and keywords never moved
	// into the foreign row.
	check(Languages::detect(QStringLiteral("x.cpp")) == IDM_LANG_CPP, "the real cpp keeps its stock detection");
	const int instre1b = NppStyleTheme::keywordClassIndex(QStringLiteral("instre1"));
	check(NppStyleTheme::Store::instance().lexerKeywords(QStringLiteral("cpp"), instre1b) == QStringLiteral("ordersecond"),
		"the real cpp keywords are not absorbed by the foreign case-variant row");
	// Duplicate styleID merge: the later row overrides exactly the channels
	// it applies. MERGETWO carries colorStyle=2 — its foreground bit is OFF,
	// so the earlier red survives its presence; the background bit is on,
	// so green wins; fontStyle=0 is a real clear of the earlier bold.
	auto &page = editor(window);
	page.send(SCI_COLOURISE, 0, -1);
	QApplication::processEvents();
	check(page.send(SCI_STYLEGETFORE, 23) == xmlColour("FF0000"),
		QStringLiteral("a colour bit OFF in the later row keeps the earlier colour, got %1").arg(page.send(SCI_STYLEGETFORE, 23), 0, 16));
	check(page.send(SCI_STYLEGETBACK, 23) == xmlColour("00FF00"),
		QStringLiteral("the later row background wins, got %1").arg(page.send(SCI_STYLEGETBACK, 23), 0, 16));
	check(page.send(SCI_STYLEGETBOLD, 23) == 0, "the later explicit fontStyle=0 clears the earlier bold");
	// The bit decides alone, the value never does: MERGEFG2 has no fgColor
	// at all yet its default colorStyle keeps both bits — exactly like
	// setSpecialStyle the merged foreground is the raw -1 sentinel,
	// replacing the earlier red rather than preserving it.
	const auto *merged25 = NppStyleTheme::Store::instance().lexer(QStringLiteral("cpp"), 25);
	check(merged25 && merged25->foreground == -1,
		"a set colour bit applies even the absent raw colour like the original — no half-preservation");
	check(merged25 && (merged25->colorStyle & 1), "the merged row keeps the applying bit");
	// Strict id parsing at the model level (application iterates the
	// compile-time style table, so parse correctness is what the rows prove):
	// hex per pugixml, leading-zero decimal, garbage absent, overflow clamped
	// dead — never truncated into the live styles 0 or 5.
	const auto lexerRow = [](int id) { return NppStyleTheme::Store::instance().lexer(QStringLiteral("cpp"), id); };
	check(lexerRow(24) && lexerRow(24)->foreground == xmlColour("123456"), "hex styleID 0x18 parses per pugixml");
	check(lexerRow(8) && lexerRow(8)->foreground == xmlColour("234567"), "leading-zero styleID 08 stays decimal eight");
	check(!lexerRow(0), "a malformed styleID never materialises as a style 0 row — cpp has none in the model");
	check(lexerRow(5) && lexerRow(5)->foreground != xmlColour("FF00FF"),
		"an overflowing styleID clamps dead instead of truncating into style 5");
	check(lexerRow(INT_MAX) != nullptr, "the overflowing styleID clamps to INT_MAX — a dead row, not a truncation");
	// 80d: hex numeric attributes of the stock row apply for real —
	// fontStyle 0x5 is bold+underline without italic, fontSize 0xC is 12,
	// colorStyle 0x3 keeps both colour bits.
	check(page.send(SCI_STYLEGETBOLD, 5) == 1, "hex fontStyle 0x5 applies bold on the real lexer style");
	check(page.send(SCI_STYLEGETUNDERLINE, 5) == 1, "hex fontStyle 0x5 applies underline");
	check(page.send(SCI_STYLEGETITALIC, 5) == 0, "hex fontStyle 0x5 leaves italic off");
	check(page.send(SCI_STYLEGETSIZE, 5) == 12, "hex fontSize 0xC applies as twelve points");
	check(page.send(SCI_STYLEGETFORE, 5) == xmlColour("0000FF"), "hex colorStyle 0x3 keeps the foreground applying");
	// The dialog lists exactly one active row per lexer name.
	bool saved = false;
	withDialog(window, [&](QDialog &dialog) {
		auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
		int cppRows = 0;
		bool caseVariantListed = false;
		bool emptyItemListed = false;
		for (int i = 0; i < languages->count(); ++i)
		{
			const QString data = languages->itemData(i).toString();
			if (data == QLatin1String("cpp"))
				++cppRows;
			if (data == QLatin1String("CPP"))
				caseVariantListed = true;
			if (languages->itemText(i).isEmpty())
				emptyItemListed = true;
		}
		check(cppRows == 1, "exactly one active cpp row is listed");
		check(caseVariantListed, "the case-variant row is a DISTINCT lexer of the original wcscmp identity — listed, never shadowing");
		check(!emptyItemListed, "no empty language item is listed");
		bool noNameListed = false;
		for (int i = 0; i < languages->count(); ++i)
			if (languages->itemText(i) == QLatin1String("NoName"))
				noNameListed = true;
		check(!noNameListed, "a nameless LexerType is never listed — its empty key would alias Global Styles");
		// Edits land in the ACTIVE row only: type a further user ext and a
		// keyword, save, then verify the shadowed row is byte-untouched.
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		// The hex attributes populate the controls honestly.
		check(dialog.findChild<QCheckBox *>(QStringLiteral("bold"))->isChecked(), "the bold checkbox follows the hex fontStyle");
		check(dialog.findChild<QCheckBox *>(QStringLiteral("underline"))->isChecked(), "the underline checkbox follows the hex fontStyle");
		check(!dialog.findChild<QCheckBox *>(QStringLiteral("italic"))->isChecked(), "the italic checkbox follows the hex fontStyle");
		check(dialog.findChild<QComboBox *>(QStringLiteral("fontSize"))->currentText() == QStringLiteral("12"), "the font size combo follows the hex fontSize");
		// Toggling exactly one checkbox must preserve every other bit — the
		// read of the stored hex value goes through the pugixml semantics.
		dialog.findChild<QCheckBox *>(QStringLiteral("italic"))->click();
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETITALIC, 5) == 1, "the italic toggle applies live");
		check(page.send(SCI_STYLEGETBOLD, 5) == 1, "the bold bit survives the italic toggle");
		check(page.send(SCI_STYLEGETUNDERLINE, 5) == 1, "the underline bit survives the italic toggle");
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userExt")), QStringLiteral("confext zzc duplexkeep"));
		typeLine(dialog.findChild<QLineEdit *>(QStringLiteral("userKeywords")), QStringLiteral("duplexword"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the duplex save closes cleanly");
		saved = true;
	});
	check(saved, "the duplex driver ran");
	const QByteArray xml = fileBytes(profileDir() + QStringLiteral("/stylers.xml"));
	check(xml.count("duplexkeep") == 1, "the user ext landed exactly once — in the active row");
	check(xml.count("ext=\"shadowext\"") == 1, "the shadowed duplicate row keeps its own ext untouched");
	check(xml.count("shadowword") == 1, "the shadowed row keyword payload survives verbatim");
	check(xml.count("duplexword") == 1, "the edited keyword landed exactly once");
	check(xml.contains("name=\"CPP\""), "the foreign duplicate lexer row is never lost");
	check(xml.contains("nosuchlexer"), "the unknown lexer row is never lost");
	check(xml.count("fontStyle=\"7\"") == 1, "the toggled fontStyle persisted as decimal seven — every hex bit preserved");
	check(xml.contains("desc=\"NoName\""), "the nameless lexer element is never deleted");
	check(Languages::detect(QStringLiteral("x.duplexkeep")) == IDM_LANG_CPP, "the active row binding detects after the save");
	std::fprintf(stderr, "PASS ext keywords duplex\n");
}

inline void extKeyDuplexRestart(QMainWindow &window)
{
	auto &page = editor(window);
	page.send(SCI_COLOURISE, 0, -1);
	QApplication::processEvents();
	check(page.send(SCI_STYLEGETBOLD, 5) == 1, "the bold bit persists after the restart");
	check(page.send(SCI_STYLEGETUNDERLINE, 5) == 1, "the underline bit persists after the restart");
	check(page.send(SCI_STYLEGETITALIC, 5) == 1, "the toggled italic persists after the restart");
	check(page.send(SCI_STYLEGETSIZE, 5) == 12, "the hex font size persists after the restart");
	check(Languages::detect(QStringLiteral("x.duplexkeep")) == IDM_LANG_CPP, "the active row binding persists after the restart");
	std::fprintf(stderr, "PASS ext keywords duplex restart\n");
}

inline void transparencyStage(QMainWindow &window)
{
	const bool russian = qEnvironmentVariable("NPP_UI_LANGUAGE") == QByteArrayLiteral("russian");
	// Dirty-neutrality baseline: every XML under the profile hashed before the
	// dialog — a theme write of any kind would change exactly these files.
	const auto snapshot = [] {
		QMap<QString, QByteArray> files;
		const QString base = profileDir();
		QStringList pending{base};
		while (!pending.isEmpty())
		{
			const QString dir = pending.takeFirst();
			for (const auto &entry : QDir(dir).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot))
				if (entry.isDir())
					pending.append(entry.absoluteFilePath());
				else if (entry.suffix().compare(QStringLiteral("xml"), Qt::CaseInsensitive) == 0)
					files.insert(entry.absoluteFilePath().mid(base.size()), fileBytes(entry.absoluteFilePath()));
		}
		return files;
	};
	const auto before = snapshot();

	withDialog(window, [&](QDialog &dialog) {
		auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("transparencyEnabled"));
		auto *slider = dialog.findChild<QSlider *>(QStringLiteral("transparencyPercent"));
		check(box && slider, "transparency checkbox and slider exist");
		const QString expected = russian ? QStringLiteral("Прозрачность") : QStringLiteral("Transparency");
		check(box->text().remove(QLatin1Char('&')) == expected,
			"localized transparency caption, got: " + box->text());
		check(slider->minimum() == 20 && slider->maximum() == 200, "slider range is the original 20..200");
		check(slider->value() == 150, "slider default position is the original 150");
		check(!box->isChecked(), "a fresh process starts opaque");
		check(!slider->isEnabled(), "slider is disabled while the checkbox is off");

		box->setChecked(true);
		QApplication::processEvents();
		check(slider->isEnabled(), "slider enabled by the checkbox");
		auto *languageCombo = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
		auto *content = dialog.findChild<QWidget *>(QStringLiteral("styleConfiguratorContent"));
		check(content, "the single content container exists");
		const auto effectOpacity = [&](int expected) {
			if (QGuiApplication::platformName() == QStringLiteral("xcb"))
			{
				check(qAbs(dialog.windowOpacity() - expected / 255.0) < 0.01,
					QStringLiteral("xcb window opacity follows the slider, got %1").arg(dialog.windowOpacity()));
				return;
			}
			check(dialog.windowOpacity() > 0.99, "wayland path never relies on the no-op windowOpacity");
			auto *effect = qobject_cast<QGraphicsOpacityEffect *>(content->graphicsEffect());
			check(effect, "the uniform fade is one opacity effect on the content container");
			check(qAbs(effect->opacity() - expected / 255.0) < 0.01,
				QStringLiteral("effect opacity follows the slider byte, got %1 want %2").arg(effect->opacity()).arg(expected / 255.0));
			// No palette mutation anywhere: the uniform fade must not touch
			// per-widget colours — inheritance and child modals stay exact.
			check(languageCombo->palette().color(QPalette::Active, QPalette::Button).alpha() == 255,
				"no per-widget palette is mutated by the transparency");
		};
		effectOpacity(150);

		slider->setValue(60);
		QApplication::processEvents();
		effectOpacity(60);

		// Dirty-neutrality, the exact upstream meaning: with only transparency
		// touched the dialog is NOT modified, so switching themes must not
		// raise the SwitchUnsavedThemeWarning of the original. A modal warning
		// would steal activeModalWidget from the dialog — and the driver would
		// die on the timeout instead of reaching the checks.
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		check(QApplication::activeModalWidget() == &dialog,
			"transparency alone never marks the theme modified — no unsaved-changes warning on theme switch");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	const auto after = snapshot();
	if (after != before)
	{
		for (auto it = after.begin(); it != after.end(); ++it)
			if (!before.contains(it.key()))
				std::fprintf(stderr, "DEBUG xml appeared: %s\n", qPrintable(it.key()));
			else if (before.value(it.key()) != it.value())
				std::fprintf(stderr, "DEBUG xml changed: %s\n", qPrintable(it.key()));
		for (auto it = before.begin(); it != before.end(); ++it)
			if (!after.contains(it.key()))
				std::fprintf(stderr, "DEBUG xml vanished: %s\n", qPrintable(it.key()));
	}
	check(after == before, "theme switching after transparency and cancel write no XML");

	withDialog(window, [&](QDialog &dialog) {
		auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("transparencyEnabled"));
		auto *slider = dialog.findChild<QSlider *>(QStringLiteral("transparencyPercent"));
		check(box->isChecked(), "reopened dialog keeps the session checkbox like the persistent original");
		check(slider->value() == 60, "reopened dialog keeps the session slider position");
		check(slider->isEnabled(), "reopened slider state consistent");
		auto *content2 = dialog.findChild<QWidget *>(QStringLiteral("styleConfiguratorContent"));
		auto *effect2 = content2 ? qobject_cast<QGraphicsOpacityEffect *>(content2->graphicsEffect()) : nullptr;
		check((QGuiApplication::platformName() == QStringLiteral("xcb") && dialog.windowOpacity() < 0.99)
			|| (effect2 && qAbs(effect2->opacity() - 60.0 / 255.0) < 0.01),
			"transparency reapplies on reopening without any user action");

		// Accessibility while transparent: the editing controls keep working —
		// language switching, style selection, font checkboxes all react.
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		auto *bold = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		check(bold, "bold checkbox exists");
		const bool wasBold = bold->isChecked();
		bold->setChecked(!wasBold);
		QApplication::processEvents();
		check(bold->isChecked() != wasBold, "font checkbox toggles while transparent");
		bold->setChecked(wasBold);
		QApplication::processEvents();
		auto *content3 = dialog.findChild<QWidget *>(QStringLiteral("styleConfiguratorContent"));
		check((content3 && content3->graphicsEffect()) || dialog.windowOpacity() < 0.99,
			"transparency survives interacting with the editing controls");

		// Input while transparent: real key events land in the line edit.
		auto *ext = dialog.findChild<QLineEdit *>(QStringLiteral("userExt"));
		check(ext, "user ext edit exists");
		ext->setFocus();
		const QString before = ext->text();
		QTest::keyClicks(ext, QStringLiteral("zz"));
		check(ext->text().startsWith(before) && ext->text().endsWith(QStringLiteral("zz")),
			"keyboard input reaches the edit while transparent");
		for (int i = 0; i < 2; ++i)
			QTest::keyClick(ext, Qt::Key_Backspace);
		check(ext->text() == before, "edit restored after the input check");

		// Combo popups and child modals are separate windows of their own:
		// the dialog fade must never reach them.
		auto *combo = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
		combo->showPopup();
		QApplication::processEvents();
		QWidget *popup = nullptr;
		for (auto *top : QApplication::topLevelWidgets())
			if (top != &dialog && top->isVisible() && top->windowType() == Qt::Popup)
				popup = top;
		check(popup, "combo popup opens while transparent");
		if (popup)
		{
			check(!popup->graphicsEffect() && popup->windowOpacity() > 0.99,
				"the popup window itself is never faded");
			combo->hidePopup();
			QApplication::processEvents();
		}

		// Return to opaque: a plain repaint, nothing of the interface lost.
		box->setChecked(false);
		QApplication::processEvents();
		check(!slider->isEnabled(), "slider disabled again with the checkbox off");
		check(content3 && !content3->graphicsEffect() && dialog.windowOpacity() > 0.99,
			"unchecking removes the effect entirely — opaque with no leftover state");
		check(dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->isEnabled()
			&& dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"))->isEnabled()
			&& dialog.findChild<QListWidget *>(QStringLiteral("styleList"))->count() > 0,
			"the interface is fully present after the opaque restore");
		// And back on once more — the round trip is repeatable.
		box->setChecked(true);
		QApplication::processEvents();
		check((content3 && content3->graphicsEffect()) || dialog.windowOpacity() < 0.99,
			"transparency re-enables after the opaque restore");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	std::puts("PASS style configurator transparency controls, alpha rendering, session memory, opaque restore");
}

// Compositor-driven stage: the dialog is cycled through transparent/opaque
// states synchronised with the OUTSIDE observer through files in
// NPP_TRANS_SYNC — the harness captures real composited pixels in between.
inline void transparencyDesktopStage(QMainWindow &window)
{
	const QString sync = QString::fromUtf8(qgetenv("NPP_TRANS_SYNC"));
	check(!sync.isEmpty(), "NPP_TRANS_SYNC sync directory given");
	// Contrast fixture for the outside observer: a plain black window is
	// stacked over the editor and UNDER the dialog (creation order), so a
	// genuinely blended translucent dialog darkens measurably against its own
	// opaque capture wherever the two overlap. The white editor fixture would
	// blend white-over-white and prove nothing either way — and Scintilla
	// colours are unusable because the dialog's own live theme preview keeps
	// restyling them back.
	// Wayland window stacking is NOT creation-ordered — a separate black
	// top-level ended up UNDER the editor window and the white-over-white
	// blend proved nothing (measured). A child widget of the main window
	// instead, raised over every sibling: widget-tree ordering is absolute,
	// so the surface directly behind the dialog is black for certain.
	auto *backing = new QWidget(&window);
	backing->setObjectName(QStringLiteral("transparencyTestBacking"));
	QPalette blackPalette;
	blackPalette.setColor(QPalette::Window, QColor(0, 0, 0));
	backing->setPalette(blackPalette);
	backing->setAutoFillBackground(true);
	backing->resize(window.size());
	backing->move(0, 0);
	backing->show();
	backing->raise();
	withDialog(window, [&](QDialog &dialog) {
		auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("transparencyEnabled"));
		auto *slider = dialog.findChild<QSlider *>(QStringLiteral("transparencyPercent"));
		check(box && slider, "desktop transparency controls exist");
		const auto phase = [&](const QString &ready, const QString &ack, const std::function<void()> &action) {
			action();
			QApplication::processEvents();
			writeFile(sync + QLatin1Char('/') + ready, QByteArrayLiteral("1"));
			waitUntil([&] { return QFileInfo::exists(sync + QLatin1Char('/') + ack); }, "harness ack " + ack);
		};
		// The harness measures the style list viewport region separately —
		// the acceptance failure of the first attempt was exactly that
		// viewport staying opaque while everything else faded.
		// The transparency toggle must happen on an ALREADY-PAINTED dialog:
		// clicking inside the same event cycle as the initial show would make
		// the very first flush carry the effect and hide the entire class of
		// mid-life attachment defects — exactly what real users hit when they
		// read the dialog first and click the checkbox seconds later.
		QTest::qWait(700);
		QApplication::processEvents();
		// Geometry is reported only now — after the window has actually
		// stabilized in its final compositor position, right before the
		// first capture. Reporting earlier would bake in the pre-layout
		// placement. The xcb capture is the X server root itself and X11
		// clients know their real global position — there the harness uses
		// the global coordinates directly instead of the diff-bbox anchor,
		// because on xcb the frame and titlebar fade together with the
		// client area and the bbox is wider than the client area by exactly
		// the decoration. Wayland clients cannot know their position, so
		// the dialog-relative rect is the only meaningful one there.
		auto *list = dialog.findChild<QListWidget *>(QStringLiteral("styleList"));
		check(list, "desktop style list exists");
		const QPoint listRel = list->viewport()->mapTo(&dialog, QPoint(0, 0));
		writeFile(sync + QStringLiteral("/listrect"), QByteArray::number(listRel.x()) + ' '
			+ QByteArray::number(listRel.y()) + ' '
			+ QByteArray::number(list->viewport()->width()) + ' '
			+ QByteArray::number(list->viewport()->height()));
		const QPoint listGlobal = list->viewport()->mapToGlobal(QPoint(0, 0));
		writeFile(sync + QStringLiteral("/listrect-global"), QByteArray::number(listGlobal.x()) + ' '
			+ QByteArray::number(listGlobal.y()) + ' '
			+ QByteArray::number(list->viewport()->width()) + ' '
			+ QByteArray::number(list->viewport()->height()));
		phase(QStringLiteral("transparent-ready"), QStringLiteral("captured-transparent"), [&] {
			slider->setValue(100);
			box->setChecked(true);
		});
		// Deep-fade phase: slider 20 is where the acceptance measurement
		// caught the opaque viewport — the lower the alpha byte, the more
		// brutal the contrast of any region that escapes the fade.
		phase(QStringLiteral("weak-ready"), QStringLiteral("captured-weak"), [&] {
			slider->setValue(20);
		});
		phase(QStringLiteral("opaque-ready"), QStringLiteral("captured-opaque"), [&] {
			box->setChecked(false);
		});
		phase(QStringLiteral("again-ready"), QStringLiteral("captured-again"), [&] {
			box->setChecked(true);
			slider->setValue(100);
		});
		// Level variability proof: the same dialog at the other end of the
		// scale must measure measurably MORE opaque in the composited pixels.
		phase(QStringLiteral("strong-ready"), QStringLiteral("captured-strong"), [&] {
			slider->setValue(200);
		});
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	delete backing;
	std::puts("PASS transparency desktop sync sequence");
}


// --- Stage 82: updateFromModelXml — the in-memory model merge -------------

// Direct synthetic-unit coverage of the merge function itself: gating
// matrix, destructive-input robustness and the preservation rules. All of
// it runs against hand-built documents, so no installation file is ever
// involved.
inline void modelMergeUnits()
{
	using NppStyleTheme::mergeModelStylesXml;
	const auto makeDocs = [](QDomDocument &user, QDomDocument &model, const QByteArray &userXml, const QByteArray &modelXml) {
		check(bool(user.setContent(userXml)), "unit user xml parses");
		check(bool(model.setContent(modelXml)), "unit model xml parses");
	};
	const QByteArray modelXml =
		"<NotepadPlus modelDate=\"20261117\"><LexerStyles>"
		"<LexerType name=\"cpp\" desc=\"C++\" ext=\"\"><WordsStyle name=\"INSTRUCTION WORD\" styleID=\"5\" fgColor=\"0000FF\" bgColor=\"FFFFFF\" fontStyle=\"1\" keywordClass=\"instre1\" /><WordsStyle name=\"PREPROCESSOR\" styleID=\"9\" fgColor=\"804000\" bgColor=\"FFFFFF\" fontStyle=\"0\" /></LexerType>"
		"</LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\" /><WidgetStyle name=\"Line number margin\" styleID=\"33\" fgColor=\"808080\" bgColor=\"E4E4E4\" /></GlobalStyles></NotepadPlus>";

	// Gate: user already current or newer — absolutely nothing changes.
	for (const char *date : {"20261117", "20261118", "99999999"})
	{
		QDomDocument user, model;
		makeDocs(user, model, QByteArray("<NotepadPlus modelDate=\"") + date + "\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\" /></GlobalStyles></NotepadPlus>", modelXml);
		const QByteArray before = user.toString(2).toUtf8();
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.toString(2).toUtf8() == before, QByteArray("current/future modelDate gates the merge completely, date ") + date);
	}
	// Gate: a model without modelDate never updates anything.
	{
		QDomDocument user, model;
		makeDocs(user, model, "<NotepadPlus><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		const QByteArray before = user.toString(2).toUtf8();
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.toString(2).toUtf8() == before, "a modelDate-less model never merges");
	}
	// Broken/empty model documents are quiet no-ops.
	{
		QDomDocument user, emptyModel, garbage;
		makeDocs(user, emptyModel, "<NotepadPlus><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>", modelXml);
		garbage.setContent(QByteArray("not xml at all"));
		const QByteArray before = user.toString(2).toUtf8();
		mergeModelStylesXml(user, QDomDocument(), QStringLiteral("/tmp/x/stylers.xml"));
		mergeModelStylesXml(user, garbage, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.toString(2).toUtf8() == before, "absent/garbage model documents never merge");
	}
	// Upstream rule: without the GlobalStyles pair nothing merges — not even lexers.
	{
		QDomDocument user, model;
		makeDocs(user, model, "<NotepadPlus><LexerStyles /></NotepadPlus>", modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).isNull(),
			"missing user GlobalStyles blocks even the lexer merge — upstream fidelity");
	}
	// Blank-is-intentional: a deliberately emptied attribute is user data.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"userext\"><WordsStyle name=\"INSTRUCTION WORD\" styleID=\"5\" fgColor=\"\" bgColor=\"A0A0A0\" keywordClass=\"instre1\">userkeys</WordsStyle></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\" /></GlobalStyles></NotepadPlus>", modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto lexer = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType"));
		const auto row = lexer.firstChildElement(QStringLiteral("WordsStyle"));
		check(row.attribute(QStringLiteral("fgColor")).isEmpty() && row.hasAttribute(QStringLiteral("fgColor")), "the intentionally blank fgColor stays blank");
		check(row.attribute(QStringLiteral("bgColor")) == QStringLiteral("A0A0A0"), "user colours are never overwritten");
		check(row.attribute(QStringLiteral("fontStyle")) == QStringLiteral("1"), "the missing attribute is added from the model");
		check(row.text() == QStringLiteral("userkeys"), "user keyword text is never overwritten");
		check(lexer.attribute(QStringLiteral("ext")) == QStringLiteral("userext"), "the user ext of an existing lexer is never overwritten — upstream does not merge lexer-level attributes");
		// Cloned rows carry their model keyword text verbatim.
		const auto cloned = lexer.lastChildElement(QStringLiteral("WordsStyle"));
		check(cloned.attribute(QStringLiteral("styleID")) == QStringLiteral("9"), "the missing row is cloned");
		check(user.documentElement().attribute(QStringLiteral("modelDate")) == QStringLiteral("20261117"), "the merge stamps the user document in memory");
		// Idempotency: a second merge is a perfect no-op.
		const QByteArray once = user.toString(2).toUtf8();
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.toString(2).toUtf8() == once, "the merge is idempotent");
	}
	// Last-write-wins on duplicate styleID rows — the upstream std::map rule.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\"><WordsStyle name=\"FIRST DUP\" styleID=\"5\" fgColor=\"111111\" bgColor=\"FFFFFF\" /><WordsStyle name=\"LAST DUP\" styleID=\"5\" fgColor=\"222222\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\" /></GlobalStyles></NotepadPlus>", modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto lexer = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType"));
		auto rows = lexer.elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 3, "no duplicate rows created by the merge");
		check(rows.at(1).toElement().attribute(QStringLiteral("fontStyle")) == QStringLiteral("1") && rows.at(0).toElement().attribute(QStringLiteral("fontStyle")).isEmpty(),
			"the LAST duplicate row wins the attribute merge — upstream last-write-wins");
	}
	// The stylers.xml vs named-theme colour rule.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"112233\" bgColor=\"445566\" /></GlobalStyles></NotepadPlus>", modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		auto cloned = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).firstChildElement(QStringLiteral("WordsStyle"));
		check(cloned.attribute(QStringLiteral("fgColor")) == QStringLiteral("0000FF"), "stylers.xml keeps the model colours on clones");
		QDomDocument themed, model2;
		makeDocs(themed, model2,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"112233\" bgColor=\"445566\" /></GlobalStyles></NotepadPlus>", modelXml);
		mergeModelStylesXml(themed, model2, QStringLiteral("/tmp/x/themes/SomeTheme.xml"));
		cloned = themed.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).firstChildElement(QStringLiteral("WordsStyle"));
		check(cloned.attribute(QStringLiteral("fgColor")) == QStringLiteral("112233") && cloned.attribute(QStringLiteral("bgColor")) == QStringLiteral("445566"),
			"a named theme repaints clones with its own Default Style colours");
	}

	// --- 82a additions -------------------------------------------------
	// Hex styleID keying: a user Default Style spelt styleID="0x20" IS the
	// numeric key 32 — it must meet the decimal model row, never be
	// duplicated next to it, and keep the user colours.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"0x20\" fgColor=\"C0FFEE\" bgColor=\"111111\" fontStyle=\"0\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontName=\"Courier New\" fontStyle=\"0\" fontSize=\"10\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		int defaultCount = 0;
		QDomElement defaultRow;
		const auto gs = user.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
		for (auto widget = gs.firstChildElement(QStringLiteral("WidgetStyle")); !widget.isNull(); widget = widget.nextSiblingElement(QStringLiteral("WidgetStyle")))
			if (widget.attribute(QStringLiteral("name")) == QStringLiteral("Default Style"))
			{
				++defaultCount;
				defaultRow = widget;
			}
		check(defaultCount == 1, "the hex Default Style is never duplicated by the merge");
		check(defaultRow.attribute(QStringLiteral("styleID")) == QStringLiteral("0x20"), "the user hex spelling itself is preserved");
		check(defaultRow.attribute(QStringLiteral("fgColor")) == QStringLiteral("C0FFEE"), "the hex-row user colour is preserved");
		check(defaultRow.hasAttribute(QStringLiteral("fontName")), "the hex row gains missing model attributes — the keys met numerically");
	}
	// Hex modelDate: 0x1404cff is 20991231 — far in the future — and must
	// gate the merge exactly like its decimal value. Parsed as zero it
	// would wrongly force a merge.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"0x1404cff\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			modelXml);
		const QByteArray before = user.toString(2).toUtf8();
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.toString(2).toUtf8() == before, "a hex modelDate of a future release gates the merge");
	}
	// Numeric twin: the user's hex NUMBER row meets the decimal model row —
	// no clone, user colours preserved, missing attributes still gained.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\"><WordsStyle name=\"NUMBER\" styleID=\"0x4\" fgColor=\"ABCDEF\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\"><WordsStyle name=\"NUMBER\" styleID=\"4\" fgColor=\"FF8000\" bgColor=\"FFFFFF\" fontStyle=\"0\" fontSize=\"\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto lexer = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType"));
		const auto rows = lexer.elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 1, "no decimal clone appears next to the user hex row");
		const auto row = rows.at(0).toElement();
		check(row.attribute(QStringLiteral("styleID")) == QStringLiteral("0x4"), "the user hex spelling survives");
		check(row.attribute(QStringLiteral("fgColor")) == QStringLiteral("ABCDEF"), "the numeric twin never substitutes the user colour");
		check(row.hasAttribute(QStringLiteral("fontSize")) && row.hasAttribute(QStringLiteral("fontStyle")), "the twin still gains the missing model attributes");
	}
	// Sticky mapped colours of the whole-lexer clone, on the real model
	// composition: VERBATIM (13) is the ONE unmapped dotjs row and follows
	// the mapped OPERATOR (10) — upstream keeps the OPERATOR's mapped
	// colours on it instead of falling back to the theme default.
	{
		const QByteArray jsModel =
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles>"
			"<LexerType name=\"javascript.js\" desc=\"JavaScript\" ext=\"\">"
			"<WordsStyle name=\"OPERATOR\" styleID=\"10\" fgColor=\"000080\" bgColor=\"FFFFFF\" />"
			"<WordsStyle name=\"VERBATIM\" styleID=\"13\" fgColor=\"008080\" bgColor=\"FFFFFF\" />"
			"<WordsStyle name=\"REGEX\" styleID=\"14\" fgColor=\"800080\" bgColor=\"FFFFFF\" />"
			"</LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>";
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles>"
			"<LexerType name=\"javascript\" desc=\"JavaScript (embedded)\" ext=\"\">"
			"<WordsStyle name=\"SYMBOLS\" styleID=\"50\" fgColor=\"AA5000\" bgColor=\"BB5000\" />"
			"<WordsStyle name=\"REGEX\" styleID=\"52\" fgColor=\"AA5200\" bgColor=\"BB5200\" />"
			"</LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"112233\" bgColor=\"445566\" /></GlobalStyles></NotepadPlus>",
			jsModel);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/themes/Sticky.xml"));
		const auto clonedLexer = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).lastChildElement(QStringLiteral("LexerType"));
		const auto rows = clonedLexer.elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 3, "the whole dotjs lexer cloned");
		const auto op = rows.at(0).toElement(), verbatim = rows.at(1).toElement(), regex = rows.at(2).toElement();
		check(op.attribute(QStringLiteral("fgColor")) == QStringLiteral("AA5000"), "the mapped OPERATOR takes the embedded SYMBOLS colours");
		check(verbatim.attribute(QStringLiteral("fgColor")) == QStringLiteral("AA5000") && verbatim.attribute(QStringLiteral("bgColor")) == QStringLiteral("BB5000"),
			"STICKY: the unmapped VERBATIM keeps the previous mapped colours — never the theme default");
		check(regex.attribute(QStringLiteral("fgColor")) == QStringLiteral("AA5200"), "the next mapped row re-maps the sticky colours");
		// Without any embedded javascript the same rows fall back to the
		// theme default from the start — the control half of the stickiness.
		QDomDocument user2, model2;
		makeDocs(user2, model2,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"112233\" bgColor=\"445566\" /></GlobalStyles></NotepadPlus>",
			jsModel);
		mergeModelStylesXml(user2, model2, QStringLiteral("/tmp/x/themes/Sticky.xml"));
		const auto rows2 = user2.documentElement().firstChildElement(QStringLiteral("LexerStyles")).lastChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows2.at(1).toElement().attribute(QStringLiteral("fgColor")) == QStringLiteral("112233"), "without embedded rows every clone repaints to the theme default");
	}
	// Explicitly empty source colours propagate as empty — upstream writes
	// the blank, never falls back to the model colour.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\"><WordsStyle name=\"INSTRUCTION WORD\" styleID=\"5\" bgColor=\"A0A0A0\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/themes/Empty.xml"));
		const auto row = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).firstChildElement(QStringLiteral("WordsStyle"));
		check(row.hasAttribute(QStringLiteral("fgColor")) && row.attribute(QStringLiteral("fgColor")).isEmpty(),
			"a missing fgColor in a theme is added as the EMPTY theme default — upstream blank propagation");
		const auto cloned = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).lastChildElement(QStringLiteral("WordsStyle"));
		check(cloned.attribute(QStringLiteral("styleID")) == QStringLiteral("9") && cloned.attribute(QStringLiteral("fgColor")).isEmpty() && cloned.hasAttribute(QStringLiteral("fgColor")),
			"a cloned row in a colourless theme is blanked the same way");
		// And the stylers.xml control: no repaint there at all.
		QDomDocument plain, model2;
		makeDocs(plain, model2,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			modelXml);
		mergeModelStylesXml(plain, model2, QStringLiteral("/tmp/x/stylers.xml"));
		const auto clonedPlain = plain.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).firstChildElement(QStringLiteral("WordsStyle"));
		check(clonedPlain.attribute(QStringLiteral("fgColor")) == QStringLiteral("0000FF"), "stylers.xml clones keep the model colours — control");
	}
	// The upstream tail: searchResult is always moved to the end.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"searchResult\" desc=\"Search result\" ext=\"\" /><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			modelXml);
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto lastLexer = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).lastChildElement(QStringLiteral("LexerType"));
		check(lastLexer.attribute(QStringLiteral("name")) == QStringLiteral("searchResult"), "searchResult is moved to the end after the merge");
	}
	// Strict applicability: no stamp of contemporary without an applicable
	// merge — model missing GlobalStyles, user missing GlobalStyles,
	// foreign model root.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"cpp\" desc=\"C++\" ext=\"\" /></LexerStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		check(user.documentElement().attribute(QStringLiteral("modelDate")) == QStringLiteral("20200101"), "a GlobalStyles-less model never stamps the user file");
		QDomDocument user2, model2;
		makeDocs(user2, model2, "<NotepadPlus modelDate=\"20200101\"><LexerStyles /></NotepadPlus>", modelXml);
		mergeModelStylesXml(user2, model2, QStringLiteral("/tmp/x/stylers.xml"));
		check(user2.documentElement().attribute(QStringLiteral("modelDate")) == QStringLiteral("20200101"), "a GlobalStyles-less user file is never stamped either");
		QDomDocument user3, foreign;
		makeDocs(user3, foreign, "<NotepadPlus modelDate=\"20200101\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<ForeignRoot modelDate=\"20261117\"><LexerStyles /><GlobalStyles /></ForeignRoot>");
		mergeModelStylesXml(user3, foreign, QStringLiteral("/tmp/x/stylers.xml"));
		check(user3.documentElement().attribute(QStringLiteral("modelDate")) == QStringLiteral("20200101"), "foreign XML is never accepted as the model");
	}
	// The structural validator itself.
	{
		QDomDocument valid, broken1, broken2, broken3, empty;
		check(bool(valid.setContent(QByteArray(modelXml))), "validator fixture parses");
		check(NppStyleTheme::isValidModelDocument(valid), "the real-shaped model validates");
		check(bool(broken1.setContent(QByteArray("<NotepadPlus modelDate=\"20261117\"><LexerStyles /></NotepadPlus>"))), "broken1 parses");
		check(!NppStyleTheme::isValidModelDocument(broken1), "a GlobalStyles-less model is rejected");
		check(bool(broken2.setContent(QByteArray("<NotepadPlus><LexerStyles /><GlobalStyles /></NotepadPlus>"))), "broken2 parses");
		check(!NppStyleTheme::isValidModelDocument(broken2), "a modelDate-less model is rejected");
		check(bool(broken3.setContent(QByteArray("<Foreign modelDate=\"20261117\"><LexerStyles /><GlobalStyles /></Foreign>"))), "broken3 parses");
		check(!NppStyleTheme::isValidModelDocument(broken3), "foreign XML is rejected");
		check(!NppStyleTheme::isValidModelDocument(empty), "an empty document is rejected");
	}

	// --- 82b: zero is a valid numeric twin --------------------------------
	// The review reproduction: bash DEFAULT spelt styleID="0x0" meets the
	// decimal model row 0 — no clone, the user colour is never shadowed.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0x0\" fgColor=\"157391\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" fontSize=\"\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto rows = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 1, "no decimal clone next to the user hex ZERO row — 0 is a valid numeric twin");
		const auto row = rows.at(0).toElement();
		check(row.attribute(QStringLiteral("styleID")) == QStringLiteral("0x0"), "the user hex zero spelling survives");
		check(row.attribute(QStringLiteral("fgColor")) == QStringLiteral("157391"), "the user colour of the zero row is never shadowed by the model decimal");
		check(row.hasAttribute(QStringLiteral("fontSize")) && row.hasAttribute(QStringLiteral("fontStyle")), "the zero twin gains the missing model attributes");
	}
	// Every valid zero spelling twins: "00" decimal-multi-zero included.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"00\" fgColor=\"157391\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto rows = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 1 && rows.at(0).toElement().attribute(QStringLiteral("fgColor")) == QStringLiteral("157391"),
			"the 00 spelling twins the decimal zero too");
	}
	// Garbage never occupies the zero slot: an "abc" row does NOT block the
	// legitimate decimal model row, even with a valid zero row beside it.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"WEIRD\" styleID=\"abc\" fgColor=\"123456\" bgColor=\"FFFFFF\" /><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"157391\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" /><WordsStyle name=\"ERROR\" styleID=\"1\" fgColor=\"000000\" bgColor=\"FFA448\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto rows = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		// string-key hit on the valid zero — no clone for it; the garbage
		// row simply coexists; only the ERROR row is cloned.
		check(rows.size() == 3, "garbage beside a valid zero: no zero-clone, no garbage loss, only genuinely missing rows cloned");
		check(rows.at(1).toElement().attribute(QStringLiteral("fgColor")) == QStringLiteral("157391"), "the valid zero keeps the user colour with garbage present");
		// And without the valid zero the decimal model row IS cloned —
		// garbage must not reserve the number.
		QDomDocument user2, model2;
		makeDocs(user2, model2,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"WEIRD\" styleID=\"abc\" fgColor=\"123456\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user2, model2, QStringLiteral("/tmp/x/stylers.xml"));
		const auto rows2 = user2.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows2.size() == 2, "garbage never reserves the zero slot — the decimal model row still clones");
		check(rows2.at(1).toElement().attribute(QStringLiteral("styleID")) == QStringLiteral("0"), "the cloned decimal zero is the model row");
	}
	// Digitless-after-prefix is garbage too: "0x" alone must not twin zero.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"WEIRD\" styleID=\"0x\" fgColor=\"123456\" bgColor=\"FFFFFF\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles><LexerType name=\"bash\" desc=\"Bash\" ext=\"\"><WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontStyle=\"0\" /></LexerType></LexerStyles><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		const auto rows = user.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")).elementsByTagName(QStringLiteral("WordsStyle"));
		check(rows.size() == 2, "a digitless 0x spelling never twins the zero row");
	}
	// The WidgetStyle zero rule is untouched: styleID="0" widgets key by
	// NAME — two different zero widgets of the model both meet their twins
	// and neither is duplicated.
	{
		QDomDocument user, model;
		makeDocs(user, model,
			"<NotepadPlus modelDate=\"20200101\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /><WidgetStyle name=\"Caret colour\" styleID=\"0\" fgColor=\"111111\" /></GlobalStyles></NotepadPlus>",
			"<NotepadPlus modelDate=\"20261117\"><LexerStyles /><GlobalStyles><WidgetStyle name=\"Default Style\" styleID=\"32\" /><WidgetStyle name=\"Caret colour\" styleID=\"0\" fgColor=\"000000\" fontStyle=\"0\" /><WidgetStyle name=\"Edge colour\" styleID=\"0\" fgColor=\"222222\" /></GlobalStyles></NotepadPlus>");
		mergeModelStylesXml(user, model, QStringLiteral("/tmp/x/stylers.xml"));
		int caretCount = 0;
		const auto gs = user.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
		for (auto widget = gs.firstChildElement(QStringLiteral("WidgetStyle")); !widget.isNull(); widget = widget.nextSiblingElement(QStringLiteral("WidgetStyle")))
			if (widget.attribute(QStringLiteral("name")) == QStringLiteral("Caret colour"))
				++caretCount;
		check(caretCount == 1, "a zero-id widget keys by name — never duplicated");
	}
	std::fprintf(stderr, "PASS model merge unit matrix\n");
}

inline void modelMergeStage(QMainWindow &window)
{
	modelMergeUnits();
	const auto &store = NppStyleTheme::Store::instance();
	const QString userXml = profileDir() + QStringLiteral("/stylers.xml");
	const QByteArray crafted = fileBytes(QFileInfo(userXml).absolutePath() + QStringLiteral("/../crafted-copy.xml"));
	check(fileBytes(userXml) == crafted, "the crafted old file is what the session started with");

	// The current model date is never a written-down constant in the review:
	// it is read from the byte content of the real installation bank this very
	// session runs against, so an upstream modelDate bump cannot strand the
	// stage, and a stale bank fails the length check right here.
	const QByteArray bankBytes0 = fileBytes(store.appDir + QStringLiteral("/stylers.xml"));
	const QByteArray dateKey = "modelDate=\"";
	const int dateAt = bankBytes0.indexOf(dateKey);
	check(dateAt > 0, "the real installation bank carries a modelDate");
	const int dateBegin = dateAt + dateKey.size();
	const int dateEnd = bankBytes0.indexOf('"', dateBegin);
	check(dateEnd > dateBegin, "the bank modelDate is quoted");
	const QByteArray realDate = bankBytes0.mid(dateBegin, dateEnd - dateBegin);
	check(realDate.size() == 8, "the bank modelDate is an 8-digit stamp");
	const QString realDateString = QString::fromLatin1(realDate);
	const QByteArray realDateAttr = "modelDate=\"" + realDate + "\"";

	// 1. In-memory merge proof against the real installation model.
	check(store.active.valid, "the active theme loaded");
	const auto root = store.active.document.documentElement();
	check(root.attribute(QStringLiteral("modelDate")) == realDateString,
		"the old user copy is stamped with the model date in memory, got " + root.attribute(QStringLiteral("modelDate")));
	check(store.active.lexers.contains(QStringLiteral("javascript.js")), "the deleted javascript.js lexer is back in memory — cloned from the model");
	const auto cppGroup = store.active.lexers.value(QStringLiteral("cpp"));
	check(cppGroup.contains(9), "the deleted cpp PREPROCESSOR row is back in memory");
	check(cppGroup.value(5).foreground == xmlColour("C0FFEE"), "the user-customized instruction colour survives the merge");
	check(cppGroup.value(4).background == xmlColour("FFFFFF"), "the deleted bgColor attribute is re-added from the model");
	check(store.active.globals.contains(QStringLiteral("Line number margin")), "the deleted WidgetStyle row is back in memory");
	check(store.active.document.toString(2).contains(QStringLiteral("foreignMergePayload")), "foreign unknown content survives the merge in memory");

	// 2. Real editor effect: user customizations still drive detection and
	// styling, merged rows are part of the active theme.
	check(Languages::detect(QStringLiteral("x.mergeext")) == IDM_LANG_CPP, "the user ext customization survives the merge");
	auto &page = editor(window);
	const sptr_t keyPos = insertAndColourise(page, "mergecustomkey");
	check(page.send(SCI_GETSTYLEAT, keyPos) == 5,
		QStringLiteral("the user keyword customization still styles after the merge, got %1").arg(page.send(SCI_GETSTYLEAT, keyPos)));

	// 3. NOTHING was written — the load-time merge never touches bytes.
	check(fileBytes(userXml) == crafted, "the user file bytes are exactly unchanged after the load-time merge");
	const QByteArray bankBefore = fileBytes(store.appDir + QStringLiteral("/stylers.xml"));

	// 4. Direct loadFile matrix — the exact production entry point — on
	// crafted files inside the profile.
	const QString scratch = profileDir() + QStringLiteral("/merge-scratch");
	QDir().mkpath(scratch);
	const QByteArray modelBytes = bankBefore;
	// 4a. A current-date copy missing javascript.js must NOT be merged.
	{
		QByteArray bytes = modelBytes;
		const int start = bytes.indexOf("<LexerType name=\"javascript.js\"");
		const int end = bytes.indexOf("</LexerType>", start) + int(sizeof("</LexerType>") - 1);
		bytes.remove(start, end - start);
		writeFile(scratch + QStringLiteral("/current.xml"), bytes);
		NppStyleTheme::Theme theme;
		check(NppStyleTheme::loadFile(scratch + QStringLiteral("/current.xml"), theme), "the current-date crafted file loads");
		check(!theme.lexers.contains(QStringLiteral("javascript.js")), "a current modelDate gates the merge — nothing is added");
	}
	// 4b. An absent modelDate behaves like the oldest possible user file.
	{
		QByteArray bytes = modelBytes;
		bytes.replace(realDateAttr, "");
		const int start = bytes.indexOf("<LexerType name=\"javascript.js\"");
		const int end = bytes.indexOf("</LexerType>", start) + int(sizeof("</LexerType>") - 1);
		bytes.remove(start, end - start);
		writeFile(scratch + QStringLiteral("/undated.xml"), bytes);
		NppStyleTheme::Theme theme;
		check(NppStyleTheme::loadFile(scratch + QStringLiteral("/undated.xml"), theme), "the undated crafted file loads");
		check(theme.lexers.contains(QStringLiteral("javascript.js")), "an absent modelDate merges like the oldest user file");
	}
	// 4c. Named-theme colour rules through the real entry point: clones are
	// repainted with the theme Default colours, dotjs rows inherit the
	// user's EMBEDDED javascript colours where the mapping exists.
	{
		QByteArray bytes = modelBytes;
		bytes.replace(realDateAttr, "modelDate=\"20200101\"");
		// Theme defaults become distinctive.
		bytes.replace("<WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"000000\" bgColor=\"FFFFFF\"",
			"<WidgetStyle name=\"Default Style\" styleID=\"32\" fgColor=\"112233\" bgColor=\"445566\"");
		// Customize the embedded javascript DEFAULT row.
		bytes.replace("<WordsStyle name=\"DEFAULT\" styleID=\"41\" fgColor=\"000000\" bgColor=\"F2F4FF\"",
			"<WordsStyle name=\"DEFAULT\" styleID=\"41\" fgColor=\"AA0000\" bgColor=\"BB0000\"");
		const int start = bytes.indexOf("<LexerType name=\"javascript.js\"");
		const int end = bytes.indexOf("</LexerType>", start) + int(sizeof("</LexerType>") - 1);
		bytes.remove(start, end - start);
		// The cpp PREPROCESSOR row goes missing too — the unmapped-row
		// repaint proof needs a clone, not an existing row.
		const QByteArray preRow = "<WordsStyle name=\"PREPROCESSOR\" styleID=\"9\" fgColor=\"804000\" bgColor=\"FFFFFF\" fontName=\"\" fontStyle=\"0\" fontSize=\"\" />";
		const int preAt = bytes.indexOf(preRow, bytes.indexOf("<LexerType name=\"cpp\""));
		check(preAt > 0, "the theme craft finds the cpp PREPROCESSOR row");
		bytes.remove(preAt, preRow.size());
		writeFile(scratch + QStringLiteral("/MergeTheme.xml"), bytes);
		NppStyleTheme::Theme theme;
		check(NppStyleTheme::loadFile(scratch + QStringLiteral("/MergeTheme.xml"), theme), "the crafted theme loads");
		const auto dotjs = theme.lexers.value(QStringLiteral("javascript.js"));
		check(!dotjs.isEmpty(), "the theme gains the missing dotjs lexer");
		// styleID 11 inherits the customized embedded 41 colours — the
		// mapping wins over the theme default repaint.
		check(dotjs.value(11).foreground == xmlColour("AA0000") && dotjs.value(11).background == xmlColour("BB0000"),
			"dotjs DEFAULT inherits the user embedded-javascript colours — upstream mapping");
		// styleID 4 maps to embedded 45 (unmodified stock FF0000/F2F4FF) —
		// distinct from both the model dotjs colours and the theme defaults.
		check(dotjs.value(4).foreground == xmlColour("FF0000") && dotjs.value(4).background == xmlColour("F2F4FF"),
			"dotjs NUMBER inherits the stock embedded colours through the mapping");
		const auto cppGroupT = theme.lexers.value(QStringLiteral("cpp"));
		check(cppGroupT.value(9).foreground == xmlColour("112233") && cppGroupT.value(9).background == xmlColour("445566"),
			"unmapped cloned rows are repainted with the theme Default colours");
		// The sticky-colour quirk on the REAL model composition: VERBATIM
		// (13) is the one unmapped dotjs row and follows the mapped OPERATOR
		// (10) — both carry the stock embedded-SYMBOLS(50) colours here,
		// distinctly NOT the theme defaults 112233/445566.
		check(dotjs.value(10).foreground == xmlColour("000000") && dotjs.value(10).background == xmlColour("F2F4FF"),
			"real model: dotjs OPERATOR takes the embedded SYMBOLS colours");
		check(dotjs.value(13).foreground == xmlColour("000000") && dotjs.value(13).background == xmlColour("F2F4FF"),
			"real model: unmapped VERBATIM sticks to the previous mapped colours — never the theme default");
	}
	// 4d. The crafted copies never changed on disk — loadFile never writes.
	check(fileBytes(scratch + QStringLiteral("/MergeTheme.xml")).contains("modelDate=\"20200101\""),
		"loadFile leaves the loaded file byte-identical — no write-back anywhere");


	// 4e. The review reproduction through the real entry point: an old copy
	// whose Default Style is spelt styleID="0x20" must NOT gain a duplicate
	// decimal row — in memory and therefore in any later save.
	{
		QByteArray bytes = modelBytes;
		bytes.replace(realDateAttr, "modelDate=\"20200101\"");
		bytes.replace("<WidgetStyle name=\"Default Style\" styleID=\"32\"", "<WidgetStyle name=\"Default Style\" styleID=\"0x20\"");
		writeFile(scratch + QStringLiteral("/HexTheme.xml"), bytes);
		NppStyleTheme::Theme theme;
		check(NppStyleTheme::loadFile(scratch + QStringLiteral("/HexTheme.xml"), theme), "the hex-default theme loads");
		int defaultCount = 0;
		const auto gs = theme.document.documentElement().firstChildElement(QStringLiteral("GlobalStyles"));
		for (auto widget = gs.firstChildElement(QStringLiteral("WidgetStyle")); !widget.isNull(); widget = widget.nextSiblingElement(QStringLiteral("WidgetStyle")))
			if (widget.attribute(QStringLiteral("name")) == QStringLiteral("Default Style"))
				++defaultCount;
		check(defaultCount == 1, "no duplicate Default Style after the merge of a hex-spelt copy");
	}


	// 4f. The exact 82b review reproduction through the real entry point:
	// an old copy with bash DEFAULT spelt styleID="0x0" and a custom colour
	// must survive the merge without a decimal zero clone shadowing it.
	{
		QByteArray bytes = modelBytes;
		bytes.replace(realDateAttr, "modelDate=\"20200101\"");
		const QByteArray bashRow = "<WordsStyle name=\"DEFAULT\" styleID=\"0\" fgColor=\"000000\" bgColor=\"FFFFFF\" fontName=\"\" fontStyle=\"0\" fontSize=\"\" />";
		const int bashAt = bytes.indexOf("<LexerType name=\"bash\"");
		check(bashAt > 0, "the real model has the bash lexer");
		const int rowAt = bytes.indexOf(bashRow, bashAt);
		check(rowAt > bashAt, "the real model has the stock bash DEFAULT row");
		bytes.replace(rowAt, bashRow.size(), QByteArray("<WordsStyle name=\"DEFAULT\" styleID=\"0x0\" fgColor=\"157391\" bgColor=\"FFFFFF\" fontName=\"\" fontStyle=\"0\" fontSize=\"\" />"));
		writeFile(scratch + QStringLiteral("/ZeroHex.xml"), bytes);
		NppStyleTheme::Theme theme;
		check(NppStyleTheme::loadFile(scratch + QStringLiteral("/ZeroHex.xml"), theme), "the zero-hex copy loads");
		QDomElement bash;
		for (auto lexer = theme.document.documentElement().firstChildElement(QStringLiteral("LexerStyles")).firstChildElement(QStringLiteral("LexerType")); !lexer.isNull(); lexer = lexer.nextSiblingElement(QStringLiteral("LexerType")))
			if (lexer.attribute(QStringLiteral("name")) == QStringLiteral("bash"))
				bash = lexer;
		check(!bash.isNull(), "the bash lexer exists in the loaded theme");
		int zeroRows = 0;
		QString zeroFg;
		for (auto row = bash.firstChildElement(QStringLiteral("WordsStyle")); !row.isNull(); row = row.nextSiblingElement(QStringLiteral("WordsStyle")))
		{
			int numeric = 0;
			if (NppStyleTheme::xmlIntAttributeValid(row, QStringLiteral("styleID"), numeric) && numeric == 0)
			{
				++zeroRows;
				zeroFg = row.attribute(QStringLiteral("fgColor"));
			}
		}
		check(zeroRows == 1, "exactly one numeric-zero row after the merge — no decimal clone");
		check(zeroFg == QStringLiteral("157391"), "the user zero colour survives the real-model merge");
	}

	// 5. The dialog: the merged language is listed; cancel keeps memory
	// merged and bytes untouched; save persists exactly the merged document
	// through the protected writer.
	bool cancelDone = false;
	withDialog(window, [&](QDialog &dialog) {
		auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
		check(languages->findData(QStringLiteral("javascript.js")) >= 0, "the merged language is listed in the Style Configurator");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
		cancelDone = true;
	});
	check(cancelDone, "the cancel driver ran");
	QApplication::processEvents();
	check(fileBytes(userXml) == crafted, "Cancel writes nothing — the old bytes are exactly preserved");
	check(NppStyleTheme::Store::instance().active.document.documentElement().attribute(QStringLiteral("modelDate")) == realDateString,
		"Cancel restores the pre-dialog MERGED memory state — the merge is not rolled back");
	bool saveDone = false;
	withDialog(window, [&](QDialog &dialog) {
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		check(!dialog.isVisible(), "the merge save closes without refusal");
		saveDone = true;
	});
	check(saveDone, "the save driver ran");
	const QByteArray saved = fileBytes(userXml);
	check(saved != crafted, "the explicit save finally writes the merged content");
	check(saved.contains(realDateAttr), "the saved file carries the model date");
	check(saved.contains("name=\"javascript.js\""), "the saved file has the cloned lexer — QDom serializes cloned-element attributes in its own order, the XML is semantically identical");
	check(saved.contains("mergecustomkey"), "the saved file keeps the user keywords");
	check(saved.contains("ext=\"mergeext\""), "the saved file keeps the user ext");
	check(saved.contains("foreignMergePayload"), "the saved file keeps the foreign content");
	check(saved.contains("C0FFEE"), "the saved file keeps the user colour customization");
	check(fileBytes(store.appDir + QStringLiteral("/stylers.xml")) == bankBefore,
		"the read-only installation bank is byte-identical after everything — nothing ever writes there");
	std::fprintf(stderr, "PASS model merge end-to-end\n");
}

inline void modelMergeRestart(QMainWindow &window)
{
	// After the restart the merged-and-saved theme is simply current: the
	// gate makes the merge a no-op, customization and merged content agree.
	const auto &store = NppStyleTheme::Store::instance();
	check(store.active.lexers.contains(QStringLiteral("javascript.js")), "the merged lexer survives the restart");
	check(store.active.lexers.value(QStringLiteral("cpp")).value(5).foreground == xmlColour("C0FFEE"), "the user colour survives the restart");
	check(Languages::detect(QStringLiteral("x.mergeext")) == IDM_LANG_CPP, "the user ext survives the restart");
	auto &page = editor(window);
	const sptr_t keyPos = insertAndColourise(page, "mergecustomkey");
	check(page.send(SCI_GETSTYLEAT, keyPos) == 5, "the user keyword styles a fresh document after the restart");
	// Idempotent re-save: saving again produces byte-identical output.
	const QString userXml = profileDir() + QStringLiteral("/stylers.xml");
	const QByteArray before = fileBytes(userXml);
	bool saveDone = false;
	withDialog(window, [&](QDialog &dialog) {
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
		QApplication::processEvents();
		saveDone = true;
	});
	check(saveDone, "the restart save driver ran");
	check(fileBytes(userXml) == before, "the second save is byte-identical — the merge is idempotent across restarts");
	std::fprintf(stderr, "PASS model merge restart idempotency\n");
}

inline void setup(QMainWindow &window)
{
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	auto *open = command(window, IDM_LANGSTYLE_CONFIG_DLG);
	auto *import = command(window, IDM_SETTING_IMPORTSTYLETHEMES);
	check(open && import, "Settings menu contains Style Configurator and Import style theme(s)");
	const QString expectedOpen = russian ? QStringLiteral("Конфигуратор стилей") : QStringLiteral("Style Configurator");
	const QString expectedImport = russian ? QStringLiteral("Импортировать Тему(ы)") : QStringLiteral("Import style theme(s)");
	check(open->text().remove('&').section('\t', 0, 0).startsWith(expectedOpen), "localized Style Configurator menu caption: " + open->text());
	check(import->text().remove('&').section('\t', 0, 0).startsWith(expectedImport), "localized Import menu caption: " + import->text());

	auto *clone = command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	check(clone, "Clone to Other View command exists");
	clone->trigger();
	QApplication::processEvents();
	auto *peer = subEditor(window);
	check(peer, "document cloned into the second view");
	auto *mapToggle = command(window, IDM_VIEW_DOC_MAP);
	check(mapToggle, "Document map command exists");
	mapToggle->trigger();
	QApplication::processEvents();
	auto &page = editor(window);
	const QByteArray originalBytes = contents(page);
	const auto originalPos = page.send(SCI_GETCURRENTPOS);
	page.send(SCI_EMPTYUNDOBUFFER);
	page.send(SCI_SETSAVEPOINT);
	page.sends(SCI_APPENDTEXT, 3, "//x");
	check(page.send(SCI_CANUNDO), "undo state fixture armed");
	const auto beforeFg = page.send(SCI_STYLEGETFORE, 4);
	const auto beforeBack = page.send(SCI_STYLEGETBACK, 4);
	const auto beforeFont = fontOf(page, 4);
	const auto beforeBold = page.send(SCI_STYLEGETBOLD, 4);
	const QColor defaultFocus(255, 128, 0), defaultFrost(255, 255, 255);
	checkMapColours(window, defaultFocus, defaultFrost, int(beforeFg), int(beforeBack));

	// A same-named user XML outranks the read-only installation bank. It is
	// seeded before the first preview and must remain untouched when the later
	// unsaved-switch answer is No.
	const QString userThemes = profileDir() + QStringLiteral("/themes");
	check(QDir().mkpath(userThemes), "create user theme directory for the override fixture");
	const QString obsidianOverride = userThemes + QStringLiteral("/Obsidian.xml");
	prepareObsidianOverride(obsidianOverride);
	const QByteArray obsidianOverrideBefore = fileBytes(obsidianOverride);

	// Theme switching is a live preview: real Scintilla values and the already
	// open Document map change before Save & Close, then Cancel restores all.
	withDialog(window, [&](QDialog &dialog) {
		check(dialog.windowTitle() == expectedOpen, "localized Style Configurator dialog title: " + dialog.windowTitle());
		auto *fgEnableText = dialog.findChild<QCheckBox *>(QStringLiteral("foregroundEnabled"));
		auto *boldText = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		check(fgEnableText && boldText, "localized style controls exist");
		check(fgEnableText->text() == (russian ? QStringLiteral("Цвет текста") : QStringLiteral("Foreground color")),
			"nested foreground-control caption follows nativeLang.xml: " + fgEnableText->text());
		check(boldText->text() == (russian ? QStringLiteral("Полужирный") : QStringLiteral("Bold")),
			"nested bold-control caption follows nativeLang.xml: " + boldText->text());
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		auto *initialThemes = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
		check(QFileInfo(initialThemes->currentData().toString()).absoluteFilePath() == QFileInfo(obsidianOverride).absoluteFilePath(),
			"the user theme overrides the installed bank entry with the same name");
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22"), QStringLiteral("Obsidian NUMBER foreground is live in SCI_STYLEGETFORE, got %1").arg(page.send(SCI_STYLEGETFORE, 4), 0, 16));
		check(peer->send(SCI_STYLEGETFORE, 4) == xmlColour("FFCD22") && peer->send(SCI_STYLEGETBACK, 4) == xmlColour("293134"), "theme preview reaches the clone in the second view");
		check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("293134"), "Obsidian NUMBER background is live in SCI_STYLEGETBACK");
		check(fontOf(page, 4) == "Courier New", "Obsidian default font is visible through SCI_STYLEGETFONT");
		checkMapColours(window, QColor("#E0E2E4"), QColor("#293134"), xmlColour("FFCD22"), xmlColour("293134"));
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK) & 0xffffff) == xmlColour("404E51"), "theme selection background reaches Scintilla elements");
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET) & 0xffffff) == xmlColour("C1CBD2"), "theme caret colour reaches Scintilla elements");
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK) & 0xffffff) == xmlColour("2F393C"), "theme current-line colour reaches Scintilla elements");
		check(page.send(SCI_GETEDGECOLOUR) == xmlColour("010101"), "theme edge colour reaches Scintilla from the user override");
		check(page.send(SCI_GETMARGINBACKN, 1) == xmlColour("3F4B4E") && page.send(SCI_GETMARGINBACKN, 2) == xmlColour("3F4B4E"),
			"bookmark and change-history margins follow their theme backgrounds");
		check(page.send(SCI_STYLEGETFORE, STYLE_LINENUMBER) == xmlColour("81969A") && page.send(SCI_STYLEGETBACK, STYLE_LINENUMBER) == xmlColour("3F4B4E"),
			"line-number margin foreground/background follow the theme");
		check(page.send(SCI_INDICGETFORE, INDICATOR_HISTORY_MODIFIED_INSERTION) == xmlColour("FF8000"),
			"change-history insertion indicator foreground follows the theme");
		check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT) == 0,
			"selection text stays syntax-coloured while the single-colour preference is off");
		check(page.send(SCI_INDICGETFORE, SCE_UNIVERSAL_FOUND_STYLE) == xmlColour("6B8189")
			&& page.send(SCI_INDICGETFORE, SCE_UNIVERSAL_FOUND_STYLE_SMART) == xmlColour("56676D"),
			"find and smart-highlight indicators follow GlobalStyles bgColor");
		check(page.send(SCI_INDICGETFORE, SCE_UNIVERSAL_FOUND_STYLE_INC) == xmlColour("0080FF")
			&& page.send(SCI_INDICGETFORE, 30) == xmlColour("0080FF"),
			"incremental and find-dialog highlight indicators share the theme colour");
		check(page.send(SCI_INDICGETFORE, SCE_UNIVERSAL_FOUND_STYLE_EXT1) == xmlColour("00659B")
			&& page.send(SCI_INDICGETFORE, SCE_UNIVERSAL_TAGMATCH) == xmlColour("4D5C62"),
			"mark-style and tag indicators follow GlobalStyles bgColor");
		check(page.send(SCI_INDICGETHOVERFORE, 8) == xmlColour("FFFFFF"), "URL hovered foreground reaches its indicator channel");
		check((page.send(SCI_GETREPRESENTATIONCOLOUR, reinterpret_cast<uptr_t>("\r")) & 0xffffff) == xmlColour("808080")
			&& (page.send(SCI_GETREPRESENTATIONCOLOUR, reinterpret_cast<uptr_t>("\n")) & 0xffffff) == xmlColour("808080"),
			"EOL custom colour reaches the CR/LF representation channels");

		// Exercise the upstream selection-text preference without opening the
		// separate Preferences stage, then restore the default before proceeding.
		{
			QSettings prefs(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
			prefs.setValue(QStringLiteral("Scintilla/selectedTextForegroundSingleColor"), true);
			prefs.sync();
		}
		command(window, IDM_LANG_HTML)->trigger();
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 5) == xmlColour("FFCD22") && page.send(SCI_STYLEGETFORE, 45) == xmlColour("FFCD22")
			&& page.send(SCI_STYLEGETFORE, 83) == xmlColour("FFCD22") && page.send(SCI_STYLEGETFORE, 122) == xmlColour("FFCD22"),
			"HTML preview reads the html/javascript/asp/php embedded lexer groups");
		check((page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT) & 0xffffff) == xmlColour("C00000"),
			"selection foreground is applied only when the upstream preference is enabled");
		{
			QSettings prefs(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
			prefs.setValue(QStringLiteral("Scintilla/selectedTextForegroundSingleColor"), false);
			prefs.sync();
		}
		command(window, IDM_LANG_CPP)->trigger();
		QApplication::processEvents();
		check(page.send(SCI_GETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT) == 0,
			"disabling the preference resets all selection-text element colours");

		// The Document map widget style is edited through the same GlobalStyles
		// path and immediately recolours both the focus zone and the frosted rest.
		chooseStyle(dialog, QString(), QStringLiteral("Document map"));
		auto *mapFg = static_cast<NppStyleConfigurator::ColourButton *>(dialog.findChild<QPushButton *>(QStringLiteral("foregroundColor")));
		auto *mapBg = static_cast<NppStyleConfigurator::ColourButton *>(dialog.findChild<QPushButton *>(QStringLiteral("backgroundColor")));
		mapFg->setColour(QColor("#102030"));
		mapBg->setColour(QColor("#304050"));
		QApplication::processEvents();
		check(overlay(window)->property("focusColor").value<QColor>() == QColor("#102030"), "edited Document map fgColor previews in the open zone");
		check(overlay(window)->property("frostColor").value<QColor>() == QColor("#304050"), "edited Document map bgColor previews in the open map");

		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		auto *fgEnable = dialog.findChild<QCheckBox *>(QStringLiteral("foregroundEnabled"));
		auto *bgEnable = dialog.findChild<QCheckBox *>(QStringLiteral("backgroundEnabled"));
		auto *fg = static_cast<NppStyleConfigurator::ColourButton *>(dialog.findChild<QPushButton *>(QStringLiteral("foregroundColor")));
		auto *bg = static_cast<NppStyleConfigurator::ColourButton *>(dialog.findChild<QPushButton *>(QStringLiteral("backgroundColor")));
		auto *fontName = dialog.findChild<QComboBox *>(QStringLiteral("fontName"));
		auto *fontSize = dialog.findChild<QComboBox *>(QStringLiteral("fontSize"));
		auto *bold = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		check(fgEnable && bgEnable && fg && bg && fontName && fontSize && bold, "colour, font and font-style controls exist");
		fgEnable->setChecked(true);
		bgEnable->setChecked(true);
		fg->setColour(QColor("#123456"));
		bg->setColour(QColor("#654321"));
		selectComboItem(fontName, QStringLiteral("DejaVu Sans Mono"));
		selectComboItem(fontSize, QStringLiteral("12"));
		bold->setChecked(true);
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("123456"), "edited foreground previews in the open editor");
		check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("654321"), "edited background previews in the open editor");
		check(fontOf(page, 4) == "DejaVu Sans Mono", "edited font previews through SCI_STYLEGETFONT");
		check(page.send(SCI_STYLEGETSIZE, 4) == 12, "edited font size previews");
		check(page.send(SCI_STYLEGETBOLD, 4), "edited bold previews");

		// Canonical unsaved-theme warning: answering No discards the in-memory
		// edit and completes the switch rather than silently keeping either state.
		bool warningAnswered = false;
		QTimer::singleShot(250, [&warningAnswered] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "unsaved theme switch warning appears");
			auto *no = box->button(QMessageBox::No);
			check(no, "unsaved theme switch warning has No");
			warningAnswered = true;
			no->click();
		});
		auto *themes = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
		const int monokai = themes->findText(QStringLiteral("Monokai"));
		check(monokai >= 0, "Monokai theme listed");
		themes->setCurrentIndex(monokai);
		QApplication::processEvents();
		check(warningAnswered, "unsaved theme switch warning was answered");
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("AE81FF") && page.send(SCI_STYLEGETBACK, 4) == xmlColour("272822"),
			"answering No discards unsaved edits and applies the newly selected theme");
		checkMapColours(window, QColor("#F8F8F2"), QColor("#272822"), xmlColour("AE81FF"), xmlColour("272822"));
		// Monokai distinguishes the two XML cases exactly as the original does:
		// cpp NUMBER has fontStyle="" (an explicit regular style), while nfo
		// DEFAULT omits fontStyle and therefore inherits bold from Default Style.
		chooseStyle(dialog, QString(), QStringLiteral("Default Style"));
		dialog.findChild<QCheckBox *>(QStringLiteral("bold"))->setChecked(true);
		QApplication::processEvents();
		check(!page.send(SCI_STYLEGETBOLD, 4), "an empty fontStyle attribute is explicit zero, not inheritance");
		command(window, IDM_LANG_ASCII)->trigger();
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETBOLD, STYLE_DEFAULT), "a missing fontStyle attribute inherits bold through STYLE_CLEARALL");
		command(window, IDM_LANG_CPP)->trigger();
		QApplication::processEvents();
		check(!page.send(SCI_STYLEGETBOLD, 4), "returning to cpp reapplies the explicit empty fontStyle zero");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	check(contents(page).endsWith("//x") && contents(page).startsWith(originalBytes), "cancel never rewrites document bytes");
	check(page.send(SCI_GETCURRENTPOS) == originalPos, "cancel preserves the exact caret position");
	check(page.send(SCI_CANUNDO), "cancel preserves undo history");
	check(page.send(SCI_STYLEGETFORE, 4) == beforeFg && page.send(SCI_STYLEGETBACK, 4) == beforeBack, "cancel restores exact lexer colours");
	check(peer->send(SCI_STYLEGETFORE, 4) == beforeFg && peer->send(SCI_STYLEGETBACK, 4) == beforeBack, "cancel restores the second view too");
	check(fontOf(page, 4) == beforeFont && page.send(SCI_STYLEGETBOLD, 4) == beforeBold, "cancel restores exact font state");
	checkMapColours(window, defaultFocus, defaultFrost, int(beforeFg), int(beforeBack));
	check(fileBytes(obsidianOverride) == obsidianOverrideBefore, "cancel and No leave the pre-existing user theme file byte-for-byte untouched");

	// Import from a path containing spaces and Cyrillic. Valid original XML is
	// copied, malformed XML and a duplicate bank name are refused without writes.
	QString valid, invalid, duplicate;
	prepareImportFixture(window, &valid, &invalid, &duplicate);
	const QString conflict = QFileInfo(valid).absolutePath() + QStringLiteral("/Конфликт.xml");
	check(QFile::copy(valid, conflict), "copy a valid theme under a user-conflicting custom name");
	const QString semanticSource = QFileInfo(valid).absolutePath() + QStringLiteral("/Семантика Тест.xml");
	prepareSemanticFixture(valid, semanticSource);
	check(QDir().mkpath(userThemes), "create the user theme directory for the collision fixture");
	writeFile(userThemes + QStringLiteral("/Конфликт.xml"), "foreign-conflict-user-data");
	runImport(window, {valid, semanticSource, invalid, duplicate, conflict});
	const QString imported = userThemes + QStringLiteral("/Тема Импорт.xml");
	check(QFileInfo::exists(imported), "valid original theme imported into the writable user theme directory");
	const QString semanticImported = userThemes + QStringLiteral("/Семантика Тест.xml");
	check(QFileInfo::exists(semanticImported), "semantic theme fixture imported from the Cyrillic directory with spaces");
	check(fileBytes(userThemes + QStringLiteral("/сломанная.xml")) == fileBytes(invalid),
		"malformed XML is copied byte-for-byte like upstream import, without overwriting existing files");
	check(fileBytes(userThemes + QStringLiteral("/Obsidian.xml")) == obsidianOverrideBefore, "duplicate installed-bank name was neither copied nor allowed to overwrite the user override");
	check(fileBytes(userThemes + QStringLiteral("/Конфликт.xml")) == "foreign-conflict-user-data", "pre-existing user file with the same theme name was not overwritten");
	check(!fileBytes(QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Black board.xml")).isEmpty(), "installed read-only theme bank remains intact");

	// Insert a foreign node into the user copy before loading it: saving through
	// the configurator must not strip foreign XML while changing known styles.
	{
		QFile file(imported);
		check(file.open(QIODevice::ReadOnly), "read imported user copy");
		QByteArray xml = file.readAll();
		file.close();
		xml.replace("</NotepadPlus>", "<ForeignThemeNode keep=\"yes\"><Nested value=\"1\"/></ForeignThemeNode></NotepadPlus>");
		check(file.open(QIODevice::WriteOnly | QIODevice::Truncate), "seed foreign XML in the user copy");
		file.write(xml);
	}

	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Семантика Тест"));
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("102030"), "colorStyle foreground bit applies the stored lexer colour");
		check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("0C1021"), "disabled colorStyle background bit leaves the theme default background");
		check(fontOf(page, 4) == "Courier New", "an unavailable XML font falls back to the upstream Courier New name");
		check(overlay(window)->property("focusColor").value<QColor>() == QColor("#A1A2A3")
			&& overlay(window)->property("frostColor").value<QColor>() == QColor("#B1B2B3"),
			"Document map uses raw widget colours even when colorStyle bits are off");
		command(window, IDM_LANG_HTML)->trigger();
		QApplication::processEvents();
		check(page.send(SCI_STYLEGETFORE, 5) == xmlColour("212223") && page.send(SCI_STYLEGETBACK, 5) == xmlColour("313233"), "semantic html group applies");
		check(page.send(SCI_STYLEGETFORE, 45) == xmlColour("010203") && page.send(SCI_STYLEGETBACK, 45) == xmlColour("111213"), "semantic embedded javascript group applies");
		check(page.send(SCI_STYLEGETFORE, 83) == xmlColour("070809") && page.send(SCI_STYLEGETBACK, 83) == xmlColour("171819"), "semantic embedded asp group applies");
		check(page.send(SCI_STYLEGETFORE, 122) == xmlColour("040506") && page.send(SCI_STYLEGETBACK, 122) == xmlColour("141516"), "semantic embedded php group applies");
		command(window, IDM_LANG_CPP)->trigger();
		QApplication::processEvents();
		auto *languages = dialog.findChild<QComboBox *>(QStringLiteral("languageSelect"));
		const int cppDisplay = languages->findText(QStringLiteral("C++"));
		check(cppDisplay >= 0 && languages->itemData(cppDisplay).toString() == QStringLiteral("cpp"),
			"language list displays upstream descriptions while retaining XML lexer keys");
		chooseStyle(dialog, QString(), QStringLiteral("Document map"));
		check(!dialog.findChild<QComboBox *>(QStringLiteral("fontName"))->isEnabled()
			&& !dialog.findChild<QCheckBox *>(QStringLiteral("bold"))->isEnabled(),
			"a WidgetStyle without fontName disables the upstream font controls");
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		dialog.findChild<QCheckBox *>(QStringLiteral("bold"))->setChecked(true);
		QApplication::processEvents();
		bool semanticWarningAnswered = false;
		QTimer::singleShot(250, [&semanticWarningAnswered] {
			auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(box, "unsaved semantic theme warning appears");
			auto *yes = box->button(QMessageBox::Yes);
			check(yes, "unsaved semantic theme warning has Yes");
			semanticWarningAnswered = true;
			yes->click();
		});
		chooseTheme(dialog, QStringLiteral("Тема Импорт"));
		QApplication::processEvents();
		check(semanticWarningAnswered, "unsaved semantic theme warning Yes was answered");
		const QByteArray savedSemantic = fileBytes(semanticImported);
		QDomDocument semanticDocument;
		check(static_cast<bool>(semanticDocument.setContent(savedSemantic)), "saved semantic theme remains well-formed XML");
		const auto semanticRow = NppStyleConfigurator::findStyleElement(semanticDocument, false, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		check(!semanticRow.isNull(), "saved semantic cpp NUMBER row exists");
		check(semanticRow.attribute(QStringLiteral("colorStyle")) == QStringLiteral("1")
			&& semanticRow.attribute(QStringLiteral("bgColor")) == QStringLiteral("A0B0C0"),
			"Yes-saving a switch preserves a stored background even when its colorStyle bit is disabled");
		check(semanticRow.attribute(QStringLiteral("fontStyle")) == QStringLiteral("1"), "Yes-saving a switch writes the edited bold bit into the semantic theme");
		check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("D8FA3C"), "imported original theme applies to the editor");
		check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("0C1021"), "imported original theme background applies");
		checkMapColours(window, QColor("#F8F8F8"), QColor("#0C1021"), xmlColour("D8FA3C"), xmlColour("0C1021"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		auto *bold = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		bold->setChecked(true);
		QApplication::processEvents();
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	const QByteArray savedUser = fileBytes(imported);
	check(savedUser.contains("ForeignThemeNode") && savedUser.contains("Nested value=\"1\""), "save preserves foreign XML nodes in the user theme");
	check(savedUser.contains("name=\"NUMBER\""), "save keeps the edited lexer style element");
	check(QFileInfo(profileDir() + QStringLiteral("/kuspad-plus-plus.ini")).exists(), "user selection is persisted in profile settings");
	check(contents(page).endsWith("//x") && contents(page).startsWith(originalBytes), "save never rewrites document bytes");
	check(page.send(SCI_GETCURRENTPOS) == originalPos && page.send(SCI_CANUNDO), "save preserves caret position and undo history");

	// Stale-write protection is byte/existence based. Each external mutation
	// below is answered by the real Save & Close button, must leave that exact
	// external state untouched, and Cancel still rolls back the in-memory
	// preview without touching the document draft or Undo history.
	const QByteArray importedBaseline = fileBytes(imported);
	const QString settingsPath = profileDir() + QStringLiteral("/kuspad-plus-plus.ini");
	const QByteArray settingsBeforeConflicts = fileBytes(settingsPath);
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Тема Импорт"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));

		const QString externalValidSource = QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml");
		atomicWrite(imported, fileBytes(externalValidSource));
		clickSaveExpectingRefusal(dialog, russian, imported);
		check(fileBytes(imported) == fileBytes(externalValidSource), "changed external XML remains byte-for-byte untouched after refusal");

		const QByteArray broken = "<NotepadPlus><LexerStyles>";
		atomicWrite(imported, broken);
		clickSaveExpectingRefusal(dialog, russian, imported);
		check(fileBytes(imported) == broken, "broken external XML remains byte-for-byte untouched after refusal");

		check(QFile::remove(imported), "delete the theme externally for the stale-save fixture");
		clickSaveExpectingRefusal(dialog, russian, imported);
		check(!QFileInfo::exists(imported), "deleted theme XML is not resurrected by a stale save");

		writeFile(imported, importedBaseline);
		const QString linkSource = userThemes + QStringLiteral("/внешняя-cсылка.xml");
		writeFile(linkSource, fileBytes(externalValidSource));
		check(QFile::remove(imported), "remove the regular theme before the symlink fixture");
		check(QFile::link(linkSource, imported), "replace the theme path with a symlink externally");
		clickSaveExpectingRefusal(dialog, russian, imported);
		check(QFileInfo(imported).isSymLink(), "stale save neither follows nor replaces the externally installed symlink");
		check(fileBytes(linkSource) == fileBytes(externalValidSource), "symlink target bytes remain untouched");
		check(QFile::remove(imported), "remove the symlink fixture");
		writeFile(imported, importedBaseline);

		check(QFile::setPermissions(userThemes, QFileDevice::ReadOwner | QFileDevice::ExeOwner),
			"make the user theme directory unwritable for the save fixture");
		clickSaveExpectingRefusal(dialog, russian, imported);
		check(fileBytes(imported) == importedBaseline, "unwritable theme directory leaves the existing XML byte-exact");
		check(QFile::setPermissions(userThemes, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner),
			"restore user theme directory permissions");

		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	check(fileBytes(imported) == importedBaseline, "Cancel after stale-save refusals leaves the restored external XML exact");
	check(contents(page).endsWith("//x") && contents(page).startsWith(originalBytes), "Cancel after stale-save refusal preserves document bytes");
	check(page.send(SCI_GETCURRENTPOS) == originalPos && page.send(SCI_CANUNDO), "Cancel after stale-save refusal preserves caret and Undo");
	check(fileBytes(settingsPath) == settingsBeforeConflicts, "stale-save refusals do not rewrite the persisted theme selection");

	// A bank theme initially has no writable profile copy. If that copy appears
	// externally after the configurator captured "absent", Save & Close must
	// not overwrite it and must not adopt it as the persisted selection.
	const QString monokaiTarget = userThemes + QStringLiteral("/Monokai.xml");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Monokai"));
		atomicWrite(monokaiTarget, fileBytes(QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml")));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));
		clickSaveExpectingRefusal(dialog, russian, monokaiTarget);
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	check(fileBytes(monokaiTarget) == fileBytes(QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml")),
		"externally appeared profile copy of a bank theme remains byte-exact");
	{
		const QSettings settings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("kuspad-plus-plus"), QStringLiteral("kuspad-plus-plus"));
		check(settings.value(QStringLiteral("Style/ThemeFile")).toString() != monokaiTarget,
			"refused save of an externally appeared bank-theme copy does not change the selected theme setting");
	}

	// The Yes answer on theme switching is another write path and gets the same
	// freshness refusal; the switch is reverted and the external bytes survive.
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Тема Импорт"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));
		atomicWrite(imported, fileBytes(QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml")));
		bool questionSeen = false, refusalSeen = false;
		QTimer::singleShot(100, [&] {
			auto *question = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
			check(question, "Yes/No unsaved-switch question appears before the stale write");
			auto *yes = question->button(QMessageBox::Yes);
			check(yes, "unsaved-switch question has Yes");
			questionSeen = true;
			yes->click();
			QTimer::singleShot(100, [&] {
				closeRefusalBox(russian, imported);
				refusalSeen = true;
			});
		});
		chooseTheme(dialog, QStringLiteral("Monokai"));
		QApplication::processEvents();
		check(questionSeen && refusalSeen, "Yes-save during theme switching reaches the stale-write refusal");
		auto *themes = dialog.findChild<QComboBox *>(QStringLiteral("themeSelect"));
		check(themes && themes->currentText() == QStringLiteral("Тема Импорт"), "failed Yes-save reverts the theme selector to the unsaved theme");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	check(fileBytes(imported) == fileBytes(QCoreApplication::applicationDirPath() + QStringLiteral("/themes/Obsidian.xml")),
		"Yes-switch refusal leaves the externally replaced XML byte-exact");
	writeFile(imported, importedBaseline);

	// Normal first save of a read-only bank theme still creates the profile copy
	// when the captured state is truly absent and unchanged.
	check(QFile::remove(monokaiTarget), "remove the external bank-copy fixture before the normal first save");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Monokai"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	{
		const QByteArray savedMonokai = fileBytes(monokaiTarget);
		QDomDocument monokaiDocument;
		check(static_cast<bool>(monokaiDocument.setContent(savedMonokai)), "normal bank-theme copy is well-formed XML");
		const auto row = NppStyleConfigurator::findStyleElement(monokaiDocument, false, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		check(!row.isNull() && row.attribute(QStringLiteral("fontSize")) == QStringLiteral("22"),
			"normal bank-theme copy receives the edited cpp NUMBER size");
	}

	// Return the persisted selection to the imported fixture through the public
	// dialog so the restart verification below exercises the pre-existing path.
	check(QFile::setPermissions(imported, QFileDevice::ReadOwner | QFileDevice::WriteOwner),
		"make the existing user theme owner-only before the repeat save");
	const auto importedPermissions = QFileInfo(imported).permissions();
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Тема Импорт"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	check(fileBytes(imported).contains("ForeignThemeNode"), "repeat normal save keeps foreign nodes after snapshot refresh");
	check(QFileInfo(imported).permissions() == importedPermissions,
		"atomic theme publication preserves the existing user XML permissions");

	// Documents created after the save use the persisted working theme immediately.
	command(window, IDM_FILE_NEW)->trigger();
	QApplication::processEvents();
	auto &fresh = activeEditor(window);
	fresh.sends(SCI_SETTEXT, 0, "int fresh = 42;\n");
	command(window, IDM_LANG_CPP)->trigger();
	QApplication::processEvents();
	check(fresh.send(SCI_STYLEGETFORE, 4) == xmlColour("D8FA3C") && fresh.send(SCI_STYLEGETBACK, 4) == xmlColour("0C1021"),
		"new documents receive the saved user theme");
	// The imported XML carries two MATLAB user keywords absent from
	// langs.model.xml. Real lexing must style those complete words without
	// styling an ordinary identifier.
	fresh.sends(SCI_SETTEXT, 0, "endfunction endif ordinary\n");
	command(window, IDM_LANG_MATLAB)->trigger();
	QApplication::processEvents();
	fresh.send(SCI_COLOURISE, 0, -1);
	QByteArray lexerName(int(fresh.send(SCI_GETLEXERLANGUAGE, 0, 0)) + 1, '\0');
	fresh.send(SCI_GETLEXERLANGUAGE, 0, reinterpret_cast<sptr_t>(lexerName.data()));
	check(fresh.send(SCI_GETSTYLEAT, 0) == 4 && fresh.send(SCI_GETSTYLEAT, 12) == 4,
		QStringLiteral("theme WordsStyle user keywords reach the real MATLAB lexer, styles %1/%2/%3 lexer %4")
			.arg(fresh.send(SCI_GETSTYLEAT, 0)).arg(fresh.send(SCI_GETSTYLEAT, 12)).arg(fresh.send(SCI_GETSTYLEAT, 18)).arg(QString::fromUtf8(lexerName)));
	check(fresh.send(SCI_GETSTYLEAT, 18) != 4, "ordinary MATLAB identifier is not promoted to a keyword");
	std::printf("PASS style configurator setup %s: menu, live preview, real Scintilla values, cancel rollback, import, both views, new documents, document map, lexer keywords and save\n", russian ? "russian" : "english");
}

inline void brokenDirectory(QMainWindow &window)
{
	QString valid, invalid, duplicate;
	prepareImportFixture(window, &valid, &invalid, &duplicate);
	const QString userThemes = profileDir() + QStringLiteral("/themes");
	check(QDir().mkpath(userThemes), "create user theme directory for the broken-directory case");
	const QString foreign = userThemes + QStringLiteral("/foreign.keep");
	{
		QFile file(foreign);
		check(file.open(QIODevice::WriteOnly), "write pre-existing foreign user file");
		file.write("foreign-user-data");
	}
	check(QFile::setPermissions(userThemes, QFileDevice::ReadOwner | QFileDevice::ExeOwner), "make the user theme directory unwritable");
	runImport(window, {valid, invalid, duplicate});
	check(!QFileInfo::exists(userThemes + QStringLiteral("/Тема Импорт.xml")), "unwritable user theme directory was not bypassed");
	check(fileBytes(foreign) == "foreign-user-data", "pre-existing foreign user file survived the broken directory");
	check(QFile::setPermissions(userThemes, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner), "restore fixture permissions");
	std::puts("PASS style theme import refuses an unwritable user directory without destroying foreign files");
}

inline QString raceFile(const QString &name)
{
	const QString dir = QString::fromUtf8(qgetenv("NPP_STYLE_RACE_DIR"));
	check(!dir.isEmpty(), "two-instance race directory is configured");
	return dir + QLatin1Char('/') + name;
}

inline QByteArray fontSizeAttribute(const QString &path)
{
	QDomDocument document;
	check(static_cast<bool>(document.setContent(fileBytes(path))), "race winner theme remains well-formed XML");
	const auto row = NppStyleConfigurator::findStyleElement(document, false, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
	check(!row.isNull(), "race winner cpp NUMBER row exists");
	return row.attribute(QStringLiteral("fontSize")).toUtf8();
}

inline void raceSecond(QMainWindow &window)
{
	const QString target = profileDir() + QStringLiteral("/themes/Океан QA.xml");
	waitUntil([&] { return QFileInfo::exists(raceFile(QStringLiteral("first-ready"))); },
		"first instance captured the shared theme baseline");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Океан QA"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("18"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	check(fontSizeAttribute(target) == "18", "second instance publishes its newer theme write");
	check(fileBytes(target).contains("ThirdParty") && fileBytes(target).contains("retain-me"),
		"second instance write preserves foreign XML nodes");
	writeFile(raceFile(QStringLiteral("second-done")), "done");
	std::puts("PASS style theme two-instance race: second instance saved first");
}

inline void raceFirst(QMainWindow &window)
{
	const bool russian = qgetenv("NPP_UI_LANGUAGE") == "russian";
	const QString target = profileDir() + QStringLiteral("/themes/Океан QA.xml");
	const QByteArray baseline = fileBytes(target);
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Океан QA"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));
		writeFile(raceFile(QStringLiteral("first-ready")), "ready");
		waitUntil([&] { return QFileInfo::exists(raceFile(QStringLiteral("second-done"))); },
			"second instance completed its winning theme write");
		const QByteArray winner = fileBytes(target);
		clickSaveExpectingRefusal(dialog, russian, target);
		check(fileBytes(target) == winner, "first instance stale save leaves the second instance XML byte-for-byte untouched");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	check(fileBytes(target) != baseline, "the two-instance fixture really changed underneath the first instance");
	check(fontSizeAttribute(target) == "18", "first instance did not overwrite the second instance font size");
	check(fileBytes(target).contains("ThirdParty") && fileBytes(target).contains("retain-me"),
		"foreign XML nodes survive the two-instance refusal");
	std::puts("PASS style theme two-instance race: stale first instance refused, Cancel remains available");
}

inline void builtinClean(QMainWindow &window)
{
	const QString userThemes = profileDir() + QStringLiteral("/themes");
	check(!QFileInfo::exists(userThemes), "clean built-in-save profile starts without a user themes directory");
	const QString target = userThemes + QStringLiteral("/Obsidian.xml");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Obsidian"));
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("NUMBER"));
		chooseFontSize(dialog, QStringLiteral("22"));
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	check(fontSizeAttribute(target) == "22", "first bank-theme save creates the user copy even when themes/ was absent");
	check(!QFileInfo::exists(profileDir() + QStringLiteral("/style-themes-write.lock")), "theme write lock is removed after publication");
	std::puts("PASS style theme first bank save creates a missing user themes directory");
}

inline void verify(QMainWindow &window)
{
	auto &page = editor(window);
	check(page.send(SCI_STYLEGETFORE, 4) == xmlColour("D8FA3C"), "imported theme foreground persists after restart");
	check(page.send(SCI_STYLEGETBACK, 4) == xmlColour("0C1021"), "imported theme background persists after restart");
	check(page.send(SCI_STYLEGETBOLD, 4), "edited bold font style persists after restart");
	auto *mapToggle = command(window, IDM_VIEW_DOC_MAP);
	mapToggle->trigger();
	QApplication::processEvents();
	checkMapColours(window, QColor("#F8F8F8"), QColor("#0C1021"), xmlColour("D8FA3C"), xmlColour("0C1021"));
	page.sends(SCI_SETTEXT, 0, "endfunction endif ordinary\n");
	command(window, IDM_LANG_MATLAB)->trigger();
	QApplication::processEvents();
	page.send(SCI_COLOURISE, 0, -1);
	check(page.send(SCI_GETSTYLEAT, 0) == 4 && page.send(SCI_GETSTYLEAT, 12) == 4 && page.send(SCI_GETSTYLEAT, 18) != 4,
		"theme lexer keywords persist after restart");
	std::puts("PASS style configurator restart: persisted user XML theme reapplied to editor, document map and lexer keywords");
}
// --- 83: WidgetStyle colours reach the Qt widgets ---
inline int countPixels(const QImage &image, const QRect &area, const QColor &colour)
{
	int count = 0;
	for (int y = std::max(0, area.top()); y <= area.bottom() && y < image.height(); ++y)
		for (int x = std::max(0, area.left()); x <= area.right() && x < image.width(); ++x)
			if (image.pixelColor(x, y) == colour)
				++count;
	return count;
}
inline int countPixels(const QImage &image, const QRect &area, const std::function<bool(const QColor &)> &match)
{
	int count = 0;
	for (int y = std::max(0, area.top()); y <= area.bottom() && y < image.height(); ++y)
		for (int x = std::max(0, area.left()); x <= area.right() && x < image.width(); ++x)
			if (match(image.pixelColor(x, y)))
				++count;
	return count;
}
inline QImage grabBar(QTabBar *bar)
{
	bar->update();
	QApplication::processEvents();
	return bar->grab().toImage();
}
inline void widgetThemeStage(QMainWindow &window)
{
	auto &page = editor(window);
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs, "main document tabs exist");
	auto *bar = tabs->tabBar();
	// 1. Bank resolution: the light bank follows the plain rows of the active
	// user stylers.xml, the dark bank its "dark mode" twins — proven on a
	// throwaway dark-palette bar because the probe desktop is light.
	check(TabColours::background(*bar, 0) == QColor(0x12, 0x34, 0x56),
		"light individual tab bank follows Tab color 1 bgColor of the theme, got " + TabColours::background(*bar, 0).name());
	// The bank decision follows the REAL mode bit, never a surface color —
	// the probe drives it through the same publication the mode machinery
	// writes, since no preferences round trip is involved here.
	qApp->setProperty("nppEffectiveDark", true);
	QTabBar fakeDark;
	check(TabColours::background(fakeDark, 0) == QColor(0x65, 0x43, 0x21),
		"dark individual tab bank follows Tab color dark mode 1 bgColor, got " + TabColours::background(fakeDark, 0).name());
	qApp->setProperty("nppEffectiveDark", false);
	// 2. Real painting: stripe, inactive fill and both text colours.
	command(window, IDM_FILE_NEW)->trigger();
	QApplication::processEvents();
	check(tabs->count() == 2, "a second tab exists");
	check(tabs->currentIndex() == 1, "the new tab is active");
	auto image = grabBar(bar);
	const auto activeRect = bar->tabRect(1), inactiveRect = bar->tabRect(0);
	const QRect stripe(activeRect.left() + 4, activeRect.top() + 1, activeRect.width() - 8, 2);
	check(countPixels(image, stripe, QColor(0xE6, 0, 0xE6)) > stripe.width(),
		"the active tab top stripe is painted with the themed focused indicator");
	check(countPixels(image, inactiveRect, QColor(0x33, 0x33, 0x33)) > 20,
		"the inactive tab fill follows the themed Inactive tabs bgColor");
	// Antialiased text has no pure core pixels at this size — the proof is
	// channel dominance, not an exact match.
	check(countPixels(image, activeRect, [](const QColor &c) { return c.red() > 150 && c.green() < 120 && c.blue() < 120; }) >= 2,
		"the active tab text is painted with the themed Active tab text colour");
	check(countPixels(image, inactiveRect, [](const QColor &c) { return c.green() > 100 && c.red() < 100 && c.blue() < 100; }) >= 2,
		"the inactive tab text is painted with the themed Inactive tabs fgColor");
	// 3. An individually coloured inactive tab fills with the theme bank.
	command(window, IDM_VIEW_TAB_COLOUR_1)->trigger();
	QApplication::processEvents();
	check(TabColours::colourId(*bar, 1) == 0, "the colour command tagged the current tab");
	image = grabBar(bar);
	check(countPixels(image, bar->tabRect(1), QColor(0x12, 0x34, 0x56)) <= 20,
		"the coloured active tab keeps the selection fill — upstream fills only the inactive ones");
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	image = grabBar(bar);
	check(countPixels(image, bar->tabRect(1), QColor(0x12, 0x34, 0x56)) > 20,
		"the coloured inactive tab fills with the themed Tab color 1 bank entry");
	// 4. Find dialog status: not-found, count and wrap colours of the theme.
	command(window, IDM_SEARCH_FIND)->trigger();
	QApplication::processEvents();
	auto *dialog = window.findChild<QDialog *>(QStringLiteral("findDialog"));
	check(dialog, "the find dialog opens");
	auto *field = dialog->findChild<QComboBox *>(QStringLiteral("findWhat"));
	auto *next = dialog->findChild<QPushButton *>(QStringLiteral("findNext"));
	auto *status = dialog->findChild<QLabel *>(QStringLiteral("findStatus"));
	check(field && next && status, "find dialog controls exist");
	field->setEditText(QStringLiteral("zzz-absent-zzz"));
	next->click();
	QApplication::processEvents();
	check(status->palette().color(QPalette::WindowText) == QColor(0xC0, 0, 0xFF),
		"the not-found status is painted with the themed Find status: Not found colour, got " + status->palette().color(QPalette::WindowText).name());
	field->setEditText(QStringLiteral("int"));
	dialog->findChild<QPushButton *>(QStringLiteral("countAll"))->click();
	QApplication::processEvents();
	check(status->palette().color(QPalette::WindowText) == QColor(0, 0xC0, 0xFF),
		"the count status is painted with the themed Find status: Message colour, got " + status->palette().color(QPalette::WindowText).name());
	auto *wrap = dialog->findChild<QCheckBox *>(QStringLiteral("wrapAround"));
	check(wrap, "wrap checkbox exists");
	if (!wrap->isChecked())
		wrap->click();
	page.send(SCI_SETCURRENTPOS, page.send(SCI_GETLENGTH));
	QApplication::processEvents();
	next->click();
	QApplication::processEvents();
	check(status->text().length() > 0, "the wrap search wrote a status");
	check(status->palette().color(QPalette::WindowText) == QColor(0, 0xFF, 0x80),
		"the end-reached status is painted with the themed Find status: Search end reached colour, got " + status->palette().color(QPalette::WindowText).name());
	// 5. Two views: the inactive view paints the unfocused indicator of the
	// theme — drawTabbarColoursFromStylerArray distinguishes the pair.
	auto *clone = command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	check(clone, "clone-to-other-view command exists");
	dialog->close();
	QApplication::processEvents();
	tabs->setCurrentIndex(0);
	clone->trigger();
	QApplication::processEvents();
	image = grabBar(bar);
	const auto mainActive = bar->tabRect(bar->currentIndex());
	const QRect mainStripe(mainActive.left() + 4, mainActive.top() + 1, mainActive.width() - 8, 2);
	check(countPixels(image, mainStripe, QColor(0, 0xE6, 0xE6)) > mainStripe.width(),
		"the inactive view paints the themed unfocused indicator stripe");
	std::puts("PASS widget theme: tab stripes, inactive/active tab text, coloured tab banks, find status colours and the unfocused stripe follow the XML theme");
}
// The invalid-attribute semantics of the original: a color that fails the
// hex parse collapses to the same -1 sentinel as a missing one. Upstream
// excludes it from the tab channels through the != -1 guard of
// drawTabbarColoursFromStylerArray, so the compiled statics keep ownership —
// for the stripes the mode-independent RGB(250,170,60)/RGB(250,210,150)
// pair, never the model values. For the fills and the find status upstream
// lacks the guard and would paint white; the port deliberately does not
// copy that artifact and keeps the defaults there too.
inline void widgetThemeInvalidStage(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs, "main document tabs exist");
	auto *bar = tabs->tabBar();
	// 1. The invalid find status color keeps the fallback red — never white.
	command(window, IDM_SEARCH_FIND)->trigger();
	QApplication::processEvents();
	auto *dialog = window.findChild<QDialog *>(QStringLiteral("findDialog"));
	check(dialog, "the find dialog opens");
	dialog->findChild<QComboBox *>(QStringLiteral("findWhat"))->setEditText(QStringLiteral("zzz-absent-zzz"));
	dialog->findChild<QPushButton *>(QStringLiteral("findNext"))->click();
	QApplication::processEvents();
	const QColor statusColour = dialog->findChild<QLabel *>(QStringLiteral("findStatus"))->palette().color(QPalette::WindowText);
	check(statusColour == QColor(0xFF, 0, 0),
		qPrintable(QStringLiteral("the invalid not-found row keeps the red fallback — no white artifact (%1)").arg(statusColour.name())));
	dialog->close();
	QApplication::processEvents();
	// 2. The invalid fill row keeps the compiled bank entry — never white.
	command(window, IDM_FILE_NEW)->trigger();
	QApplication::processEvents();
	tabs->setCurrentIndex(1);
	command(window, IDM_VIEW_TAB_COLOUR_1)->trigger();
	QApplication::processEvents();
	tabs->setCurrentIndex(0);
	QApplication::processEvents();
	auto image = grabBar(bar);
	check(countPixels(image, bar->tabRect(1), QColor(0xF3, 0xF0, 0xCB)) > 20,
		"the invalid Tab color 1 bgColor keeps the compiled light bank entry — no white artifact");
	check(countPixels(image, bar->tabRect(1), QColor(0xFF, 0xFF, 0xFF)) < 20,
		"the white overflow of the upstream unguarded path is not copied");
	// 3. The invalid unfocused indicator falls back to the mode-independent
	// compiled static FAD296 — not the FFCAB0 the model theme carries.
	auto *clone = command(window, IDM_VIEW_CLONE_TO_ANOTHER_VIEW);
	check(clone, "clone-to-other-view command exists");
	clone->trigger();
	QApplication::processEvents();
	image = grabBar(bar);
	const auto activeRect = bar->tabRect(bar->currentIndex());
	const QRect stripe(activeRect.left() + 4, activeRect.top() + 1, activeRect.width() - 8, 2);
	check(countPixels(image, stripe, QColor(0xFA, 0xD2, 0x96)) > stripe.width(),
		"the invalid unfocused indicator falls back to the compiled static of TabBar.cpp:49");
	check(countPixels(image, stripe, QColor(0xFF, 0xCA, 0xB0)) == 0,
		"the model unfocused value never surfaces without a valid row — the statics are not the model");
	std::puts("PASS widget invalid: missing/invalid colors keep the compiled fallbacks — statics for stripes, no white artifact anywhere");
}
inline void widgetThemeCfgStage(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs, "main document tabs exist");
	auto *bar = tabs->tabBar();
	const auto stripeColour = [bar] {
		const auto image = grabBar(bar);
		const auto rect = bar->tabRect(bar->currentIndex());
		const QRect stripe(rect.left() + 4, rect.top() + 1, rect.width() - 8, 2);
		for (const QColor &candidate : {QColor(0xFA, 0xAA, 0x3C), QColor(0x12, 0x31, 0x23), QColor(0xFE, 0x01, 0x02)})
			if (countPixels(image, stripe, candidate) > stripe.width())
				return candidate;
		return QColor();
	};
	const QString userTheme = profileDir() + QStringLiteral("/themes/Виджеты QA.xml");
	const QByteArray seededBytes = fileBytes(userTheme);
	check(seededBytes.contains("123123"), "the seeded user theme carries the customized indicator");
	check(stripeColour() == QColor(0xFA, 0xAA, 0x3C), "the fixture starts on the stock focused indicator");
	// Live preview of a theme switch recolours the stripe without any save;
	// cancel restores the original, a repeated choice plus Save & Close keeps it.
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Виджеты QA"));
		QApplication::processEvents();
		check(stripeColour() == QColor(0x12, 0x31, 0x23), "the dialog theme preview recolours the tab stripe live");
		dialog.findChild<QPushButton *>(QStringLiteral("cancel"))->click();
	});
	QApplication::processEvents();
	check(stripeColour() == QColor(0xFA, 0xAA, 0x3C), "cancel restores the original stripe colour");
	check(fileBytes(userTheme) == seededBytes, "cancel never rewrites the user theme bytes");
	withDialog(window, [&](QDialog &dialog) {
		chooseTheme(dialog, QStringLiteral("Виджеты QA"));
		QApplication::processEvents();
		// A direct WidgetStyle edit on top of the preview: the colour button of
		// the dialog drives the same live path a QColorDialog choice would.
		chooseStyle(dialog, QString(), QStringLiteral("Active tab focused indicator"));
		if (auto *button = dialog.findChild<QPushButton *>(QStringLiteral("foregroundColor")))
		{
			static_cast<NppStyleConfigurator::ColourButton *>(button)->setColour(QColor(0xFE, 0x01, 0x02));
			QApplication::processEvents();
			check(stripeColour() == QColor(0xFE, 0x01, 0x02), "a WidgetStyle colour edit recolours the stripe in the live preview");
		}
		else
			check(false, "the foreground colour button exists");
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	QApplication::processEvents();
	check(stripeColour() == QColor(0xFE, 0x01, 0x02), "the edited stripe colour survives Save & Close");
	check(fileBytes(userTheme).contains("FE0102"), "the edited indicator colour is written into the user copy of the theme");
	std::puts("PASS widget theme configurator: live preview, cancel restore, direct WidgetStyle edit and Save & Close reach the tab bar");
}
inline void widgetThemeCfgRestart(QMainWindow &window)
{
	auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("mainDocumentTabs"));
	check(tabs, "main document tabs exist");
	auto *bar = tabs->tabBar();
	const auto image = grabBar(bar);
	const auto rect = bar->tabRect(bar->currentIndex());
	const QRect stripe(rect.left() + 4, rect.top() + 1, rect.width() - 8, 2);
	check(countPixels(image, stripe, QColor(0xFE, 0x01, 0x02)) > stripe.width(),
		"the edited WidgetStyle indicator colour is painted already at startup after the restart");
	check(TabColours::background(*bar, 0) == QColor(0xA1, 0xA2, 0xA3),
		"the edited individual tab bank persists after the restart, got " + TabColours::background(*bar, 0).name());
	std::puts("PASS widget theme restart: saved WidgetStyle colours reach the tab bar at startup");
}

// Stage 134 / upstream 1c7b23e4e: a negative fontSize once overflowed the
// Win32 dialog conversion buffer. The Qt port has no fixed stack buffer to
// smash, but the boundary is pinned behaviourally: the hostile theme loads,
// the negative size never reaches Scintilla, the configurator shows a blank
// size instead of garbage, and an unrelated edit round trip neither crashes
// nor invents a size.
inline void negativeFontSizeStage(QMainWindow &window)
{
	auto &page = editor(window);
	command(window, IDM_LANG_CPP)->trigger();
	QApplication::processEvents();
	// cpp KEYWORD is style 5 of the cpp lexer; the fixture theme carries
	// fontSize="-5" on it. A negative size must never reach the engine.
	const int size = int(page.send(SCI_STYLEGETSIZE, 5));
	check(size > 0, qPrintable(QStringLiteral("negative fontSize reached the lexer, size %1").arg(size)));
	withDialog(window, [&](QDialog &dialog) {
		chooseStyle(dialog, QStringLiteral("cpp"), QStringLiteral("INSTRUCTION WORD"));
		auto *fontSize = dialog.findChild<QComboBox *>(QStringLiteral("fontSize"));
		auto *bold = dialog.findChild<QCheckBox *>(QStringLiteral("bold"));
		check(fontSize && bold, "font controls exist");
		check(fontSize->currentText().trimmed().isEmpty(),
			qPrintable(QStringLiteral("negative fontSize shows blank, got <%1>").arg(fontSize->currentText())));
		// An unrelated edit round trip must not invent a size.
		bold->setChecked(true);
		QApplication::processEvents();
		check(fontSize->currentText().trimmed().isEmpty(), "unrelated edit invented a font size");
		check(int(page.send(SCI_STYLEGETSIZE, 5)) > 0, "negative size reached the lexer during the edit");
		dialog.findChild<QPushButton *>(QStringLiteral("saveClose"))->click();
	});
	QApplication::processEvents();
	std::puts("PASS negative fontSize: hostile theme loads, blank in dialog, never reaches the lexer, edit round trip clean");
	qApp->quit();
}
inline void negativeFontSizeRestart(QMainWindow &window)
{
	auto &page = editor(window);
	command(window, IDM_LANG_CPP)->trigger();
	QApplication::processEvents();
	check(int(page.send(SCI_STYLEGETSIZE, 5)) > 0, "negative fontSize reached the lexer after restart");
	check(page.send(SCI_STYLEGETBOLD, 5), "the unrelated bold edit persisted after restart");
	std::puts("PASS negative fontSize restart: lexer still clean, genuine edit persisted");
	qApp->quit();
}

}
