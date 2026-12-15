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

#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QString>

#include "base/bittorrent/torrent.h"

class QDialog;
class QLineEdit;
class QListWidget;
class QStatusBar;
class QStyledItemDelegate;
class QTabWidget;
class QToolBar;
class QTreeView;
class QWidget;

namespace MacOSStyle
{
    bool isDarkMode();
    QColor accentColor();
    QColor hairlineColor();
    QColor secondaryTextColor();
    QColor cardBackgroundColor();
    QColor cardBorderColor();
    QColor pillTrackColor();
    QColor sidebarSelectionColor();
    QColor statusColor(BitTorrent::TorrentState state);
    QColor signalColor(BitTorrent::TorrentState state);

    QFont tabularNumbersFont(const QFont &baseFont);
    QIcon createTemplateIcon(const QString &svgResourcePath);
    QStyledItemDelegate *createSidebarDelegate(QObject *parent = nullptr);

    void polishToolBar(QToolBar *toolBar);
    void polishTabWidget(QTabWidget *tabWidget);
    void polishSearchEdit(QLineEdit *edit);
    void polishSidebar(QWidget *sidebar, QWidget *scrollContent = nullptr);
    void polishTransferList(QTreeView *view);
    void polishPropTabBarContainer(QWidget *container);
    void polishStatusBar(QStatusBar *statusBar);
    void polishDialogCards(QWidget *root);
    void polishPreferencesDialog(QDialog *dialog, QListWidget *sidebar, QWidget *contentRoot);
    void polishAboutDialog(QDialog *dialog);
}
