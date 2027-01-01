// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_updater.h"

#include "releases/file_checksum.h"
#include "update/release_verification.h"

#include <QDir>
#include <QFileInfo>
#include <QThread>

#include <atomic>
#include <utility>

namespace {

constexpr auto kPartEnd = QLatin1StringView(".part");
// Held by the window whose download is in the folder, from the download until it ends or forgets it
constexpr auto kLockName = QLatin1StringView(".lock");

} // namespace

// Shared with the thread, which may outlive this object.
struct AppUpdater::Hashing {
    std::atomic_bool cancelled = false;
    std::optional<QByteArray> sum;
};

AppUpdater::AppUpdater(const AppUpdateSettings &settings, QObject *parent)
    : QObject(parent), settings_(settings), transfer_(settings.timeout), lock_(settings.folder + u'/' + kLockName)
{
    // Never stale by its age, because a download may take long. A lock whose process has ended counts as left over,
    // as far as the system can tell: on the desktop the number of a process is not given again soon.
    lock_.setStaleLockTime(0);
    connect(&transfer_, &HttpTransfer::progressed, this, [this](qint64 bytes) {
        if (step_ == Step::File)
            emit progressed(bytes);
    });
    connect(&transfer_, &HttpTransfer::finished, this, [this](const std::optional<UpdateError> &error) {
        part_.close();
        // Listed, but gone: the same as a release without them
        const bool missing = error && error->code == UpdateError::Code::ServerFailure && error->details == u"HTTP 404";
        if (missing && step_ == Step::Checksums)
            fail({UpdateError::Code::NoChecksum, kChecksumsName});
        else if (missing && step_ == Step::Signature)
            fail({UpdateError::Code::NoSignature, kSignatureName});
        else if (error && error->code == UpdateError::Code::TooLarge && step_ != Step::File)
            fail({UpdateError::Code::InvalidAnswer, error->details});
        else if (error)
            fail(*error);
        else
            received();
    });
}

AppUpdater::~AppUpdater()
{
    blockSignals(true);
    stopWork();
}

void AppUpdater::check()
{
    if (state_ != State::Idle && state_ != State::Ready)
        return;
    setState(State::Checking);
    fetch(Step::List, GitHubServers::address(settings_.servers.api, QStringLiteral("repos/%1/releases").arg(settings_.repository),
                                             QStringLiteral("per_page=20")),
          settings_.maxListBytes);
}

void AppUpdater::download(const AppRelease &release)
{
    if (state_ != State::Idle && state_ != State::Ready)
        return;
    release_ = release;
    expected_.clear();
    setState(State::Downloading);
    using enum UpdateError::Code;
    // Nothing is loaded that could not be installed anyway.
    if (!release.file || release.file->size <= 0)
        failLater({NoFile, settings_.fileEnd});
    else if (release.file->size > settings_.maxFileBytes)
        failLater({TooLarge, QStringLiteral("%1 bytes").arg(release.file->size)});
    else if (settings_.publicKey.isEmpty())
        failLater({NoSigningKey, QStringLiteral("The app was built without a key")});
    else if (!release.checksums)
        failLater({NoChecksum, kChecksumsName});
    else if (!release.signature)
        failLater({NoSignature, kSignatureName});
    else if (!QDir().mkpath(settings_.folder))
        failLater({CannotWrite, settings_.folder});
    else if (!takeFolder())
        failLater({Busy, QStringLiteral("Another window loads or keeps a version")});
    else
        fetch(Step::Checksums, downloadAddress(kChecksumsName), settings_.maxChecksumBytes);
}

bool AppUpdater::takeFolder()
{
    if (!settings_.onlyOneWindow)
        return lock_.isLocked() || lock_.tryLock(0);
    // Left over from an earlier version or a test, never from a running window
    QFile::remove(lock_.fileName());
    return true;
}

void AppUpdater::forget()
{
    if (state_ != State::Ready)
        return;
    QFile::remove(finalPath());
    QFile::remove(partPath());
    expected_.clear();
    setState(State::Idle);
}

void AppUpdater::cancel()
{
    if (state_ == State::Idle || state_ == State::Ready)
        return;
    stopWork();
    setState(State::Idle);
}

qint64 AppUpdater::downloadedBytes(const AppRelease &release) const
{
    if (!release.file)
        return 0;
    const QString name = settings_.folder + u'/' + release.file->name;
    return qMin(qMax(QFileInfo(name).size(), QFileInfo(name + kPartEnd).size()), release.file->size);
}

void AppUpdater::setState(State state)
{
    if (state == state_)
        return;
    state_ = state;
    // Nothing of this window waits in the folder any longer.
    if (state == State::Idle && lock_.isLocked())
        lock_.unlock();
    emit stateChanged();
}

void AppUpdater::fetch(Step step, const QUrl &url, qint64 maxBytes)
{
    step_ = step;
    buffer_.close();
    buffer_.setData({});
    buffer_.open(QIODevice::WriteOnly);
    transfer_.get(url, step == Step::List ? QList<QUrl>{settings_.servers.api} : settings_.servers.downloads(), &buffer_, maxBytes);
}

