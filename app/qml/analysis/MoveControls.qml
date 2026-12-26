// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Steps through the game, turns the board and switches the drawing mode. The first buttons never change their place.
RowLayout {
    id: root

    required property Commands commands
    // The results of the analysis have no space next to the moves.
    property bool offersAnalysis: false
    // They begin with the coach.
    property bool leadsToCoach: false
    // The way to the next key move, where the coach has no buttons of his own.
    property bool offersKeyMove: false
    readonly property bool showsKeyMove: offersKeyMove && commands.keyMove.available

    signal analysisRequested

    spacing: width >= 7 * Theme.touchSize + 6 * 8 || !(offersAnalysis || showsKeyMove) ? 8 : 3
    uniformCellSizes: true

    component ControlButton: IconButton {
        Layout.fillWidth: true
    }

    ControlButton {
        action: root.commands.toStart
    }
    ControlButton {
        action: root.commands.back
        autoRepeat: true
    }
    ControlButton {
        action: root.commands.forward
        autoRepeat: true
    }
    ControlButton {
        action: root.commands.toEnd
    }
    KeyMoveButton {
        Layout.fillWidth: true
        visible: root.showsKeyMove
        keyMove: root.commands.keyMove
    }
    ControlButton {
        action: root.commands.flip
    }
    ControlButton {
        action: root.commands.draw
        primary: checked
    }
    ControlButton {
        visible: root.offersAnalysis
        text: root.leadsToCoach ? qsTr("Coach und Analyse") : qsTr("Analyse")
        icon.source: "qrc:/icons/analysis/" + (root.leadsToCoach ? "coach" : "overview") + ".svg"
        onClicked: root.analysisRequested()
    }
}
