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

#include "updatedialog.h"

#include <algorithm>

#include <QCloseEvent>
#include <QDesktopServices>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "base/global.h"
#include "base/utils/misc.h"
#include "macosstyle.h"
#include "programupdater.h"
#include "uithememanager.h"

UpdateDialog::UpdateDialog(QWidget *parent)
    : QDialog {parent}
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("qBittorrent Evolution Update"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setMinimumWidth(460);

    setupUI();
    applyTheme();
    connect(UIThemeManager::instance(), &UIThemeManager::themeChanged, this, &UpdateDialog::applyTheme);
}

UpdateDialog::~UpdateDialog()
{
    if (m_updater && ((m_state == State::Downloading) || (m_state == State::Verifying)))
        m_updater->cancelDownload();
}

void UpdateDialog::setupUI()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 20, 20, 18);
    mainLayout->setSpacing(14);

    // Header row: icon + title/message
    auto *headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(14);

    m_iconLabel = new QLabel(this);
    m_iconLabel->setFixedSize(48, 48);
    m_iconLabel->setScaledContents(true);
    headerLayout->addWidget(m_iconLabel, 0, Qt::AlignTop);

    auto *headerTextLayout = new QVBoxLayout;
    headerTextLayout->setSpacing(4);

    m_titleLabel = new QLabel(this);
    QFont titleFont = m_titleLabel->font();
    titleFont.setPointSize(titleFont.pointSize() + 3);
    titleFont.setWeight(QFont::DemiBold);
    m_titleLabel->setFont(titleFont);
    m_titleLabel->setWordWrap(true);
    headerTextLayout->addWidget(m_titleLabel);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setWordWrap(true);
    headerTextLayout->addWidget(m_messageLabel);

    m_versionLabel = new QLabel(this);
    m_versionLabel->setWordWrap(true);
    headerTextLayout->addWidget(m_versionLabel);

    headerLayout->addLayout(headerTextLayout, 1);
    mainLayout->addLayout(headerLayout);

    // Asset info label
    m_assetInfoLabel = new QLabel(this);
    m_assetInfoLabel->setWordWrap(true);
    mainLayout->addWidget(m_assetInfoLabel);

    // Release notes box
    m_notesBrowser = new QTextBrowser(this);
    m_notesBrowser->setOpenExternalLinks(true);
    m_notesBrowser->setMaximumHeight(160);
    m_notesBrowser->setMinimumHeight(90);
    mainLayout->addWidget(m_notesBrowser);

    // Progress bar + status
    auto *progressLayout = new QVBoxLayout;
    progressLayout->setSpacing(6);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setTextVisible(true);
    m_progressBar->setMinimum(0);
    m_progressBar->setMaximum(100);
    progressLayout->addWidget(m_progressBar);

    m_progressLabel = new QLabel(this);
    m_progressLabel->setWordWrap(true);
    progressLayout->addWidget(m_progressLabel);

    mainLayout->addLayout(progressLayout);

    // GitHub release link
    m_releaseLinkLabel = new QLabel(this);
    m_releaseLinkLabel->setOpenExternalLinks(true);
    mainLayout->addWidget(m_releaseLinkLabel);

    // Buttons row
    auto *buttonLayout = new QHBoxLayout;
    buttonLayout->setSpacing(8);

    m_openPageButton = new QPushButton(tr("Open Releases Page"), this);
    connect(m_openPageButton, &QPushButton::clicked, this, [this]()
    {
        if (m_updater)
            m_updater->updateProgram();
        else
            QDesktopServices::openUrl(QUrl(u"https://github.com/Playragnarok/qBittorrent/releases/latest"_s));
    });
    buttonLayout->addWidget(m_openPageButton);

    buttonLayout->addStretch(1);

    m_secondaryButton = new QPushButton(tr("Close"), this);
    connect(m_secondaryButton, &QPushButton::clicked, this, &UpdateDialog::onSecondaryButtonClicked);
    buttonLayout->addWidget(m_secondaryButton);

    m_primaryButton = new QPushButton(tr("Download and Install"), this);
    m_primaryButton->setDefault(true);
    connect(m_primaryButton, &QPushButton::clicked, this, &UpdateDialog::onPrimaryButtonClicked);
    buttonLayout->addWidget(m_primaryButton);

    mainLayout->addLayout(buttonLayout);
}

