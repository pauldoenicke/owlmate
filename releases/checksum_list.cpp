// SPDX-License-Identifier: GPL-3.0-or-later
#include "releases/checksum_list.h"

#include <QList>

#include <algorithm>

namespace {

constexpr qsizetype kDigits = 64;

bool isHexadecimal(QByteArrayView text)
{
    return std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); });
}

} // namespace

std::optional<QHash<QString, QByteArray>> readChecksums(const QByteArray &text)
{
    QHash<QString, QByteArray> sums;
    for (QByteArray line : text.split('\n')) {
        if (line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty())
            continue;
        if (line.size() < kDigits + 3 || !isHexadecimal(line.first(kDigits)) || line[kDigits] != ' '
            || (line[kDigits + 1] != ' ' && line[kDigits + 1] != '*'))
            return std::nullopt;
        const QString name = QString::fromUtf8(line.sliced(kDigits + 2));
        // sha256sum marks names with a backslash or a line break with a backslash at the start.
        if (name.contains(u'/') || name.contains(u'\\') || sums.contains(name))
            return std::nullopt;
        sums.insert(name, QByteArray::fromHex(line.first(kDigits)));
    }
    return sums;
}
