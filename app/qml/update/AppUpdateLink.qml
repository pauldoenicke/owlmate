// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Leads from the settings to new versions of the app.
ColumnLayout {
    id: root

    required property Command command

    spacing: 6

    AppText {
        Layout.fillWidth: true
        text: AppUpdates.offered ? qsTr("Du hast OwlMate %1. Version %2 ist verfügbar.").arg(AppUpdates.current).arg(AppUpdates.offered)
                                 : qsTr("Du hast OwlMate %1.").arg(AppUpdates.current)
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
    AppButton {
        Layout.fillWidth: true
        action: root.command
    }
}
