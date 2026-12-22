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

#include <QByteArray>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QVariant>

#include "base/global.h"
#include "base/logger.h"
#include "base/net/downloadmanager.h"
#include "base/net/proxyconfigurationmanager.h"
#include "base/preferences.h"
#include "base/utils/fs.h"
#include "base/utils/os.h"
#include "base/version.h"

namespace
{
    const QString RELEASES_API_URL = u"https://api.github.com/repos/Playragnarok/qBittorrent/releases/latest"_s;
    const QString DEFAULT_RELEASES_URL = u"https://github.com/Playragnarok/qBittorrent/releases/latest"_s;
    const QString USER_AGENT = QStringLiteral("qBittorrent-Evolution/" QBT_VERSION_2 " ProgramUpdater");
    constexpr int MAX_DOWNLOAD_REDIRECTS = 10;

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

    bool isAllowedReleaseHost(const QString &host)
    {
        return (host.compare(u"github.com"_s, Qt::CaseInsensitive) == 0);
    }

    bool isAllowedAssetHost(const QString &host)
    {
        if (host.compare(u"github.com"_s, Qt::CaseInsensitive) == 0)
            return true;

        return host.endsWith(u".githubusercontent.com"_s, Qt::CaseInsensitive);
    }

    QUrl sanitizeReleaseUrl(const QString &rawUrl)
    {
        const QUrl parsed {rawUrl};
        if (parsed.isValid() && (parsed.scheme() == u"https"_s) && isAllowedReleaseHost(parsed.host()))
            return parsed;

        return QUrl {DEFAULT_RELEASES_URL};
    }

    QUrl sanitizeAssetUrl(const QString &rawUrl)
    {
        const QUrl parsed {rawUrl};
        if (parsed.isValid() && (parsed.scheme() == u"https"_s) && isAllowedAssetHost(parsed.host()))
            return parsed;

        return {};
    }

    QString normalizeSha256(const QString &rawDigest)
    {
        QString normalized = rawDigest.trimmed().toLower();
        if (normalized.startsWith(u"sha256:"_s))
            normalized.remove(0, 7);

        static const QRegularExpression sha256Pattern {u"^[0-9a-f]{64}$"_s};
        if (sha256Pattern.match(normalized).hasMatch())
            return normalized;

        return {};
    }

    QString parseSha256FromSumsFile(const QByteArray &data, const QString &targetFileName)
    {
        const QString text = QString::fromUtf8(data);
        const QStringList lines = text.split(u'\n');
        static const QRegularExpression linePattern {uR"(^([0-9a-fA-F]{64})\s+[* ]?(.+)$)"_s};

        for (const QString &rawLine : lines)
        {
            const QString line = rawLine.trimmed();
            if (line.isEmpty())
                continue;

            const QRegularExpressionMatch match = linePattern.match(line);
            if (!match.hasMatch())
                continue;

            QString fileName = match.captured(2).trimmed();
            if (fileName.startsWith(u"./"_s))
                fileName.remove(0, 2);

            if (fileName.compare(targetFileName, Qt::CaseInsensitive) == 0)
                return match.captured(1).toLower();
        }

        return {};
    }

    QString computeFileSha256(const Path &filePath)
    {
        QFile file {filePath.data()};
        if (!file.open(QIODevice::ReadOnly))
            return {};

        QCryptographicHash hasher {QCryptographicHash::Sha256};
        if (!hasher.addData(&file))
            return {};

        return QString::fromLatin1(hasher.result().toHex()).toLower();
    }

    QString normalizedArch()
    {
        const QString arch = QSysInfo::currentCpuArchitecture().toLower();
        if ((arch == u"arm64"_s) || (arch == u"aarch64"_s))
            return u"arm64"_s;
        if ((arch == u"x86_64"_s) || (arch == u"amd64"_s) || (arch == u"x64"_s))
            return u"x64"_s;
        return arch;
    }

#ifdef Q_OS_MACOS
    QString currentAppBundlePath()
    {
        QDir dir {QCoreApplication::applicationDirPath()};
        for (int i = 0; i < 4; ++i)
        {
            if (dir.dirName().endsWith(u".app"_s, Qt::CaseInsensitive))
                return dir.absolutePath();
            if (!dir.cdUp())
                break;
        }
        return {};
    }
#endif

#ifdef Q_OS_WIN
    bool isWindowsPortableInstall()
    {
        const QDir appDir {QCoreApplication::applicationDirPath()};
        const Path portableProfilePath {appDir.filePath(u"profile"_s)};
        const bool hasProfileDir = Utils::Fs::isDir(portableProfilePath);
        const bool hasUninstaller = QFileInfo::exists(appDir.filePath(u"uninst.exe"_s));
        return hasProfileDir && !hasUninstaller;
    }
#endif

#ifdef Q_OS_LINUX
    QString currentAppImagePath()
    {
        const QString appImage = qEnvironmentVariable("APPIMAGE").trimmed();
        if (!appImage.isEmpty() && QFileInfo::exists(appImage))
            return QFileInfo(appImage).canonicalFilePath();
        return {};
    }
#endif

