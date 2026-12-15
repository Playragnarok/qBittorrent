/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2024-2026  Vladimir Golovnev <glassez@yandex.ru>
 * Copyright (C) 2006  Christophe Dumez <chris@qbittorrent.org>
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

#include "deletionconfirmationdialog.h"

#include <QPushButton>

#include "base/bittorrent/session.h"
#include "base/preferences.h"
#include "uithememanager.h"
#include "utils.h"

#ifdef Q_OS_MACOS
#include "macosstyle.h"
#include "macutilities.h"
#endif

using namespace Qt::Literals::StringLiterals;

DeletionConfirmationDialog::DeletionConfirmationDialog(QWidget *parent, const int torrentsCount, const QString &name, const bool defaultDeleteFiles)
    : QDialog(parent)
    , m_ui {new Ui::DeletionConfirmationDialog}
{
    m_ui->setupUi(this);

    if (torrentsCount == 1)
        m_ui->label->setText(tr("Are you sure you want to remove '%1' from the transfer list?", "Are you sure you want to remove 'ubuntu-linux-iso' from the transfer list?").arg(name.toHtmlEscaped()));
    else
        m_ui->label->setText(tr("Are you sure you want to remove these %1 torrents from the transfer list?", "Are you sure you want to remove these 5 torrents from the transfer list?").arg(QString::number(torrentsCount)));

    // Icons
    const QSize iconSize = Utils::Gui::largeIconSize();
    m_ui->labelWarning->setPixmap(UIThemeManager::instance()->getIcon(u"dialog-warning"_s).pixmap(iconSize));
    m_ui->labelWarning->setFixedWidth(iconSize.width());
    m_ui->rememberBtn->setIcon(UIThemeManager::instance()->getIcon(u"object-locked"_s));
    m_ui->rememberBtn->setIconSize(Utils::Gui::mediumIconSize());
    connect(m_ui->rememberBtn, &QCheckBox::clicked, this, [this]
    {
        Preferences::instance()->setRemoveTorrentContent(m_ui->checkRemoveContent->isChecked());
        m_ui->rememberBtn->setEnabled(false);
    });

    const bool removeTorrentContent = defaultDeleteFiles || Preferences::instance()->removeTorrentContent();
    m_ui->checkRemoveContent->setChecked(removeTorrentContent);
#ifdef Q_OS_MACOS
    MacUtils::configureDialogWindow(this);
    MacOSStyle::polishDialogCards(this);

    const auto updateDestructiveButtonStyle = [this](const bool removeContent)
    {
        if (QPushButton *okButton = m_ui->buttonBox->button(QDialogButtonBox::Ok))
        {
            if (removeContent)
            {
                okButton->setStyleSheet(uR"(
                    QPushButton {
                        background-color: #FF3B30;
                        color: #FFFFFF;
                        border: 1px solid #D70015;
                        border-radius: 6px;
                        padding: 5px 14px;
                        font-weight: 600;
                    }
                    QPushButton:hover {
                        background-color: #E0352B;
                    }
                    QPushButton:pressed {
                        background-color: #C72E24;
                    }
                )"_s);
            }
            else
            {
                const bool dark = MacOSStyle::isDarkMode();
                const QString tintBg = dark ? u"rgba(255, 69, 58, 42)"_s : u"rgba(255, 59, 48, 28)"_s;
                const QString textColor = dark ? u"#FF6961"_s : u"#D70015"_s;
                const QString border = dark ? u"rgba(255, 69, 58, 120)"_s : u"rgba(255, 59, 48, 95)"_s;
                okButton->setStyleSheet(uR"(
                    QPushButton {
                        background-color: %1;
                        color: %2;
                        border: 1px solid %3;
                        border-radius: 6px;
                        padding: 5px 14px;
                        font-weight: 600;
                    }
                    QPushButton:hover {
                        background-color: rgba(255, 59, 48, 52);
                    }
                )"_s.arg(tintBg, textColor, border));
            }
        }
    };
    updateDestructiveButtonStyle(removeTorrentContent);
#endif
    connect(m_ui->checkRemoveContent, &QCheckBox::clicked, this, [this
#ifdef Q_OS_MACOS
        , updateDestructiveButtonStyle
#endif
    ]
    {
        const bool removeTorrentContent = m_ui->checkRemoveContent->isChecked();
        m_ui->rememberBtn->setEnabled(removeTorrentContent != Preferences::instance()->removeTorrentContent());
        m_ui->buttonBox->button(QDialogButtonBox::Ok)->setText(removeTorrentContent ? tr("Remove torrent and content") : tr("Remove torrent"));
#ifdef Q_OS_MACOS
        updateDestructiveButtonStyle(removeTorrentContent);
#endif
    });
    m_ui->buttonBox->button(QDialogButtonBox::Ok)->setText(removeTorrentContent ? tr("Remove torrent and content") : tr("Remove torrent"));
    m_ui->buttonBox->button(QDialogButtonBox::Cancel)->setFocus();

    connect(m_ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(m_ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

DeletionConfirmationDialog::~DeletionConfirmationDialog()
{
    delete m_ui;
}

bool DeletionConfirmationDialog::isRemoveContentSelected() const
{
    return m_ui->checkRemoveContent->isChecked();
}
