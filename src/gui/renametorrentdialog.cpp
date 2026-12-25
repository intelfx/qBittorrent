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

#include "renametorrentdialog.h"

#include <optional>

#include <QHeaderView>
#include <QPushButton>

#include "base/bittorrent/torrent.h"
#include "base/bittorrent/torrentcontentlayout.h"
#include "base/bittorrent/torrentfilepaths.h"
#include "base/exceptions.h"
#include "base/global.h"
#include "raisedmessagebox.h"
#include "stagedtorrentcontent.h"
#include "uithememanager.h"
#include "ui_renametorrentdialog.h"

#define SETTINGS_KEY(name) u"GUI/RenameTorrentDialog/" name

using namespace BitTorrent;

namespace
{
    // Must be in the same order as the items of the combo box
    enum LayoutItem
    {
        Current,
        Original,
        Subfolder,
        NoSubfolder
    };
}

RenameTorrentDialog::RenameTorrentDialog(Torrent *torrent, QWidget *parent)
    : QDialog(parent)
    , m_ui {new Ui::RenameTorrentDialog}
    , m_torrent {torrent}
    , m_torrentInfo {torrent->info()}
    , m_oldFilePaths {torrent->filePaths()}
    , m_oldFilePriorities {torrent->filePriorities()}
    , m_filePaths {m_oldFilePaths}
    , m_filePriorities {m_oldFilePriorities}
    , m_storeDialogSize {SETTINGS_KEY(u"Size"_s)}
    , m_storeTreeHeaderState {SETTINGS_KEY(u"TreeHeaderState"_s)}
{
    m_ui->setupUi(this);

    setWindowIcon(UIThemeManager::instance()->getIcon(u"edit-rename"_s));
    m_ui->torrentNameLabel->setText(torrent->name());

    m_content = std::make_unique<StagedTorrentContent>(m_torrentInfo, m_filePaths, m_filePriorities, std::function<void ()> {});

    if (const QByteArray state = m_storeTreeHeaderState; !state.isEmpty())
        m_ui->contentTreeView->header()->restoreState(state);
    else
        m_ui->contentTreeView->setColumnWidth(TorrentContentWidget::Name, 400);
    // Hide useless columns after loading the header state
    m_ui->contentTreeView->hideColumn(TorrentContentWidget::Progress);
    m_ui->contentTreeView->hideColumn(TorrentContentWidget::Remaining);
    m_ui->contentTreeView->hideColumn(TorrentContentWidget::Availability);
    m_ui->contentTreeView->setColumnsVisibilityMode(TorrentContentWidget::ColumnsVisibilityMode::Locked);
    m_ui->contentTreeView->setDoubleClickAction(TorrentContentWidget::DoubleClickAction::Rename);
    m_ui->contentTreeView->setContentHandler(m_content.get());

    connect(m_ui->nameEdit, &TorrentNameEdit::stateChanged, this, &RenameTorrentDialog::updateButtons);
    connect(m_ui->contentLayoutComboBox, &QComboBox::currentIndexChanged, this, &RenameTorrentDialog::applyContentLayout);
    connect(m_ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    m_ui->nameEdit->setContentWidget(m_ui->contentTreeView);
    m_ui->nameEdit->applyCurrentName();
    m_ui->nameEdit->setFocus();
    m_ui->nameEdit->selectAll();

    if (const QSize dialogSize = m_storeDialogSize; dialogSize.isValid())
        resize(dialogSize);
}

RenameTorrentDialog::~RenameTorrentDialog()
{
    // The content is destroyed before child widgets
    m_ui->contentTreeView->setContentHandler(nullptr);
    delete m_ui;
}

void RenameTorrentDialog::accept()
{
    try
    {
        if (const std::optional<QString> name = m_ui->nameEdit->changedName())
            m_torrent->setNameAndFilePaths(*name, m_filePaths);
        else
            m_torrent->setFilePaths(m_filePaths);
    }
    catch (const RuntimeError &error)
    {
        RaisedMessageBox::warning(this, tr("Rename error"), error.message(), QMessageBox::Ok);
        return;
    }

    if (m_filePriorities != m_oldFilePriorities)
    {
        // Don't revert the changes that could have been made elsewhere in the meantime
        QList<DownloadPriority> filePriorities = m_torrent->filePriorities();
        for (qsizetype i = 0; i < filePriorities.size(); ++i)
        {
            if (m_filePriorities.at(i) != m_oldFilePriorities.at(i))
                filePriorities[i] = m_filePriorities.at(i);
        }
        m_torrent->prioritizeFiles(filePriorities);
    }

    QDialog::accept();
}

void RenameTorrentDialog::done(const int result)
{
    m_storeDialogSize = size();
    m_storeTreeHeaderState = m_ui->contentTreeView->header()->saveState();
    QDialog::done(result);
}

void RenameTorrentDialog::applyContentLayout()
{
    PathList filePaths = m_oldFilePaths;
    switch (m_ui->contentLayoutComboBox->currentIndex())
    {
    case LayoutItem::Current:
        break;
    case LayoutItem::Original:
        filePaths = m_torrentInfo.filePaths();
        break;
    case LayoutItem::Subfolder:
        filePaths = FilePaths::applyContentLayout(filePaths, TorrentContentLayout::Subfolder, m_torrent->name());
        break;
    case LayoutItem::NoSubfolder:
        filePaths = FilePaths::applyContentLayout(filePaths, TorrentContentLayout::NoSubfolder, m_torrent->name());
        break;
    }

    m_ui->contentTreeView->setHighlightedFiles({});
    try
    {
        m_content->setFilePaths(filePaths);
    }
    catch (const RuntimeError &error)
    {
        RaisedMessageBox::warning(this, tr("Rename error"), error.message(), QMessageBox::Ok);
    }
}

void RenameTorrentDialog::updateButtons()
{
    m_ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(!m_ui->nameEdit->hasError());
}
