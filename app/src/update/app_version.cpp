// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_version.h"

#include <QList>
#include <QRegularExpression>

#include <algorithm>
#include <compare>
#include <optional>

namespace {

struct Parsed {
    QList<qulonglong> numbers;
    QStringList preRelease; // empty for a final version
};

std::optional<Parsed> parse(const QString &version)
{
    // Numbers without leading zeros, as semver requires. Build metadata after + is not used by the releases.
    static const QRegularExpression form(QStringLiteral(
        R"(^(0|[1-9]\d{0,8})\.(0|[1-9]\d{0,8})\.(0|[1-9]\d{0,8})(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?$)"));
    const QRegularExpressionMatch match = form.match(version);
    if (!match.hasMatch())
        return std::nullopt;
    Parsed parsed{{match.captured(1).toULongLong(), match.captured(2).toULongLong(), match.captured(3).toULongLong()}, {}};
    if (match.hasCaptured(4))
        parsed.preRelease = match.captured(4).split(u'.');
    return parsed;
}

bool isNumber(const QString &part)
{
    return !part.isEmpty() && std::ranges::all_of(part, [](QChar c) { return c.isDigit() && c.unicode() < 128; });
}

// Rule 11 of semver: numbers compare as numbers and come before words, and more parts win if all others are equal.
std::strong_ordering compareParts(const QStringList &a, const QStringList &b)
{
    for (qsizetype i = 0; i < std::min(a.size(), b.size()); ++i) {
        const bool numberA = isNumber(a[i]);
        const bool numberB = isNumber(b[i]);
        if (numberA && numberB) {
            // Longer numbers without leading zeros are larger.
            if (const auto order = a[i].size() <=> b[i].size(); order != 0)
                return order;
        } else if (numberA != numberB) {
            return numberA ? std::strong_ordering::less : std::strong_ordering::greater;
        }
        if (const int order = QString::compare(a[i], b[i], Qt::CaseSensitive); order != 0)
            return order <=> 0;
    }
    return a.size() <=> b.size();
}

} // namespace

bool isAppVersion(const QString &version)
{
    return parse(version).has_value();
}

bool isNewerAppVersion(const QString &version, const QString &than)
{
    const std::optional<Parsed> a = parse(version);
    const std::optional<Parsed> b = parse(than);
    if (!a || !b)
        return false;
    if (a->numbers != b->numbers)
        return a->numbers > b->numbers;
    // A final version is newer than its pre-releases.
    if (a->preRelease.isEmpty() || b->preRelease.isEmpty())
        return a->preRelease.isEmpty() && !b->preRelease.isEmpty();
    return compareParts(a->preRelease, b->preRelease) > 0;
}
