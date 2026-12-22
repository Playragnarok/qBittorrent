/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2026  Vladimir Golovnev <glassez@yandex.ru>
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

#include "macosstyle.h"

#include <algorithm>
#include <cmath>

#include <QApplication>
#include <QDialog>
#include <QHeaderView>
#include <QIconEngine>
#include <QImage>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QRegularExpression>
#include <QStatusBar>
#include <QStyledItemDelegate>
#include <QSvgRenderer>
#include <QTabBar>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeView>
#include <QWidget>

#include "base/global.h"
#ifdef Q_OS_MACOS
#include "macutilities.h"
#endif

using namespace Qt::Literals::StringLiterals;

namespace
{
    QString rgbaString(const QColor &color)
    {
        return u"rgba(%1, %2, %3, %4)"_s.arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
    }

    class TemplateIconEngine final : public QIconEngine
    {
    public:
        explicit TemplateIconEngine(const QString &svgPath)
            : m_svgPath {svgPath}
        {
        }

        void paint(QPainter *painter, const QRect &rect, const QIcon::Mode mode, const QIcon::State state) override
        {
            if (rect.isEmpty())
                return;

            const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : qApp->devicePixelRatio();
            const QPixmap pm = scaledPixmap(rect.size(), mode, state, dpr);
            painter->drawPixmap(rect, pm);
        }

        QPixmap pixmap(const QSize &size, const QIcon::Mode mode, const QIcon::State state) override
        {
            return scaledPixmap(size, mode, state, qApp->devicePixelRatio());
        }

        QPixmap scaledPixmap(const QSize &size, const QIcon::Mode mode, [[maybe_unused]] const QIcon::State state, const qreal scale) override
        {
            const QSize logicalSize = size.isValid() ? size : QSize(24, 24);
            const qreal effectiveScale = std::max<qreal>(scale, 1.0);
            const QSize pixelSize {
                std::max(1, static_cast<int>(std::lround(logicalSize.width() * effectiveScale))),
                std::max(1, static_cast<int>(std::lround(logicalSize.height() * effectiveScale)))
            };

            QImage img {pixelSize, QImage::Format_ARGB32_Premultiplied};
            img.fill(Qt::transparent);

            QSvgRenderer renderer {m_svgPath};
            if (renderer.isValid())
            {
                QPainter p {&img};
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setRenderHint(QPainter::SmoothPixmapTransform, true);
                renderer.render(&p, QRectF(QPointF(0, 0), QSizeF(pixelSize)));
                p.setCompositionMode(QPainter::CompositionMode_SourceIn);
                p.fillRect(img.rect(), tintColorForMode(mode));
            }

            QPixmap pm = QPixmap::fromImage(img);
            pm.setDevicePixelRatio(effectiveScale);
            return pm;
        }

        QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override
        {
            return size;
        }

        QIconEngine *clone() const override
        {
            return new TemplateIconEngine(m_svgPath);
        }

    private:
        static QColor tintColorForMode(const QIcon::Mode mode)
        {
            const bool dark = MacOSStyle::isDarkMode();
            switch (mode)
            {
            case QIcon::Selected:
                return Qt::white;
            case QIcon::Disabled:
                return dark ? QColor(255, 255, 255, 72) : QColor(0, 0, 0, 68);
            case QIcon::Active:
                return dark ? QColor(255, 255, 255, 245) : QColor(29, 29, 31, 240);
            case QIcon::Normal:
            default:
                return dark ? QColor(235, 235, 245, 215) : QColor(29, 29, 31, 210);
            }
        }

        QString m_svgPath;
    };

    class SidebarItemDelegate final : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
        {
            QSize s = QStyledItemDelegate::sizeHint(option, index);
            s.setHeight(std::max(s.height(), 28));
            return s;
        }

