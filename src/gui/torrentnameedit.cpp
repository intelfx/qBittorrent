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

#include "torrentnameedit.h"

#include <QAction>
#include <QScopedValueRollback>

#include "base/bittorrent/torrentcontenthandler.h"
#include "base/bittorrent/torrentfilepaths.h"
#include "base/exceptions.h"
#include "base/global.h"
#include "torrentcontentwidget.h"
#include "uithememanager.h"

using namespace BitTorrent;

TorrentNameEdit::TorrentNameEdit(QWidget *parent)
    : QLineEdit(parent)
    , m_errorAction {addAction(UIThemeManager::instance()->getIcon(u"dialog-warning"_s), QLineEdit::TrailingPosition)}
{
    setEnabled(false);
    m_errorAction->setVisible(false);
    connect(this, &QLineEdit::textEdited, this, &TorrentNameEdit::renameFiles);
}

void TorrentNameEdit::setContentWidget(TorrentContentWidget *contentWidget)
{
    if (m_contentHandler)
        m_contentHandler->disconnect(this);

    m_contentWidget = contentWidget;
    m_contentHandler = contentWidget->contentHandler();
    Q_ASSERT(m_contentHandler);

    m_baseName.clear();
    m_isBaseNameChanged = false;
    clear();

    connect(m_contentHandler, &TorrentContentHandler::fileRenamed, this, &TorrentNameEdit::reset);
    connect(m_contentHandler, &TorrentContentHandler::folderRenamed, this, &TorrentNameEdit::reset);
    connect(m_contentHandler, &TorrentContentHandler::filePathsChanged, this, &TorrentNameEdit::reset);
    reset();
}

void TorrentNameEdit::applyCurrentName()
{
    if (isEnabled())
        renameFiles(text());
}

bool TorrentNameEdit::hasError() const
{
    return m_errorAction->isVisible();
}

std::optional<QString> TorrentNameEdit::changedName() const
{
    if (!isEnabled() || hasError() || (!m_isBaseNameChanged && (text() == m_baseName)))
        return std::nullopt;

    return text();
}

void TorrentNameEdit::reset()
{
    if (m_isRenamingFiles)
        return;

    m_baseFilePaths = m_contentHandler->filePaths();
    m_baseHighlightedFiles = m_contentWidget->highlightedFiles();

    const std::optional<QString> name = FilePaths::title(m_baseFilePaths);
    // The name that was changed by the user is still in effect if other changes don't affect it
    m_isBaseNameChanged = name && (changedName() == name);
    m_baseName = name.value_or(QString());

    setEnabled(name.has_value());
    setToolTip(name ? QString() : tr("The torrent has no single top-level file or folder"));
    if (text() != m_baseName)
        setText(m_baseName);
    setErrorMessage({});
}

void TorrentNameEdit::renameFiles(const QString &name)
{
    const auto result = FilePaths::changeTitle(m_baseFilePaths, name);
    const PathList filePaths = result.value_or(m_baseFilePaths);
    QString errorMessage = result ? QString() : result.error();

    QSet<int> highlightedFiles = m_baseHighlightedFiles;
    for (int i = 0; i < filePaths.size(); ++i)
    {
        if (filePaths.at(i).filename() != m_baseFilePaths.at(i).filename())
            highlightedFiles.insert(i);
    }

    try
    {
        const QScopedValueRollback guard {m_isRenamingFiles, true};
        m_contentHandler->setFilePaths(filePaths);
        m_contentWidget->setHighlightedFiles(highlightedFiles);
    }
    catch (const RuntimeError &error)
    {
        if (errorMessage.isEmpty())
            errorMessage = error.message();
    }

    setErrorMessage(errorMessage);
}

void TorrentNameEdit::setErrorMessage(const QString &errorMessage)
{
    m_errorAction->setVisible(!errorMessage.isEmpty());
    m_errorAction->setToolTip(errorMessage);
    emit stateChanged();
}
