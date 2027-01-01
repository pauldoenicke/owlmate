// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/app_installer.h"
#include "update/replace_and_restart.h"

#include <QProcess>

#include <chrono>
#include <functional>
#include <memory>

// macOS: copies OwlMate.app out of the .dmg in the place of the running one and starts it. Whatever fails before, the
// .dmg is opened instead and the user finishes by hand. Uses only programs of the system, so the tests can replace them.
class MacInstaller : public AppInstaller
{
    Q_OBJECT

public:
    struct Tools {
        QString hdiutil = QStringLiteral("/usr/bin/hdiutil");
        QString ditto = QStringLiteral("/usr/bin/ditto");
        std::function<bool(const QString &file)> open; // shows the .dmg in the Finder
        std::chrono::milliseconds commandTimeout{120'000};
    };

    // bundle: the running OwlMate.app, empty if the app does not run from one
    MacInstaller(const QString &bundle, const QString &markerFolder, std::chrono::milliseconds startTimeout, Tools tools,
                 QObject *parent = nullptr);
    ~MacInstaller() override;

    InstallSupport support() const override;
    void install(const QString &file, const QByteArray &sha256) override;

    // The bundle that contains the running program, empty if there is none
    static QString runningBundle();

private:
    void attach();
    void run(const QString &program, const QStringList &arguments, std::function<void(bool done)> next);
    void detach(std::function<void()> next);
    void openInstead();

    const QString bundle_;
    const QString markerFolder_;
    const std::chrono::milliseconds startTimeout_;
    const Tools tools_;
    QString file_;
    QString mountPoint_;
    std::unique_ptr<QProcess> process_;
    std::unique_ptr<ReplaceAndRestart> replacement_;
};
