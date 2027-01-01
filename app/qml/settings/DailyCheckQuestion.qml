// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Asks once whether the app may look for new versions without being told to.
Rectangle {
    id: root

    property string question: qsTr("Soll OwlMate einmal am Tag nach neuen Versionen suchen?")

    signal answered(yes: bool)

    implicitHeight: column.implicitHeight + 24
    radius: Theme.radius
    color: "transparent"
    border.color: Theme.dim

    ColumnLayout {
        id: column

        x: 12
        y: 12
        width: parent.width - 24
        spacing: 8

        AppText {
            Layout.fillWidth: true
            text: root.question
            font.weight: Font.DemiBold
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Dafür fragt die App GitHub. Geladen wird nur, was du bestätigst.")
            color: Theme.dim
            font.pixelSize: Theme.px(14)
        }
        Flow {
            Layout.fillWidth: true
            spacing: 8

            AppButton {
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Ja, täglich")
                onClicked: root.answered(true)
            }
            AppButton {
                width: Math.min(implicitWidth, parent.width)
                text: qsTr("Nein")
                onClicked: root.answered(false)
            }
        }
    }
}
