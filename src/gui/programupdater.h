/*
 * Bittorrent Client using Qt and libtorrent.
 * Copyright (C) 2021  Mike Tzou (Chocobo1)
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

#pragma once

#include <QtTypes>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include "base/path.h"
#include "base/utils/version.h"

class QFile;
class QNetworkAccessManager;
class QNetworkReply;
class QTemporaryDir;

namespace Net
{
    class DownloadHandler;
    struct DownloadResult;
}

class ProgramUpdater final : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ProgramUpdater)

public:
    using Version = Utils::Version<4, 2>;

    enum class CheckStatus
    {
        UpToDate,
        UpdateAvailable,
        Error
    };

    enum class InstallMode
    {
        None,
        MacOSDmg,
        WindowsInstaller,
        WindowsPortableZip,
        LinuxAppImageReplace,
        LinuxAppImageLaunch
    };

    struct ReleaseAsset
    {
        QString name;
        QUrl downloadUrl;
        qint64 size = -1;
        QString sha256;
    };

    explicit ProgramUpdater(QObject *parent = nullptr);
    ~ProgramUpdater() override;

    void checkForUpdates();
    void startDownload();
    void cancelDownload();
    bool installUpdate(QString *errorMessage = nullptr);

    CheckStatus checkStatus() const;
    QString lastError() const;

    Version getNewVersion() const;
    QString getNewVersionLabel() const;
    QUrl getReleaseUrl() const;
    QString getReleaseNotes() const;
    ReleaseAsset getMatchedAsset() const;
    InstallMode getInstallMode() const;
    bool canAutoInstall() const;
    bool wasDownloadCancelled() const;
    QString installActionDescription() const;
    Path downloadedFilePath() const;

    bool updateProgram() const;

    static QString currentVersionLabel();

signals:
    void updateCheckFinished();
    void downloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void downloadVerifying();
    void downloadFinished(bool success, const QString &errorMessage);

private slots:
    void onMetadataDownloadFinished(const Net::DownloadResult &result);
    void onChecksumsDownloadFinished(const Net::DownloadResult &result);

private:
    void applyProxySettings();
    void startAssetRequest(const QUrl &url, int redirectCount);
    void onAssetReadyRead();
    void onAssetFinished(int redirectCount);
    void verifyDownloadedFile();
    void finishDownload(bool success, const QString &errorMessage = {});
    void cleanupDownloadTemp();

    CheckStatus m_checkStatus = CheckStatus::UpToDate;
    QString m_lastError;

    Version m_newVersion;
    QString m_newVersionTag;
    QUrl m_releaseUrl;
    QString m_releaseNotes;

    ReleaseAsset m_matchedAsset;
    QUrl m_checksumsUrl;
    InstallMode m_installMode = InstallMode::None;

    QNetworkAccessManager *m_networkManager = nullptr;
    QNetworkReply *m_activeReply = nullptr;
    QPointer<Net::DownloadHandler> m_checksumHandler;
    QTemporaryDir *m_downloadTempDir = nullptr;
    QFile *m_downloadFile = nullptr;
    Path m_downloadedFilePath;
    bool m_downloadCancelled = false;
    bool m_keepTempDirOnDestruct = false;
};
