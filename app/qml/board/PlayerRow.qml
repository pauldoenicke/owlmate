// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Name, rating, captured pieces and clock of one player.
RowLayout {
    id: root

    required property player player
    required property bool white
    // Of a game against a friend, undefined for all others
    property var clock
    property bool compact: false
    // Only name and clock, if the board needs the height
    property bool dense: false
    // Everything in one line, on an upright phone
    property bool flat: false

    readonly property int pieceSize: Theme.px(compact || flat ? 14 : 16)

    spacing: 10

    Rectangle {
        Layout.preferredWidth: root.dense || root.flat ? 20 : root.compact ? 26 : 32
        Layout.preferredHeight: Layout.preferredWidth
        radius: 6
        color: root.white ? Theme.whitePlayer : Theme.blackPlayer
        border.color: Theme.dim
    }

    GridLayout {
        id: texts

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        // Otherwise a name on its own would limit the width and move to the middle.
        Layout.maximumWidth: 10000
        columns: root.flat ? 2 : 1
        rowSpacing: 1
        columnSpacing: 8

        AppText {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignLeft
            Layout.minimumWidth: root.flat ? Math.min(implicitWidth, Theme.px(80)) : 0
            Layout.maximumWidth: root.flat ? Math.ceil(implicitWidth) : Infinity
            text: root.player.name
            font.weight: Font.Bold
            wrapMode: Text.NoWrap
            // In one line with everything else, a long name becomes smaller before it is cut off.
            fontSizeMode: root.flat ? Text.HorizontalFit : Text.FixedSize
            minimumPixelSize: 12
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        Row {
            id: details

            // In one line, everything has to share the width. None of this depends on what is visible, otherwise it would flicker.
            readonly property real ratingSpace: root.player.rating ? Math.min(rating.implicitWidth, Theme.px(56)) + spacing : 0
            readonly property real advantageSpace: root.player.advantage > 0 ? advantage.implicitWidth + spacing : 0
            readonly property int count: root.player.captured.length
            readonly property real natural: root.pieceSize * 0.65
            // Beside a long name, the captured pieces move closer together.
            readonly property real step: !root.flat || count < 2 ? natural
                : Math.min(natural, (width - ratingSpace - advantageSpace - 5 - root.pieceSize) / (count - 1))
            // Not even one of them fits beside the rest, for example with large text and a clock.
            readonly property bool crowded: root.flat && width < ratingSpace + advantageSpace + 4 + root.pieceSize
            readonly property real wanted: ratingSpace + advantageSpace + (count > 0 ? 5 + root.pieceSize + natural * (count - 1) : 0)
            // With the pieces as close as they can still be told apart easily
            readonly property real needed: ratingSpace + advantageSpace + (count > 0 ? 5 + root.pieceSize * (1 + 0.45 * (count - 1)) : 0)

            Layout.fillWidth: true
            Layout.preferredWidth: root.flat ? wanted : -1
            Layout.minimumWidth: root.flat ? Math.max(0, Math.min(needed, texts.width - Theme.px(80) - texts.columnSpacing)) : 0
            visible: !root.dense && (root.player.rating || root.player.captured.length > 0)
            spacing: 6

            AppText {
                id: rating

                visible: text && (!root.flat || details.width >= details.advantageSpace + details.ratingSpace - details.spacing)
                width: Math.min(implicitWidth, root.flat ? Theme.px(56) : details.width * 0.4)
                elide: Text.ElideRight
                height: root.pieceSize
                verticalAlignment: Text.AlignVCenter
                text: root.player.rating
                color: Theme.dim
                font.pixelSize: Theme.px(13)
                wrapMode: Text.NoWrap
                Accessible.name: qsTr("Elo %1").arg(text)
            }
            // Pieces of both colors are easy to see on the color of the squares.
            Rectangle {
                Accessible.role: Accessible.StaticText
                Accessible.name: qsTr("Geschlagen: %1").arg(root.player.capturedText)
                // Too close to each other, they cannot be told apart.
                visible: details.count > 0 && !details.crowded && details.step >= root.pieceSize * 0.25
                width: pieces.width + 4
                height: root.pieceSize
                radius: 3
                color: Theme.darkSquare

                Row {
                    id: pieces

                    x: 2
                    spacing: details.step - root.pieceSize

                    Repeater {
                        model: root.player.captured

                        BoardPiece {
                            required property string modelData

                            code: modelData
                            width: root.pieceSize
                            height: width
                        }
                    }
                }
            }
            AppText {
                id: advantage

                height: root.pieceSize
                verticalAlignment: Text.AlignVCenter
                visible: root.player.advantage > 0 && (!root.flat || details.width >= details.advantageSpace - details.spacing)
                text: "+" + root.player.advantage
                color: Theme.dim
                font.pixelSize: Theme.px(13)
                Accessible.name: qsTr("Materialvorteil %1").arg(root.player.advantage)
            }
        }
    }

    AppText {
        id: time

        readonly property bool running: root.clock?.running ?? false
        readonly property bool low: root.clock?.low ?? false

        visible: text
        text: root.clock ? root.clock.text : root.player.clock
        color: running ? Theme.accentInk : Theme.ink
        font.weight: Font.ExtraBold
        // The digits must not move while the clock runs.
        font.features: ({ "tnum": 1 })
        padding: 4
        leftPadding: low ? symbol.width + 14 : 10
        rightPadding: 10
        wrapMode: Text.NoWrap
        Accessible.role: Accessible.StaticText
        Accessible.name: low ? qsTr("Uhr %1, wenig Zeit").arg(text) : running ? qsTr("Uhr %1, läuft").arg(text) : qsTr("Uhr %1").arg(text)

        Rectangle {
            anchors.fill: parent
            z: -1
            radius: 6
            color: time.running ? Theme.accent : Theme.raised
            border.color: time.low ? Theme.warning : "transparent"
            border.width: 2
        }
        // Not only the color warns.
        Icon {
            id: symbol

            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
            visible: time.low
            icon: "qrc:/icons/friend/low-time.svg"
            size: Math.round(time.font.pixelSize * 1.1)
            color: time.color
        }
    }
}
