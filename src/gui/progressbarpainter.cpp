/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2025  Vladimir Golovnev <glassez@yandex.ru>
 * Copyright (C) 2020  Prince Gupta <jagannatharjun11@gmail.com>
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

#include "progressbarpainter.h"

#include <algorithm>

#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStyleOptionProgressBar>
#include <QStyleOptionViewItem>

#ifdef Q_OS_WIN
#include <QProxyStyle>
#endif

#include "base/global.h"
#include "gui/uithememanager.h"

#ifdef Q_OS_MACOS
#include "gui/macosstyle.h"
#endif

ProgressBarPainter::ProgressBarPainter(QObject *parent)
    : QObject(parent)
{
#ifdef Q_OS_WIN
    auto *fusionStyle = new QProxyStyle(u"fusion"_s);
    fusionStyle->setParent(&m_dummyProgressBar);
    m_dummyProgressBar.setStyle(fusionStyle);
#endif

    applyUITheme();
    connect(UIThemeManager::instance(), &UIThemeManager::themeChanged, this, &ProgressBarPainter::applyUITheme);
}

void ProgressBarPainter::paint(QPainter *painter, const QStyleOptionViewItem &option, const QString &text, const int progress, const QColor &color) const
{
#ifdef Q_OS_MACOS
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QStyle *baseStyle = option.widget ? option.widget->style() : m_dummyProgressBar.style();
    baseStyle->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, painter, option.widget);

    const bool isEnabled = option.state.testFlag(QStyle::State_Enabled);
    const bool isSelected = option.state.testFlag(QStyle::State_Selected);
    const bool isActive = option.state.testFlag(QStyle::State_Active);
    const int clampedProgress = std::clamp(progress, 0, 100);

    QColor fillColor;
    if (!isEnabled)
        fillColor = MacOSStyle::isDarkMode() ? QColor(142, 142, 147, 130) : QColor(174, 174, 178, 190);
    else if (color.isValid())
        fillColor = color;
    else if (m_chunkColor.isValid())
        fillColor = m_chunkColor;
    else
        fillColor = MacOSStyle::accentColor();

    if (isSelected && isActive)
        fillColor = QColor(255, 255, 255, isEnabled ? 230 : 140);

    const QColor trackColor = (isSelected && isActive)
        ? QColor(255, 255, 255, 64)
        : MacOSStyle::pillTrackColor();

    const QRect innerRect = option.rect.adjusted(8, 0, -8, 0);
    const QFont tabFont = MacOSStyle::tabularNumbersFont([&]()
    {
        QFont f = option.font;
        f.setPointSizeF(std::max(10.5, f.pointSizeF() - 0.5));
        return f;
    }());
    painter->setFont(tabFont);

    if (innerRect.width() >= 96)
    {
        const int labelWidth = 44;
        const int gap = 8;
        const int barHeight = 7;
        const int barWidth = std::max(16, innerRect.width() - labelWidth - gap);
        const int barY = innerRect.top() + (innerRect.height() - barHeight) / 2;
        const QRectF trackRect {static_cast<qreal>(innerRect.left()), static_cast<qreal>(barY)
            , static_cast<qreal>(barWidth), static_cast<qreal>(barHeight)};

        painter->setPen(Qt::NoPen);
        painter->setBrush(trackColor);
        painter->drawRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);

        if (clampedProgress > 0)
        {
            const qreal rawFillW = (trackRect.width() * clampedProgress) / 100.0;
            const qreal fillW = std::clamp(rawFillW, static_cast<qreal>(barHeight), trackRect.width());
            QPainterPath clipPath;
            clipPath.addRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);
            painter->save();
            painter->setClipPath(clipPath);
            painter->setBrush(fillColor);
            painter->drawRoundedRect(QRectF(trackRect.left(), trackRect.top(), fillW, trackRect.height())
                , barHeight / 2.0, barHeight / 2.0);
            painter->restore();
        }

        const QRect textRect {innerRect.left() + barWidth + gap, innerRect.top(), labelWidth, innerRect.height()};
        painter->setPen((isSelected && isActive) ? Qt::white : option.palette.color(QPalette::Text));
        painter->drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, text);
    }
    else if (innerRect.width() > 16)
    {
        const int barHeight = 16;
        const int barY = innerRect.top() + (innerRect.height() - barHeight) / 2;
        const QRectF trackRect {static_cast<qreal>(innerRect.left()), static_cast<qreal>(barY)
            , static_cast<qreal>(innerRect.width()), static_cast<qreal>(barHeight)};

        painter->setPen(Qt::NoPen);
        painter->setBrush(trackColor);
        painter->drawRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);

        if (clampedProgress > 0)
        {
            const qreal fillW = std::clamp((trackRect.width() * clampedProgress) / 100.0
                , static_cast<qreal>(barHeight), trackRect.width());
            QPainterPath clipPath;
            clipPath.addRoundedRect(trackRect, barHeight / 2.0, barHeight / 2.0);
            painter->save();
            painter->setClipPath(clipPath);
            painter->setBrush(fillColor);
            painter->drawRect(QRectF(trackRect.left(), trackRect.top(), fillW, trackRect.height()));
            painter->restore();
        }

        painter->setPen((isSelected && isActive) ? Qt::white : option.palette.color(QPalette::Text));
        painter->drawText(trackRect, Qt::AlignCenter, text);
    }

    painter->restore();
#else
    QStyleOptionProgressBar styleOption;
    styleOption.initFrom(&m_dummyProgressBar);
    // QStyleOptionProgressBar fields
    styleOption.maximum = 100;
    styleOption.minimum = 0;
    styleOption.progress = progress;
    styleOption.text = text;
    styleOption.textVisible = true;
    // QStyleOption fields
    styleOption.rect = option.rect.adjusted(0, 1, 0, -1);
    // Qt 6 requires QStyle::State_Horizontal to be set for correctly drawing horizontal progress bar
    styleOption.state = option.state | QStyle::State_Horizontal;

    const bool isEnabled = option.state.testFlag(QStyle::State_Enabled);
    styleOption.palette.setCurrentColorGroup(isEnabled ? QPalette::Active : QPalette::Disabled);

    if (color.isValid())
    {
        styleOption.palette.setColor(QPalette::Highlight, color);
    }
    else if (m_chunkColor.isValid())
    {
        styleOption.palette.setColor(QPalette::Highlight, m_chunkColor);
    }

    painter->save();
    const QStyle *style = m_dummyProgressBar.style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &option, painter, option.widget);
    style->drawControl(QStyle::CE_ProgressBar, &styleOption, painter, &m_dummyProgressBar);
    painter->restore();
#endif
}

void ProgressBarPainter::applyUITheme()
{
    m_chunkColor = UIThemeManager::instance()->getColor(u"ProgressBar"_s);
}
