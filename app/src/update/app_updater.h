// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "releases/http_transfer.h"
#include "releases/update_error.h"
#include "update/app_release.h"
#include "update/app_update_settings.h"

#include <QBuffer>
#include <QFile>
#include <QLockFile>
#include <QObject>

#include <memory>
#include <optional>

// Looks for newer releases of the app and loads the file for this system. The signature of the checksums is checked
// before the file is loaded at all, the file itself afterwards. Installing is the task of an AppInstaller.
// Does one thing at a time. Nothing here waits for the disk or the network for longer than a moment.
class AppUpdater : public QObject
{
    Q_OBJECT

public:
    enum class State { Idle, Checking, Downloading, Verifying, Ready };
    Q_ENUM(State)

    explicit AppUpdater(const AppUpdateSettings &settings = {}, QObject *parent = nullptr);
    ~AppUpdater() override;

    State state() const { return state_; }
    const AppUpdateSettings &settings() const { return settings_; }

    // Both only work while Idle or Ready and end with one signal after returning, unless cancelled.
    void check();
    void download(const AppRelease &release);
    // What has been loaded stays, so that the next download continues.
    void cancel();
    // Deletes the checked file while Ready, and gives the folder free for other windows.
    void forget();

    // The checked file, only while Ready
    QString file() const { return state_ == State::Ready ? finalPath() : QString(); }
    QByteArray fileChecksum() const { return expected_; }
    // Bytes that an interrupted download has left behind
    qint64 downloadedBytes(const AppRelease &release) const;

signals:
    void stateChanged();
    // The newest release that is newer than the running version, empty if there is none
    void checked(const std::optional<AppRelease> &newest);
    void progressed(qint64 bytes);
    void ready(const QString &file);
    void failed(const UpdateError &error);

private:
    enum class Step { List, Checksums, Signature, File };
    struct Hashing;

    void setState(State state);
    bool takeFolder();
    void fetch(Step step, const QUrl &url, qint64 maxBytes);
    void received();
    void checkSignature();
    void fetchFile();
    void verifyFile();
    void fail(const UpdateError &error);
    void failLater(const UpdateError &error);
    void stopWork();
    QUrl downloadAddress(const QString &name) const;
    QString finalPath() const;
    QString partPath() const;

    const AppUpdateSettings settings_;
    State state_ = State::Idle;
    HttpTransfer transfer_;
    Step step_ = Step::List;
    QBuffer buffer_;
    QByteArray checksums_;
    AppRelease release_;
    QByteArray expected_; // checksum of the file, from the signed list
    QFile part_;
    QLockFile lock_;
    std::shared_ptr<Hashing> hashing_;
    std::unique_ptr<QObject> task_; // for what follows later
};
