#pragma once

#include "ui-language.h"

#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QString>
#include <QVector>

#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

#include "context-menu.inc"

namespace NppContextMenu
{
struct Item
{
	int id = -1;
	QString displayAs;
	QString folder;
	QString menuEntry;
	QString menuItem;
	QString pluginEntry;
	QString pluginCommand;
};

struct Model
{
	bool valid = false;
	bool exists = false;
	QVector<Item> items;
	QString error;
};

inline QByteArray standardTemplate()
{
	return QByteArray(reinterpret_cast<const char *>(nppContextMenuTemplateBytes), nppContextMenuTemplateSize);
}

// The first-start transition of Parameters.cpp: create the standard user file only
// when the path does not exist. O_EXCL is the important property here — an existing
// customized or damaged contextMenu.xml is never replaced by the template.
inline bool ensureUserFile(const QString &path)
{
	if (QFileInfo::exists(path))
		return true;
	if (!QDir().mkpath(QFileInfo(path).absolutePath()))
		return false;
	const QByteArray native = QFile::encodeName(path);
	QByteArray stagingNative = native + ".create.XXXXXX";
	const int fd = ::mkstemp(stagingNative.data());
	if (fd < 0)
		return false;
	const QByteArray bytes = standardTemplate();
	qsizetype written = 0;
	while (written < bytes.size())
	{
		const auto result = ::write(fd, bytes.constData() + written, bytes.size() - written);
		if (result < 0 && errno == EINTR)
			continue;
		if (result <= 0)
		{
			::close(fd);
			::unlink(stagingNative.constData());
			return false;
		}
		written += result;
	}
	int synced;
	do { synced = ::fdatasync(fd); } while (synced < 0 && errno == EINTR);
	const int closed = ::close(fd);
	if (synced < 0 || closed != 0)
	{
		::unlink(stagingNative.constData());
		return false;
	}
	// link(2) publishes the completed bytes atomically and, unlike rename(2),
	// refuses to replace a user file that appeared after the initial existence check.
	const bool published = ::link(stagingNative.constData(), native.constData()) == 0
		|| (errno == EEXIST && QFileInfo::exists(path));
	::unlink(stagingNative.constData());
	return published;
}

inline Model load(const QString &path)
{
	Model result;
	QFile file(path);
	result.exists = file.exists();
	if (!result.exists || !file.open(QIODevice::ReadOnly))
	{
		result.error = file.errorString();
		return result;
	}
	const QByteArray bytes = file.readAll();
	QString parseError;
	int line = 0, column = 0;
	QDomDocument doc;
	if (!doc.setContent(bytes, false, &parseError, &line, &column))
	{
		result.error = QStringLiteral("%1 (%2:%3)").arg(parseError).arg(line).arg(column);
		return result;
	}
	const auto root = doc.documentElement();
	if (root.isNull() || root.tagName() != QStringLiteral("NotepadPlus"))
	{
		result.error = QStringLiteral("NotepadPlus root missing");
		return result;
	}
	const auto section = root.firstChildElement(QStringLiteral("ScintillaContextMenu"));
	result.valid = true;
	for (auto node = section.firstChildElement(QStringLiteral("Item")); !node.isNull();
		node = node.nextSiblingElement(QStringLiteral("Item")))
	{
		Item item;
		item.displayAs = node.attribute(QStringLiteral("ItemNameAs"));
		item.folder = node.attribute(QStringLiteral("FolderName"));
		const QString translate = node.attribute(QStringLiteral("TranslateID"));
		if (!translate.isEmpty())
			item.folder = NppUiLanguage::misc(translate.toUtf8().constData(), item.folder);
		bool numeric = false;
		const int id = node.attribute(QStringLiteral("id")).toInt(&numeric);
		if (numeric && id >= 0)
		{
			item.id = id;
			result.items.append(item);
			continue;
		}
		item.menuEntry = node.attribute(QStringLiteral("MenuEntryName"));
		item.menuItem = node.attribute(QStringLiteral("MenuItemName"));
		if (!item.menuEntry.isEmpty() && !item.menuItem.isEmpty())
		{
			result.items.append(item);
			continue;
		}
		item.menuEntry.clear();
		item.menuItem.clear();
		item.pluginEntry = node.attribute(QStringLiteral("PluginEntryName"));
		item.pluginCommand = node.attribute(QStringLiteral("PluginCommandItemName"));
		if (!item.pluginEntry.isEmpty() && !item.pluginCommand.isEmpty())
			result.items.append(item);
	}
	return result;
}
}
