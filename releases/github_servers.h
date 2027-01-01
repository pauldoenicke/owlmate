// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QString>
#include <QUrl>

// The servers of GitHub that releases come from. Nothing else may answer, also not after a redirect.
struct GitHubServers {
    QUrl api = QUrl(QStringLiteral("https://api.github.com"));
    QUrl site = QUrl(QStringLiteral("https://github.com"));
    // The site redirects downloads to one of these.
    QList<QUrl> storage = {QUrl(QStringLiteral("https://release-assets.githubusercontent.com")),
                           QUrl(QStringLiteral("https://objects.githubusercontent.com"))};

    // Address on one of the servers
    static QUrl address(const QUrl &server, const QString &path, const QString &query = {})
    {
        QUrl url = server;
        url.setPath(u'/' + path);
        url.setQuery(query);
        return url;
    }
    // Where downloads may lead
    QList<QUrl> downloads() const { return QList<QUrl>{site} + storage; }
};
