#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QResource>
#include <QSettings>
#include <QStandardPaths>

namespace NppUiLanguage
{
inline constexpr auto setting = "Application/UiLanguage";

inline QJsonObject read(const QString &name)
{
	QFile file(":/npp/languages/" + name + ".json");
	if (!file.open(QIODevice::ReadOnly))
		return {};
	return QJsonDocument::fromJson(file.readAll()).object();
}

struct Catalog
{
	QJsonObject languages, codes, english, selected;
	QStringList systemUiLanguages;
	QString id;
	bool ready = false;

	explicit Catalog(const QString &executable)
	{
		auto path = qEnvironmentVariable("NPP_UI_CATALOGS");
		if (path.isEmpty())
		{
			const auto directory = executable.isEmpty() ? QCoreApplication::applicationDirPath()
				: QFileInfo(executable.contains('/') ? executable : QStandardPaths::findExecutable(executable)).canonicalPath();
			path = QDir(directory).filePath("ui-languages.rcc");
		}
		if (!QResource::registerResource(path))
			return;
		const auto index = read("languages");
		languages = index.value("languages").toObject();
		codes = index.value("codes").toObject();
		const QSettings prefs(QSettings::IniFormat, QSettings::UserScope, "kuspad-plus-plus", "kuspad-plus-plus");
		// Snapshot before the process overrides LANGUAGE for the platform theme:
		// the system choice of the localization combo must mean the user's
		// desktop, not the language already selected in the application. Parsed
		// straight from the environment because QLocale::system().uiLanguages()
		// caches its answer process-wide at first use — calling it here, before
		// the override, would freeze Qt and KDE's ki18n to the pre-override
		// chain for the whole session and the platform buttons would ignore the
		// application language even at startup.
		systemUiLanguages = [](const QByteArray &language) {
			QStringList result;
			const auto add = [&result](QByteArray value) {
				// locale syntax language[_territory][.codeset][@modifier]
				const int cut = value.indexOf('.');
				if (cut >= 0)
					value.truncate(cut);
				const int modifier = value.indexOf('@');
				if (modifier >= 0)
					value.truncate(modifier);
				if (!value.isEmpty() && value != "C" && value != "POSIX")
					result.append(QString::fromLatin1(value));
			};
			for (const auto &entry : language.split(':'))
				add(entry);
			for (const char *variable : {"LC_ALL", "LC_MESSAGES", "LANG"})
			{
				const QByteArray value = qgetenv(variable);
				if (!value.isEmpty())
				{
					add(value);
					break;
				}
			}
			return result;
		}(qgetenv("LANGUAGE"));
		apply(qEnvironmentVariable("NPP_UI_LANGUAGE", prefs.value(setting).toString()));
	}

	// Resolution of the LocalizationSwitcher of the original: an explicit name
	// wins verbatim, an empty request follows the system uiLanguages chain,
	// and everything falls back to English. Used both at startup and for the
	// live IDC_COMBO_LOCALIZATION switch.
	QString resolve(const QString &requested) const
	{
		if (languages.contains(requested))
			return requested;
		const auto candidates = requested.isEmpty() ? systemUiLanguages : QStringList{requested};
		for (QString tag : candidates)
		{
			tag = tag.toLower().replace('_', '-');
			const QString territory = QLocale(tag).name().toLower().replace('_', '-');
			for (const auto &code : {tag, territory, tag.section('-', 0, 0)})
				if (languages.contains(codes.value(code).toString()))
					return codes.value(code).toString();
		}
		return QStringLiteral("english");
	}

	// switchToLang of the original, with English kept as the permanent basic
	// language exactly like the two-step CBN_SELCHANGE sequence: every lookup
	// falls back to the English catalog before the compiled-in fallback text.
	void apply(const QString &requested)
	{
		id = resolve(requested);
		english = read("english");
		selected = id == "english" ? english : read(id);
		ready = !selected.isEmpty() && !english.isEmpty();
	}

	QString lookup(const QString &key, const QString &fallback) const
	{
		const auto entry = selected.value(key);
		return entry.isString() ? entry.toString() : english.value(key).toString(fallback);
	}
};

inline const Catalog &catalog(const QString &executable = {})
{
	static const Catalog current(executable);
	return current;
}

// NPPM_INTERNAL_RELOADNATIVELANG, catalog side: re-read the selected language
// in place. The static object identity is preserved, so every later lookup —
// including dialogs created after the switch — sees the new language at once.
inline bool switchTo(const QString &requested)
{
	auto &current = const_cast<Catalog &>(catalog());
	const QString before = current.id;
	current.apply(requested);
	return current.ready && current.id != before;
}

inline QString menu(const char *section, const QString &key, const QString &fallback = {})
{
	return catalog().lookup(QStringLiteral("menu/") + section + '/' + key, fallback);
}

inline QString attribute(const char *section, const char *name, const QString &fallback = {})
{
	return catalog().lookup(QStringLiteral("dialog/") + section + "/@" + name, fallback);
}

inline QString plainCaption(QString text)
{
	// Win32 and Qt use "&X" and the CJK "(&X)" for mnemonics and "&&" for a literal ampersand.
	static const QRegularExpression mnemonic(QStringLiteral(R"(\(&.\)|&(&?))"));
	return text.replace(mnemonic, QStringLiteral("\\1")).trimmed();
}

inline QString commandCaption(int id)
{
	auto text = plainCaption(menu("Commands", QString::number(id)));
	if (text.endsWith("..."))
		text.chop(3);
	else if (text.endsWith(u'…'))
		text.chop(1);
	return text.trimmed();
}

inline QString dialog(const char *section, int id, const QString &fallback = {})
{
	return catalog().lookup(QStringLiteral("dialog/") + section + '/' + QString::number(id), fallback);
}

inline QString combo(const char *section, int id, int index)
{
	return catalog().lookup(QStringLiteral("dialog/") + section + '/' + QString::number(id) + '/' + QString::number(index), {});
}

inline QString misc(const char *key, const QString &fallback = {})
{
	return catalog().lookup(QStringLiteral("misc/") + key, fallback);
}

inline QString panel(const char *section, const char *key)
{
	return catalog().lookup(QStringLiteral("panel/") + section + '/' + key, {});
}

inline QString message(const char *key, const char *name, const QString &fallback = {})
{
	return catalog().lookup(QStringLiteral("message/") + key + '/' + name, fallback);
}

inline QString port(const char *key)
{
	return catalog().lookup(QStringLiteral("port/") + key, {});
}

// Filesystem paths and file names substituted into a translated sentence are
// wrapped in Unicode directional isolates (LRI/PDI): inside right-to-left
// interface text a bare insertion is reordered by the bidi algorithm — Latin
// segments, slashes and digits scatter across the line — while the isolate
// pins it as one left-to-right run in logical order. The isolates are
// zero-width formatting characters of the display string only: the path text
// itself, file names on disk and stored data stay byte-exact.
inline QString isolatedInsertion(const QString &path)
{
	if (path.isEmpty())
		return path;
	return QString(QChar(0x2066)) + path + QString(QChar(0x2069));
}
}
