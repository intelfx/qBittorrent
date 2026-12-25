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

#include "checkedinputdialog.h"

#include <algorithm>

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

CheckedInputDialog::CheckedInputDialog(const QString &title, const QString &label, const QString &text
        , const CheckFunction &checkFunction, QWidget *parent)
    : QDialog(parent)
    , m_checkFunction {checkFunction}
    , m_lineEdit {new QLineEdit(text, this)}
    , m_messageLabel {new QLabel(this)}
{
    setWindowTitle(title);

    auto *textLabel = new QLabel(label, this);
    textLabel->setBuddy(m_lineEdit);

    m_messageLabel->setTextFormat(Qt::PlainText);
    m_messageLabel->setWordWrap(true);
    // Reserve the space for two lines to avoid resizing of the dialog while typing
    m_messageLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_messageLabel->setMinimumHeight(m_messageLabel->fontMetrics().lineSpacing() * 2);

    auto *buttonBox = new QDialogButtonBox((QDialogButtonBox::Ok | QDialogButtonBox::Cancel), this);
    m_okButton = buttonBox->button(QDialogButtonBox::Ok);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(textLabel);
    layout->addWidget(m_lineEdit);
    layout->addWidget(m_messageLabel);
    layout->addStretch();
    layout->addWidget(buttonBox);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_lineEdit, &QLineEdit::textChanged, this, &CheckedInputDialog::check);

    m_lineEdit->selectAll();
    check();

    const int textWidth = m_lineEdit->fontMetrics().horizontalAdvance(text);
    resize(std::clamp((textWidth + 60), 400, 900), sizeHint().height());
}

QString CheckedInputDialog::text() const
{
    return m_lineEdit->text();
}

QLineEdit *CheckedInputDialog::lineEdit() const
{
    return m_lineEdit;
}

void CheckedInputDialog::check()
{
    const CheckResult result = m_checkFunction(m_lineEdit->text());
    m_okButton->setEnabled(result.isAcceptable);
    m_messageLabel->setText(result.message);
}