    QList<ProgramUpdater::ReleaseAsset> parseAssets(const QJsonArray &assetsArray, QUrl *checksumsUrl)
    {
        QList<ProgramUpdater::ReleaseAsset> assets;
        assets.reserve(assetsArray.size());

        for (const QJsonValue &val : assetsArray)
        {
            if (!val.isObject())
                continue;

            const QJsonObject assetObj = val.toObject();
            const QString name = assetObj.value(u"name"_s).toString().trimmed();
            const QUrl url = sanitizeAssetUrl(assetObj.value(u"browser_download_url"_s).toString());
            if (name.isEmpty() || !url.isValid())
                continue;

            if (checksumsUrl && (name.compare(u"SHA256SUMS.txt"_s, Qt::CaseInsensitive) == 0))
            {
                *checksumsUrl = url;
                continue;
            }

            ProgramUpdater::ReleaseAsset asset;
            asset.name = name;
            asset.downloadUrl = url;
            const qint64 size = assetObj.value(u"size"_s).toInteger(-1);
            asset.size = (size > 0) ? size : -1;
            asset.sha256 = normalizeSha256(assetObj.value(u"digest"_s).toString());
            assets.append(asset);
        }

        return assets;
    }

    bool selectAssetForCurrentPlatform(const QList<ProgramUpdater::ReleaseAsset> &assets
        , ProgramUpdater::ReleaseAsset *outAsset
        , ProgramUpdater::InstallMode *outMode)
    {
        const QString arch = normalizedArch();

        const auto findByExactOrPattern = [&assets](const QString &exactName) -> const ProgramUpdater::ReleaseAsset *
        {
            for (const ProgramUpdater::ReleaseAsset &asset : assets)
            {
                if (asset.name.compare(exactName, Qt::CaseInsensitive) == 0)
                    return &asset;
            }
            return nullptr;
        };

#if defined(Q_OS_MACOS)
        const QString exact = u"qBittorrent-Evolution-For-MacOS-%1.dmg"_s.arg(arch);
        if (const ProgramUpdater::ReleaseAsset *asset = findByExactOrPattern(exact))
        {
            *outAsset = *asset;
            *outMode = ProgramUpdater::InstallMode::MacOSDmg;
            return true;
        }
        // Fallback: any macOS DMG matching current architecture
        for (const ProgramUpdater::ReleaseAsset &asset : assets)
        {
            const QString lower = asset.name.toLower();
            if (lower.endsWith(u".dmg"_s) && lower.contains(u"macos"_s) && lower.contains(arch))
            {
                *outAsset = asset;
                *outMode = ProgramUpdater::InstallMode::MacOSDmg;
                return true;
            }
        }
        return false;

#elif defined(Q_OS_WIN)
        const bool isPortable = isWindowsPortableInstall();
        const QString winArch = (arch == u"arm64"_s) ? u"arm64"_s : u"x64"_s;
        const QString preferredName = isPortable
            ? u"qBittorrent-Evolution-For-Windows-%1-Portable.zip"_s.arg(winArch)
            : u"qBittorrent-Evolution-For-Windows-%1-Installer.exe"_s.arg(winArch);
        const ProgramUpdater::InstallMode preferredMode = isPortable
            ? ProgramUpdater::InstallMode::WindowsPortableZip
            : ProgramUpdater::InstallMode::WindowsInstaller;

        if (const ProgramUpdater::ReleaseAsset *asset = findByExactOrPattern(preferredName))
        {
            *outAsset = *asset;
            *outMode = preferredMode;
            return true;
        }

        const QString preferredExt = isPortable ? u".zip"_s : u".exe"_s;
        for (const ProgramUpdater::ReleaseAsset &asset : assets)
        {
            const QString lower = asset.name.toLower();
            if (lower.contains(u"windows"_s) && lower.contains(winArch) && lower.endsWith(preferredExt))
            {
                *outAsset = asset;
                *outMode = preferredMode;
                return true;
            }
        }
        return false;

#elif defined(Q_OS_LINUX)
        const QString linuxArch = (arch == u"arm64"_s) ? u"arm64"_s : u"x86_64"_s;
        const QString exact = u"qBittorrent-Evolution-For-Linux-%1.AppImage"_s.arg(linuxArch);
        const bool isRunningAppImage = !currentAppImagePath().isEmpty();
        const ProgramUpdater::InstallMode mode = isRunningAppImage
            ? ProgramUpdater::InstallMode::LinuxAppImageReplace
            : ProgramUpdater::InstallMode::LinuxAppImageLaunch;

        if (const ProgramUpdater::ReleaseAsset *asset = findByExactOrPattern(exact))
        {
            *outAsset = *asset;
            *outMode = mode;
            return true;
        }

        for (const ProgramUpdater::ReleaseAsset &asset : assets)
        {
            const QString lower = asset.name.toLower();
            if (lower.contains(u"linux"_s) && lower.contains(linuxArch) && lower.endsWith(u".appimage"_s))
            {
                *outAsset = asset;
                *outMode = mode;
                return true;
            }
        }
        return false;

#else
        Q_UNUSED(assets);
        Q_UNUSED(findByExactOrPattern);
        Q_UNUSED(outAsset);
        Q_UNUSED(outMode);
        return false;
#endif
    }

