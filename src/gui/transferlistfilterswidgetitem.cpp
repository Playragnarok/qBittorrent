/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2025  Vladimir Golovnev <glassez@yandex.ru>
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

#include "transferlistfilterswidgetitem.h"

#include <QCheckBox>
#include <QFont>
#include <QPainter>
#include <QPainterPath>
#include <QString>
#include <QStyleOptionViewItem>
#include <QVBoxLayout>

#ifdef Q_OS_MACOS
#include "macosstyle.h"
#endif

namespace
{
    class ArrowCheckBox final : public QCheckBox
    {
    public:
        using QCheckBox::QCheckBox;

    private:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter {this};

#ifdef Q_OS_MACOS
            painter.setRenderHint(QPainter::Antialiasing, true);

            const QColor headerColor = MacOSStyle::secondaryTextColor();
            QFont f = font();
            painter.setFont(f);

            const int chevronX = 14;
            const int chevronY = height() / 2;
            QPainterPath chevron;
            if (isChecked())
            {
                chevron.moveTo(chevronX - 3.5, chevronY - 1.5);
                chevron.lineTo(chevronX, chevronY + 2.0);
                chevron.lineTo(chevronX + 3.5, chevronY - 1.5);
            }
            else
            {
                chevron.moveTo(chevronX - 1.5, chevronY - 3.5);
                chevron.lineTo(chevronX + 2.0, chevronY);
                chevron.lineTo(chevronX - 1.5, chevronY + 3.5);
            }

            QPen pen {headerColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin};
            painter.setPen(pen);
            painter.drawPath(chevron);

            const QRect textRect {24, 0, std::max(0, width() - 30), height()};
            painter.setPen(headerColor);
            painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text());
#else
            QStyleOptionViewItem indicatorOption;
            indicatorOption.initFrom(this);
            indicatorOption.rect = style()->subElementRect(QStyle::SE_CheckBoxIndicator, &indicatorOption, this);
            indicatorOption.state |= (QStyle::State_Children
                | (isChecked() ? QStyle::State_Open : QStyle::State_None));
            style()->drawPrimitive(QStyle::PE_IndicatorBranch, &indicatorOption, &painter, this);

            QStyleOptionButton labelOption;
            initStyleOption(&labelOption);
            labelOption.rect = style()->subElementRect(QStyle::SE_CheckBoxContents, &labelOption, this);
            style()->drawControl(QStyle::CE_CheckBoxLabel, &labelOption, &painter, this);
#endif
        }
    };
}

TransferListFiltersWidgetItem::TransferListFiltersWidgetItem(const QString &caption, QWidget *filterWidget, QWidget *parent)
    : QWidget(parent)
    , m_caption {new ArrowCheckBox(caption, this)}
    , m_filterWidget {filterWidget}
{
    QFont font;
#ifdef Q_OS_MACOS
    font.setPointSizeF(11.0);
    font.setWeight(QFont::DemiBold);
    m_caption->setFont(font);
    m_caption->setFixedHeight(22);
    m_caption->setCursor(Qt::PointingHandCursor);
#else
    font.setBold(true);
    font.setCapitalization(QFont::AllUppercase);
    m_caption->setFont(font);
#endif

    auto *layout = new QVBoxLayout(this);
#ifdef Q_OS_MACOS
    layout->setContentsMargins(0, 6, 0, 2);
    layout->setSpacing(3);
#else
    layout->setContentsMargins(0, 2, 0, 0);
    layout->setSpacing(2);
#endif
    layout->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    layout->addWidget(m_caption);
    layout->addWidget(m_filterWidget);

    m_filterWidget->setAccessibleName(caption);
    m_filterWidget->setVisible(m_caption->isChecked());

    connect(m_caption, &QCheckBox::toggled, m_filterWidget, &QWidget::setVisible);
    connect(m_caption, &QCheckBox::toggled, this, &TransferListFiltersWidgetItem::toggled);
}

bool TransferListFiltersWidgetItem::isChecked() const
{
    return m_caption->isChecked();
}

void TransferListFiltersWidgetItem::setChecked(const bool value)
{
    m_caption->setChecked(value);
}
