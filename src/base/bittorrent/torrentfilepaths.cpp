/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2026  Ivan Shapovalov <intelfx@intelfx.name>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * In addition, as a special exception, the copyright holders give permission to
 * link this program with the OpenSSL project's "OpenSSL" library (or with
 * modified versions of it that use the same license as the "OpenSSL" library),
 * and distribute the linked executables. You must obey the GNU General Public
 * License in all respects for all of the code used other than "OpenSSL".  If you
 * modify file(s), you may extend this exception to your version of the file(s),
 * but you are not obligated to do so. If you do not wish to do so, delete this
 * exception statement from your version.
 */

#include "torrentfilepaths.h"

#include <algorithm>

#include <QCoreApplication>
#include <QSet>
#include <QStringView>

#include "base/global.h"
#include "base/utils/fs.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    QString tr(const char *sourceText)
    {
        return QCoreApplication::translate("BitTorrent::FilePaths", sourceText);
    }

    // Representation of the path that is the same for all the paths that file system considers equal
    QString pathKey(const Path &path)
    {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
        return path.data().toCaseFolded();
#else
        return path.data();
#endif
    }

    // Unlike `Path::relativePathOf()` it doesn't depend on the current file system state
    Path relativePath(const Path &path, const Path &ancestor)
    {
        return Path(path.data().sliced(ancestor.data().size() + 1));
    }

    bool isValidRelativePath(const Path &path)
    {
        if (path.isEmpty() || path.isAbsolute())
            return false;

        return std::ranges::all_of(QStringView(path.data()).split(u'/'), [](const QStringView component)
        {
            return Utils::Fs::isValidFileName(component);
        });
    }
}

nonstd::expected<void, QString> BitTorrent::FilePaths::check(const PathList &filePaths)
{
    QSet<QString> files;
    files.reserve(filePaths.size());
    for (const Path &path : filePaths)
    {
        if (!isValidRelativePath(path))
            return nonstd::make_unexpected(tr("The path is invalid: '%1'.").arg(path.toString()));

        const QString key = pathKey(path);
        if (files.contains(key))
            return nonstd::make_unexpected(tr("Several files have the same path: '%1'.").arg(path.toString()));

        files.insert(key);
    }

    QSet<QString> checkedFolders;
    for (const Path &path : filePaths)
    {
        for (Path folder = path.parentPath(); !folder.isEmpty(); folder = folder.parentPath())
        {
            const QString key = pathKey(folder);
            if (checkedFolders.contains(key))
                break;

            if (files.contains(key))
                return nonstd::make_unexpected(tr("The path belongs to both a file and a folder: '%1'.").arg(folder.toString()));

            checkedFolders.insert(key);
        }
    }

    return {};
}

PathList BitTorrent::FilePaths::moveEntries(const PathList &filePaths, const QList<EntryMove> &moves)
{
    PathList newFilePaths = filePaths;
    for (Path &path : newFilePaths)
    {
        const EntryMove *bestMove = nullptr;
        for (const EntryMove &move : moves)
        {
            const bool isAffected = (path == move.from) || path.hasAncestor(move.from);
            if (isAffected && (!bestMove || (move.from.data().size() > bestMove->from.data().size())))
                bestMove = &move;
        }

        if (bestMove)
            path = (path == bestMove->from) ? bestMove->to : (bestMove->to / relativePath(path, bestMove->from));
    }

    return newFilePaths;
}

PathList BitTorrent::FilePaths::topmostEntries(const PathList &entries)
{
    PathList result;
    for (const Path &entry : entries)
    {
        const bool isNested = std::ranges::any_of(entries, [&entry](const Path &other) { return entry.hasAncestor(other); });
        if (!isNested && !result.contains(entry))
            result.append(entry);
    }

    return result;
}

