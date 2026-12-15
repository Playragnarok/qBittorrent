/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2025  Vladimir Golovnev <glassez@yandex.ru>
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

#include "transferlistdelegate.h"

#include <algorithm>

#include <QModelIndex>
#include <QPainter>
#include <QStyle>

#include "base/preferences.h"
#include "transferlistmodel.h"

#ifdef Q_OS_MACOS
#include "macosstyle.h"
#endif

TransferListDelegate::TransferListDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize TransferListDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Reimplementing sizeHint() because the 'name' column contains text+icon.
    // When that WHOLE column goes out of view(eg user scrolls horizontally)
    // the rows shrink if the text's height is smaller than the icon's height.
    // This happens because icon from the 'name' column is no longer drawn.

    if (m_nameColHeight == -1)
    {
        const QModelIndex nameColumn = index.sibling(index.row(), TransferListModel::TR_NAME);
        m_nameColHeight = QStyledItemDelegate::sizeHint(option, nameColumn).height();
    }

    QSize size = QStyledItemDelegate::sizeHint(option, index);
#ifdef Q_OS_MACOS
    size.setHeight(std::max({30, m_nameColHeight, size.height()}));
#else
    size.setHeight(std::max(m_nameColHeight, size.height()));
#endif
    return size;
}

void TransferListDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    switch (index.column())
    {
    case TransferListModel::TR_PROGRESS:
        {
            using namespace BitTorrent;

            const auto isEnableState = [](const TorrentState state) -> bool
            {
                switch (state)
                {
                case TorrentState::Error:
                case TorrentState::StoppedDownloading:
                case TorrentState::Unknown:
                    return false;
                default:
                    return true;
                }
            };

            const int progress = static_cast<int>(index.data(TransferListModel::UnderlyingDataRole).toReal());

            const QModelIndex statusIndex = index.siblingAtColumn(TransferListModel::TR_STATUS);
            const auto torrentState = statusIndex.data(TransferListModel::UnderlyingDataRole).value<TorrentState>();

            QStyleOptionViewItem customOption {option};
            customOption.state.setFlag(QStyle::State_Enabled, isEnableState(torrentState));

#ifdef Q_OS_MACOS
            const QColor color = Preferences::instance()->getProgressBarFollowsTextColor()
                ? index.data(Qt::ForegroundRole).value<QColor>()
                : MacOSStyle::statusColor(torrentState);
#else
            const QColor color = Preferences::instance()->getProgressBarFollowsTextColor() ? index.data(Qt::ForegroundRole).value<QColor>() : QColor();
#endif

            m_progressBarPainter.paint(painter, customOption, index.data().toString(), progress, color);
        }
        break;
#ifdef Q_OS_MACOS
    case TransferListModel::TR_STATUS:
        {
            using namespace BitTorrent;

            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);

            const QStyle *style = option.widget ? option.widget->style() : nullptr;
            if (style)
                style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, painter, option.widget);

            const auto torrentState = index.data(TransferListModel::UnderlyingDataRole).value<TorrentState>();
            const QString statusText = index.data(Qt::DisplayRole).toString();
            const QColor stateColor = MacOSStyle::statusColor(torrentState);
            const bool selected = option.state.testFlag(QStyle::State_Selected);
            const bool active = option.state.testFlag(QStyle::State_Active);
            const bool dark = MacOSStyle::isDarkMode();

            QFont badgeFont = option.font;
            badgeFont.setPointSizeF(std::max(10.5, badgeFont.pointSizeF() - 0.5));
            badgeFont.setWeight(QFont::Medium);
            painter->setFont(badgeFont);

            const QFontMetrics fm {badgeFont};
            const int availWidth = std::max(0, option.rect.width() - 12);
            const int dotSize = 6;
            const int innerPadLeft = 8;
            const int innerPadRight = 8;
            const int dotGap = 6;
            const int maxTextWidth = std::max(0, availWidth - innerPadLeft - dotSize - dotGap - innerPadRight);
            const QString elidedText = fm.elidedText(statusText, Qt::ElideRight, maxTextWidth);
            const int textWidth = fm.horizontalAdvance(elidedText);

            const int pillWidth = std::min(availWidth, innerPadLeft + dotSize + dotGap + textWidth + innerPadRight);
            const int pillHeight = 20;
            const int pillY = option.rect.top() + (option.rect.height() - pillHeight) / 2;
            const QRectF pillRect {static_cast<qreal>(option.rect.left() + 6), static_cast<qreal>(pillY)
                , static_cast<qreal>(pillWidth), static_cast<qreal>(pillHeight)};

            QColor pillBg;
            QColor dotColor;
            QColor textColor;
            if (selected && active)
            {
                pillBg = QColor(255, 255, 255, 44);
                dotColor = Qt::white;
                textColor = Qt::white;
            }
            else
            {
                pillBg = stateColor;
                pillBg.setAlpha(dark ? 42 : 28);
                dotColor = stateColor;
                textColor = dark ? stateColor.lighter(128) : stateColor.darker(125);
            }

            if (pillWidth > 16)
            {
                painter->setPen(Qt::NoPen);
                painter->setBrush(pillBg);
                painter->drawRoundedRect(pillRect, pillHeight / 2.0, pillHeight / 2.0);

                const qreal dotY = pillRect.top() + (pillRect.height() - dotSize) / 2.0;
                painter->setBrush(dotColor);
                painter->drawEllipse(QRectF(pillRect.left() + innerPadLeft, dotY, dotSize, dotSize));

                painter->setPen(textColor);
                const QRectF textRect {pillRect.left() + innerPadLeft + dotSize + dotGap, pillRect.top()
                    , static_cast<qreal>(std::max(0, textWidth)), pillRect.height()};
                painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elidedText);
            }

            painter->restore();
        }
        break;
#endif
    default:
        {
#ifdef Q_OS_MACOS
            QStyleOptionViewItem customOption {option};
            customOption.font = MacOSStyle::tabularNumbersFont(option.font);
            QStyledItemDelegate::paint(painter, customOption, index);
#else
            QStyledItemDelegate::paint(painter, option, index);
#endif
        }
        break;
    }
}
