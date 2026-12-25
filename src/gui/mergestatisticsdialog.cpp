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

#include "mergestatisticsdialog.h"

#include <utility>

#include <QCheckBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

#include "base/bittorrent/session.h"
#include "base/bittorrent/torrent.h"
#include "base/utils/misc.h"
#include "raisedmessagebox.h"

using namespace BitTorrent;

MergeStatisticsDialog::MergeStatisticsDialog(const Torrent *source, const Torrent *target, QWidget *parent)
    : QDialog(parent)
    , m_sourceID {source->id()}
    , m_targetID {target->id()}
    , m_sourceLabel {new QLabel(this)}
    , m_targetLabel {new QLabel(this)}
    , m_removeSourceCheckBox {new QCheckBox(tr("Remove the old torrent (its files are kept)"), this)}
{
    setWindowTitle(tr("Merge Statistics"));

    auto *descriptionLabel = new QLabel(tr("Downloaded and uploaded amounts, active time and seeding time of the old torrent will be added to the new torrent."), this);
    descriptionLabel->setWordWrap(true);

    for (QLabel *label : {m_sourceLabel, m_targetLabel})
    {
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
    }

    auto *swapButton = new QPushButton(tr("S&wap"), this);
    swapButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    auto *formLayout = new QFormLayout;
    formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    formLayout->addRow(tr("Old torrent:"), m_sourceLabel);
    formLayout->addRow(tr("New torrent:"), m_targetLabel);
    formLayout->addRow(QString(), swapButton);

    m_removeSourceCheckBox->setChecked(true);

    auto *buttonBox = new QDialogButtonBox((QDialogButtonBox::Ok | QDialogButtonBox::Cancel), this);
    buttonBox->button(QDialogButtonBox::Ok)->setText(tr("Merge"));

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(descriptionLabel);
    layout->addLayout(formLayout);
    layout->addWidget(m_removeSourceCheckBox);
    layout->addStretch();
    layout->addWidget(buttonBox);

    connect(swapButton, &QAbstractButton::clicked, this, [this]
    {
        std::swap(m_sourceID, m_targetID);
        updateLabels();
    });
    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(Session::instance(), &Session::torrentAboutToBeRemoved, this, [this](const Torrent *torrent)
    {
        if ((torrent->id() == m_sourceID) || (torrent->id() == m_targetID))
            reject();
    });

    updateLabels();
    resize(sizeHint().expandedTo({560, 0}));
}

void MergeStatisticsDialog::accept()
{
    if (!Session::instance()->mergeTorrentStatistics(m_sourceID, m_targetID, m_removeSourceCheckBox->isChecked()))
    {
        RaisedMessageBox::warning(this, tr("Merge Statistics"), tr("Unable to merge statistics of these torrents."), QMessageBox::Ok);
        return;
    }

    emit merged();
    QDialog::accept();
}

void MergeStatisticsDialog::updateLabels()
{
    const auto updateLabel = [](QLabel *label, const TorrentID &id)
    {
        const Torrent *torrent = Session::instance()->getTorrent(id);
        if (!torrent)
            return;

        // Names of the torrents are often the same
        label->setText(torrent->name() + u'\n' + tr("Added on %1, downloaded %2, uploaded %3")
                .arg(QLocale().toString(torrent->addedTime(), QLocale::ShortFormat)
                    , Utils::Misc::friendlyUnit(torrent->totalDownload()), Utils::Misc::friendlyUnit(torrent->totalUpload())));
    };
    updateLabel(m_sourceLabel, m_sourceID);
    updateLabel(m_targetLabel, m_targetID);
}
