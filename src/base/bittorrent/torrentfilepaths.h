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

#pragma once

#include <optional>

#include <QList>
#include <QString>

#include "base/3rdparty/expected.hpp"
#include "base/path.h"
#include "torrentcontentlayout.h"

// Calculations on paths of torrent files.
// Lists of file paths are in file index order. "Entry" is either a file or a folder.
namespace BitTorrent::FilePaths
{
    struct EntryMove
    {
        Path from;
        Path to; // empty path means that content of the folder is moved to the top level
    };

    // Checks that all paths are valid and don't clash with each other
    nonstd::expected<void, QString> check(const PathList &filePaths);

    // If a file is affected by several moves then the one with the longest `from` is applied
    PathList moveEntries(const PathList &filePaths, const QList<EntryMove> &moves);

    // Entries that aren't inside of other entries, without duplicates
    PathList topmostEntries(const PathList &entries);

    // `std::nullopt` if entries are in different folders
    std::optional<Path> commonParent(const PathList &entries);

    // Empty folder path means the top level
    QList<EntryMove> movesIntoFolder(const PathList &entries, const Path &folder);

    // Moves content of the folders to their parent folders
    PathList flattenFolders(const PathList &filePaths, const PathList &folders);

    PathList applyContentLayout(const PathList &originalFilePaths, TorrentContentLayout contentLayout, const QString &torrentName);

    // Name of the single top-level folder, or name of the single file without its extension.
    // `std::nullopt` if there are several top-level entries.
    std::optional<QString> title(const PathList &filePaths);

    // Renames the single top-level entry along with the files directly in it that are named after it
    nonstd::expected<PathList, QString> changeTitle(const PathList &filePaths, const QString &newTitle);
}