        void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);

            const bool selected = option.state.testFlag(QStyle::State_Selected);
            const bool hovered = option.state.testFlag(QStyle::State_MouseOver);
            const bool active = option.widget
                ? option.widget->isActiveWindow()
                : option.state.testFlag(QStyle::State_Active);
            const bool dark = MacOSStyle::isDarkMode();

            const QRect pillRect = option.rect.adjusted(6, 1, -6, -1);

            if (selected)
            {
                QColor selColor = MacOSStyle::accentColor();
                if (!active)
                {
                    selColor = dark ? QColor(255, 255, 255, 34) : QColor(0, 0, 0, 22);
                }
                painter->setPen(Qt::NoPen);
                painter->setBrush(selColor);
                painter->drawRoundedRect(pillRect, 6, 6);
            }
            else if (hovered)
            {
                painter->setPen(Qt::NoPen);
                painter->setBrush(dark ? QColor(255, 255, 255, 16) : QColor(0, 0, 0, 12));
                painter->drawRoundedRect(pillRect, 6, 6);
            }

            int xLeft = pillRect.left() + 8;

            const QVariant iconVar = index.data(Qt::DecorationRole);
            if (iconVar.canConvert<QIcon>())
            {
                const QIcon icon = qvariant_cast<QIcon>(iconVar);
                if (!icon.isNull())
                {
                    const int iconSize = 16;
                    const QRect iconRect {xLeft, pillRect.top() + (pillRect.height() - iconSize) / 2, iconSize, iconSize};
                    const QIcon::Mode iconMode = (selected && active) ? QIcon::Selected : QIcon::Normal;
                    icon.paint(painter, iconRect, Qt::AlignCenter, iconMode);
                    xLeft += iconSize + 8;
                }
            }

            QString labelText = index.data(Qt::DisplayRole).toString();
            QString countText;

            static const QRegularExpression countRegex {uR"(^(.*)\s+\((\d+)\)$)"_s};
            if (const QRegularExpressionMatch match = countRegex.match(labelText); match.hasMatch())
            {
                labelText = match.captured(1);
                countText = match.captured(2);
            }

            int xRight = pillRect.right() - 8;
            const bool whiteOnAccent = selected && active;

            if (!countText.isEmpty())
            {
                const QFont badgeFont = MacOSStyle::tabularNumbersFont([&]()
                {
                    QFont f = option.font;
                    f.setPointSizeF(std::max(10.0, f.pointSizeF() - 1.5));
                    f.setWeight(QFont::Medium);
                    return f;
                }());

                const QFontMetrics badgeFm {badgeFont};
                const int textW = badgeFm.horizontalAdvance(countText);
                const int badgeW = std::max(20, textW + 10);
                const int badgeH = 17;
                const QRect badgeRect {xRight - badgeW, pillRect.top() + (pillRect.height() - badgeH) / 2, badgeW, badgeH};

                painter->setPen(Qt::NoPen);
                if (whiteOnAccent)
                    painter->setBrush(QColor(255, 255, 255, 52));
                else
                    painter->setBrush(dark ? QColor(255, 255, 255, 22) : QColor(0, 0, 0, 14));
                painter->drawRoundedRect(badgeRect, badgeH / 2.0, badgeH / 2.0);

                painter->setFont(badgeFont);
                painter->setPen(whiteOnAccent ? Qt::white : MacOSStyle::secondaryTextColor());
                painter->drawText(badgeRect, Qt::AlignCenter, countText);

                xRight = badgeRect.left() - 6;
            }

            QFont labelFont = option.font;
            if (selected)
                labelFont.setWeight(QFont::Medium);
            painter->setFont(labelFont);
            painter->setPen(whiteOnAccent ? Qt::white : option.palette.color(QPalette::Text));

            const QRect textRect {xLeft, pillRect.top(), std::max(0, xRight - xLeft), pillRect.height()};
            const QString elided = painter->fontMetrics().elidedText(labelText, Qt::ElideRight, textRect.width());
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elided);

            painter->restore();
        }
    };
}

namespace MacOSStyle
{
    bool isDarkMode()
    {
        const QPalette pal = qApp->palette();
        return (pal.color(QPalette::Active, QPalette::Window).lightness() < 127)
            || (pal.color(QPalette::Active, QPalette::Base).lightness() < 127);
    }

