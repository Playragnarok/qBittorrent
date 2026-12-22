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

#include <QDialog>
#include <QElapsedTimer>

class QLabel;
class QProgressBar;
class QPushButton;
class QTextBrowser;

class ProgramUpdater;

class UpdateDialog final : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(UpdateDialog)

public:
    explicit UpdateDialog(QWidget *parent = nullptr);
    ~UpdateDialog() override;

    void startCheck();
    void showUpdaterResult(ProgramUpdater *updater);

signals:
    void installRequested();
    void checkCompleted(ProgramUpdater *updater);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onCheckFinished();
    void onDownloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void onDownloadVerifying();
    void onDownloadFinished(bool success, const QString &errorMessage);
    void onPrimaryButtonClicked();
    void onSecondaryButtonClicked();

private:
    enum class State
    {
        Checking,
        UpToDate,
        UpdateAvailable,
        Downloading,
        Verifying,
        Installing,
        Error
    };

    void setupUI();
    void applyTheme();
    void setState(State state);
    void attachUpdater(ProgramUpdater *updater);
    void startDownloadAndInstall();

    ProgramUpdater *m_updater = nullptr;
    State m_state = State::Checking;
    QElapsedTimer m_speedTimer;
    qint64 m_lastBytes = 0;
    double m_lastSpeed = 0.0;

    QLabel *m_iconLabel = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_messageLabel = nullptr;
    QLabel *m_versionLabel = nullptr;
    QLabel *m_assetInfoLabel = nullptr;
    QTextBrowser *m_notesBrowser = nullptr;
    QProgressBar *m_progressBar = nullptr;
    QLabel *m_progressLabel = nullptr;
    QLabel *m_releaseLinkLabel = nullptr;
    QPushButton *m_openPageButton = nullptr;
    QPushButton *m_secondaryButton = nullptr;
    QPushButton *m_primaryButton = nullptr;
};