    bool writeExecutableScript(const QString &scriptPath, const QByteArray &content)
    {
        QFile file {scriptPath};
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;

        const qint64 written = file.write(content);
        file.close();
        if (written != content.size())
            return false;

#ifndef Q_OS_WIN
        if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner))
            return false;
#endif
        return true;
    }

#ifdef Q_OS_MACOS
    bool launchMacOSInstaller(const QString &dmgPath, const QString &tempDirPath, QString *errorMessage)
    {
        const QString targetApp = currentAppBundlePath();
        if (targetApp.isEmpty())
        {
            if (!QDesktopServices::openUrl(QUrl::fromLocalFile(dmgPath)))
            {
                if (errorMessage)
                    *errorMessage = ProgramUpdater::tr("Could not open the downloaded disk image.");
                return false;
            }
            return true;
        }

        // Script takes positional args so paths with spaces/quotes/special chars are completely safe:
        // $1 = PID, $2 = DMG path, $3 = target .app path, $4 = temp dir to clean up
        static constexpr char script[] = R"qbt_sh(#!/bin/sh
set -u
TARGET_PID="$1"
DMG_PATH="$2"
TARGET_APP="$3"
TEMP_DIR="$4"

# Wait for the running app to exit (max 60s)
i=0
while [ "$i" -lt 120 ]; do
    if ! kill -0 "$TARGET_PID" 2>/dev/null; then
        break
    fi
    sleep 0.5
    i=$((i + 1))
done
if kill -0 "$TARGET_PID" 2>/dev/null; then
    exit 1
fi

MOUNT_POINT="$(/usr/bin/mktemp -d "${TMPDIR:-/tmp}/qbt_evo_mount.XXXXXX")" || exit 1
cleanup() {
    /usr/bin/hdiutil detach "$MOUNT_POINT" -quiet 2>/dev/null || /usr/bin/hdiutil detach "$MOUNT_POINT" -force -quiet 2>/dev/null || true
    /bin/rmdir "$MOUNT_POINT" 2>/dev/null || true
}
trap cleanup EXIT

if ! /usr/bin/hdiutil attach "$DMG_PATH" -nobrowse -readonly -mountpoint "$MOUNT_POINT" -quiet; then
    /usr/bin/open "$DMG_PATH"
    exit 1
fi

APP_NAME="$(/usr/bin/basename "$TARGET_APP")"
SRC_APP="$MOUNT_POINT/$APP_NAME"
if [ ! -d "$SRC_APP" ]; then
    SRC_APP="$(/usr/bin/find "$MOUNT_POINT" -maxdepth 1 -name "*.app" -type d | /usr/bin/head -n 1)"
fi
if [ -z "$SRC_APP" ] || [ ! -d "$SRC_APP" ]; then
    /usr/bin/open "$DMG_PATH"
    exit 1
fi

TARGET_DIR="$(/usr/bin/dirname "$TARGET_APP")"
STAGE_APP="$TARGET_DIR/.${APP_NAME}.update_new"
BACKUP_APP="$TARGET_DIR/.${APP_NAME}.update_old"

if [ -w "$TARGET_DIR" ]; then
    /bin/rm -rf "$STAGE_APP" "$BACKUP_APP"
    if ! /usr/bin/ditto "$SRC_APP" "$STAGE_APP"; then
        /bin/rm -rf "$STAGE_APP"
        exit 1
    fi
    /usr/bin/xattr -dr com.apple.quarantine "$STAGE_APP" 2>/dev/null || true
    if [ -e "$TARGET_APP" ]; then
        if ! /bin/mv "$TARGET_APP" "$BACKUP_APP"; then
            /bin/rm -rf "$STAGE_APP"
            exit 1
        fi
    fi
    if ! /bin/mv "$STAGE_APP" "$TARGET_APP"; then
        if [ -e "$BACKUP_APP" ]; then
            /bin/mv "$BACKUP_APP" "$TARGET_APP"
        fi
        /bin/rm -rf "$STAGE_APP"
        exit 1
    fi
    /bin/rm -rf "$BACKUP_APP"
else
    # Request macOS administrator privileges using osascript with properly escaped args
    /usr/bin/osascript -e 'on run argv' \
        -e 'set s to quoted form of item 1 of argv' \
        -e 'set d to quoted form of item 2 of argv' \
        -e 'set t to quoted form of item 3 of argv' \
        -e 'set b to quoted form of item 4 of argv' \
        -e 'set cmd to "/bin/rm -rf " & t & " " & b & " && /usr/bin/ditto " & s & " " & t & " && (/usr/bin/xattr -dr com.apple.quarantine " & t & " 2>/dev/null || true) && /bin/mv " & d & " " & b & " && (/bin/mv " & t & " " & d & " || (/bin/mv " & b & " " & d & "; exit 1)) && /bin/rm -rf " & b' \
        -e 'do shell script cmd with administrator privileges' \
        -e 'end run' \
        "$SRC_APP" "$TARGET_APP" "$STAGE_APP" "$BACKUP_APP" || exit 1
fi

cleanup
trap - EXIT
/bin/rm -rf "$TEMP_DIR"
/usr/bin/open -n "$TARGET_APP"
)qbt_sh";

        const QString scriptPath = QDir(tempDirPath).filePath(u"apply_update.sh"_s);
        if (!writeExecutableScript(scriptPath, QByteArray::fromRawData(script, static_cast<qsizetype>(sizeof(script) - 1))))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to create the update helper script.");
            return false;
        }

        const QStringList args = {
            scriptPath,
            QString::number(QCoreApplication::applicationPid()),
            dmgPath,
            targetApp,
            tempDirPath
        };
        if (!QProcess::startDetached(u"/bin/sh"_s, args))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to start the update helper process.");
            return false;
        }
        return true;
    }
