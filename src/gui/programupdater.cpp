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

#include "programupdater.h"

#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

#include "base/global.h"
#include "base/logger.h"
#include "base/net/downloadmanager.h"
#include "base/preferences.h"
#include "base/version.h"

namespace
{
    const QString RELEASES_API_URL = u"https://api.github.com/repos/Playragnarok/qBittorrent/releases/latest"_s;
    const QString DEFAULT_RELEASES_URL = u"https://github.com/Playragnarok/qBittorrent/releases/latest"_s;
    const QString USER_AGENT = QStringLiteral("qBittorrent-Evolution/" QBT_VERSION_2 " ProgramUpdater");

    ProgramUpdater::Version parseReleaseVersion(const QString &tagName)
    {
        QString normalized = tagName.trimmed();
        while (normalized.startsWith(u'v', Qt::CaseInsensitive) || normalized.startsWith(u'.'))
            normalized.remove(0, 1);

        return ProgramUpdater::Version {normalized};
    }

    bool isVersionMoreRecent(const ProgramUpdater::Version &remoteVersion)
    {
        if (!remoteVersion.isValid())
            return false;

        const ProgramUpdater::Version currentVersion {QBT_VERSION_MAJOR, QBT_VERSION_MINOR, QBT_VERSION_BUGFIX, QBT_VERSION_BUILD};
        if (remoteVersion == currentVersion)
        {
            const bool isDevVersion = QStringLiteral(QBT_VERSION_STATUS).contains(
                QRegularExpression(u"(alpha|beta|rc)"_s));
            if (isDevVersion)
                return true;
        }
        return (remoteVersion > currentVersion);
    }

    QUrl sanitizeReleaseUrl(const QString &rawUrl)
    {
        const QUrl parsed {rawUrl};
        if (parsed.isValid() && (parsed.scheme() == u"https"_s) && (parsed.host().compare(u"github.com"_s, Qt::CaseInsensitive) == 0))
            return parsed;

        return QUrl {DEFAULT_RELEASES_URL};
    }
}

void ProgramUpdater::checkForUpdates()
{
    m_newVersion = {};
    m_newVersionTag.clear();
    m_releaseUrl = QUrl {DEFAULT_RELEASES_URL};

    Net::DownloadManager *netManager = Net::DownloadManager::instance();
    const bool useProxy = Preferences::instance()->useProxyForGeneralPurposes();

    const Net::DownloadRequest request = Net::DownloadRequest(RELEASES_API_URL)
        .userAgent(USER_AGENT);
    netManager->download(request, useProxy, this, &ProgramUpdater::downloadFinished);
}

ProgramUpdater::Version ProgramUpdater::getNewVersion() const
{
    return m_newVersion;
}

QString ProgramUpdater::getNewVersionLabel() const
{
    return !m_newVersionTag.isEmpty() ? m_newVersionTag : m_newVersion.toString();
}

QUrl ProgramUpdater::getReleaseUrl() const
{
    return m_releaseUrl.isValid() ? m_releaseUrl : QUrl {DEFAULT_RELEASES_URL};
}

void ProgramUpdater::downloadFinished(const Net::DownloadResult &result)
{
    m_newVersion = {};
    m_newVersionTag.clear();
    m_releaseUrl = QUrl {DEFAULT_RELEASES_URL};

    if (result.status != Net::DownloadStatus::Success)
    {
        LogMsg(tr("Failed to download the program update info. URL: \"%1\". Error: \"%2\"").arg(result.url, result.errorString), Log::WARNING);
        emit updateCheckFinished();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(result.data);
    if (!doc.isObject())
    {
        LogMsg(tr("Failed to parse the program update info from \"%1\".").arg(result.url), Log::WARNING);
        emit updateCheckFinished();
        return;
    }

    const QJsonObject obj = doc.object();
    const QString tagName = obj.value(u"tag_name"_s).toString().trimmed();
    m_releaseUrl = sanitizeReleaseUrl(obj.value(u"html_url"_s).toString());

    const Version remoteVersion = parseReleaseVersion(tagName);
    if (isVersionMoreRecent(remoteVersion))
    {
        m_newVersion = remoteVersion;
        m_newVersionTag = tagName;
    }

    emit updateCheckFinished();
}

bool ProgramUpdater::updateProgram() const
{
    return QDesktopServices::openUrl(getReleaseUrl());
}