void UpdateDialog::applyTheme()
{
    auto *theme = UIThemeManager::instance();
    const QString mutedColor = MacOSStyle::secondaryTextColor().name(QColor::HexArgb);

    m_versionLabel->setStyleSheet(u"color: %1;"_s.arg(mutedColor));
    m_assetInfoLabel->setStyleSheet(u"color: %1;"_s.arg(mutedColor));
    m_progressLabel->setStyleSheet(u"color: %1;"_s.arg(mutedColor));

    const bool dark = MacOSStyle::isDarkMode();
    const QString notesBg = dark ? u"rgba(255, 255, 255, 16)"_s : u"rgba(0, 0, 0, 8)"_s;
    const QString notesBorder = dark ? u"rgba(255, 255, 255, 28)"_s : u"rgba(0, 0, 0, 22)"_s;
    m_notesBrowser->setStyleSheet(u"QTextBrowser { background: %1; border: 1px solid %2; border-radius: 6px; padding: 6px; }"_s
        .arg(notesBg, notesBorder));

    switch (m_state)
    {
    case State::UpToDate:
        m_iconLabel->setPixmap(theme->getIcon(u"task-complete"_s, u"checked-completed"_s).pixmap(48, 48));
        break;
    case State::Error:
        m_iconLabel->setPixmap(theme->getIcon(u"dialog-warning"_s, u"error"_s).pixmap(48, 48));
        break;
    case State::Checking:
    case State::UpdateAvailable:
    case State::Downloading:
    case State::Verifying:
    case State::Installing:
        m_iconLabel->setPixmap(QIcon(u":/icons/macos/qbittorrent_mac.svg"_s).pixmap(48, 48));
        break;
    }
}

void UpdateDialog::attachUpdater(ProgramUpdater *updater)
{
    if (m_updater == updater)
        return;

    if (m_updater)
    {
        m_updater->disconnect(this);
        if (m_updater->parent() == this)
            m_updater->deleteLater();
    }

    m_updater = updater;
    if (!m_updater)
        return;

    m_updater->setParent(this);
    connect(m_updater, &ProgramUpdater::updateCheckFinished, this, &UpdateDialog::onCheckFinished);
    connect(m_updater, &ProgramUpdater::downloadProgress, this, &UpdateDialog::onDownloadProgress);
    connect(m_updater, &ProgramUpdater::downloadVerifying, this, &UpdateDialog::onDownloadVerifying);
    connect(m_updater, &ProgramUpdater::downloadFinished, this, &UpdateDialog::onDownloadFinished);
}

void UpdateDialog::startCheck()
{
    if (!m_updater)
        attachUpdater(new ProgramUpdater(this));

    setState(State::Checking);
    m_updater->checkForUpdates();
}

void UpdateDialog::showUpdaterResult(ProgramUpdater *updater)
{
    if (!updater)
    {
        startCheck();
        return;
    }

    attachUpdater(updater);
    onCheckFinished();
}