#endif

#ifdef Q_OS_WIN
    bool launchWindowsInstaller(const QString &packagePath
        , const QString &tempDirPath
        , const bool isPortable
        , QString *errorMessage)
    {
        const QString appDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
        const QString exePath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        const QString nativePkg = QDir::toNativeSeparators(packagePath);
        const QString nativeTemp = QDir::toNativeSeparators(tempDirPath);

        // UTF-8 BOM PowerShell script; all paths passed safely as named arguments via -File.
        static constexpr char scriptBody[] = R"qbt_ps(param(
    [int]$TargetPid,
    [string]$PackagePath,
    [string]$InstallDir,
    [string]$ExePath,
    [string]$TempDir,
    [string]$Mode
)

$ErrorActionPreference = 'Stop'

# Wait for the running qBittorrent process to exit (max 60s)
for ($i = 0; $i -lt 120; $i++) {
    $proc = Get-Process -Id $TargetPid -ErrorAction SilentlyContinue
    if (-not $proc) { break }
    Start-Sleep -Milliseconds 500
}
if (Get-Process -Id $TargetPid -ErrorAction SilentlyContinue) {
    exit 1
}

try {
    if ($Mode -eq 'installer') {
        # Elevate only the NSIS installer so the relaunched app stays unelevated.
        # In NSIS, /D= must be the last parameter and unquoted.
        $p = Start-Process -FilePath $PackagePath -ArgumentList "/S /D=$InstallDir" -Verb RunAs -Wait -PassThru
        if ($p.ExitCode -ne 0) {
            exit $p.ExitCode
        }
    }
    elseif ($Mode -eq 'portable') {
        $extractDir = Join-Path $TempDir 'extracted'
        if (Test-Path -LiteralPath $extractDir) {
            Remove-Item -LiteralPath $extractDir -Recurse -Force
        }
        Expand-Archive -LiteralPath $PackagePath -DestinationPath $extractDir -Force

        $sourceRoot = Join-Path $extractDir 'qBittorrent'
        if (-not (Test-Path -LiteralPath $sourceRoot -PathType Container)) {
            $sourceRoot = $extractDir
        }

        Copy-Item -Path (Join-Path $sourceRoot '*') -Destination $InstallDir -Recurse -Force
    }
    else {
        exit 1
    }

    if (Test-Path -LiteralPath $ExePath -PathType Leaf) {
        Start-Process -FilePath $ExePath -WorkingDirectory $InstallDir
    }
}
catch {
    Add-Type -AssemblyName PresentationFramework -ErrorAction SilentlyContinue
    [System.Windows.MessageBox]::Show("Update failed: $($_.Exception.Message)", "qBittorrent Evolution Update") | Out-Null
    exit 1
}
finally {
    Start-Sleep -Seconds 2
    if (Test-Path -LiteralPath $TempDir) {
        Remove-Item -LiteralPath $TempDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
)qbt_ps";
        QByteArray script;
        script.append("\xEF\xBB\xBF", 3);
        script.append(scriptBody, static_cast<qsizetype>(sizeof(scriptBody) - 1));

        const QString scriptPath = QDir::toNativeSeparators(QDir(tempDirPath).filePath(u"apply_update.ps1"_s));
        if (!writeExecutableScript(scriptPath, script))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to create the update helper script.");
            return false;
        }

        const Path systemPath = Utils::OS::windowsSystemPath();
        const QString psExe = (systemPath / Path(u"WindowsPowerShell/v1.0/powershell.exe"_s)).data();
        const QString executable = QFileInfo::exists(psExe) ? psExe : u"powershell.exe"_s;

        const QStringList args = {
            u"-NoProfile"_s,
            u"-ExecutionPolicy"_s,
            u"Bypass"_s,
            u"-WindowStyle"_s,
            u"Hidden"_s,
            u"-File"_s,
            scriptPath,
            u"-TargetPid"_s,
            QString::number(QCoreApplication::applicationPid()),
            u"-PackagePath"_s,
            nativePkg,
            u"-InstallDir"_s,
            appDir,
            u"-ExePath"_s,
            exePath,
            u"-TempDir"_s,
            nativeTemp,
            u"-Mode"_s,
            isPortable ? u"portable"_s : u"installer"_s
        };
        if (!QProcess::startDetached(executable, args))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to start the update helper process.");
            return false;
        }
        return true;
    }
#endif

