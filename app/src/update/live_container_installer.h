// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"
#include "update/live_container.h"

#include <functional>

// The iPhone inside LiveContainer, which signs the unsigned .ipa itself. Only the opening of addresses is iOS, so the
// rest is tested on every system.
// - Multitask mode: hands the checked file to LiveContainer, which asks whether to replace OwlMate.
// - Normal mode: LiveContainer refuses installations while an app runs in its process
//   (TweakLoader/UIKit+GuestHooks.m:513-515). So the checked file goes to the Documents folder of OwlMate, which
//   LiveContainer shows in Files, and the second step switches to LiveContainer, where its install button installs it.
class LiveContainerInstaller : public AppInstaller
{
    Q_OBJECT

public:
    // Opens an address and tells whether iOS took it. May answer before it returns or later, on this thread.
    using Opener = std::function<void(const QByteArray &url, std::function<void(bool opened)> done)>;

    struct Setup {
        LiveContainerMode mode = LiveContainerMode::Normal;
        QString lcHomePath; // LC_HOME_PATH
        QString documents; // the Documents folder of OwlMate
        QString running; // version
    };

    // Deletes packages in the Documents folder that are installed by now.
    LiveContainerInstaller(const Setup &setup, Opener opener, QObject *parent = nullptr);

    InstallSupport support() const override;
    void install(const QString &file, const QByteArray &sha256) override;
    bool canOpenInstallerApp() const override { return !prepared_.isEmpty(); }
    void openInstallerApp() override;
    void discardCopies() override;

    // The copy in the Documents folder, empty if there is none
    QString prepared() const { return prepared_; }

private:
    void open(const QByteArray &url, const QString &file, InstallResult::Kind success);
    void finish(const InstallResult &result);

    const Setup setup_;
    const Opener opener_;
    QString prepared_;
    QByteArray sha256_;
};

// Outside LiveContainer only the page of the release, as before
AppInstaller *createIosInstaller(const QString &lcHomePath, const QString &lpHomePath, const QString &documents,
                                 const QString &running, LiveContainerInstaller::Opener opener, QObject *parent);
