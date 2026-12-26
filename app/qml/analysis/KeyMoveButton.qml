// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic

// The way to the next key move as an icon. If there is none, a tap says why.
Item {
    id: root

    required property Command keyMove

    implicitWidth: button.implicitWidth
    implicitHeight: button.implicitHeight

    IconButton {
        id: button

        anchors.fill: parent
        action: root.keyMove
        icon.source: "qrc:/icons/navigation/key-move.svg"
        Accessible.description: root.keyMove.problem || root.keyMove.explanation
        ToolTip.visible: hovered || hover.hovered || told.running
        ToolTip.delay: told.running ? 0 : 600
        ToolTip.text: root.keyMove.problem || text
    }
    // Not in the button, because it notices nothing while it is disabled.
    HoverHandler { id: hover }
    TapHandler {
        enabled: !button.enabled
        onTapped: told.restart()
    }
    Timer {
        id: told

        interval: 3000
    }
    Connections {
        target: root.keyMove

        function onProblemChanged() {
            told.stop();
        }
    }
}
