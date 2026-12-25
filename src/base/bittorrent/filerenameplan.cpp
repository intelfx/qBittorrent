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

#include "filerenameplan.h"

#include <filesystem>
#include <ranges>

#include <QCoreApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QSet>

#include "base/global.h"

using namespace Qt::Literals::StringLiterals;

namespace
{
    QString tr(const char *sourceText)
    {
        return QCoreApplication::translate("BitTorrent::FileRenamePlan", sourceText);
    }

    // Unlike `Path::exists()` it doesn't follow symbolic links
    bool isPathOccupied(const Path &path)
    {
        const QFileInfo fileInfo {path.data()};
        return fileInfo.isSymLink() || fileInfo.exists();
    }

    // The path can only differ in case on case insensitive file systems
    bool isSameFile(const Path &left, const Path &right)
    {
        if (left.data().compare(right.data(), Qt::CaseInsensitive) != 0)
            return false;

        std::error_code ec;
        return std::filesystem::equivalent(left.toStdFsPath(), right.toStdFsPath(), ec);
    }
}

BitTorrent::FileRenameSteps BitTorrent::planFileRenames(const PathList &oldFilePaths, const PathList &newFilePaths)
{
    Q_ASSERT(oldFilePaths.size() == newFilePaths.size());

    QList<FileRename> renames;
    QSet<Path> targets;
    QSet<Path> targetFolders;
    for (int i = 0; i < oldFilePaths.size(); ++i)
    {
        const Path &from = oldFilePaths.at(i);
        const Path &to = newFilePaths.at(i);
        // Paths should be compared in a case sensitive manner even on case insensitive platforms
        if (from.data() == to.data())
            continue;

        renames.append({.index = i, .from = from, .to = to});
        targets.insert(to);
        for (Path folder = to.parentPath(); !folder.isEmpty() && !targetFolders.contains(folder); folder = folder.parentPath())
            targetFolders.insert(folder);
    }

    QList<FileRename> parkingStep;
    for (FileRename &rename : renames)
    {
        // Path of a file or a folder that should disappear before other files are renamed
        Path obstacle;
        if (targets.contains(rename.from) || targetFolders.contains(rename.from))
            obstacle = rename.from;
        for (Path folder = rename.from.parentPath(); !folder.isEmpty(); folder = folder.parentPath())
        {
            if (targets.contains(folder))
                obstacle = folder;
        }

        if (obstacle.isEmpty())
            continue;

        const Path temporaryPath = obstacle.parentPath() / Path(u".qbt-rename-%1"_s.arg(rename.index));
        parkingStep.append({.index = rename.index, .from = rename.from, .to = temporaryPath});
        rename.from = temporaryPath;
    }

    FileRenameSteps steps;
    if (!parkingStep.isEmpty())
        steps.append(parkingStep);
    if (!renames.isEmpty())
        steps.append(renames);
    return steps;
}

BitTorrent::FileRenameSteps BitTorrent::reversedFileRenames(const FileRenameSteps &steps)
{
    FileRenameSteps reversedSteps;
    reversedSteps.reserve(steps.size());
    for (const QList<FileRename> &step : std::views::reverse(steps))
    {
        QList<FileRename> reversedStep;
        reversedStep.reserve(step.size());
        for (const FileRename &rename : step)
            reversedStep.append({.index = rename.index, .from = rename.to, .to = rename.from});
        reversedSteps.append(reversedStep);
    }

    return reversedSteps;
}

nonstd::expected<void, QString> BitTorrent::checkFileRenames(const Path &storageLocation, const FileRenameSteps &steps)
{
    // Original paths of the files that exist
    QHash<int, Path> existingFiles;
    QSet<Path> vacatedPaths;
    for (const QList<FileRename> &step : steps)
    {
        for (const FileRename &rename : step)
        {
            const Path path = storageLocation / rename.from;
            if (!existingFiles.contains(rename.index) && isPathOccupied(path))
            {
                existingFiles.insert(rename.index, path);
                vacatedPaths.insert(path);
            }
        }
    }

    const auto isVacatedFolder = [&vacatedPaths](const Path &path)
    {
        const QFileInfo fileInfo {path.data()};
        if (fileInfo.isSymLink() || !fileInfo.isDir())
            return false;

        QDirIterator iter {path.data(), (QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot), QDirIterator::Subdirectories};
        while (iter.hasNext())
        {
            iter.next();
            const QFileInfo entryInfo = iter.fileInfo();
            const bool isFolder = entryInfo.isDir() && !entryInfo.isSymLink();
            if (!isFolder && !vacatedPaths.contains(Path(iter.filePath())))
                return false;
        }

        return true;
    };

    for (const QList<FileRename> &step : steps)
    {
        for (const FileRename &rename : step)
        {
            // Only the path is changed if the file doesn't exist, so it can be renamed to match the existing one
            const auto fileIter = existingFiles.constFind(rename.index);
            if (fileIter == existingFiles.cend())
                continue;

            const Path newPath = storageLocation / rename.to;
            if (isPathOccupied(newPath) && !vacatedPaths.contains(newPath)
                    && !isSameFile(*fileIter, newPath) && !isVacatedFolder(newPath))
            {
                return nonstd::make_unexpected(tr("The file already exists: '%1'.").arg(newPath.toString()));
            }
        }
    }

    return {};
}
