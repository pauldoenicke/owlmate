// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/file_checksum.h"

#include <QCryptographicHash>
#include <QIODevice>

namespace {

constexpr qint64 kChunk = 1024 * 1024;

} // namespace

std::optional<QByteArray> sha256Of(QIODevice &file, const std::atomic_bool &cancelled)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        if (cancelled)
            return std::nullopt;
        const QByteArray data = file.read(kChunk);
        if (data.isEmpty())
            return std::nullopt;
        hash.addData(data);
    }
    return hash.result();
}