void AppUpdater::received()
{
    switch (step_) {
    case Step::List: {
        const std::optional<QList<GitHubRelease>> releases = readReleases(buffer_.data());
        if (!releases) {
            fail({UpdateError::Code::InvalidAnswer, QStringLiteral("No list of releases")});
            return;
        }
        setState(State::Idle);
        // With a key, an unsigned release could only fail. Without one, the app only links to the page.
        emit checked(newestAppRelease(*releases, settings_.running, settings_.fileEnd, !settings_.publicKey.isEmpty()));
        return;
    }
    case Step::Checksums:
        checksums_ = buffer_.data();
        fetch(Step::Signature, downloadAddress(kSignatureName), settings_.maxSignatureBytes);
        return;
    case Step::Signature:
        checkSignature();
        return;
    case Step::File:
        verifyFile();
        return;
    }
}

void AppUpdater::checkSignature()
{
    const auto expected = checksumToExpect(checksums_, buffer_.data(), settings_.publicKey, *release_.file);
    if (const auto *error = std::get_if<UpdateError>(&expected)) {
        fail(*error);
        return;
    }
    expected_ = std::get<QByteArray>(expected);
    fetchFile();
}

void AppUpdater::fetchFile()
{
    // Only one version waits at a time.
    const QStringList names = QDir(settings_.folder).entryList(QDir::Files | QDir::Hidden | QDir::System);
    for (const QString &name : names) {
        if (name != release_.file->name && name != release_.file->name + kPartEnd && !name.startsWith(kLockName))
            QFile::remove(settings_.folder + u'/' + name);
    }
    // Loaded before, for example when the installation was not started.
    if (QFileInfo(finalPath()).size() == release_.file->size && !QFileInfo(finalPath()).isSymLink()) {
        verifyFile();
        return;
    }
    QFile::remove(finalPath());
    qint64 present = QFileInfo(partPath()).size();
    // Nothing is written through a link.
    if (present > release_.file->size || QFileInfo(partPath()).isSymLink()) {
        QFile::remove(partPath());
        present = 0;
    }
    // The installation may need a copy, for example the AppImage beside the old one.
    const qint64 needed = release_.file->size - present + release_.file->size;
    if (settings_.freeBytes(settings_.folder) < needed) {
        failLater({UpdateError::Code::NoSpace, QStringLiteral("%1 bytes needed").arg(needed)});
        return;
    }
    if (present == release_.file->size) {
        verifyFile();
        return;
    }
    part_.setFileName(partPath());
    if (!part_.open(QIODevice::ReadWrite | QIODevice::Unbuffered)) {
        failLater({UpdateError::Code::CannotWrite, part_.errorString()});
        return;
    }
    step_ = Step::File;
    transfer_.resume(downloadAddress(release_.file->name), settings_.servers.downloads(), &part_, release_.file->size);
}

void AppUpdater::verifyFile()
{
    setState(State::Verifying);
    const QString path = QFileInfo::exists(finalPath()) ? finalPath() : partPath();
    hashing_ = std::make_shared<Hashing>();
    QThread *thread = QThread::create([work = hashing_, path] {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly))
            work->sum = sha256Of(file, work->cancelled);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, this, [this, work = hashing_, path] {
        if (work != hashing_)
            return; // cancelled in the meantime
        hashing_.reset();
        if (!work->sum) {
            fail({UpdateError::Code::CannotWrite, path});
        } else if (*work->sum != expected_) {
            // Whatever arrived is not usable, so the next attempt begins again.
            QFile::remove(path);
            fail({UpdateError::Code::WrongChecksum, QString::fromLatin1(work->sum->toHex())});
        } else if (path != finalPath() && !QFile::rename(path, finalPath())) {
            fail({UpdateError::Code::CannotWrite, finalPath()});
        } else {
            setState(State::Ready);
            emit ready(finalPath());
        }
    });
    thread->start();
}

void AppUpdater::fail(const UpdateError &error)
{
    if (error.code == UpdateError::Code::TooLarge && step_ == Step::File) {
        part_.close();
        QFile::remove(partPath());
    }
    stopWork();
    setState(State::Idle);
    emit failed(error);
}

void AppUpdater::failLater(const UpdateError &error)
{
    task_ = std::make_unique<QObject>();
    QMetaObject::invokeMethod(task_.get(), [this, error] { fail(error); }, Qt::QueuedConnection);
}

void AppUpdater::stopWork()
{
    task_.reset();
    transfer_.cancel();
    part_.close();
    if (hashing_)
        std::exchange(hashing_, nullptr)->cancelled = true;
}

QUrl AppUpdater::downloadAddress(const QString &name) const
{
    return GitHubServers::address(settings_.servers.site,
                                  QStringLiteral("%1/releases/download/%2/%3").arg(settings_.repository, release_.tag, name));
}

QString AppUpdater::finalPath() const
{
    return release_.file ? settings_.folder + u'/' + release_.file->name : QString();
}

QString AppUpdater::partPath() const
{
    return finalPath() + kPartEnd;
}