std::optional<Path> BitTorrent::FilePaths::commonParent(const PathList &entries)
{
    if (entries.isEmpty())
        return std::nullopt;

    const Path parent = entries.first().parentPath();
    const bool isCommon = std::ranges::all_of(entries, [&parent](const Path &entry) { return (entry.parentPath() == parent); });
    return isCommon ? std::optional(parent) : std::nullopt;
}

QList<BitTorrent::FilePaths::EntryMove> BitTorrent::FilePaths::movesIntoFolder(const PathList &entries, const Path &folder)
{
    QList<EntryMove> moves;
    moves.reserve(entries.size());
    for (const Path &entry : entries)
        moves.append({.from = entry, .to = (folder / Path(entry.filename()))});

    return moves;
}

PathList BitTorrent::FilePaths::flattenFolders(const PathList &filePaths, const PathList &folders)
{
    PathList newFilePaths = filePaths;
    for (Path &path : newFilePaths)
    {
        Path newPath {path.filename()};
        for (Path folder = path.parentPath(); !folder.isEmpty(); folder = folder.parentPath())
        {
            if (!folders.contains(folder))
                newPath = Path(folder.filename()) / newPath;
        }

        path = newPath;
    }

    return newFilePaths;
}

PathList BitTorrent::FilePaths::applyContentLayout(const PathList &originalFilePaths
        , const TorrentContentLayout contentLayout, const QString &torrentName)
{
    if (originalFilePaths.isEmpty())
        return {};

    PathList filePaths = originalFilePaths;
    switch (contentLayout)
    {
    case TorrentContentLayout::Original:
        break;

    case TorrentContentLayout::Subfolder:
        if (Path::findRootFolder(filePaths).isEmpty())
        {
            const Path folderName {(filePaths.size() > 1) ? Utils::Fs::toValidFileName(torrentName) : QString()};
            Path::addRootFolder(filePaths, (folderName.isEmpty() ? filePaths.first().removedExtension() : folderName));
        }
        break;

    case TorrentContentLayout::NoSubfolder:
        Path::stripRootFolder(filePaths);
        break;
    }

    return filePaths;
}

std::optional<QString> BitTorrent::FilePaths::title(const PathList &filePaths)
{
    if (const Path rootFolder = Path::findRootFolder(filePaths); !rootFolder.isEmpty())
        return rootFolder.data();

    if (filePaths.size() == 1)
        return filePaths.first().removedExtension().data();

    return std::nullopt;
}

nonstd::expected<PathList, QString> BitTorrent::FilePaths::changeTitle(const PathList &filePaths, const QString &newTitle)
{
    const std::optional<QString> oldTitle = title(filePaths);
    if (!oldTitle)
        return nonstd::make_unexpected(tr("There is no single top-level file or folder."));

    if (!Utils::Fs::isValidFileName(newTitle))
        return nonstd::make_unexpected(tr("The name is invalid: '%1'.").arg(newTitle));

    PathList newFilePaths = filePaths;
    if (const Path rootFolder = Path::findRootFolder(filePaths); rootFolder.isEmpty())
    {
        newFilePaths.first() = Path(newTitle + filePaths.first().extension());
    }
    else
    {
        const Path newRootFolder {newTitle};
        bool hasMatchingFiles = false;
        for (Path &path : newFilePaths)
        {
            Path subpath = relativePath(path, rootFolder);
            const QString subpathStr = subpath.data();
            if (!subpathStr.contains(u'/')
                    && ((subpathStr == *oldTitle) || subpathStr.startsWith(*oldTitle + u'.')))
            {
                hasMatchingFiles = true;
                subpath = Path(newTitle + subpathStr.sliced(oldTitle->size()));
            }

            path = newRootFolder / subpath;
        }

        if (!hasMatchingFiles && (filePaths.size() == 1) && (filePaths.first().parentPath() == rootFolder))
            newFilePaths.first() = newRootFolder / Path(newTitle + filePaths.first().extension());
    }

    if (const auto result = check(newFilePaths); !result)
        return nonstd::make_unexpected(result.error());

    return newFilePaths;
}
