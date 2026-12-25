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

#include "stagedtorrentcontent.h"

#include <QFuture>
#include <QHash>
#include <QtVersionChecks>

#include "base/bittorrent/torrentfilepaths.h"
#include "base/bittorrent/torrentinfo.h"

StagedTorrentContent::StagedTorrentContent(const BitTorrent::TorrentInfo &torrentInfo
        , PathList &filePaths, QList<BitTorrent::DownloadPriority> &filePriorities, std::function<void ()> onFilePrioritiesChanged)
    : m_torrentInfo {torrentInfo}
    , m_filePaths {filePaths}
    , m_filePriorities {filePriorities}
    , m_onFilePrioritiesChanged {std::move(onFilePrioritiesChanged)}
{
    Q_ASSERT(filePaths.isEmpty() || (filePaths.size() == m_torrentInfo.filesCount()));

    if (const int fileCount = filesCount(); !m_filePriorities.isEmpty() && (fileCount >= 0))
        m_filePriorities.resize(fileCount, BitTorrent::DownloadPriority::Normal);
}

bool StagedTorrentContent::hasMetadata() const
{
    return m_torrentInfo.isValid();
}

int StagedTorrentContent::filesCount() const
{
    return m_torrentInfo.filesCount();
}

qlonglong StagedTorrentContent::fileSize(const int index) const
{
    Q_ASSERT((index >= 0) && (index < filesCount()));
    return m_torrentInfo.fileSize(index);
}

Path StagedTorrentContent::filePath(const int index) const
{
    Q_ASSERT((index >= 0) && (index < filesCount()));
    return (m_filePaths.isEmpty() ? m_torrentInfo.filePath(index) : m_filePaths.at(index));
}

PathList StagedTorrentContent::filePaths() const
{
    return (m_filePaths.isEmpty() ? m_torrentInfo.filePaths() : m_filePaths);
}

QList<BitTorrent::DownloadPriority> StagedTorrentContent::filePriorities() const
{
    return m_filePriorities.isEmpty()
            ? QList<BitTorrent::DownloadPriority>(filesCount(), BitTorrent::DownloadPriority::Normal)
            : m_filePriorities;
}

QList<qreal> StagedTorrentContent::filesProgress() const
{
    return QList<qreal>(filesCount(), 0);
}

QFuture<QList<qreal> > StagedTorrentContent::fetchAvailableFileFractions() const
{
#if (QT_VERSION >= QT_VERSION_CHECK(6, 6, 0))
    return QtFuture::makeReadyValueFuture(QList<qreal>(filesCount(), 0));
#else
    return QtFuture::makeReadyFuture(QList<qreal>(filesCount(), 0));
#endif
}

Path StagedTorrentContent::actualStorageLocation() const
{
    return {};
}

Path StagedTorrentContent::actualFilePath([[maybe_unused]] const int fileIndex) const
{
    return {};
}

void StagedTorrentContent::flushCache() const
{
}

void StagedTorrentContent::renameFile(const int index, const Path &newFilePath)
{
    Q_ASSERT((index >= 0) && (index < filesCount()));
    if (!((index >= 0) && (index < filesCount()))) [[unlikely]]
        return;

    const Path oldFilePath = filePath(index);
    // We should compare path in a case sensitive manner even on case insensitive
    // platforms since it can be renamed by only changing case of some character(s)
    if (oldFilePath.data() == newFilePath.data())
        return;

    doRenameFile(index, newFilePath);

    emit fileRenamed(index, oldFilePath);
}

void StagedTorrentContent::applyContentLayout(const BitTorrent::TorrentContentLayout contentLayout)
{
    Q_ASSERT(hasMetadata());
    Q_ASSERT(!m_filePaths.isEmpty());

    doSetFilePaths(BitTorrent::FilePaths::applyContentLayout(m_torrentInfo.filePaths(), contentLayout, m_torrentInfo.name()));
}

void StagedTorrentContent::prioritizeFiles(const QList<BitTorrent::DownloadPriority> &priorities)
{
    Q_ASSERT(priorities.size() == filesCount());
    m_filePriorities = priorities;
    if (m_onFilePrioritiesChanged)
        m_onFilePrioritiesChanged();
}

void StagedTorrentContent::doRenameFile(const int index, const Path &newFilePath)
{
    if (m_filePaths.isEmpty())
        m_filePaths = m_torrentInfo.filePaths();

    m_filePaths[index] = newFilePath;
}

void StagedTorrentContent::doRenameFolder(const Path &oldFolderPath, const Path &newFolderPath)
{
    QHash<int, Path> renamedFiles;
    renamedFiles.reserve(filesCount());
    for (int i = 0; i < filesCount(); ++i)
    {
        const Path path = filePath(i);
        if (path.hasAncestor(oldFolderPath))
        {
            const Path newFilePath = newFolderPath / oldFolderPath.relativePathOf(path);
            doRenameFile(i, newFilePath);
            renamedFiles.insert(i, path);
        }
    }

    emit folderRenamed(newFolderPath, oldFolderPath, renamedFiles);
}

void StagedTorrentContent::doSetFilePaths(const PathList &newFilePaths)
{
    const PathList oldFilePaths = filePaths();
    m_filePaths = newFilePaths;
    emit filePathsChanged(oldFilePaths);
}
