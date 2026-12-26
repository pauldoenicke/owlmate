// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The next steps from the move on the board: what fits the text of the coach, and the way to the next key move.
GridLayout {
    id: root

    required property Commands commands
    // As low as possible, for a small panel
    property bool compact: false
    readonly property bool needed: coachButton.wanted || keyMove.available
    readonly property Command keyMove: commands.keyMove

    // Not its own width, because that is unknown as long as it is not visible.
    columns: parent.width >= Theme.px(300) ? 2 : 1
    columnSpacing: 8
    rowSpacing: compact ? 6 : 8

    CoachButton {
        id: coachButton

        // Stays while it is disabled, so that nothing moves from one move to the next. A small panel already has a
        // button for the analysis.
        readonly property bool wanted: !(root.compact && analyzes) && (enabled || Coach.state !== Coach.NotFinished)

        // Side by side, the buttons share the width 1:1, or 2:3 in a small panel, no matter what they say: the grid
        // gives the space in the ratio of these widths. Not widths from the width of the grid, because the grid sets
        // that width itself and then has to arrange itself once more.
        Layout.preferredWidth: root.compact ? 2 : 1
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: wanted
        commands: root.commands
        brief: root.compact
        singleLine: root.compact
        horizontalPadding: root.compact ? 8 : 14
        font.pixelSize: Theme.px(root.compact ? 14 : 16)
    }
    AppButton {
        id: keyButton

        // A finger gets no tooltip, so the button itself says why it is disabled.
        readonly property bool explains: Theme.touchLayout && root.keyMove.problem

        Layout.columnSpan: coachButton.visible ? 1 : root.columns
        Layout.preferredWidth: root.compact ? 3 : 1
        Layout.fillWidth: true
        Layout.fillHeight: true
        implicitHeight: Math.max(Theme.touchSize, implicitContentHeight + (explains ? 8 : 16))
        visible: root.keyMove.available
        action: root.keyMove
        text: !explains ? root.keyMove.text : root.compact ? root.keyMove.briefProblem : root.keyMove.problem
        singleLine: root.compact && !explains
        verticalPadding: explains ? 4 : 8
        horizontalPadding: root.compact ? 8 : 14
        font.pixelSize: Theme.px(root.compact || explains ? 14 : 16)
        font.weight: explains ? Font.Normal : Font.DemiBold
        ink: explains ? Theme.dim : Theme.ink
        opacity: enabled || explains ? 1 : 0.45
        Accessible.name: root.keyMove.text
        Accessible.description: root.keyMove.problem || root.keyMove.explanation
        ToolTip.visible: hover.hovered && !explains && ToolTip.text && contains(mapFromItem(root, hover.point.position))
        ToolTip.delay: 600
        ToolTip.text: root.keyMove.problem
    }

    // Not in the button, because it does not notice the mouse while it is disabled.
    HoverHandler { id: hover }
}