#ifdef Q_OS_LINUX
    bool launchLinuxInstaller(const QString &appImagePath
        , const QString &tempDirPath
        , const QString &assetName
        , const bool replaceInPlace
        , QString *errorMessage)
    {
        QString targetPath;
        if (replaceInPlace)
        {
            targetPath = currentAppImagePath();
        }
        else
        {
            QString downloadsDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
            if (downloadsDir.isEmpty())
                downloadsDir = QDir::homePath();
            QDir().mkpath(downloadsDir);
            targetPath = QDir(downloadsDir).filePath(assetName);
        }

        if (targetPath.isEmpty())
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Could not determine the installation path for the AppImage.");
            return false;
        }

        // $1 = PID, $2 = downloaded AppImage, $3 = target path, $4 = temp dir, $5 = current APPDIR (may be empty)
        static constexpr char script[] = R"qbt_sh(#!/bin/sh
set -u
TARGET_PID="$1"
SRC_APPIMAGE="$2"
TARGET_PATH="$3"
TEMP_DIR="$4"
OLD_APPDIR="$5"

# Wait for the running app to exit (max 60s)
i=0
while [ "$i" -lt 120 ]; do
    if ! kill -0 "$TARGET_PID" 2>/dev/null; then
        break
    fi
    sleep 0.5
    i=$((i + 1))
done
if kill -0 "$TARGET_PID" 2>/dev/null; then
    exit 1
fi

TARGET_DIR="$(dirname "$TARGET_PATH")"
STAGE_FILE="$TARGET_DIR/.qbt_evo_update.tmp.$$"

mkdir -p "$TARGET_DIR" 2>/dev/null || true
if [ -w "$TARGET_DIR" ]; then
    cp -f "$SRC_APPIMAGE" "$STAGE_FILE" || exit 1
    chmod 0755 "$STAGE_FILE" || { rm -f "$STAGE_FILE"; exit 1; }
    mv -f "$STAGE_FILE" "$TARGET_PATH" || { rm -f "$STAGE_FILE"; exit 1; }
elif command -v pkexec >/dev/null 2>&1; then
    pkexec sh -c 'cp -f "$1" "$2" && chmod 0755 "$2" && mv -f "$2" "$3" || { rm -f "$2"; exit 1; }' _ "$SRC_APPIMAGE" "$STAGE_FILE" "$TARGET_PATH" || exit 1
else
    exit 1
fi

rm -rf "$TEMP_DIR"

# Clean AppImage runtime environment variables before launching the new binary
unset APPIMAGE APPDIR OWD ARGV0 LD_LIBRARY_PATH QT_PLUGIN_PATH QML2_IMPORT_PATH
if [ -n "$OLD_APPDIR" ] && [ -n "${XDG_DATA_DIRS:-}" ]; then
    NEW_XDG=""
    OLD_IFS="$IFS"
    IFS=":"
    for entry in $XDG_DATA_DIRS; do
        case "$entry" in
            "$OLD_APPDIR/"*|"$OLD_APPDIR") ;;
            *) NEW_XDG="${NEW_XDG:+${NEW_XDG}:}${entry}" ;;
        esac
    done
    IFS="$OLD_IFS"
    export XDG_DATA_DIRS="$NEW_XDG"
fi

nohup "$TARGET_PATH" >/dev/null 2>&1 &
)qbt_sh";

        const QString scriptPath = QDir(tempDirPath).filePath(u"apply_update.sh"_s);
        if (!writeExecutableScript(scriptPath, QByteArray::fromRawData(script, static_cast<qsizetype>(sizeof(script) - 1))))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to create the update helper script.");
            return false;
        }

        const QStringList args = {
            scriptPath,
            QString::number(QCoreApplication::applicationPid()),
            appImagePath,
            targetPath,
            tempDirPath,
            qEnvironmentVariable("APPDIR")
        };
        if (!QProcess::startDetached(u"/bin/sh"_s, args))
        {
            if (errorMessage)
                *errorMessage = ProgramUpdater::tr("Failed to start the update helper process.");
            return false;
        }
        return true;
    }
#endif
}

ProgramUpdater::ProgramUpdater(QObject *parent)
    : QObject {parent}
{
}

ProgramUpdater::~ProgramUpdater()
{
    cancelDownload();
    if (!m_keepTempDirOnDestruct)
        cleanupDownloadTemp();
}

void ProgramUpdater::checkForUpdates()
{
    cancelDownload();
    cleanupDownloadTemp();
    m_downloadCancelled = false;
    m_keepTempDirOnDestruct = false;

    m_checkStatus = CheckStatus::UpToDate;
    m_lastError.clear();
    m_newVersion = {};
    m_newVersionTag.clear();
    m_releaseUrl = QUrl {DEFAULT_RELEASES_URL};
    m_releaseNotes.clear();
    m_matchedAsset = {};
    m_checksumsUrl.clear();
    m_installMode = InstallMode::None;

    Net::DownloadManager *netManager = Net::DownloadManager::instance();
    const bool useProxy = Preferences::instance()->useProxyForGeneralPurposes();

    const Net::DownloadRequest request = Net::DownloadRequest(RELEASES_API_URL)
        .userAgent(USER_AGENT);
    netManager->download(request, useProxy, this, &ProgramUpdater::onMetadataDownloadFinished);
}

