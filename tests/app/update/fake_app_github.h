// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "tests/releases/signing_keys.h"
#include "tests/sources/test_server.h"
#include "update/app_update_settings.h"

#include <QCryptographicHash>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <memory>
#include <optional>

// Local servers that answer like GitHub for the releases of the app: one with the list and the downloads, which it
// redirects to another one, as GitHub does. The releases are signed with a key that exists only during the test.
class FakeAppGitHub
{
public:
    static inline const QString kEnd = QStringLiteral("linux-x86_64.AppImage");
    // The kind of package of the system that is played, for example "ios-unsigniert.ipa"
    QString end = kEnd;

    struct Release {
        QString version;
        QByteArray file = "new version\n";
        bool draft = false;
        bool prerelease = false;
        bool withChecksums = true;
        bool withSignature = true;
        bool withFile = true;
        const SigningKey *signer = nullptr; // another key than the one of the app, if set
        std::optional<QByteArray> signature = {}; // instead of a real one
        std::optional<QByteArray> fileSum = {}; // in SHA256SUMS, instead of the right one
        std::optional<QString> digest = {}; // that GitHub reports, instead of the right one
        qint64 size = -1; // that GitHub reports, instead of the right one
        QString notes = QStringLiteral("Neu: Updates der App");
    };

    void add(const Release &release)
    {
        const QString tag = u'v' + release.version;
        const QString name = appFileName(release.version, end);
        const QByteArray sum = QCryptographicHash::hash(release.file, QCryptographicHash::Sha256);
        const QByteArray sums = release.fileSum.value_or(sum).toHex() + "  " + name.toUtf8() + '\n'
            + QByteArray(64, 'c') + "  OwlMate-" + release.version.toUtf8() + "-web.zip\n";
        const QByteArray signature = release.signature.value_or((release.signer ? *release.signer : key).sign(sums));
        QJsonArray assets;
        auto addAsset = [&](const QString &asset, const QByteArray &content, const QString &digest, qint64 size) {
            files.insert(tag + u'/' + asset, content);
            assets.append(QJsonObject{{"name", asset}, {"size", size < 0 ? content.size() : size}, {"digest", digest},
                                      {"browser_download_url", "https://example.com/elsewhere"}});
        };
        auto digestOf = [](const QByteArray &content) {
            return QStringLiteral("sha256:") + QString::fromLatin1(QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex());
        };
        if (release.withFile)
            addAsset(name, release.file, release.digest.value_or(digestOf(release.file)), release.size);
        addAsset(appFileName(release.version, QStringLiteral("windows-x64.exe")), "windows", digestOf("windows"), -1);
        if (release.withChecksums)
            addAsset(kChecksumsName, sums, digestOf(sums), -1);
        if (release.withSignature)
            addAsset(kSignatureName, signature, digestOf(signature), -1);
        releases.prepend(QJsonObject{{"tag_name", tag}, {"draft", release.draft}, {"prerelease", release.prerelease},
                                     {"body", release.notes}, {"assets", assets}});
    }

    AppUpdateSettings settings(const QString &folder) const
    {
        AppUpdateSettings settings;
        settings.servers.api = site.url();
        settings.servers.site = site.url();
        settings.servers.storage = {storage.url()};
        settings.running = QStringLiteral("0.1.0");
        settings.fileEnd = end;
        settings.publicKey = key.publicKey();
        settings.folder = folder;
        settings.timeout = std::chrono::seconds(20);
        return settings;
    }

    int searches() const { return static_cast<int>(site.paths().filter(QStringLiteral("/repos/")).size()); }
    int downloads(const QString &name) const { return static_cast<int>(storage.paths().filter(name).size()); }
    int requests() const { return static_cast<int>(site.requests.size() + storage.requests.size()); }

    SigningKey key;
    QJsonArray releases;
    QHash<QString, QByteArray> files; // by tag and name
    std::optional<TestResponse> listAnswer;
    std::function<TestResponse(const TestRequest &)> storageAnswer;
    std::optional<QUrl> redirect; // for downloads, instead of the storage

    TestServer storage{[this](const TestRequest &request) { return storageAnswer ? storageAnswer(request) : part(request); }};
    TestServer site{[this](const TestRequest &request) -> TestResponse {
        if (request.path.startsWith(QStringLiteral("/repos/pauldoenicke/owlmate/releases")))
            return listAnswer.value_or(TestResponse{.body = QJsonDocument(releases).toJson()});
        const QString start = QStringLiteral("/pauldoenicke/owlmate/releases/download/");
        if (!request.path.startsWith(start))
            return {.status = 404};
        const QUrl target = redirect.value_or(storage.url());
        return {.status = 302, .headers = {"Location: " + target.toEncoded() + '/' + request.path.sliced(start.size()).toUtf8() + "?secret=1"}};
    }};

    // The file, from the first byte that was asked for
    TestResponse part(const TestRequest &request) const
    {
        const QString path = request.path.sliced(1).section(u'?', 0, 0);
        if (!files.contains(path))
            return {.status = 404};
        const QByteArray file = files.value(path);
        const QByteArray range = request.headers.value("range");
        if (range.isEmpty())
            return {.body = file};
        const qint64 start = range.sliced(6).chopped(1).toLongLong();
        return {.status = 206, .body = file.sliced(start),
                .headers = {"Content-Range: bytes " + QByteArray::number(start) + '-' + QByteArray::number(file.size() - 1) + '/'
                            + QByteArray::number(file.size())}};
    }
};
