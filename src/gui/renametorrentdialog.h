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

#include <memory>

#include <QDialog>

#include "base/bittorrent/downloadpriority.h"
#include "base/bittorrent/torrentinfo.h"
#include "base/path.h"
#include "base/settingvalue.h"

class StagedTorrentContent;

namespace BitTorrent
{
    class Torrent;
}

namespace Ui
{
    class RenameTorrentDialog;
}

// All the changes are staged until the dialog is accepted
class RenameTorrentDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RenameTorrentDialog)

public:
    explicit RenameTorrentDialog(BitTorrent::Torrent *torrent, QWidget *parent = nullptr);
    ~RenameTorrentDialog() override;

    void accept() override;
    void done(int result) override;

private:
    void applyContentLayout();
    void updateButtons();

    Ui::RenameTorrentDialog *m_ui = nullptr;
    BitTorrent::Torrent *m_torrent = nullptr;

    const BitTorrent::TorrentInfo m_torrentInfo;
    const PathList m_oldFilePaths;
    const QList<BitTorrent::DownloadPriority> m_oldFilePriorities;

    PathList m_filePaths;
    QList<BitTorrent::DownloadPriority> m_filePriorities;
    std::unique_ptr<StagedTorrentContent> m_content;

    SettingValue<QSize> m_storeDialogSize;
    SettingValue<QByteArray> m_storeTreeHeaderState;
};
