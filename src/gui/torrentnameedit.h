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

#include <QLineEdit>
#include <QPointer>
#include <QSet>

#include "base/path.h"

class QAction;
class TorrentContentWidget;

namespace BitTorrent
{
    class TorrentContentHandler;
}

// Renames the single top-level file or folder of the torrent along with the files named after it.
// Files renamed this way are highlighted in the content widget.
class TorrentNameEdit final : public QLineEdit
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TorrentNameEdit)

public:
    explicit TorrentNameEdit(QWidget *parent = nullptr);

    // Uses content handler that is currently set to the widget
    void setContentWidget(TorrentContentWidget *contentWidget);

    // Applies the current name even if it wasn't changed by the user,
    // so that files get the name of their top-level folder
    void applyCurrentName();

    bool hasError() const;

    // `std::nullopt` if the name wasn't changed by the user
    std::optional<QString> changedName() const;

signals:
    void stateChanged();

private:
    void reset();
    void renameFiles(const QString &name);
    void setErrorMessage(const QString &errorMessage);

    TorrentContentWidget *m_contentWidget = nullptr;
    QPointer<BitTorrent::TorrentContentHandler> m_contentHandler;
    QAction *m_errorAction = nullptr;

    // State since the last change of file paths that was made by other means
    PathList m_baseFilePaths;
    QSet<int> m_baseHighlightedFiles;
    QString m_baseName;
    bool m_isBaseNameChanged = false;

    bool m_isRenamingFiles = false;
};
