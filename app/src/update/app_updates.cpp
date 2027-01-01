// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_updates.h"

#include "analysis/game_analysis.h"
#include "presentation/presentation.h"
#include "update/app_update_error_text.h"

#include <QLocale>
#include <QSettings>

#include <utility>

namespace {

const auto kDismissedKey = QStringLiteral("appUpdate/dismissed");
constexpr qsizetype kLongestNotes = 3000;

QString megabytes(qint64 bytes)
{
    return QLocale(QLocale::German).toString((bytes + 500'000) / 1'000'000);
}

} // namespace

AppUpdates *AppUpdates::create(QQmlEngine *engine, QJSEngine *)
{
    return new AppUpdates(engine->singletonInstance<GameAnalysis *>("OwlMate", "GameAnalysis"),
                          engine->singletonInstance<Presentation *>("OwlMate", "Presentation"));
}

AppUpdates::AppUpdates(GameAnalysis *analysis, Presentation *presentation, QObject *parent)
    : QObject(parent), analysis_(analysis), presentation_(presentation)
{
    setSource({});
    setInstaller(createAppInstaller(nullptr));
    if (analysis_)
        connect(analysis_, &GameAnalysis::lockedChanged, this, &AppUpdates::updateBlock);
    if (presentation_)
        connect(presentation_, &Presentation::changed, this, &AppUpdates::updateBlock);
    wasBlocked_ = isBlocked();
    connect(&daily_, &DailyCheck::woken, this, &AppUpdates::checkIfDue);
    daily_.start();
}

AppUpdates::~AppUpdates() = default;

void AppUpdates::setSource(const AppUpdateSettings &source)
{
    updater_ = std::make_unique<AppUpdater>(source);
    connectUpdater();
}

void AppUpdates::setInstaller(AppInstaller *installer)
{
    installer_.reset(installer);
    installer_->setParent(nullptr);
    // A game or a presentation may begin while it copies or starts the new version.
    installer_->setLockCheck([this] { return isBlocked(); });
    connect(installer_.get(), &AppInstaller::finished, this, &AppUpdates::finishInstall);
    emit changed();
    emit textChanged();
}

void AppUpdates::connectUpdater()
{
    connect(updater_.get(), &AppUpdater::stateChanged, this, [this] {
        switch (updater_->state()) {
        case AppUpdater::State::Idle: break; // How it ended follows.
        case AppUpdater::State::Checking:
            if (!quiet_)
                setState(Checking);
            break;
        case AppUpdater::State::Downloading: setState(Downloading); break;
        case AppUpdater::State::Verifying: setState(Verifying); break;
        case AppUpdater::State::Ready: break; // ready() follows.
        }
    });
    connect(updater_.get(), &AppUpdater::progressed, this, [this](qint64 bytes) {
        downloaded_ = bytes;
        const int percent = static_cast<int>(progress() * 100);
        if (percent != std::exchange(percent_, percent))
            emit textChanged();
    });
    connect(updater_.get(), &AppUpdater::checked, this, [this](const std::optional<AppRelease> &newest) {
        daily_.remember();
        const bool quiet = std::exchange(quiet_, false);
        if (newest != offer_)
            foundQuietly_ = quiet;
        offer_ = newest;
        setState(Idle);
    });
    connect(updater_.get(), &AppUpdater::ready, this, [this] { setState(Ready); });
    connect(updater_.get(), &AppUpdater::failed, this, &AppUpdates::handleFailure);
}

bool AppUpdates::isBusy() const
{
    const AppUpdater::State state = updater_->state();
    return (state != AppUpdater::State::Idle && state != AppUpdater::State::Ready) || state_ == Installing;
}

QString AppUpdates::current() const
{
    return updater_->settings().running;
}

QString AppUpdates::offeredSize() const
{
    return offer_ && offer_->file ? tr("%1 MB").arg(megabytes(offer_->file->size)) : QString();
}

QString AppUpdates::notes() const
{
    if (!offer_)
        return {};
    const QString notes = offer_->notes.trimmed();
    return notes.size() > kLongestNotes ? notes.first(kLongestNotes) + QStringLiteral(" …") : notes;
}

AppUpdates::Way AppUpdates::way() const
{
    switch (installer_->support().way) {
    case InstallWay::Replace: return Replace;
    case InstallWay::Installer: return Installer;
    case InstallWay::System: return System;
    case InstallWay::OpenPackage: return OpenPackage;
    case InstallWay::LiveContainer: return LiveContainer;
    case InstallWay::LiveContainerFiles: return LiveContainerFiles;
    case InstallWay::Manual: break;
    }
    return Manual;
}

bool AppUpdates::canDownload() const
{
    return offer_ && offer_->file && way() != Manual && !isBlocked();
}

QString AppUpdates::manualText() const
{
    if (!offer_)
        return {};
    if (!offer_->file && way() != Manual)
        return appUpdateErrorText({UpdateError::Code::NoFile}, offer_->version);
    const InstallSupport support = installer_->support();
    switch (support.way == InstallWay::Manual ? support.reason : ManualReason::None) {
    case ManualReason::NotPackaged:
        return tr("Diese Ausgabe von OwlMate wurde nicht aus einem Paket installiert und kann sich nicht selbst ersetzen. Lade die "
                  "neue Version von ihrer Seite.");
    case ManualReason::NoWritePermission:
        return tr("OwlMate darf „%1“ nicht ersetzen. Lade die neue Version von ihrer Seite, oder lege OwlMate in einen Ordner, in "
                  "dem du schreiben darfst.").arg(support.place);
    case ManualReason::NotPossible:
        return tr("Auf diesem Gerät kann sich OwlMate nicht selbst aktualisieren. Lade die neue Version von ihrer Seite und "
                  "installiere sie wie die erste. Deine Partien und Einstellungen bleiben.");
    case ManualReason::SharedInLiveContainer:
        return tr("OwlMate läuft in LiveContainer als geteilte App, deren Dateien nicht in der App „Dateien“ liegen. Starte OwlMate in "
                  "LiveContainer mit „Multitasking“, dann übergibt es neue Versionen selbst. Sonst lade die neue Version von ihrer "
                  "Seite.");
    case ManualReason::None: break;
    }
    return {};
}

QString AppUpdates::installText() const
{
    switch (way()) {
    case Replace: return tr("Installieren und neu starten");
    case Installer: return tr("Installationsprogramm starten");
    case System: return tr("Installieren");
    case OpenPackage: return tr("Paket öffnen");
    case LiveContainer: return tr("An LiveContainer übergeben");
    case LiveContainerFiles: return opensLiveContainer() ? tr("Zu LiveContainer wechseln") : tr("In „Dateien“ bereitlegen");
    case Manual: break;
    }
    return {};
}

bool AppUpdates::opensLiveContainer() const
{
    return way() == LiveContainerFiles && installer_->canOpenInstallerApp() && isReadyToInstall() && !isBlocked();
}

QString AppUpdates::downloadedSize() const
{
    const qint64 bytes = offer_ ? updater_->downloadedBytes(*offer_) : 0;
    return bytes > 0 && state_ != Ready ? tr("%1 MB").arg(megabytes(bytes)) : QString();
}

QString AppUpdates::text() const
{
    const QString version = offered();
    switch (state_) {
    case Checking: return tr("OwlMate sucht auf GitHub nach einer neuen Version.");
    case Downloading:
        return tr("OwlMate %1 wird geladen, %2 von %3 MB.").arg(version, megabytes(downloaded_),
                                                               megabytes(offer_ && offer_->file ? offer_->file->size : 0));
    case Verifying: return tr("OwlMate %1 wird geprüft.").arg(version);
    case Ready:
        if (!problem_.isEmpty())
            return problem_;
        return tr("OwlMate %1 ist geladen, Signatur und Prüfsumme stimmen.").arg(version);
    case Installing:
        switch (way()) {
        case Replace: return tr("OwlMate %1 wird installiert und startet gleich.").arg(version);
        case LiveContainer: return tr("OwlMate %1 wird geprüft und an LiveContainer übergeben.").arg(version);
        case LiveContainerFiles:
            return switching_ ? tr("OwlMate %1 wird geprüft, dann öffnet sich LiveContainer.").arg(version)
                              : tr("OwlMate %1 wird geprüft und in „Dateien“ gelegt.").arg(version);
        case Installer:
        case System:
        case OpenPackage:
        case Manual: break;
        }
        return tr("OwlMate %1 wird an die Installation übergeben.").arg(version);
    case Installed:
    case Failed: return problem_;
    case Idle: break;
    }
    if (isBlocked())
        return appUpdateErrorText({UpdateError::Code::Locked}, version);
    if (offer_) {
        const QString started = downloadedSize();
        return started.isEmpty() ? tr("OwlMate %1 ist verfügbar. Du hast Version %2.").arg(version, current())
                                 : tr("OwlMate %1 ist verfügbar. %2 von %3 sind schon geladen.").arg(version, started, offeredSize());
    }
    return daily_.last().isValid() ? tr("Du hast die neueste Version, OwlMate %1.").arg(current())
                                   : tr("OwlMate hat noch nicht nach einer neuen Version gesucht.");
}

double AppUpdates::progress() const
{
    const qint64 size = offer_ && offer_->file ? offer_->file->size : 0;
    return size > 0 ? static_cast<double>(downloaded_) / static_cast<double>(size) : 0;
}

QString AppUpdates::lastCheckText() const
{
    return daily_.last().isValid()
        ? tr("Zuletzt gesucht am %1 Uhr.").arg(QLocale(QLocale::German).toString(daily_.last().toLocalTime(), QStringLiteral("d. MMMM yyyy 'um' HH:mm")))
        : QString();
}

void AppUpdates::setChecksDaily(bool checks)
{
    if (!daily_.setEnabled(checks))
        return;
    emit checksDailyChanged();
    if (daily_.isDue())
        check();
}

bool AppUpdates::isBlocked() const
{
    return (analysis_ && analysis_->isLocked()) || (presentation_ && presentation_->isActive());
}

QString AppUpdates::notice() const
{
    if (!offer_ || !foundQuietly_ || isBlocked() || QSettings().value(kDismissedKey).toString() == offer_->version)
        return {};
    return tr("OwlMate %1 ist verfügbar.").arg(offer_->version);
}

void AppUpdates::check()
{
    if (updater_->state() == AppUpdater::State::Checking && std::exchange(quiet_, false))
        setState(Checking); // From now on somebody waits for it.
    else
        startCheck(false);
}

void AppUpdates::checkIfDue()
{
    if (daily_.isDue())
        startCheck(true);
}

void AppUpdates::startCheck(bool quietly)
{
    // A search would forget the checked file, which may be on its way to the installation right now. After an
    // installation, it would offer the version that has just been installed.
    if (isBlocked() || isBusy() || isReadyToInstall() || runsElsewhere_)
        return;
    quiet_ = quietly;
    updater_->check();
}

void AppUpdates::download()
{
    if (!canDownload())
        return;
    if (std::exchange(quiet_, false)) {
        updater_->cancel(); // What the user wants goes first.
        daily_.remember();
    }
    if (isBusy())
        return;
    downloaded_ = updater_->downloadedBytes(*offer_);
    percent_ = 0;
    updater_->download(*offer_);
}

void AppUpdates::cancel()
{
    if (!isBusy() || state_ == Installing)
        return;
    updater_->cancel();
    if (!std::exchange(quiet_, false))
        setState(Idle);
}

bool AppUpdates::isReadyToInstall() const
{
    // After Android or the Finder got the file, the user may have cancelled. So only a version that already runs
    // elsewhere ends it.
    return updater_->state() == AppUpdater::State::Ready && state_ != Installing && !runsElsewhere_;
}

void AppUpdates::install()
{
    // That one ends with installEnded().
    if (state_ == Installing)
        return;
    // The app waits for the answer, whatever the reason.
    if (!isReadyToInstall()) {
        emit installEnded(false);
        return;
    }
    if (isBlocked()) {
        setState(Failed, appUpdateErrorText({UpdateError::Code::Locked}, offered()));
        emit installEnded(false);
        return;
    }
    switching_ = installer_->canOpenInstallerApp();
    setState(Installing);
    if (switching_)
        installer_->openInstallerApp();
    else
        installer_->install(updater_->file(), updater_->fileChecksum());
}

bool AppUpdates::canDiscard() const
{
    // Never during a game against a friend or a presentation, as nothing else here
    return isReadyToInstall() && !isBlocked();
}

void AppUpdates::discard()
{
    if (!canDiscard())
        return;
    installer_->discardCopies();
    updater_->forget();
    downloaded_ = 0;
    setState(Idle);
}

void AppUpdates::dismissNotice()
{
    if (offer_)
        QSettings().setValue(kDismissedKey, offer_->version);
    foundQuietly_ = false;
    emit changed();
}

void AppUpdates::setState(State state, const QString &problem)
{
    state_ = state;
    problem_ = problem;
    emit changed();
    emit textChanged();
}

void AppUpdates::handleFailure(const UpdateError &error)
{
    qWarning("App update failed with code %d: %s", static_cast<int>(error.code), qPrintable(error.details));
    const bool quiet = std::exchange(quiet_, false);
    // A search that reached GitHub counts, so that there is at most one a day without being asked.
    if ((quiet || state_ == Checking) && error.code != UpdateError::Code::NoConnection)
        daily_.remember();
    // Nobody waits for the result, and nothing is lost.
    if (quiet) {
        setState(state_, problem_);
        return;
    }
    setState(Failed, appUpdateErrorText(error, offered()));
}

void AppUpdates::finishInstall(const InstallResult &result)
{
    if (state_ != Installing)
        return;
    const QString version = offered();
    using Kind = InstallResult::Kind;
    switch (result.kind) {
    case Kind::Quit:
        if (!isBlocked()) {
            emit installEnded(true);
            return;
        }
        // The new version answered just when a game against a friend or a presentation began. That goes on here.
        runsElsewhere_ = true;
        setState(Installed, tr("OwlMate %1 ist installiert und läuft schon in einem eigenen Fenster. Beende diese Version nach der "
                               "Partie oder der Präsentation.").arg(version));
        break;
    case Kind::HandedOver:
        if (way() == LiveContainer) {
            // LiveContainer replaces the bundle of the running app, and it says nothing while it installs something else.
            setState(Installed, tr("LiveContainer fragt jetzt, ob es OwlMate durch Version %1 ersetzen soll. Wähle dort die vorhandene "
                                   "App und nicht „Neu installieren“. Schließe OwlMate danach und starte es in LiveContainer neu. "
                                   "Deine Partien und Einstellungen bleiben. Erscheint keine Frage, wechsle zu LiveContainer oder "
                                   "tippe noch einmal auf „%2“.").arg(version, installText()));
            break;
        }
        if (way() == LiveContainerFiles) {
            setState(Installed, filesSteps());
            break;
        }
        setState(Installed, tr("Android fragt jetzt, ob OwlMate %1 installiert werden soll. Deine Partien und Einstellungen bleiben. "
                               "Meldet Android einen Fehler, lade die Version von ihrer Seite.").arg(version));
        break;
    case Kind::NeedsPermission:
        setState(Ready, tr("Erlaube OwlMate in den Einstellungen von Android, Apps zu installieren. Tippe danach noch einmal auf "
                           "„%1“.").arg(installText()));
        break;
    case Kind::ManualSteps:
        if (way() == LiveContainerFiles) {
            setState(Installed, filesSteps());
            break;
        }
        setState(Installed, tr("Das Paket von OwlMate %1 ist geöffnet. Beende OwlMate, ziehe die App in den Ordner „Programme“ und "
                               "ersetze die alte. Deine Partien und Einstellungen bleiben.").arg(version));
        break;
    case Kind::Failed:
        // The download stays, so trying again needs no new one.
        if (result.error.code == UpdateError::Code::StartFailed && way() == LiveContainer) {
            setState(Failed, tr("LiveContainer lässt sich nicht öffnen. Lade OwlMate %1 von der Seite der Version und installiere die "
                                "Datei in LiveContainer mit dem Plus oben links und „IPA-Datei installieren“.").arg(version));
            break;
        }
        if (result.error.code == UpdateError::Code::StartFailed && way() == LiveContainerFiles) {
            setState(Failed, tr("LiveContainer lässt sich nicht öffnen. Öffne LiveContainer selbst und installiere die Datei aus „Dateien“ "
                                "unter „%1“ mit dem Plus oben links und „IPA-Datei installieren“.").arg(installer_->support().place));
            break;
        }
        setState(Failed, appUpdateErrorText(result.error, version));
        break;
    }
    emit installEnded(false);
}

QString AppUpdates::filesSteps() const
{
    return tr("OwlMate %1 ist geprüft und liegt in der App „Dateien“ unter „%2“. Wechsle zu LiveContainer, tippe dort auf das Plus "
              "oben links und „IPA-Datei installieren“, wähle die Datei und ersetze die vorhandene App. Deine Partien und "
              "Einstellungen bleiben.")
        .arg(offered(), installer_->support().place);
}

void AppUpdates::updateBlock()
{
    const bool blocked = isBlocked();
    if (blocked == std::exchange(wasBlocked_, blocked))
        return;
    if (blocked && isBusy() && state_ != Installing) {
        const bool quiet = std::exchange(quiet_, false);
        updater_->cancel();
        if (!quiet)
            setState(Failed, appUpdateErrorText({UpdateError::Code::Locked}, offered()));
        return;
    }
    emit changed();
    emit textChanged();
}