void UpdateDialog::setState(const State state)
{
    m_state = state;
    applyTheme();

    const QString currentVer = ProgramUpdater::currentVersionLabel();

    switch (state)
    {
    case State::Checking:
        m_titleLabel->setText(tr("Checking for updates..."));
        m_messageLabel->setText(tr("Connecting to GitHub Releases to check the latest version."));
        m_versionLabel->setText(tr("Current version: %1").arg(currentVer));
        m_versionLabel->show();
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->setRange(0, 0);
        m_progressBar->show();
        m_progressLabel->hide();
        m_releaseLinkLabel->hide();
        m_openPageButton->hide();
        m_secondaryButton->setText(tr("Cancel"));
        m_secondaryButton->setEnabled(true);
        m_secondaryButton->show();
        m_primaryButton->hide();
        break;

    case State::UpToDate:
        m_titleLabel->setText(tr("You are up to date"));
        m_messageLabel->setText(tr("You are already using the latest version of qBittorrent Evolution."));
        m_versionLabel->setText(tr("Current version: %1").arg(currentVer));
        m_versionLabel->show();
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->hide();
        m_progressLabel->hide();
        if (m_updater)
        {
            const QString urlStr = m_updater->getReleaseUrl().toString(QUrl::FullyEncoded);
            m_releaseLinkLabel->setText(u"<a href=\"%1\">%2</a>"_s.arg(urlStr, tr("View release page on GitHub")));
            m_releaseLinkLabel->show();
        }
        else
        {
            m_releaseLinkLabel->hide();
        }
        m_openPageButton->hide();
        m_secondaryButton->setText(tr("Check Again"));
        m_secondaryButton->setEnabled(true);
        m_secondaryButton->show();
        m_primaryButton->setText(tr("Close"));
        m_primaryButton->setEnabled(true);
        m_primaryButton->show();
        break;

    case State::UpdateAvailable:
        {
            const QString newVer = m_updater ? m_updater->getNewVersionLabel() : QString {};
            m_titleLabel->setText(tr("Update available: %1").arg(newVer));
            m_versionLabel->setText(tr("Current version: %1  →  Latest version: %2").arg(currentVer, newVer));
            m_versionLabel->show();

            if (m_updater && m_updater->canAutoInstall())
            {
                const ProgramUpdater::ReleaseAsset asset = m_updater->getMatchedAsset();
                const QString sizeStr = (asset.size > 0) ? Utils::Misc::friendlyUnit(asset.size) : tr("Unknown size");
                m_messageLabel->setText(m_updater->installActionDescription());
                m_assetInfoLabel->setText(tr("Package: %1 (%2)").arg(asset.name, sizeStr));
                m_assetInfoLabel->show();
                m_primaryButton->setText(tr("Download and Install"));
                m_primaryButton->setEnabled(true);
                m_primaryButton->show();
                m_openPageButton->hide();
            }
            else
            {
                m_messageLabel->setText(tr("A new version is available, but no automatic installer package matched this system. You can download it from GitHub Releases."));
                m_assetInfoLabel->hide();
                m_primaryButton->setText(tr("Open Releases Page"));
                m_primaryButton->setEnabled(true);
                m_primaryButton->show();
                m_openPageButton->hide();
            }

            if (m_updater && !m_updater->getReleaseNotes().isEmpty())
            {
                m_notesBrowser->setMarkdown(m_updater->getReleaseNotes());
                m_notesBrowser->show();
            }
            else
            {
                m_notesBrowser->hide();
            }

            m_progressBar->hide();
            m_progressLabel->hide();
            if (m_updater)
            {
                const QString urlStr = m_updater->getReleaseUrl().toString(QUrl::FullyEncoded);
                m_releaseLinkLabel->setText(u"<a href=\"%1\">%2</a>"_s.arg(urlStr, tr("View release notes on GitHub")));
                m_releaseLinkLabel->show();
            }
            m_secondaryButton->setText(tr("Later"));
            m_secondaryButton->setEnabled(true);
            m_secondaryButton->show();
        }
        break;

    case State::Downloading:
        m_titleLabel->setText(tr("Downloading update..."));
        m_messageLabel->setText(tr("Please wait while the update package is being downloaded."));
        m_versionLabel->setText(m_updater ? m_updater->getMatchedAsset().name : QString {});
        m_versionLabel->show();
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->setRange(0, 100);
        m_progressBar->setValue(0);
        m_progressBar->show();
        m_progressLabel->setText(tr("Starting download..."));
        m_progressLabel->show();
        m_releaseLinkLabel->hide();
        m_openPageButton->hide();
        m_secondaryButton->setText(tr("Cancel"));
        m_secondaryButton->setEnabled(true);
        m_secondaryButton->show();
        m_primaryButton->hide();
        break;

    case State::Verifying:
        m_titleLabel->setText(tr("Verifying update..."));
        m_messageLabel->setText(tr("Checking SHA-256 integrity of the downloaded package."));
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->setRange(0, 0);
        m_progressBar->show();
        m_progressLabel->setText(tr("Please wait..."));
        m_progressLabel->show();
        m_releaseLinkLabel->hide();
        m_openPageButton->hide();
        m_secondaryButton->setText(tr("Cancel"));
        m_secondaryButton->setEnabled(true);
        m_secondaryButton->show();
        m_primaryButton->hide();
        break;

    case State::Installing:
        m_titleLabel->setText(tr("Installing update..."));
        m_messageLabel->setText(tr("qBittorrent Evolution will close and restart automatically to finish installing the update."));
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->setRange(0, 0);
        m_progressBar->show();
        m_progressLabel->hide();
        m_releaseLinkLabel->hide();
        m_openPageButton->hide();
        m_secondaryButton->hide();
        m_primaryButton->hide();
        break;

    case State::Error:
        m_titleLabel->setText(tr("Update failed"));
        m_versionLabel->setText(tr("Current version: %1").arg(currentVer));
        m_versionLabel->show();
        m_assetInfoLabel->hide();
        m_notesBrowser->hide();
        m_progressBar->hide();
        m_progressLabel->hide();
        m_releaseLinkLabel->hide();
        m_openPageButton->show();
        m_secondaryButton->setText(tr("Close"));
        m_secondaryButton->setEnabled(true);
        m_secondaryButton->show();
        m_primaryButton->setText(tr("Retry"));
        m_primaryButton->setEnabled(true);
        m_primaryButton->show();
        break;
    }

    adjustSize();
}

void UpdateDialog::onCheckFinished()
{
    if (!m_updater)
        return;

    emit checkCompleted(m_updater);

    switch (m_updater->checkStatus())
    {
    case ProgramUpdater::CheckStatus::UpdateAvailable:
        setState(State::UpdateAvailable);
        break;
    case ProgramUpdater::CheckStatus::UpToDate:
        setState(State::UpToDate);
        break;
    case ProgramUpdater::CheckStatus::Error:
        m_messageLabel->setText(m_updater->lastError().isEmpty()
            ? tr("Failed to check for updates.")
            : m_updater->lastError());
        setState(State::Error);
        break;
    }
}

