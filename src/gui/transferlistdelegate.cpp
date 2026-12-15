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

#include <QIcon>
#ifdef Q_OS_MACOS
#include <QLocale>
#endif
#include <QModelIndex>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>

#include "base/preferences.h"
#include "base/unicodestrings.h"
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
    size.setHeight(std::max({64, m_nameColHeight, size.height()}));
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
    case TransferListModel::TR_NAME:
        {
            using namespace BitTorrent;

            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);

            const QStyle *style = option.widget ? option.widget->style() : nullptr;
            if (style)
                style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, painter, option.widget);

            const bool dark = MacOSStyle::isDarkMode();
            const QRect content = option.rect.adjusted(10, 7, -10, -7);

            const QString name = index.data(Qt::DisplayRole).toString();
            const auto torrentState = index.siblingAtColumn(TransferListModel::TR_STATUS).data(TransferListModel::UnderlyingDataRole).value<TorrentState>();
            const qreal rawProgress = index.siblingAtColumn(TransferListModel::TR_PROGRESS).data(TransferListModel::UnderlyingDataRole).toReal();
            const int progress = std::clamp(static_cast<int>(rawProgress), 0, 100);
            const QString progressStr = index.siblingAtColumn(TransferListModel::TR_PROGRESS).data(Qt::DisplayRole).toString();

            const QAbstractItemModel *model = index.model();
            const QString seedsHdr = model ? model->headerData(TransferListModel::TR_SEEDS, Qt::Horizontal, Qt::DisplayRole).toString() : QString();
            const QString peersHdr = model ? model->headerData(TransferListModel::TR_PEERS, Qt::Horizontal, Qt::DisplayRole).toString() : QString();
            const QString ratioHdr = model ? model->headerData(TransferListModel::TR_RATIO, Qt::Horizontal, Qt::DisplayRole).toString() : QString();
            const QString etaHdr = model ? model->headerData(TransferListModel::TR_ETA, Qt::Horizontal, Qt::DisplayRole).toString() : QString();

            const QString completedStr = index.siblingAtColumn(TransferListModel::TR_COMPLETED).data(Qt::DisplayRole).toString();
            const QString sizeStr = index.siblingAtColumn(TransferListModel::TR_SIZE).data(Qt::DisplayRole).toString();
            const QString seedsStr = index.siblingAtColumn(TransferListModel::TR_SEEDS).data(Qt::DisplayRole).toString();
            const QString peersStr = index.siblingAtColumn(TransferListModel::TR_PEERS).data(Qt::DisplayRole).toString();
            const QString dlSpeedStr = index.siblingAtColumn(TransferListModel::TR_DLSPEED).data(Qt::DisplayRole).toString();
            const QString upSpeedStr = index.siblingAtColumn(TransferListModel::TR_UPSPEED).data(Qt::DisplayRole).toString();
            const QString ratioStr = index.siblingAtColumn(TransferListModel::TR_RATIO).data(Qt::DisplayRole).toString();
            const QString etaStr = index.siblingAtColumn(TransferListModel::TR_ETA).data(Qt::DisplayRole).toString();

            const bool isStoppedOrError = (torrentState == TorrentState::StoppedDownloading)
                || (torrentState == TorrentState::Error)
                || (torrentState == TorrentState::MissingFiles)
                || (torrentState == TorrentState::Unknown);
            const bool isCompleted = (rawProgress >= 99.999)
                || (torrentState == TorrentState::Uploading)
                || (torrentState == TorrentState::ForcedUploading)
                || (torrentState == TorrentState::StalledUploading)
                || (torrentState == TorrentState::StoppedUploading)
                || (torrentState == TorrentState::QueuedUploading);

            const QColor primaryText = dark ? QColor(255, 255, 255) : QColor(17, 17, 17);
            const QColor secondaryText = dark ? QColor(225, 230, 240, 195) : QColor(34, 38, 46, 185);
            const QColor blueColor = dark ? QColor(77, 163, 255) : QColor(27, 108, 229);
            const QColor barFillColor = isStoppedOrError
                ? (dark ? QColor(142, 142, 147, 170) : QColor(120, 124, 132, 180))
                : MacOSStyle::statusColor(torrentState);
            const QColor barTrackColor = dark ? QColor(255, 255, 255, 34) : QColor(27, 108, 229, 26);

            // 1) Top line: Title on left, Downloaded/Completed / Total Size · % on right
            const QString localeStr = Preferences::instance()->getLocale();
            const QLocale locale = localeStr.isEmpty() ? QLocale::system() : QLocale(localeStr);
            const QString completedLabel = (locale.language() == QLocale::Thai)
                ? u"ดาวน์โหลดสำเร็จ"_s
                : tr("Completed");
            const QString downloadedPart = isCompleted
                ? completedLabel
                : (completedStr.isEmpty() ? u"0 B"_s : completedStr);
            const QString sizeProgress = sizeStr.isEmpty()
                ? downloadedPart
                : u"%1 / %2  ·  %3"_s.arg(downloadedPart, sizeStr, progressStr);
            const QString &topRightText = sizeProgress;
            QFont pctFont = MacOSStyle::tabularNumbersFont(option.font);
            pctFont.setPointSizeF(11.5);
            pctFont.setWeight(QFont::DemiBold);
            const QFontMetrics pctFm {pctFont};
            const int pctWidth = std::max(60, pctFm.horizontalAdvance(topRightText) + 8);

            const QRect pctRect {content.right() - pctWidth, content.top(), pctWidth, 18};
            painter->setFont(pctFont);
            painter->setPen(isStoppedOrError ? primaryText : blueColor);
            painter->drawText(pctRect, Qt::AlignRight | Qt::AlignVCenter, topRightText);

            QFont titleFont = option.font;
            titleFont.setPointSizeF(12.5);
            titleFont.setWeight(QFont::DemiBold);
            painter->setFont(titleFont);
            painter->setPen(primaryText);
            const QRect titleRect {content.left(), content.top(), std::max(0, content.width() - pctWidth - 8), 18};
            const QString elidedName = painter->fontMetrics().elidedText(name, Qt::ElideRight, titleRect.width());
            painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, elidedName);

            // 2) Middle line: Capsule Progress Bar (Transmission-style)
            const int barHeight = 7;
            const int barY = content.top() + 21;
            const QRectF trackRect {static_cast<qreal>(content.left()), static_cast<qreal>(barY)
                , static_cast<qreal>(std::max(16, content.width())), static_cast<qreal>(barHeight)};

            painter->setPen(Qt::NoPen);
            painter->setBrush(barTrackColor);
            painter->drawRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);

            if (progress > 0)
            {
                const qreal fillW = std::clamp((trackRect.width() * progress) / 100.0
                    , static_cast<qreal>(barHeight), trackRect.width());
                QPainterPath clipPath;
                clipPath.addRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);
                painter->save();
                painter->setClipPath(clipPath);
                painter->setBrush(barFillColor);
                painter->drawRoundedRect(QRectF(trackRect.left(), trackRect.top(), fillW, trackRect.height())
                    , barHeight / 2.0, barHeight / 2.0);
                painter->restore();
            }

            // 3) Bottom line: Speed (DL/UL), Seeds, Peers, Ratio, ETA
            const QStringList detailParts {
                u"↓ %1"_s.arg(dlSpeedStr.isEmpty() ? u"—"_s : dlSpeedStr),
                u"↑ %1"_s.arg(upSpeedStr.isEmpty() ? u"—"_s : upSpeedStr),
                u"%1: %2"_s.arg(seedsHdr, seedsStr.isEmpty() ? u"0 (0)"_s : seedsStr),
                u"%1: %2"_s.arg(peersHdr, peersStr.isEmpty() ? u"0 (0)"_s : peersStr),
                u"%1: %2"_s.arg(ratioHdr, ratioStr.isEmpty() ? u"0.00"_s : ratioStr),
                u"%1: %2"_s.arg(etaHdr, etaStr.isEmpty() ? C_INFINITY : etaStr)
            };
            const QString detailsLine = detailParts.join(u"   •   "_s);

            QFont subFont = MacOSStyle::tabularNumbersFont(option.font);
            subFont.setPointSizeF(10.5);
            painter->setFont(subFont);
            painter->setPen(secondaryText);

            const QRect subRect {content.left(), content.top() + 32, std::max(0, content.width()), 17};
            const QString elidedSub = painter->fontMetrics().elidedText(detailsLine, Qt::ElideRight, subRect.width());
            painter->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter, elidedSub);

            painter->restore();
        }
        break;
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
            const QVariant iconVar = index.data(Qt::DecorationRole);
            const QIcon stateIcon = iconVar.canConvert<QIcon>() ? qvariant_cast<QIcon>(iconVar) : QIcon();
            const QColor pillSignalColor = MacOSStyle::signalColor(torrentState);
            const bool dark = MacOSStyle::isDarkMode();

            QFont badgeFont = option.font;
            badgeFont.setPointSizeF(11.0);
            badgeFont.setWeight(QFont::Medium);
            painter->setFont(badgeFont);

            const QFontMetrics fm {badgeFont};
            const int availWidth = std::max(0, option.rect.width() - 14);
            const int iconSize = stateIcon.isNull() ? 0 : 16;
            const int innerPadLeft = 8;
            const int innerPadRight = 10;
            const int iconGap = (iconSize > 0) ? 6 : 0;
            const int maxTextWidth = std::max(0, availWidth - innerPadLeft - iconSize - iconGap - innerPadRight);
            const QString elidedText = fm.elidedText(statusText, Qt::ElideRight, maxTextWidth);
            const int textWidth = fm.horizontalAdvance(elidedText);

            const int pillWidth = std::min(availWidth, innerPadLeft + iconSize + iconGap + textWidth + innerPadRight);
            const int pillHeight = 24;
            const int pillY = option.rect.top() + (option.rect.height() - pillHeight) / 2;
            const QRectF pillRect {static_cast<qreal>(option.rect.left() + 7), static_cast<qreal>(pillY)
                , static_cast<qreal>(pillWidth), static_cast<qreal>(pillHeight)};

            QColor pillBg = pillSignalColor;
            pillBg.setAlpha(dark ? 44 : 24);
            QColor pillBorder = pillSignalColor;
            pillBorder.setAlpha(dark ? 110 : 72);
            const QColor textColor = dark ? QColor(255, 255, 255) : QColor(17, 17, 17);

            if (pillWidth > 18)
            {
                painter->setPen(QPen(pillBorder, 1.0));
                painter->setBrush(pillBg);
                painter->drawRoundedRect(pillRect, pillHeight / 2.0, pillHeight / 2.0);

                if (iconSize > 0)
                {
                    const QRect iconRect {
                        static_cast<int>(pillRect.left()) + innerPadLeft,
                        static_cast<int>(pillRect.top()) + (pillHeight - iconSize) / 2,
                        iconSize,
                        iconSize
                    };
                    stateIcon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal);
                }

                painter->setPen(textColor);
                const QRectF textRect {pillRect.left() + innerPadLeft + iconSize + iconGap, pillRect.top()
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
