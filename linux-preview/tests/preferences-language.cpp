#include "menuCmdID.h"
#include "ui-language.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTimer>
#include <QXmlStreamReader>
#include <cstdio>

namespace
{
struct Page
{
	QString title;
	QHash<int, QString> items;
	QHash<int, QHash<int, QString>> combos;
};
using Pages = QHash<QString, Page>;

// The runtime catalogs substitute the application self-name at generation
// time (apply_brand in ui-language-data.py covers the dialog group the
// Preferences are read from); the reference expectations re-based here pass
// through the identical rule, so the comparison stays byte-exact against the
// captions the application actually shows — same substitution, not a looser one.
QString branded(QString caption)
{
	return caption.replace(QLatin1String("Notepad++"), QString::fromUtf8("Кусьпад++"));
}

void readItem(QXmlStreamReader &xml, Page &page)
{
	const auto attrs = xml.attributes();
	const auto caption = attrs.value("name").toString();
	if (!caption.isEmpty())
		page.items.insert(attrs.value("id").toInt(), branded(caption));
	xml.skipCurrentElement();
}

void readCombo(QXmlStreamReader &xml, Page &page)
{
	auto &captions = page.combos[xml.attributes().value("id").toInt()];
	int index = 0;
	while (xml.readNextStartElement())
	{
		if (xml.name() == u"Element")
		{
			const auto value = xml.attributes().value("name");
			if (!value.isEmpty())
				captions[index] = branded(value.toString());
			++index;
		}
		xml.skipCurrentElement();
	}
}

// Read from the original XML independently of the application's packed resources.
void readPreferences(const QDir &tests, const QString &language, Pages &pages)
{
	QFile file(tests.filePath("../../PowerEditor/installer/nativeLang/" + language + ".xml"));
	if (!file.open(QIODevice::ReadOnly))
		qFatal("Cannot open the reference catalog %s", qPrintable(file.fileName()));
	QXmlStreamReader xml(&file);
	while (!xml.atEnd())
	{
		xml.readNext();
		if (!xml.isStartElement() || xml.name() != u"Preference")
			continue;
		const auto title = xml.attributes().value("title").toString();
		if (!title.isEmpty())
			pages[QString()].title = branded(title);
		while (xml.readNextStartElement())
		{
			if (xml.name() == u"Item")
			{
				readItem(xml, pages[QString()]);
				continue;
			}
			auto &page = pages[xml.name().toString()];
			const auto pageTitle = xml.attributes().value("title").toString();
			if (!pageTitle.isEmpty())
				page.title = branded(pageTitle);
			while (xml.readNextStartElement())
			{
				if (xml.name() == u"Item")
					readItem(xml, page);
				else if (xml.name() == u"ComboBox")
					readCombo(xml, page);
				else
					xml.skipCurrentElement();
			}
		}
		if (xml.hasError())
			qFatal("Cannot read Preferences from %s: %s", qPrintable(language), qPrintable(xml.errorString()));
		return;
	}
	// Legacy catalogs may have no Preferences section. The English reference remains.
	if (language == "english" || xml.hasError())
		qFatal("Missing English Preferences or invalid catalog: %s", qPrintable(language));
}

QJsonObject readPortStrings(const QDir &tests, const QString &language)
{
	QFile file(tests.filePath("../translations/" + language + ".json"));
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return QJsonDocument::fromJson(file.readAll()).object();
}

QStringList visibleCaptions(QWidget *page)
{
	QStringList captions;
	auto controls = page->findChildren<QWidget *>();
	controls.prepend(page); // Backup uses a group box as the page itself.
	for (auto *widget : controls)
	{
		if (!widget->isVisible())
			continue;
		if (auto *group = qobject_cast<QGroupBox *>(widget))
		{
			if (!group->title().isEmpty())
				captions.append(group->title());
		}
		else if (auto *box = qobject_cast<QCheckBox *>(widget))
		{
			if (!box->text().isEmpty())
				captions.append(box->text());
		}
		else if (auto *radio = qobject_cast<QRadioButton *>(widget); radio && !radio->text().isEmpty())
			captions.append(radio->text());
		else if (auto *button = qobject_cast<QPushButton *>(widget))
		{
			if (!button->text().isEmpty())
				captions.append(button->text());
		}
		else if (auto *label = qobject_cast<QLabel *>(widget))
		{
			// The live date-time preview carries a changing formatted value,
			// not a localized caption; it is proven strictly per page instead.
			// Same for the numeric echo of the Editing 1 frame width slider.
			if (label->objectName() == QLatin1String("dateTimePreview")
				|| label->objectName() == QLatin1String("frameWidthDisplay")
				// The slider value echoes of the Margins/Border/Edge page are
				// live numbers exactly like the frame width one — proven
				// strictly per page below, never localized captions.
				|| label->objectName() == QLatin1String("borderWidthDisplay")
				|| label->objectName() == QLatin1String("paddingLeftDisplay")
				|| label->objectName() == QLatin1String("paddingRightDisplay")
				|| label->objectName() == QLatin1String("distractionFreeDisplay"))
				continue;
			// Empty labels carry no caption: the word character warning of
			// the Delimiter page is an empty static until whitespace typed,
			// exactly like IDD_STATIC_WORDCHAR_WARNING of the original.
			if (!label->text().isEmpty())
				captions.append(label->text());
		}
	}
	// Captions with embedded newlines (the multiline radio of the Delimiter
	// page) compare by their XML-normalized form, exactly how the original
	// catalogs carry them in attribute text.
	for (auto &caption : captions)
		caption.replace(QLatin1Char('\n'), QLatin1Char(' '));
	captions.sort();
	return captions;
}

void checkDetection(QWidget *page, const Page &reference)
{
	auto *group = page->findChild<QGroupBox *>("fileDetectionGroup");
	auto *scope = page->findChild<QComboBox *>("fileDetectionScope");
	auto *quiet = page->findChild<QCheckBox *>("fileDetectionSilent");
	auto *end = page->findChild<QCheckBox *>("fileDetectionGoToEnd");
	if (!group || !scope || !quiet || !end || !scope->isVisible() || scope->count() != 3 ||
		scope->accessibleName() != group->title() || group->layout()->indexOf(scope) != 0 ||
		group->layout()->indexOf(quiet) != 1 || group->layout()->indexOf(end) != 2)
		qFatal("File status controls or their order differ from Preferences/MISC");
	for (int i = 0; i < scope->count(); ++i)
		if (scope->itemText(i).isEmpty() || scope->itemText(i) != reference.combos.value(6347).value(i))
			qFatal("Wrong caption for file detection choice %d", i);

	const int stage = qEnvironmentVariableIntValue("PREVIEW_FILE_DETECTION_STAGE");
	if (!stage)
		return;
	QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
	auto state = [&](int index, bool silent, bool atEnd, const char *token) {
		const bool enabled = index != 2;
		if (scope->currentIndex() != index || quiet->isEnabled() != enabled || end->isEnabled() != enabled ||
			quiet->isChecked() != silent || end->isChecked() != atEnd ||
			settings.value("File/Auto-detection", "yes").toString() != QLatin1String(token))
			qFatal("File detection stage %d expected index %d, checks %d/%d, config %s", stage, index, silent, atEnd, token);
	};
	switch (stage)
	{
		case 1:
			state(0, false, false, "yes");
			quiet->click();
			state(0, true, false, "auto");
			end->click();
			state(0, true, true, "autoUpdate2End");
			quiet->click();
			state(0, false, true, "Update2End");
			scope->setCurrentIndex(1);
			state(1, false, true, "Update2EndOld");
			end->click();
			state(1, false, false, "yesOld");
			quiet->click();
			state(1, true, false, "autoOld");
			end->click();
			state(1, true, true, "autoUpdate2EndOld");
			break;
		case 2:
			state(1, true, true, "autoUpdate2EndOld");
			scope->setCurrentIndex(2);
			state(2, true, true, "no");
			scope->setCurrentIndex(0);
			state(0, true, true, "autoUpdate2End");
			scope->setCurrentIndex(2);
			break;
		case 3:
			state(2, false, false, "no");
			scope->setCurrentIndex(0);
			end->click();
			state(0, false, true, "Update2End");
			break;
		case 4:
			state(0, false, true, "Update2End");
			break;
		default:
			qFatal("Unexpected file detection test stage %d", stage);
	}
}

void verify(QDialog &dialog)
{
	const auto language = qEnvironmentVariable("NPP_UI_LANGUAGE", "english");
	const QDir tests = QFileInfo(QString::fromUtf8(__FILE__)).absoluteDir();
	Pages reference;
	readPreferences(tests, "english", reference);
	Pages native;
	const auto english = readPortStrings(tests, "english");
	const auto selected = readPortStrings(tests, language);
	if (language != "english")
	{
		// The runtime catalogs are generated as supplement | nativeLang-XML
		// (ui-language-data.py): the XML of the selected language wins, the
		// project supplement fills what it does not carry, and only the rest
		// keeps the English substitution. Mirror exactly that priority — a
		// standalone parse decides the XML coverage because `reference`
		// already holds the English text of every untranslated control.
		readPreferences(tests, language, native);
		for (auto section = native.constBegin(); section != native.constEnd(); ++section)
		{
			auto &page = reference[section.key()];
			if (!section->title.isEmpty())
				page.title = section->title;
			for (auto item = section->items.constBegin(); item != section->items.constEnd(); ++item)
				page.items.insert(item.key(), item.value());
			for (auto combo = section->combos.constBegin(); combo != section->combos.constEnd(); ++combo)
				for (auto element = combo->constBegin(); element != combo->constEnd(); ++element)
					page.combos[combo.key()][element.key()] = element.value();
		}
		const auto fill = [&selected](const QString &key, bool covered, QString &target) {
			if (covered)
				return;
			const auto value = selected.value(key);
			if (value.isString())
				target = branded(value.toString());
		};
		for (auto section = reference.begin(); section != reference.end(); ++section)
		{
			const auto nativePage = native.value(section.key());
			const QString prefix = QStringLiteral("dialog/Preference/")
				+ (section.key().isEmpty() ? QString() : section.key() + QLatin1Char('/'));
			fill(prefix + QStringLiteral("@title"), !nativePage.title.isEmpty(), section->title);
			for (auto item = section->items.begin(); item != section->items.end(); ++item)
				fill(prefix + QString::number(item.key()), nativePage.items.contains(item.key()), item.value());
			for (auto combo = section->combos.begin(); combo != section->combos.end(); ++combo)
				for (auto element = combo->begin(); element != combo->end(); ++element)
					fill(prefix + QString::number(combo.key()) + QLatin1Char('/') + QString::number(element.key()),
						nativePage.combos.value(combo.key()).contains(element.key()), element.value());
		}
	}
	const auto port = [&](const QString &key) { return selected.value(key).toString(english.value(key).toString()); };

	struct Category { const char *section; QList<int> ids; };
	const Category pages[] = {
		{"Global", {6123, 6131, 6122, 6132, 6133, 6134, 7165, 7166, 7168}},
		{"Toolbar", {6102, 6103, 6104, 6129, 6130, 6105, 6011, 6012, 6013, 6014, 6015, 6016, 6017, 6018, 6019, 6020, 6021, 6022, 6023, 6024}},
		{"Tabbar", {6125, 6108, 6126, 6109, 6110, 6112, 6115, 6135, 6111}},
		{"Scintillas", {6651, 6652, 6653, 6654, 6655, 6216, 6217, 6219, 6221, 6222, 6227, 6228, 6229, 6230, 6215, 6245, 6246, 6239, 6214, 6225, 6236, 6234, 6266, 6280}},
		{"Scintillas2", {6521, 6522, 6523, 6247, 6248, 6249, 6250, 6252, 6260, 6254, 6255, 6256, 6258, 6259}},
		{"MarginsBorderEdge", {6201, 6202, 6203, 6204, 6205, 6226, 6291, 6206, 6292, 6293, 6207, 6295, 6223, 6296, 6211, 6213, 6231, 6235, 6208, 6209, 6210, 6212}},
		{"NewDoc", {6419, 6401, 6402, 6403, 6404, 6405, 6406, 6407, 6420, 6408, 6409, 6410, 6411, 6432, 6433}},
		{"DefaultDir", {6413, 6414, 6415, 6431}},
		{"RecentFilesHistory", {6304, 6305, 6306, 6429, 6424, 6425, 6426, 6427}},
		{"Highlighting", {6351, 6352, 6353, 6333, 6326, 6354, 6332, 6338, 6339, 6340, 6329, 6327, 6328, 6330}},
		{"Searching", {6907, 6910, 6913, 6908, 6916, 6909, 6902, 6903, 6906, 6917}},
		{"Backup", {6817, 6309, 6818, 6819, 6821, 6822, 6825, 6801, 6315, 6316, 6317, 6804, 6803}},
		{"MultiInstance", {6151, 6152, 6153, 6154, 6155, 6171, 6172, 6175, 6181, 6182, 6183, 6184, 6185, 6186, 6187, 6188, 6189}},
		{"AutoCompletion", {6807, 6808, 6809, 6810, 6816, 6869, 6870, 6871, 6824, 6811, 6813, 6872, 6815, 6851, 6857, 6858, 6859, 6860, 6863, 6866}},
		{"Delimiter", {6251, 6252, 6255, 6256, 6161, 6162, 6163}},
		{"Performance", {7141, 7143, 7144, 7146, 7147, 7148, 7149, 7150, 7151, 7152}},
		{"Cloud", {6318, 6319, 6320, 6350, 6264}},
		{"MISC", {6312, 6313, 6325, 6324, 6114, 6117, 6344, 6345, 6346, 6308, 6360, 6334, 6331, 6322, 6337, 6361, 6366}},
	};
	auto *list = dialog.findChild<QListWidget *>();
	auto *stack = dialog.findChild<QStackedWidget *>();
	auto *close = dialog.findChild<QPushButton *>();
	const auto &root = reference.value(QString());
	if (!list || !stack || !close || !close->isVisible() || close->text() != root.items.value(6001)
		|| dialog.windowTitle() != root.title)
		qFatal("Preferences title, pages or Close button are incorrect for %s", qPrintable(language));
	for (const auto &[section, ids] : pages)
	{
		const auto &expected = reference.value(section);
		const auto categories = list->findItems(expected.title, Qt::MatchExactly);
		if (expected.title.isEmpty() || categories.size() != 1)
			qFatal("Missing or duplicate %s category in %s", section, qPrintable(language));
		list->setCurrentItem(categories.first());
		QCoreApplication::processEvents();
		QStringList captions;
		for (int id : ids)
		{
			if (!expected.items.contains(id))
				qFatal("Missing reference item %s/%d", section, id);
			// Same newline normalization as the live captions: XML attribute
			// text carries the Delimiter multiline radio normalized to a
			// space, while entity-encoded newlines survive on both sides.
			captions.append(QString(expected.items.value(id)).replace(QLatin1Char('\n'), QLatin1Char(' ')));
		}
		if (QLatin1String(section) == QLatin1String("Global"))
		{
			const auto *languages = stack->currentWidget()->findChild<QComboBox *>("uiLanguage");
			if (!languages || !languages->isVisible() || languages->itemText(0) != port("preferences.system-language"))
				qFatal("Missing translated system-language choice for %s", qPrintable(language));
		}
		if (QLatin1String(section) == QLatin1String("MultiInstance"))
		{
			captions.append(QStringLiteral("yyyy-MM-dd HH:mm:ss H:m d/M/yyyy MMM d, yyyy  tt h:m"));
			captions.append(QStringLiteral("1985-10-26 16:24:42 16:24 26/10/1985 Oct 26, 1985  PM 4:24"));
			auto *edit = stack->currentWidget()->findChild<QLineEdit *>("dateTimeFormat");
			auto *preview = stack->currentWidget()->findChild<QLabel *>("dateTimePreview");
			auto *reverse = stack->currentWidget()->findChild<QCheckBox *>("dateTimeReverse");
			if (!edit || !preview || !reverse || !edit->isVisible() || !preview->isVisible() || !reverse->isVisible())
				qFatal("Missing visible date-time controls in %s", qPrintable(language));
			if (preview->text().isEmpty())
				qFatal("Empty date-time preview in %s", qPrintable(language));
			const QString originalFormat = edit->text();
			edit->setText(QStringLiteral("'FIXED'"));
			if (preview->text() != QStringLiteral("FIXED"))
				qFatal("Quoted literal must preview verbatim in %s, got [%s]", qPrintable(language), qPrintable(preview->text()));
			edit->setText(QStringLiteral("yyyy"));
			if (preview->text() != QDateTime::currentDateTime().toString(QStringLiteral("yyyy")))
				qFatal("Year-only format must preview the current year in %s, got [%s]", qPrintable(language), qPrintable(preview->text()));
			edit->setText(originalFormat);
		}
		if (QLatin1String(section) == QLatin1String("AutoCompletion"))
		{
			// The morphing opener labels of the Auto-Insert checkboxes are the
			// rc texts of the original (factory-unchecked state), identical in
			// every language — they are not part of the XML catalogs.
			for (const QString &opener : {QStringLiteral(" \x22"), QStringLiteral(" '"), QStringLiteral(" ("), QStringLiteral(" ["), QStringLiteral(" {")})
				captions.append(opener);
		}
		if (QLatin1String(section) == QLatin1String("Delimiter"))
		{
			// The blabla illustration captions are the rc texts of the
			// original where the catalogs have no entry (english) and the
			// translated items where they do (russian) — resolved exactly like
			// the page itself; the (?) pseudo-link is a fixed string.
			const char *fallback1 = "bla bla bla bla bla bla";
			const char *fallback2 = "bla bla bla bla bla bla bla bla bla bla bla bla";
			captions.append(NppUiLanguage::dialog("Preference/Delimiter", 6257, QString::fromUtf8(fallback1)));
			captions.append(NppUiLanguage::dialog("Preference/Delimiter", 6258, QString::fromUtf8(fallback2)));
			captions.append(QStringLiteral("(?)"));
		}
		if (QLatin1String(section) == QLatin1String("RecentFilesHistory"))
		{
			// The (0 – 30) / (1 – 259) range statics are fixed rc texts of
			// the original where the catalogs have no entry.
			captions.append(QStringLiteral("(0 – 30)"));
			captions.append(QStringLiteral("(1 – 259)"));
		}
		if (QLatin1String(section) == QLatin1String("Searching"))
		{
			// The two (?) pseudo-links of the threshold rows are fixed rc
			// strings, exactly like the Delimiter word-chars one.
			captions.append(QStringLiteral("(?)"));
			captions.append(QStringLiteral("(?)"));
		}
		if (QLatin1String(section) == QLatin1String("MISC"))
		{
			checkDetection(stack->currentWidget(), expected);
			// IDC_COMBO_SYSTRAY_ACTION_CHOICE: the four sta_* positions of
			// the original in their exact order, localized by the ComboBox
			// 6307 elements of the catalog — the combo itself carries no
			// caption for visibleCaptions, so it is proven item by item here.
			auto *trayChoice = stack->currentWidget()->findChild<QComboBox *>("trayMode");
			if (!trayChoice || !trayChoice->isVisible() || trayChoice->count() != 4)
				qFatal("Missing visible tray mode choice in %s", qPrintable(language));
			for (int i = 0; i < 4; ++i)
				if (trayChoice->itemText(i).isEmpty() || trayChoice->itemText(i) != expected.combos.value(6307).value(i))
					qFatal("Wrong caption for tray mode choice %d in %s", i, qPrintable(language));
		}
		if (QLatin1String(section) == QLatin1String("Scintillas"))
		{
			// The frame width echo is a live value, not a caption: it must
			// match the persisted setting exactly like the original static
			// next to IDC_CARETLINEFRAME_WIDTH_SLIDER. The caret width combo
			// entries are added programmatically by the original dialog and
			// are never localized, so they are no XML captions either.
			QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
			const int width = settings.value(QLatin1String("Editing/currentLineFrameWidth"), 1).toInt();
			auto *display = stack->currentWidget()->findChild<QLabel *>("frameWidthDisplay");
			if (!display || !display->isVisible() || display->text() != QString::number(width))
				qFatal("Frame width display does not echo the setting in %s", qPrintable(language));
			auto *widths = stack->currentWidget()->findChild<QComboBox *>("caretWidthCombo");
			const QStringList fixed = {QStringLiteral("0"), QStringLiteral("1"), QStringLiteral("2"),
				QStringLiteral("3"), QStringLiteral("Block"), QStringLiteral("Block After")};
			if (!widths || widths->count() != fixed.size())
				qFatal("Caret width combo missing in %s", qPrintable(language));
			for (int i = 0; i < fixed.size(); ++i)
				if (widths->itemText(i) != fixed.at(i))
					qFatal("Caret width choice %d is not the fixed original text in %s", i, qPrintable(language));
		}
		if (QLatin1String(section) == QLatin1String("Scintillas2"))
		{
			// The "?" note button and the two "..." style-configurator
			// launchers are the fixed rc texts of the original — no catalog
			// entry exists for them in any language.
			captions.append(QStringLiteral("?"));
			captions.append(QStringLiteral("..."));
			captions.append(QStringLiteral("..."));
		}
		if (QLatin1String(section) == QLatin1String("MarginsBorderEdge"))
		{
			// The "(?)" vertical edge pseudo-link is the fixed rc text of the
			// original — no catalog entry exists for it in any language. The
			// slider value echoes must match the persisted settings exactly
			// like the Editing 1 frame width display.
			captions.append(QStringLiteral("(?)"));
			QSettings settings(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
			const struct { const char *display; const char *key; int fallback; } echoes[] = {
				{"borderWidthDisplay", "Margins/borderWidth", 2},
				{"paddingLeftDisplay", "Margins/paddingLeft", 0},
				{"paddingRightDisplay", "Margins/paddingRight", 0},
				{"distractionFreeDisplay", "Margins/distractionFreeDivPart", 4},
			};
			for (const auto &echo : echoes)
			{
				auto *display = stack->currentWidget()->findChild<QLabel *>(echo.display);
				const int value = settings.value(QLatin1String(echo.key), echo.fallback).toInt();
				if (!display || !display->isVisible() || display->text() != QString::number(value))
					qFatal("Margins echo %s does not match the setting in %s", echo.display, qPrintable(language));
			}
		}
		if (QLatin1String(section) == QLatin1String("Backup") || QLatin1String(section) == QLatin1String("DefaultDir"))
			// The fixed "..." browse button of the original rc.
			captions.append(QStringLiteral("..."));
		if (QLatin1String(section) == QLatin1String("Performance"))
			// The fixed "(?)" hint button of the original rc.
			captions.append(QStringLiteral("(?)"));
		if (QLatin1String(section) == QLatin1String("Toolbar"))
			// The "(?)" accent tip of IDD_ACCENT_TIP_STATIC: fixed rc text,
			// its explanation travels in the tooltip instead.
			captions.append(QStringLiteral("(?)"));
		captions.sort();
		const auto actual = visibleCaptions(stack->currentWidget());
		if (actual != captions)
			qFatal("%s/%s: expected [%s], found [%s]", qPrintable(language), section,
				qPrintable(captions.join(" | ")), qPrintable(actual.join(" | ")));
	}
	close->click();
	std::printf("PASS %s visible controls on all Preferences pages\n", qPrintable(language));
}

void schedule()
{
	QTimer::singleShot(0, [] {
		for (auto *widget : QApplication::topLevelWidgets())
			if (auto *window = qobject_cast<QMainWindow *>(widget))
				for (auto *action : window->findChildren<QAction *>())
					if (action->data().toInt() == IDM_SETTING_PREFERENCE && action->isEnabled())
					{
						QTimer::singleShot(0, [] {
							auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
							if (!dialog)
								qFatal("Preferences did not open");
							verify(*dialog);
						});
						action->trigger();
						if (qEnvironmentVariableIntValue("PREVIEW_FILE_DETECTION_STAGE") == 2)
						{
							QTimer::singleShot(0, [] {
								auto *reopened = qobject_cast<QDialog *>(QApplication::activeModalWidget());
								auto *scope = reopened ? reopened->findChild<QComboBox *>("fileDetectionScope") : nullptr;
								if (!scope || !scope->isVisible() || scope->currentIndex() != 2)
									qFatal("Reopening Preferences lost the disabled file detection scope");
								for (const char *name : {"fileDetectionSilent", "fileDetectionGoToEnd"})
								{
									auto *box = reopened->findChild<QCheckBox *>(name);
									if (!box || box->isEnabled() || !box->isChecked())
										qFatal("Reopening Preferences lost the inactive check marks before restart");
								}
								reopened->accept();
							});
							action->trigger();
						}
						qApp->quit();
						return;
					}
		qFatal("Preferences command is unavailable");
	});
}
}
Q_COREAPP_STARTUP_FUNCTION(schedule)