    QColor accentColor()
    {
#ifdef Q_OS_MACOS
        const QColor sysAccent = MacUtils::systemAccentColor();
        return sysAccent.isValid() ? sysAccent : QColor(0, 122, 255);
#else
        const QColor sysAccent = qApp->palette().color(QPalette::Active, QPalette::Accent);
        return (sysAccent.isValid() && (sysAccent.alpha() > 0)) ? sysAccent : QColor(0, 122, 255);
#endif
    }

    QColor hairlineColor()
    {
        return isDarkMode() ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 22);
    }

    QColor secondaryTextColor()
    {
        return isDarkMode() ? QColor(235, 235, 245, 150) : QColor(60, 60, 67, 153);
    }

    QColor cardBackgroundColor()
    {
        return isDarkMode() ? QColor(255, 255, 255, 14) : QColor(248, 248, 250, 235);
    }

    QColor cardBorderColor()
    {
        return isDarkMode() ? QColor(255, 255, 255, 26) : QColor(0, 0, 0, 24);
    }

    QColor pillTrackColor()
    {
        return isDarkMode() ? QColor(255, 255, 255, 20) : QColor(0, 0, 0, 14);
    }

    QColor sidebarSelectionColor()
    {
        QColor accent = accentColor();
        accent.setAlpha(isDarkMode() ? 70 : 42);
        return accent;
    }

    QColor statusColor(const BitTorrent::TorrentState state)
    {
        const bool dark = isDarkMode();
        switch (state)
        {
        case BitTorrent::TorrentState::Downloading:
        case BitTorrent::TorrentState::DownloadingMetadata:
        case BitTorrent::TorrentState::ForcedDownloading:
        case BitTorrent::TorrentState::ForcedDownloadingMetadata:
            return dark ? QColor(77, 163, 255) : QColor(27, 108, 229);

        case BitTorrent::TorrentState::StalledDownloading:
            return dark ? QColor(110, 179, 255) : QColor(59, 125, 221);

        case BitTorrent::TorrentState::Uploading:
        case BitTorrent::TorrentState::ForcedUploading:
        case BitTorrent::TorrentState::StalledUploading:
            return dark ? QColor(116, 185, 255) : QColor(19, 79, 168);

        case BitTorrent::TorrentState::QueuedDownloading:
        case BitTorrent::TorrentState::QueuedUploading:
        case BitTorrent::TorrentState::CheckingDownloading:
        case BitTorrent::TorrentState::CheckingUploading:
        case BitTorrent::TorrentState::CheckingResumeData:
        case BitTorrent::TorrentState::Moving:
            return dark ? QColor(156, 198, 245) : QColor(43, 76, 126);

        case BitTorrent::TorrentState::StoppedUploading:
        case BitTorrent::TorrentState::StoppedDownloading:
        case BitTorrent::TorrentState::Unknown:
            return dark ? QColor(229, 229, 234) : QColor(28, 28, 30);

        case BitTorrent::TorrentState::MissingFiles:
        case BitTorrent::TorrentState::Error:
            return dark ? QColor(255, 255, 255) : QColor(17, 17, 17);
        }

        return dark ? QColor(255, 255, 255) : QColor(17, 17, 17);
    }

    QColor signalColor(const BitTorrent::TorrentState state)
    {
        switch (state)
        {
        case BitTorrent::TorrentState::Downloading:
        case BitTorrent::TorrentState::DownloadingMetadata:
        case BitTorrent::TorrentState::ForcedDownloading:
        case BitTorrent::TorrentState::ForcedDownloadingMetadata:
            return QColor(0, 122, 255);

        case BitTorrent::TorrentState::StalledDownloading:
            return QColor(50, 173, 230);

        case BitTorrent::TorrentState::Uploading:
        case BitTorrent::TorrentState::ForcedUploading:
        case BitTorrent::TorrentState::StalledUploading:
            return QColor(40, 205, 65);

        case BitTorrent::TorrentState::QueuedDownloading:
        case BitTorrent::TorrentState::QueuedUploading:
            return QColor(255, 159, 10);

        case BitTorrent::TorrentState::CheckingDownloading:
        case BitTorrent::TorrentState::CheckingUploading:
        case BitTorrent::TorrentState::CheckingResumeData:
        case BitTorrent::TorrentState::Moving:
            return QColor(88, 86, 214);

        case BitTorrent::TorrentState::MissingFiles:
        case BitTorrent::TorrentState::Error:
            return QColor(255, 59, 48);

        case BitTorrent::TorrentState::StoppedUploading:
        case BitTorrent::TorrentState::StoppedDownloading:
        case BitTorrent::TorrentState::Unknown:
        default:
            return QColor(142, 142, 147);
        }
    }

    QFont tabularNumbersFont(const QFont &baseFont)
    {
        QFont f {baseFont};
        f.setFeature(QFont::Tag("tnum"), 1);
        return f;
    }

    QIcon createTemplateIcon(const QString &svgResourcePath)
    {
        return QIcon(new TemplateIconEngine(svgResourcePath));
    }

    QStyledItemDelegate *createSidebarDelegate(QObject *parent)
    {
        return new SidebarItemDelegate(parent);
    }

    void polishToolBar(QToolBar *toolBar)
    {
        if (!toolBar)
            return;

        const bool dark = isDarkMode();
        const QString hoverBg = dark ? u"rgba(255, 255, 255, 24)"_s : u"rgba(0, 0, 0, 15)"_s;
        const QString checkedBg = rgbaString([&]()
        {
            QColor c = accentColor();
            c.setAlpha(dark ? 75 : 42);
            return c;
        }());
        const QString checkedBorder = rgbaString([&]()
        {
            QColor c = accentColor();
            c.setAlpha(dark ? 150 : 120);
            return c;
        }());

        if (QLayout *layout = toolBar->layout())
            layout->setContentsMargins(6, 1, 6, 1);
        toolBar->setContentsMargins(0, 0, 0, 0);
        toolBar->setFixedHeight(44);
        toolBar->setIconSize(QSize(24, 24));
        toolBar->setStyleSheet(uR"(
            QToolBar {
                spacing: 5px;
                padding: 2px 8px;
                border: none;
            }
            QToolBar > QToolButton {
                border: 1px solid transparent;
                border-radius: 7px;
                padding: 3px 6px;
                min-width: 28px;
                min-height: 24px;
                margin: 0px 1px;
                background: transparent;
            }
            QToolBar > QToolButton:hover {
                background-color: %1;
            }
            QToolBar > QToolButton:pressed {
                background-color: %1;
            }
            QToolBar > QToolButton:checked {
                background-color: %2;
                border: 1px solid %3;
            }
        )"_s.arg(hoverBg, checkedBg, checkedBorder));
    }

    void polishTabWidget(QTabWidget *tabWidget)
    {
        if (!tabWidget)
            return;

        const bool dark = isDarkMode();
        const QString trackBg = rgbaString(pillTrackColor());
        const QString activeBg = dark ? u"rgba(255, 255, 255, 38)"_s : u"rgba(255, 255, 255, 245)"_s;
        const QString activeBorder = dark ? u"rgba(255, 255, 255, 28)"_s : u"rgba(0, 0, 0, 22)"_s;
        const QString text = dark ? u"#F5F5F7"_s : u"#1D1D1F"_s;
        const QString mutedText = rgbaString(secondaryTextColor());

        tabWidget->setDocumentMode(true);
        tabWidget->setContentsMargins(0, 0, 0, 0);

        if (QTabBar *bar = tabWidget->tabBar())
        {
            bar->setExpanding(false);
            bar->setDrawBase(false);
            tabWidget->setStyleSheet(uR"(
                QTabWidget::pane {
                    border: none;
                    margin: 0px;
                    padding: 0px;
                }
            )"_s);
            bar->setStyleSheet(uR"(
                QTabBar {
                    background-color: %1;
                    border-radius: 8px;
                    padding: 3px;
                    margin-bottom: 0px;
                }
                QTabBar::tab {
                    background: transparent;
                    border: 1px solid transparent;
                    border-radius: 6px;
                    padding: 4px 14px;
                    color: %2;
                    font-size: 12px;
                    font-weight: 500;
                    min-height: 18px;
                }
                QTabBar::tab:hover:!selected {
                    color: %3;
                }
                QTabBar::tab:selected {
                    background-color: %4;
                    border: 1px solid %5;
                    color: %3;
                    font-weight: 600;
                }
            )"_s.arg(trackBg, mutedText, text, activeBg, activeBorder));
        }
    }

    void polishSearchEdit(QLineEdit *edit)
    {
        if (!edit)
            return;

        const bool dark = isDarkMode();
        const QString bg = dark ? u"rgba(255, 255, 255, 22)"_s : u"rgba(0, 0, 0, 13)"_s;
        const QString border = dark ? u"rgba(255, 255, 255, 32)"_s : u"rgba(0, 0, 0, 24)"_s;
        const QString focusBorder = rgbaString(accentColor());
        const QString text = dark ? u"#F5F5F7"_s : u"#1D1D1F"_s;

        edit->setFixedHeight(26);
        edit->setStyleSheet(uR"(
            QLineEdit {
                background-color: %1;
                border: 1px solid %2;
                border-radius: 7px;
                padding: 2px 8px;
                color: %3;
                selection-background-color: %4;
            }
            QLineEdit:focus {
                border: 1.5px solid %4;
                background-color: %5;
            }
            QLineEdit QToolButton {
                border: none;
                padding: 0px;
                margin: 0px;
                min-width: 16px;
                min-height: 16px;
                background: transparent;
            }
        )"_s.arg(bg, border, text, focusBorder
            , dark ? u"rgba(255, 255, 255, 30)"_s : u"rgba(255, 255, 255, 235)"_s));
    }

    void polishSidebar(QWidget *sidebar, QWidget *scrollContent)
    {
        if (!sidebar)
            return;

#ifdef Q_OS_MACOS
        MacUtils::applySidebarVibrancy(sidebar, scrollContent);
#else
        Q_UNUSED(scrollContent);
#endif

        const bool dark = isDarkMode();
        const QString border = rgbaString(hairlineColor());
        const QString scrollbarHandle = dark ? u"rgba(255, 255, 255, 55)"_s : u"rgba(0, 0, 0, 45)"_s;
#ifdef Q_OS_MACOS
        const QString sidebarBg = u"transparent"_s;
#else
        const QString sidebarBg = dark ? u"rgba(28, 30, 36, 255)"_s : u"rgba(242, 242, 247, 255)"_s;
#endif

        sidebar->setStyleSheet(uR"(
            QScrollArea, QScrollArea > QWidget > QWidget {
                background: transparent;
            }
            QListWidget, QTreeView {
                background: transparent;
                border: none;
                outline: none;
            }
            QScrollBar:vertical {
                background: transparent;
                width: 6px;
                margin: 4px 2px;
            }
            QScrollBar::handle:vertical {
                background: %1;
                border-radius: 3px;
                min-height: 24px;
            }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
                background: transparent;
                height: 0px;
            }
            TransferListFiltersWidget {
                background-color: %3;
                border-right: 1px solid %2;
            }
        )"_s.arg(scrollbarHandle, border, sidebarBg));
    }

    void polishTransferList(QTreeView *view)
    {
        if (!view)
            return;

        const bool dark = isDarkMode();
        const QString border = rgbaString(hairlineColor());
        const QString headerBg = dark ? u"rgba(24, 27, 34, 255)"_s : u"rgba(244, 247, 252, 255)"_s;
        const QString viewBg = dark ? u"#14161A"_s : u"#FFFFFF"_s;
        const QString altBg = dark ? u"#1B1E24"_s : u"#F5F8FD"_s;
        const QString text = dark ? u"#FFFFFF"_s : u"#111111"_s;
        const QString selBg = dark ? u"rgba(77, 163, 255, 58)"_s : u"rgba(27, 108, 229, 34)"_s;
        const QString selInactiveBg = dark ? u"rgba(77, 163, 255, 32)"_s : u"rgba(27, 108, 229, 20)"_s;
        const QString scrollHandle = dark ? u"rgba(255, 255, 255, 65)"_s : u"rgba(0, 0, 0, 52)"_s;

        view->setFrameShape(QFrame::NoFrame);
        view->setIndentation(0);
        if (QHeaderView *hdr = view->header())
        {
            hdr->setFixedHeight(26);
            hdr->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        }

        view->setStyleSheet(uR"(
            QTreeView {
                background-color: %1;
                alternate-background-color: %2;
                color: %3;
                border: none;
                outline: none;
                show-decoration-selected: 1;
                selection-background-color: %4;
                selection-color: %3;
            }
            QTreeView::item {
                color: %3;
            }
            QTreeView::item:selected {
                background-color: %4;
                color: %3;
            }
            QTreeView::item:selected:!active {
                background-color: %5;
                color: %3;
            }
            QHeaderView::section {
                background-color: %6;
                color: %3;
                border: none;
                border-bottom: 1px solid %7;
                border-right: 1px solid %7;
                padding: 3px 8px;
                font-weight: 600;
                font-size: 11px;
            }
            QHeaderView::section:last {
                border-right: none;
            }
            QScrollBar:horizontal {
                background: transparent;
                height: 8px;
                margin: 1px 4px;
            }
            QScrollBar:vertical {
                background: transparent;
                width: 8px;
                margin: 4px 1px;
            }
            QScrollBar::handle:horizontal {
                background: %8;
                border-radius: 3px;
                min-width: 28px;
            }
            QScrollBar::handle:vertical {
                background: %8;
                border-radius: 3px;
                min-height: 28px;
            }
            QScrollBar::add-line, QScrollBar::sub-line,
            QScrollBar::add-page, QScrollBar::sub-page {
                background: transparent;
                width: 0px;
                height: 0px;
            }
        )"_s.arg(viewBg, altBg, text, selBg, selInactiveBg, headerBg, border, scrollHandle));
    }

    void polishPropTabBarContainer(QWidget *container)
    {
        if (!container)
            return;

        const bool dark = isDarkMode();
        const QString border = rgbaString(hairlineColor());
        const QString barBg = dark ? u"rgba(36, 36, 38, 240)"_s : u"rgba(246, 246, 248, 255)"_s;
        const QString hoverBg = dark ? u"rgba(255, 255, 255, 18)"_s : u"rgba(0, 0, 0, 12)"_s;
        const QString activeBg = dark ? u"rgba(255, 255, 255, 36)"_s : u"rgba(255, 255, 255, 245)"_s;
        const QString activeBorder = dark ? u"rgba(255, 255, 255, 30)"_s : u"rgba(0, 0, 0, 24)"_s;
        const QString text = dark ? u"#F5F5F7"_s : u"#1D1D1F"_s;
        const QString muted = rgbaString(secondaryTextColor());

        container->setStyleSheet(uR"(
            QWidget#propTabBarContainer {
                background-color: %1;
                border-top: 1px solid %2;
                border-bottom: 1px solid %2;
            }
            QWidget#propTabBarContainer QPushButton {
                background: transparent;
                border: 1px solid transparent;
                border-radius: 6px;
                padding: 3px 10px;
                color: %3;
                font-size: 11.5px;
                font-weight: 500;
                min-height: 20px;
            }
            QWidget#propTabBarContainer QPushButton:hover:!checked {
                background-color: %4;
                color: %5;
            }
            QWidget#propTabBarContainer QPushButton:checked {
                background-color: %6;
                border: 1px solid %7;
                color: %5;
                font-weight: 600;
            }
        )"_s.arg(barBg, border, muted, hoverBg, text, activeBg, activeBorder));
    }

    void polishStatusBar(QStatusBar *statusBar)
    {
        if (!statusBar)
            return;

        const bool dark = isDarkMode();
        const QString border = rgbaString(hairlineColor());
        const QString bg = dark ? u"#181B22"_s : u"#F4F7FC"_s;
        const QString text = dark ? u"#FFFFFF"_s : u"#111111"_s;

        statusBar->setFixedHeight(26);
        statusBar->setFont(tabularNumbersFont(statusBar->font()));
        statusBar->setStyleSheet(uR"(
            QStatusBar {
                background-color: %1;
                border-top: 1px solid %2;
                color: %3;
                font-size: 11px;
                padding-left: 8px;
                padding-right: 8px;
            }
            QStatusBar::item {
                border: none;
            }
            QStatusBar QLabel {
                color: %3;
                font-size: 11px;
            }
            QStatusBar QPushButton {
                border: none;
                background: transparent;
                border-radius: 5px;
                padding: 2px 6px;
                color: %3;
                font-size: 11px;
            }
            QStatusBar QPushButton:hover {
                background-color: %4;
            }
        )"_s.arg(bg, border, text, rgbaString(pillTrackColor())));
    }

    void polishDialogCards(QWidget *root)
    {
        if (!root)
            return;

        const bool dark = isDarkMode();
        const QString cardBg = rgbaString(cardBackgroundColor());
        const QString cardBorder = rgbaString(cardBorderColor());
        const QString titleColor = dark ? u"#F5F5F7"_s : u"#1D1D1F"_s;

        root->setStyleSheet(uR"(
            QGroupBox {
                background-color: %1;
                border: 1px solid %2;
                border-radius: 9px;
                margin-top: 22px;
                padding: 12px 12px 10px 12px;
                font-weight: 600;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                subcontrol-position: top left;
                left: 6px;
                top: 2px;
                padding: 0 2px;
                color: %3;
                font-size: 12px;
                font-weight: 600;
            }
            QGroupBox::indicator {
                width: 14px;
                height: 14px;
            }
        )"_s.arg(cardBg, cardBorder, titleColor));
    }

    void polishPreferencesDialog(QDialog *dialog, QListWidget *sidebar, QWidget *contentRoot)
    {
#ifdef Q_OS_MACOS
        if (dialog)
            MacUtils::configureDialogWindow(dialog);
#else
        Q_UNUSED(dialog);
#endif

        if (sidebar)
        {
            const bool dark = isDarkMode();
            const QString border = rgbaString(hairlineColor());
            const QString sidebarBg = dark ? u"rgba(36, 36, 38, 255)"_s : u"rgba(242, 242, 247, 255)"_s;
            const QString hoverBg = dark ? u"rgba(255, 255, 255, 16)"_s : u"rgba(0, 0, 0, 10)"_s;
            const QString selBg = rgbaString(accentColor());
            const QString text = dark ? u"#E5E5EA"_s : u"#1D1D1F"_s;

            sidebar->setViewMode(QListView::ListMode);
            sidebar->setFlow(QListView::TopToBottom);
            sidebar->setWrapping(false);
            sidebar->setIconSize(QSize(18, 18));
            sidebar->setSpacing(2);
            sidebar->setFixedWidth(180);
#ifdef Q_OS_MACOS
            sidebar->setAttribute(Qt::WA_MacShowFocusRect, false);
#endif
            sidebar->setFrameShape(QFrame::NoFrame);

            sidebar->setStyleSheet(uR"(
                QListWidget {
                    background-color: %1;
                    border: none;
                    border-right: 1px solid %2;
                    padding: 8px 6px;
                    outline: none;
                    color: %3;
                }
                QListWidget::item {
                    border-radius: 6px;
                    padding: 6px 10px;
                    margin: 1px 0px;
                    color: %3;
                }
                QListWidget::item:hover:!selected {
                    background-color: %4;
                }
                QListWidget::item:selected {
                    background-color: %5;
                    color: #FFFFFF;
                    font-weight: 500;
                }
            )"_s.arg(sidebarBg, border, text, hoverBg, selBg));
        }

        if (contentRoot)
            polishDialogCards(contentRoot);
    }

    void polishAboutDialog(QDialog *dialog)
    {
        if (!dialog)
            return;

#ifdef Q_OS_MACOS
        MacUtils::configureDialogWindow(dialog);
#endif
        polishDialogCards(dialog);
    }
}
