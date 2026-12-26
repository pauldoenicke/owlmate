// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/app_update_error_text.h"

#include <QCoreApplication>
#include <QLocale>

namespace {

struct Text
{
    Q_DECLARE_TR_FUNCTIONS(AppUpdateError)
};

} // namespace

QString appUpdateErrorText(const UpdateError &error, const QString &version)
{
    using enum UpdateError::Code;
    switch (error.code) {
    case NoConnection:
        return Text::tr("GitHub ist nicht erreichbar. Prüfe die Internetverbindung und versuche es noch einmal.");
    case ConnectionLost:
        return Text::tr("Die Verbindung ist abgebrochen. Du kannst den Download fortsetzen.");
    case InsecureConnection:
        return Text::tr("Es kommt keine sichere Verbindung zu GitHub zustande. Prüfe Datum und Uhrzeit des Geräts und dein Netzwerk.");
    case RedirectRefused:
        return Text::tr("Der Download führt zu einer fremden Adresse. OwlMate hat ihn deshalb abgebrochen.");
    case RateLimited:
        if (error.retryAt.isValid())
            return Text::tr("GitHub beantwortet gerade keine weiteren Anfragen. Versuche es ab %1 Uhr noch einmal.")
                .arg(QLocale(QLocale::German).toString(error.retryAt.toLocalTime().addSecs(59).time(), QStringLiteral("HH:mm")));
        return Text::tr("GitHub beantwortet gerade keine weiteren Anfragen. Versuche es in einer Stunde noch einmal.");
    case ServerFailure:
        return Text::tr("GitHub hat gerade ein Problem. Versuche es später noch einmal.");
    case InvalidAnswer:
        return Text::tr("Die Antwort von GitHub ist nicht lesbar. Versuche es später noch einmal.");
    case NoFile:
        return Text::tr("OwlMate %1 ist erschienen, aber ohne eine Datei für dieses System. Auf der Seite der Version steht, was es "
                        "gibt.").arg(version);
    case NoChecksum:
        return Text::tr("OwlMate %1 hat keine Prüfsumme für dieses System. Ohne sie installiert OwlMate nichts.").arg(version);
    case WrongChecksum:
        return Text::tr("Die geladene Datei stimmt nicht mit ihrer Prüfsumme überein und wurde gelöscht. Installiert wurde nichts. Lade "
                        "OwlMate %1 noch einmal.").arg(version);
    case TooLarge:
        return Text::tr("Die Datei von OwlMate %1 ist unerwartet groß und wurde nicht installiert.").arg(version);
    case NoSpace:
        return Text::tr("Für OwlMate %1 ist nicht genug Speicherplatz frei. Schaffe Platz und versuche es noch einmal.").arg(version);
    case CannotWrite:
        return Text::tr("OwlMate %1 lässt sich nicht speichern oder installieren. Prüfe den freien Speicherplatz und die Schreibrechte, "
                        "oder lade die Version von ihrer Seite.").arg(version);
    case NoSigningKey:
        return Text::tr("Diese Ausgabe von OwlMate enthält keinen Schlüssel, um neue Versionen zu prüfen. Sie installiert deshalb "
                        "nichts selbst. Lade OwlMate %1 von der Seite der Version.").arg(version);
    case NoSignature:
        return Text::tr("OwlMate %1 ist noch nicht signiert. Ohne Signatur installiert OwlMate nichts. Versuche es später noch einmal "
                        "oder lade die Version von ihrer Seite.").arg(version);
    case WrongSignature:
        return Text::tr("Die Signatur von OwlMate %1 ist ungültig. Die Version stammt vielleicht nicht vom Entwickler und wird nicht "
                        "installiert.").arg(version);
    case StartFailed:
        return Text::tr("OwlMate %1 ist nicht gestartet. Deine bisherige Version bleibt, du kannst sie weiter verwenden.").arg(version);
    case Locked:
        return Text::tr("Während einer Partie gegen einen Freund oder einer Präsentation lädt und installiert OwlMate keine neue Version.");
    case Busy: // Another window holds app-update/.
        return Text::tr("Ein anderes Fenster von OwlMate lädt gerade eine neue Version oder hält sie zur Installation bereit. "
                        "Installiere sie dort, oder schließe das andere Fenster und versuche es noch einmal.");
    // Only for archives of Stockfish
    case DamagedArchive:
    case UnsafeArchive:
    case TrialFailed:
        break;
    }
    return Text::tr("OwlMate %1 lässt sich gerade nicht installieren. Versuche es später noch einmal.").arg(version);
}
