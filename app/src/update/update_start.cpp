// SPDX-License-Identifier: GPL-3.0-or-later
#include "update/update_start.h"

#include <QFile>

void confirmUpdatedStart()
{
    const QString marker = qEnvironmentVariable(kUpdateStartVariable);
    // Stockfish and every other program started from here must not answer in its place.
    qunsetenv(kUpdateStartVariable);
    if (marker.isEmpty())
        return;
    QFile file(marker);
    // Only a new file, so that the variable cannot overwrite anything.
    if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly))
        file.write("started\n");
}