ProgramUpdater::CheckStatus ProgramUpdater::checkStatus() const
{
    return m_checkStatus;
}

QString ProgramUpdater::lastError() const
{
    return m_lastError;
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

QString ProgramUpdater::getReleaseNotes() const
{
    return m_releaseNotes;
}

ProgramUpdater::ReleaseAsset ProgramUpdater::getMatchedAsset() const
{
    return m_matchedAsset;
}

ProgramUpdater::InstallMode ProgramUpdater::getInstallMode() const
{
    return m_installMode;
}

bool ProgramUpdater::canAutoInstall() const
{
    return m_matchedAsset.downloadUrl.isValid() && (m_installMode != InstallMode::None);
}

bool ProgramUpdater::wasDownloadCancelled() const
{
    return m_downloadCancelled;
}

QString ProgramUpdater::installActionDescription() const
{
    switch (m_installMode)
    {
    case InstallMode::MacOSDmg:
        return tr("Downloads the macOS DMG, installs the new app bundle, and restarts qBittorrent Evolution.");
    case InstallMode::WindowsInstaller:
        return tr("Downloads the Windows installer, runs a silent upgrade, and restarts qBittorrent Evolution.");
    case InstallMode::WindowsPortableZip:
        return tr("Downloads the portable archive, updates program files while keeping your profile, and restarts qBittorrent Evolution.");
    case InstallMode::LinuxAppImageReplace:
        return tr("Downloads the new AppImage, replaces the current AppImage, and restarts qBittorrent Evolution.");
    case InstallMode::LinuxAppImageLaunch:
        return tr("Downloads the AppImage to your Downloads folder, launches it, and exits this instance.");
    default:
        return {};
    }
}

Path ProgramUpdater::downloadedFilePath() const
{
    return m_downloadedFilePath;
}

QString ProgramUpdater::currentVersionLabel()
{
    return QStringLiteral(QBT_VERSION);
}

void ProgramUpdater::onMetadataDownloadFinished(const Net::DownloadResult &result)
{
    m_newVersion = {};
    m_newVersionTag.clear();
    m_releaseUrl = QUrl {DEFAULT_RELEASES_URL};
    m_releaseNotes.clear();
    m_matchedAsset = {};
    m_checksumsUrl.clear();
    m_installMode = InstallMode::None;

    if (result.status != Net::DownloadStatus::Success)
    {
        m_checkStatus = CheckStatus::Error;
        m_lastError = result.errorString.isEmpty()
            ? tr("Failed to connect to GitHub Releases.")
            : result.errorString;
        LogMsg(tr("Failed to download the program update info. URL: \"%1\". Error: \"%2\"").arg(result.url, m_lastError), Log::WARNING);
        emit updateCheckFinished();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(result.data);
    if (!doc.isObject())
    {
        m_checkStatus = CheckStatus::Error;
        m_lastError = tr("Failed to parse the release information from GitHub.");
        LogMsg(tr("Failed to parse the program update info from \"%1\".").arg(result.url), Log::WARNING);
        emit updateCheckFinished();
        return;
    }

    const QJsonObject obj = doc.object();
    const QString tagName = obj.value(u"tag_name"_s).toString().trimmed();
    m_releaseUrl = sanitizeReleaseUrl(obj.value(u"html_url"_s).toString());
    m_releaseNotes = obj.value(u"body"_s).toString().trimmed();

    const Version remoteVersion = parseReleaseVersion(tagName);
    if (!remoteVersion.isValid())
    {
        m_checkStatus = CheckStatus::Error;
        m_lastError = tr("The latest GitHub release tag (\"%1\") does not contain a valid version number.").arg(tagName);
        emit updateCheckFinished();
        return;
    }

    if (isVersionMoreRecent(remoteVersion))
    {
        m_checkStatus = CheckStatus::UpdateAvailable;
        m_newVersion = remoteVersion;
        m_newVersionTag = tagName;

        const QList<ReleaseAsset> assets = parseAssets(obj.value(u"assets"_s).toArray(), &m_checksumsUrl);
        selectAssetForCurrentPlatform(assets, &m_matchedAsset, &m_installMode);
    }
    else
    {
        m_checkStatus = CheckStatus::UpToDate;
    }

    emit updateCheckFinished();
}

void ProgramUpdater::applyProxySettings()
{
    if (!m_networkManager)
        return;

    if (!Preferences::instance()->useProxyForGeneralPurposes())
    {
        m_networkManager->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        return;
    }

    const Net::ProxyConfiguration proxyConfig = Net::ProxyConfigurationManager::instance()->proxyConfiguration();
    switch (proxyConfig.type)
    {
    case Net::ProxyType::None:
    case Net::ProxyType::SOCKS4:
        m_networkManager->setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        break;
    case Net::ProxyType::HTTP:
        {
            QNetworkProxy proxy {QNetworkProxy::HttpProxy, proxyConfig.ip, proxyConfig.port
                , (proxyConfig.authEnabled ? proxyConfig.username : QString())
                , (proxyConfig.authEnabled ? proxyConfig.password : QString())};
            proxy.setCapabilities(proxyConfig.hostnameLookupEnabled
                ? (proxy.capabilities() | QNetworkProxy::HostNameLookupCapability)
                : (proxy.capabilities() & ~QNetworkProxy::HostNameLookupCapability));
            m_networkManager->setProxy(proxy);
        }
        break;
    case Net::ProxyType::SOCKS5:
        {
            QNetworkProxy proxy {QNetworkProxy::Socks5Proxy, proxyConfig.ip, proxyConfig.port
                , (proxyConfig.authEnabled ? proxyConfig.username : QString())
                , (proxyConfig.authEnabled ? proxyConfig.password : QString())};
            proxy.setCapabilities(proxyConfig.hostnameLookupEnabled
                ? (proxy.capabilities() | QNetworkProxy::HostNameLookupCapability)
                : (proxy.capabilities() & ~QNetworkProxy::HostNameLookupCapability));
            m_networkManager->setProxy(proxy);
        }
        break;
    }
}

void ProgramUpdater::startDownload()
{
    if (!canAutoInstall())
    {
        finishDownload(false, tr("No compatible update package is available for this platform."));
        return;
    }

    cancelDownload();
    cleanupDownloadTemp();
    m_downloadCancelled = false;
    m_keepTempDirOnDestruct = false;

    m_downloadTempDir = new QTemporaryDir(QDir::tempPath() + u"/qbt_evo_update_XXXXXX"_s);
    if (!m_downloadTempDir->isValid())
    {
        finishDownload(false, tr("Failed to create a temporary folder for the update."));
        return;
    }

    // Prevent the OS from deleting files underneath the script until the script removes the folder.
    m_downloadTempDir->setAutoRemove(false);

    const QString safeFileName = QFileInfo(m_matchedAsset.name).fileName();
    if (safeFileName.isEmpty() || !Utils::Fs::isValidFileName(safeFileName))
    {
        finishDownload(false, tr("Invalid update package filename."));
        return;
    }

    const QString destPath = QDir(m_downloadTempDir->path()).filePath(safeFileName);
    m_downloadedFilePath = Path(destPath);

    m_downloadFile = new QFile(destPath, this);
    if (!m_downloadFile->open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        finishDownload(false, tr("Failed to create temporary update file: %1").arg(m_downloadFile->errorString()));
        return;
    }

    if (!m_networkManager)
        m_networkManager = new QNetworkAccessManager(this);

    applyProxySettings();
    startAssetRequest(m_matchedAsset.downloadUrl, 0);
}

void ProgramUpdater::startAssetRequest(const QUrl &url, const int redirectCount)
{
    if (!url.isValid() || (url.scheme() != u"https"_s) || !isAllowedAssetHost(url.host()))
    {
        finishDownload(false, tr("Blocked unsafe update download URL."));
        return;
    }

    QNetworkRequest request {url};
    request.setRawHeader("User-Agent", USER_AGENT.toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);

    m_activeReply = m_networkManager->get(request);
    connect(m_activeReply, &QNetworkReply::readyRead, this, &ProgramUpdater::onAssetReadyRead);
    connect(m_activeReply, &QNetworkReply::downloadProgress, this, [this](const qint64 received, const qint64 total)
    {
        const qint64 effectiveTotal = (total > 0) ? total : m_matchedAsset.size;
        emit downloadProgress(received, effectiveTotal);
    });
    connect(m_activeReply, &QNetworkReply::finished, this, [this, redirectCount]()
    {
        onAssetFinished(redirectCount);
    });
}

void ProgramUpdater::onAssetReadyRead()
{
    if (!m_activeReply || !m_downloadFile)
        return;

    const QVariant redirection = m_activeReply->attribute(QNetworkRequest::RedirectionTargetAttribute);
    if (redirection.isValid())
    {
        // Do not write redirect response body into the installer file.
        m_activeReply->readAll();
        return;
    }

    const QByteArray chunk = m_activeReply->readAll();
    if (!chunk.isEmpty() && (m_downloadFile->write(chunk) != chunk.size()))
    {
        m_activeReply->abort();
        finishDownload(false, tr("Failed to write update file to disk: %1").arg(m_downloadFile->errorString()));
    }
}

void ProgramUpdater::onAssetFinished(const int redirectCount)
{
    QNetworkReply *reply = m_activeReply;
    m_activeReply = nullptr;
    if (!reply)
        return;

    reply->deleteLater();

    if (m_downloadCancelled)
    {
        finishDownload(false, tr("Download canceled."));
        return;
    }

    if (reply->error() != QNetworkReply::NoError)
    {
        finishDownload(false, tr("Download failed: %1").arg(reply->errorString()));
        return;
    }

    const QVariant redirection = reply->attribute(QNetworkRequest::RedirectionTargetAttribute);
    if (redirection.isValid())
    {
        if (redirectCount >= MAX_DOWNLOAD_REDIRECTS)
        {
            finishDownload(false, tr("Too many redirects while downloading the update."));
            return;
        }

        const QUrl resolvedUrl = reply->url().resolved(redirection.toUrl());
        if (m_downloadFile)
        {
            m_downloadFile->resize(0);
            m_downloadFile->seek(0);
        }
        startAssetRequest(resolvedUrl, redirectCount + 1);
        return;
    }

    if (m_downloadFile)
    {
        const QByteArray remaining = reply->readAll();
        if (!remaining.isEmpty() && (m_downloadFile->write(remaining) != remaining.size()))
        {
            finishDownload(false, tr("Failed to write update file to disk: %1").arg(m_downloadFile->errorString()));
            return;
        }
        m_downloadFile->flush();
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }

    verifyDownloadedFile();
}

void ProgramUpdater::verifyDownloadedFile()
{
    emit downloadVerifying();

    if (!m_matchedAsset.sha256.isEmpty())
    {
        const QString actualHash = computeFileSha256(m_downloadedFilePath);
        if (actualHash.isEmpty() || (actualHash != m_matchedAsset.sha256))
        {
            finishDownload(false, tr("Checksum verification failed. The downloaded file may be corrupted or tampered with."));
            return;
        }
        finishDownload(true);
        return;
    }

    if (m_checksumsUrl.isValid())
    {
        Net::DownloadManager *netManager = Net::DownloadManager::instance();
        const bool useProxy = Preferences::instance()->useProxyForGeneralPurposes();
        const Net::DownloadRequest request = Net::DownloadRequest(m_checksumsUrl.toString())
            .userAgent(USER_AGENT);
        m_checksumHandler = netManager->download(request, useProxy);
        connect(m_checksumHandler, &Net::DownloadHandler::finished, this, &ProgramUpdater::onChecksumsDownloadFinished);
        return;
    }

    // No checksum published in this release; proceed with HTTPS-verified download.
    finishDownload(true);
}

void ProgramUpdater::onChecksumsDownloadFinished(const Net::DownloadResult &result)
{
    m_checksumHandler = nullptr;
    if (m_downloadCancelled)
    {
        finishDownload(false, tr("Download canceled."));
        return;
    }

    if (result.status != Net::DownloadStatus::Success)
    {
        finishDownload(false, tr("Failed to download SHA256SUMS.txt to verify the update: %1").arg(result.errorString));
        return;
    }

    const QString expectedHash = parseSha256FromSumsFile(result.data, m_matchedAsset.name);
    if (expectedHash.isEmpty())
    {
        finishDownload(false, tr("Could not find checksum for \"%1\" in SHA256SUMS.txt.").arg(m_matchedAsset.name));
        return;
    }

    const QString actualHash = computeFileSha256(m_downloadedFilePath);
    if (actualHash.isEmpty() || (actualHash != expectedHash))
    {
        finishDownload(false, tr("Checksum verification failed. The downloaded file may be corrupted or tampered with."));
        return;
    }

    finishDownload(true);
}

void ProgramUpdater::cancelDownload()
{
    m_downloadCancelled = true;
    if (m_checksumHandler)
    {
        Net::DownloadHandler *handler = m_checksumHandler;
        m_checksumHandler = nullptr;
        handler->disconnect(this);
        handler->cancel();
    }
    if (m_activeReply)
    {
        QNetworkReply *reply = m_activeReply;
        m_activeReply = nullptr;
        reply->abort();
        reply->deleteLater();
    }
    if (m_downloadFile)
    {
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }
}

void ProgramUpdater::finishDownload(const bool success, const QString &errorMessage)
{
    if (m_downloadFile)
    {
        m_downloadFile->close();
        delete m_downloadFile;
        m_downloadFile = nullptr;
    }

    if (!success)
        cleanupDownloadTemp();

    emit downloadFinished(success, errorMessage);
}

void ProgramUpdater::cleanupDownloadTemp()
{
    if (m_downloadTempDir)
    {
        m_downloadTempDir->remove();
        delete m_downloadTempDir;
        m_downloadTempDir = nullptr;
    }
    m_downloadedFilePath = {};
}

bool ProgramUpdater::installUpdate(QString *errorMessage)
{
    if (!m_downloadTempDir || m_downloadedFilePath.isEmpty() || !QFileInfo::exists(m_downloadedFilePath.data()))
    {
        if (errorMessage)
            *errorMessage = tr("The downloaded update package is no longer available.");
        return false;
    }

    const QString packagePath = m_downloadedFilePath.data();
    const QString tempDirPath = m_downloadTempDir->path();
    bool launched = false;

#if defined(Q_OS_MACOS)
    launched = launchMacOSInstaller(packagePath, tempDirPath, errorMessage);
#elif defined(Q_OS_WIN)
    launched = launchWindowsInstaller(packagePath, tempDirPath
        , (m_installMode == InstallMode::WindowsPortableZip), errorMessage);
#elif defined(Q_OS_LINUX)
    launched = launchLinuxInstaller(packagePath, tempDirPath, m_matchedAsset.name
        , (m_installMode == InstallMode::LinuxAppImageReplace), errorMessage);
#else
    launched = QDesktopServices::openUrl(QUrl::fromLocalFile(packagePath));
    if (!launched && errorMessage)
        *errorMessage = tr("Automatic installation is not supported on this platform.");
#endif

    if (launched)
        m_keepTempDirOnDestruct = true;

    return launched;
}

bool ProgramUpdater::updateProgram() const
{
    return QDesktopServices::openUrl(getReleaseUrl());
}
