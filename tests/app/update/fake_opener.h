// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "update/live_container_installer.h"

#include <QByteArrayList>

// Opens nothing, but notes the addresses and answers as the test wants, like UIApplication for LiveContainer.
struct FakeOpener {
    QByteArrayList urls;
    bool opens = true;

    LiveContainerInstaller::Opener function()
    {
        return [this](const QByteArray &url, std::function<void(bool)> done) {
            urls.append(url);
            done(opens);
        };
    }
};
