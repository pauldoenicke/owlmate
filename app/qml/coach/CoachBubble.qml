// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// What the coach says about the move on the board, or why he says nothing. Scrolls if the text is too long.
ScrollColumn {
    id: root

    // Shows with a soft edge that the text goes on, instead of cutting through a line.
    property bool fades: false
    // Less text, for a small panel
    property bool brief: false
    property int textSize: 15
    readonly property real lineHeight: line.implicitHeight
    readonly property bool cut: contentHeight > height + 1

    // A tap on a text that is not completely in view
    signal enlargeRequested

    component Fade: Rectangle {
        required property bool atTop

        // Not a part of what scrolls
        parent: root
        width: root.width
        height: Math.min(root.height / 2, Theme.px(root.textSize * 1.4))
        y: atTop ? 0 : root.height - height
        gradient: Gradient {
            GradientStop { position: atTop ? 1 : 0; color: Qt.alpha(Theme.panel, 0) }
            GradientStop { position: atTop ? 0 : 1; color: Theme.panel }
        }
    }

    readonly property bool ready: Coach.state === Coach.Ready

    function explanation(): string {
        switch (Coach.state) {
        case Coach.NotFinished:
            return GameAnalysis.positionCount === 1
                ? qsTr("Den Coach gibt es nur für beendete Partien. Das hier ist eine einzelne Stellung, dafür gibt es Bewertung und Varianten.")
                : qsTr("Den Coach gibt es nur für beendete Partien. Diese Partie ist noch offen, dafür gibt es Bewertung und Varianten.");
        case Coach.TriedOut:
            return brief ? qsTr("Dieser Zug kommt in der Partie nicht vor, deshalb gibt es keine Erklärung.") : qsTr("Dieser Zug kommt in der Partie nicht vor, deshalb gibt es dazu keine Erklärung. Bewertung und Varianten zeigen, was er wert ist.");
        case Coach.NoMove:
            return GameAnalysis.state === GameAnalysis.Idle
                ? qsTr("Diese Partie ist noch nicht analysiert. Nach der Analyse steht hier zu jedem Zug, was er bewirkt und was besser gewesen wäre.")
                : qsTr("Das ist der Anfang der Partie. Geh sie Zug für Zug durch, dann steht hier, was jeder Zug bewirkt.");
        case Coach.NotEvaluated:
            switch (GameAnalysis.state) {
            case GameAnalysis.Idle:
                return qsTr("Dieser Zug ist noch nicht analysiert. Nach der Analyse steht hier, was er bewirkt und was besser gewesen wäre.");
            case GameAnalysis.Running:
                return qsTr("Dieser Zug wird noch analysiert. Die Erklärung erscheint hier von selbst.");
            default:
                return qsTr("Dieser Zug ist noch nicht analysiert. Setze die Analyse fort, um die Erklärung zu sehen.");
            }
        }
        return "";
    }

    spacing: 8

    CoachText {
        Layout.fillWidth: true
        visible: root.ready
        pixelSize: Theme.px(root.textSize)
        text: Coach.comment.text
        words: visible ? Coach.comment.words : []
    }
    AppText {
        Layout.fillWidth: true
        visible: !root.ready
        text: root.explanation()
        font.pixelSize: Theme.px(root.textSize)
        color: Theme.dim
    }
    AppText {
        id: line

        parent: root
        visible: false
        text: "X"
        font.pixelSize: Theme.px(root.textSize)
    }
    TapHandler {
        enabled: root.cut
        onTapped: root.enlargeRequested()
    }
    Fade {
        atTop: true
        visible: root.fades && root.contentY > 1
    }
    Fade {
        atTop: false
        visible: root.fades && root.contentY + root.height < root.contentHeight - 1
    }
    Connections {
        target: Coach

        function onChanged() {
            root.contentY = 0;
        }
    }
}
