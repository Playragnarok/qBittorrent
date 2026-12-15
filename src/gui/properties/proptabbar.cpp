/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2010  Christophe Dumez <chris@qbittorrent.org>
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

#include "proptabbar.h"

#include <QButtonGroup>
#include <QFocusEvent>
#include <QKeySequence>
#include <QPushButton>
#include <QSpacerItem>

#include "base/global.h"
#include "gui/uithememanager.h"

#ifdef Q_OS_MACOS
#include "gui/macosstyle.h"
#endif

namespace
{
    class PropTabButton final : public QPushButton
    {
        Q_OBJECT
        Q_DISABLE_COPY_MOVE(PropTabButton)

    public:
        using QPushButton::QPushButton;

        void setPersistentDown(const bool down)
        {
#ifdef Q_OS_MACOS
            setChecked(down);
#else
            m_persistentDown = down;
            setDown(down);
#endif
        }

    private:
        void focusOutEvent(QFocusEvent *event) override
        {
            QPushButton::focusOutEvent(event);
#ifndef Q_OS_MACOS
            if (m_persistentDown)
                setDown(true);
#endif
        }

        bool m_persistentDown = false;
    };
}

PropTabBar::PropTabBar(QWidget *parent)
    : QHBoxLayout(parent)
{
    setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
#ifdef Q_OS_MACOS
    setContentsMargins(8, 4, 8, 4);
    setSpacing(4);
#else
    setSpacing(3);
#endif
    m_btnGroup = new QButtonGroup(this);
#ifdef Q_OS_MACOS
    m_btnGroup->setExclusive(false);
#endif

    const auto setupMacButton = [](QPushButton *btn)
    {
#ifdef Q_OS_MACOS
        btn->setCheckable(true);
        btn->setFlat(true);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setIconSize(QSize(14, 14));
#else
        Q_UNUSED(btn);
#endif
    };

    // General tab
    QPushButton *mainInfosButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"help-about"_s, u"document-properties"_s),
        tr("General"), parent);
    setupMacButton(mainInfosButton);
    mainInfosButton->setShortcut(Qt::ALT | Qt::Key_G);
    addWidget(mainInfosButton);
    m_btnGroup->addButton(mainInfosButton, MainTab);
    // Trackers tab
    QPushButton *trackersButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"trackers"_s, u"network-server"_s),
        tr("Trackers"), parent);
    setupMacButton(trackersButton);
    trackersButton->setShortcut(Qt::ALT | Qt::Key_C);
    addWidget(trackersButton);
    m_btnGroup->addButton(trackersButton, TrackersTab);
    // Peers tab
    QPushButton *peersButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"peers"_s),
        tr("Peers"), parent);
    setupMacButton(peersButton);
    peersButton->setShortcut(Qt::ALT | Qt::Key_R);
    addWidget(peersButton);
    m_btnGroup->addButton(peersButton, PeersTab);
    // URL seeds tab
    QPushButton *URLSeedsButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"network-server"_s),
        tr("HTTP Sources"), parent);
    setupMacButton(URLSeedsButton);
    URLSeedsButton->setShortcut(Qt::ALT | Qt::Key_B);
    addWidget(URLSeedsButton);
    m_btnGroup->addButton(URLSeedsButton, URLSeedsTab);
    // Files tab
    QPushButton *filesButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"directory"_s),
        tr("Content"), parent);
    setupMacButton(filesButton);
    filesButton->setShortcut(Qt::ALT | Qt::Key_Z);
    addWidget(filesButton);
    m_btnGroup->addButton(filesButton, FilesTab);
    // Spacer
    addItem(new QSpacerItem(0, 0, QSizePolicy::Expanding, QSizePolicy::Fixed));
    // Speed tab
    QPushButton *speedButton = new PropTabButton(
        UIThemeManager::instance()->getIcon(u"chart-line"_s),
        tr("Speed"), parent);
    setupMacButton(speedButton);
    speedButton->setShortcut(Qt::ALT | Qt::Key_D);
    addWidget(speedButton);
    m_btnGroup->addButton(speedButton, SpeedTab);
    // SIGNAL/SLOT
    connect(m_btnGroup, &QButtonGroup::idClicked
            , this, &PropTabBar::setCurrentIndex);
}

int PropTabBar::currentIndex() const
{
    return m_currentIndex;
}

void PropTabBar::setCurrentIndex(int index)
{
    if (index >= m_btnGroup->buttons().size())
        index = 0;
    // If asked to hide or if the currently selected tab is clicked
    if ((index < 0) || (m_currentIndex == index))
    {
        if (m_currentIndex >= 0)
        {
          static_cast<PropTabButton *>(m_btnGroup->button(m_currentIndex))->setPersistentDown(false);
          m_currentIndex = -1;
          emit visibilityToggled(false);
        }
        return;
    }
    // Unselect previous tab
    if (m_currentIndex >= 0)
    {
        static_cast<PropTabButton *>(m_btnGroup->button(m_currentIndex))->setPersistentDown(false);
    }
    else
    {
        // Nothing was selected, show!
        emit visibilityToggled(true);
    }
    // Select the new button
    static_cast<PropTabButton *>(m_btnGroup->button(index))->setPersistentDown(true);
    m_currentIndex = index;
    // Emit the signal
    emit tabChanged(index);
}

#include "proptabbar.moc"