void UpdateDialog::startDownloadAndInstall()
{
    if (!m_updater)
        return;

    m_lastBytes = 0;
    m_lastSpeed = 0.0;
    m_speedTimer.restart();
    setState(State::Downloading);
    m_updater->startDownload();
}

void UpdateDialog::onDownloadProgress(const qint64 bytesReceived, const qint64 bytesTotal)
{
    if (m_state != State::Downloading)
        return;

    if (bytesTotal > 0)
    {
        if (m_progressBar->maximum() != 100)
            m_progressBar->setRange(0, 100);
        const int percent = static_cast<int>(std::clamp((static_cast<double>(bytesReceived) * 100.0) / static_cast<double>(bytesTotal), 0.0, 100.0));
        m_progressBar->setValue(percent);
    }
    else
    {
        if (m_progressBar->maximum() != 0)
            m_progressBar->setRange(0, 0);
    }

    const qint64 elapsedMs = m_speedTimer.elapsed();
    if (elapsedMs >= 400)
    {
        const qint64 deltaBytes = bytesReceived - m_lastBytes;
        if (deltaBytes >= 0)
            m_lastSpeed = (static_cast<double>(deltaBytes) * 1000.0) / static_cast<double>(elapsedMs);
        m_lastBytes = bytesReceived;
        m_speedTimer.restart();
    }

    const QString receivedStr = Utils::Misc::friendlyUnit(bytesReceived);
    const QString speedStr = (m_lastSpeed > 0.0)
        ? Utils::Misc::friendlyUnit(static_cast<qint64>(m_lastSpeed), true)
        : QString {};

    if (bytesTotal > 0)
    {
        const QString totalStr = Utils::Misc::friendlyUnit(bytesTotal);
        if (!speedStr.isEmpty())
            m_progressLabel->setText(tr("%1 of %2 (%3)").arg(receivedStr, totalStr, speedStr));
        else
            m_progressLabel->setText(tr("%1 of %2").arg(receivedStr, totalStr));
    }
    else
    {
        if (!speedStr.isEmpty())
            m_progressLabel->setText(tr("%1 downloaded (%2)").arg(receivedStr, speedStr));
        else
            m_progressLabel->setText(tr("%1 downloaded").arg(receivedStr));
    }
}

void UpdateDialog::onDownloadVerifying()
{
    setState(State::Verifying);
}

void UpdateDialog::onDownloadFinished(const bool success, const QString &errorMessage)
{
    if (!success)
    {
        if (m_updater && m_updater->wasDownloadCancelled())
        {
            setState(State::UpdateAvailable);
            return;
        }

        m_messageLabel->setText(errorMessage.isEmpty() ? tr("Failed to download the update.") : errorMessage);
        setState(State::Error);
        return;
    }

    setState(State::Installing);

    QString installError;
    if (!m_updater || !m_updater->installUpdate(&installError))
    {
        m_messageLabel->setText(installError.isEmpty()
            ? tr("Failed to start the update installer.")
            : installError);
        setState(State::Error);
        return;
    }

    // Give the UI a brief moment to paint the "Installing" state before closing.
    QTimer::singleShot(300, this, [this]()
    {
        emit installRequested();
    });
}

void UpdateDialog::onPrimaryButtonClicked()
{
    switch (m_state)
    {
    case State::UpToDate:
        close();
        break;
    case State::UpdateAvailable:
        if (m_updater && m_updater->canAutoInstall())
            startDownloadAndInstall();
        else if (m_updater)
            m_updater->updateProgram();
        break;
    case State::Error:
        if (m_updater && (m_updater->checkStatus() == ProgramUpdater::CheckStatus::UpdateAvailable) && m_updater->canAutoInstall())
            startDownloadAndInstall();
        else
            startCheck();
        break;
    default:
        break;
    }
}

void UpdateDialog::onSecondaryButtonClicked()
{
    switch (m_state)
    {
    case State::Checking:
        if (m_updater)
            m_updater->disconnect(this);
        close();
        break;
    case State::Downloading:
    case State::Verifying:
        if (m_updater)
            m_updater->cancelDownload();
        setState(State::UpdateAvailable);
        break;
    case State::UpToDate:
        startCheck();
        break;
    case State::UpdateAvailable:
    case State::Error:
    default:
        close();
        break;
    }
}

void UpdateDialog::closeEvent(QCloseEvent *event)
{
    if (m_state == State::Installing)
    {
        event->ignore();
        return;
    }

    if ((m_state == State::Downloading) || (m_state == State::Verifying))
    {
        if (m_updater)
            m_updater->cancelDownload();
    }

    QDialog::closeEvent(event);
}
