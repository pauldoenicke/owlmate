// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Says what the arrow on the board means, next to a small one that looks the same.
RowLayout {
    id: root

    // Larger than the note, so that a finger hits its move easily
    property Item touchArea: text
    // The better move stays, also without the arrow. Where to go on is only said together with it.
    property bool keepsBetterMove: false
    readonly property bool wanted: BestMove.active || (keepsBetterMove && BestMove.kind === BestMove.Instead)

    spacing: 6

    Item {
        visible: BestMove.shown
        implicitWidth: arrow.squareSize * 1.75
        implicitHeight: arrow.squareSize
        Accessible.ignored: true

        BoardArrow {
            id: arrow

            readonly property bool instead: BestMove.kind === BestMove.Instead

            // From a8 to c8, it begins a bit to the right of the middle of a8.
            x: -squareSize * 0.75
            outline: GameSession.drawing.shape(56, 58, 0).outline
            color: instead ? Theme.bestMoveLine : Theme.bestMove
            line: instead ? Theme.bestMove : Theme.bestMoveLine
            opacity: 1
            squareSize: Math.min(Theme.px(16), 24)
        }
    }
    CoachText {
        id: text

        Layout.fillWidth: true
        touchArea: root.touchArea
        reach: touchArea === text ? Theme.touchSize / 2 : Theme.touchSize
        pixelSize: Theme.px(14)
        text: BestMove.text
        words: BestMove.words
    }
}
