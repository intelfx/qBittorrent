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

#include <QList>
#include <QString>

#include "base/3rdparty/expected.hpp"
#include "base/path.h"

namespace BitTorrent
{
    struct FileRename
    {
        int index = 0;
        Path from;
        Path to;

        friend bool operator==(const FileRename &lhs, const FileRename &rhs) = default;
    };

    // Renames that can be performed in any order within a single step.
    // A step must be completed before the next one is started.
    using FileRenameSteps = QList<QList<FileRename>>;

    // Files that occupy new paths of other files are moved to temporary paths in the first step
    FileRenameSteps planFileRenames(const PathList &oldFilePaths, const PathList &newFilePaths);

    // Steps that undo the given ones
    FileRenameSteps reversedFileRenames(const FileRenameSteps &steps);

    // Checks that no other files are going to be overwritten
    nonstd::expected<void, QString> checkFileRenames(const Path &storageLocation, const FileRenameSteps &steps);
}
