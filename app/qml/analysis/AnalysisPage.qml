// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts

// Everything about the game next to or below the board: moves, controls and the results of the analysis.
// On narrow windows the controls are at the bottom, where the thumb is.
GridLayout {
    id: root

    required property Commands commands
    property bool controlsAtBottom: false
    // On an upright phone the text of the coach matters more than large buttons: only one row of them, and a button that
    // shows any tab instead of the board.
    property bool savesRows: false
    property bool drawingMode: false
    // Way back to the results of the search
    property bool offersResults: false
    property alias drawingColor: tools.color
    // Only moves and controls fit below the board. The rest is shown instead of the board.
    property bool tight: false
    property bool coversBoard: false

    readonly property bool locked: GameAnalysis.locked
    // Graph, variations and moves fit below each other.
    readonly property bool roomy: !tight && !(savesRows && coversBoard) && height >= Theme.px(520)
    // Enough for the coach as well. Otherwise he has a tab.
    readonly property bool spacious: roomy && height >= Theme.px(640)
    readonly property bool showsCoach: !locked && (spacious || (tab === "coach" && bubble.height > 0))
    // What the arrow for the best move means is in view.
    readonly property bool explainsBestMove: coachPanel.visible || verdict.visible || status.explainsBestMove || note.visible
    // Moves only on their own if the rest has no space
    readonly property bool movesOnly: locked || (tight && !coversBoard)
    property string chosenTab: "moves"
    readonly property string tab: movesOnly ? "moves"
        : tabs.some(entry => entry.name === chosenTab) ? chosenTab : !coversBoard ? "moves" : savesRows && GameAnalysis.rated ? "coach" : "overview"
    readonly property var tabs: [
        { name: "coach", text: qsTr("Coach"), shown: !spacious },
        { name: "moves", text: qsTr("Züge"), shown: !coversBoard || !tight },
        { name: "lines", text: qsTr("Varianten"), shown: !roomy },
        { name: "overview", text: qsTr("Übersicht"), shown: true }
    ].filter(entry => entry.shown)

    // A finger or the mouse is choosing a move in the graph.
    property bool choosing: false

    signal coverRequested
    signal back

    // coach, moves or overview. Does nothing if it is in view anyway.
    function show(tab: string) {
        if (tabs.some(entry => entry.name === tab))
            chosenTab = tab;
    }

    columns: 1
    // Small, so that two lines of the coach fit even with a font with high lines, such as Segoe UI.
    rowSpacing: roomy ? 10 : savesRows ? 3 : 4

    MessageBox {
        Layout.row: 0
        Layout.fillWidth: true
        Layout.maximumHeight: Math.max(Theme.touchSize, root.height * 0.35)
        visible: text
        text: GameLoader.notice
        onDismissed: GameLoader.dismissMessages()
    }
    // Otherwise nobody would know why everything about the evaluation is missing.
    HintText {
        Layout.row: 1
        visible: FriendGame.state === FriendGame.Elsewhere && root.height >= Theme.px(230)
        text: qsTr("Solange du in einem anderen Fenster gegen einen Freund spielst, ist die Analyse auch hier gesperrt.")
    }
    AppButton {
        Layout.row: 1
        Layout.fillWidth: true
        visible: root.offersResults && root.height >= Theme.px(230)
        text: qsTr("Zurück zur Partieliste")
        onClicked: root.commands.results.trigger()
    }
    RowLayout {
        Layout.row: 2
        Layout.fillWidth: true
        visible: root.coversBoard
        spacing: 4

        IconButton {
            text: qsTr("Zurück zum Brett")
            icon.source: "qrc:/icons/navigation/previous.svg"
            onClicked: root.back()
        }
        AppText {
            Layout.fillWidth: true
            text: qsTr("Analyse")
            font.pixelSize: Theme.px(18)
            font.weight: Font.ExtraBold
            wrapMode: Text.NoWrap
            Accessible.role: Accessible.Heading
            Accessible.name: text
        }
        IconButton {
            action: root.commands.bestMove
            primary: BestMove.shown
        }
        IconButton {
            action: root.commands.analysisSettings
        }
    }
    CoachPanel {
        id: coachPanel

        Layout.row: 3
        Layout.fillWidth: true
        visible: root.spacious && !root.locked
    }
    RowLayout {
        id: verdictRow

        Layout.row: 4
        Layout.fillWidth: true
        Layout.fillHeight: false
        // With little space, overview and variations need it more.
        visible: !root.movesOnly && (root.roomy || root.coversBoard || status.needed || ["coach", "moves"].includes(root.tab))
        spacing: 8

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 10

            CoachButtons {
                Layout.fillWidth: true
                Layout.fillHeight: false
                visible: root.spacious && needed
                commands: root.commands
            }
            MoveVerdict {
                id: verdict

                Layout.fillWidth: true
                touchArea: verdictRow
                keepsBetterMove: root.savesRows
                visible: !root.spacious && (!status.visible || (root.roomy && GameAnalysis.position.valid))
            }
            AnalysisStatus {
                id: status

                Layout.fillWidth: true
                compact: root.savesRows
                touchArea: verdictRow
                visible: needed && !(root.spacious && idle && !failed)
                commands: root.commands
            }
        }
        IconButton {
            Layout.alignment: Qt.AlignTop
            visible: !root.coversBoard
            action: root.commands.bestMove
            primary: BestMove.shown
        }
        IconButton {
            Layout.alignment: Qt.AlignTop
            visible: !root.coversBoard
            action: root.commands.analysisSettings
        }
    }
    Loader {
        id: graph

        Layout.row: 5
        Layout.fillWidth: true
        // Only the graph that is shown calculates anything.
        active: root.visible && root.roomy && !root.locked && GameAnalysis.positionCount > 1 && GameAnalysis.evaluatedCount > 1
        visible: active
        sourceComponent: EvaluationGraph { onPressedChanged: root.choosing = pressed }
    }
    MoveControls {
        Layout.row: root.controlsAtBottom ? 11 : 6
        Layout.fillWidth: true
        visible: !root.coversBoard
        commands: root.commands
        offersAnalysis: root.tight && !root.locked
        leadsToCoach: root.savesRows && GameAnalysis.rated
        offersKeyMove: root.savesRows && !root.tight
        onAnalysisRequested: root.coverRequested()
    }
    DrawingTools {
        id: tools

        Layout.row: root.controlsAtBottom ? 10 : 7
        Layout.fillWidth: true
        visible: root.drawingMode && !root.coversBoard
        showHint: root.roomy
    }
    RowLayout {
        Layout.row: 8
        Layout.fillWidth: true
        Layout.fillHeight: false
        visible: !root.movesOnly
        spacing: 0

        PanelTabs {
            Layout.fillWidth: true
            tabs: root.tabs
            current: root.tab
            onChosen: name => root.chosenTab = name
        }
        IconButton {
            id: enlarge

            Layout.fillHeight: true
            visible: root.savesRows && !root.coversBoard
            text: qsTr("Statt des Bretts zeigen")
            icon.source: "qrc:/icons/controls/enlarge.svg"
            ink: Theme.dim
            // Continues the line below the tabs.
            background: Rectangle {
                radius: 5
                color: enlarge.hovered || enlarge.down ? Theme.raised : "transparent"

                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 1
                    color: Theme.line
                }
                FocusRing { target: enlarge }
            }
            onClicked: root.coverRequested()
        }
    }
    ColumnLayout {
        id: results

        Layout.row: 9
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 6

        BestMoveNote {
            id: note

            // High enough for a finger, if two moves still fit below
            readonly property bool high: root.savesRows && results.height >= Theme.touchSize + results.spacing + 2 * Theme.px(36)

            Layout.fillWidth: true
            Layout.preferredHeight: high ? Math.max(Theme.touchSize, implicitHeight) : -1
            touchArea: note
            keepsBetterMove: root.savesRows
            // Nothing else says it, and there is still space for one move below.
            visible: wanted && !root.coversBoard && !coachPanel.visible && !verdict.visible && !status.explainsBestMove
                     && results.height >= implicitHeight + results.spacing + Math.max(Theme.touchSize, Theme.px(24))
        }

        // Above the moves only as high as necessary
        ScrollColumn {
            Layout.fillWidth: true
            Layout.fillHeight: root.tab === "lines"
            Layout.preferredHeight: root.tab === "lines" ? 0 : Math.min(contentHeight, root.height * 0.4)
            visible: !root.movesOnly && (root.tab === "lines" || (root.roomy && root.tab === "moves"))

            EngineLines {
                Layout.fillWidth: true
                commands: root.commands
                offersBestMove: !root.roomy && !root.coversBoard
            }
        }
        Item {
            id: textSpace

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "coach" && !root.locked

            CoachBubble {
                id: bubble

                // With very little space, only whole lines, or nothing. The button beside the tabs is always there.
                readonly property int lines: Math.floor((textSpace.height + 1) / lineHeight)

                width: parent.width
                height: !root.savesRows || lines > 2 ? textSpace.height : lines * lineHeight
                visible: height > 0
                fades: root.savesRows && lines > 2
                brief: root.savesRows && !root.coversBoard
                // Larger where a usual text still fits completely
                textSize: root.savesRows && !root.tight && (root.coversBoard || root.height >= Theme.px(270)) ? 17 : 15
                onEnlargeRequested: if (root.savesRows && !root.coversBoard) root.coverRequested()
            }
        }
        // The other steps are in the row of controls and in the text about the arrow.
        CoachButton {
            Layout.fillWidth: true
            visible: root.savesRows && !root.coversBoard && root.tab === "coach" && !root.locked && !tools.visible && returns
            commands: root.commands
        }
        CoachButtons {
            Layout.fillWidth: true
            Layout.fillHeight: false
            // Always in view, while the text scrolls. Only the tools for drawing need the space more.
            visible: root.tab === "coach" && !root.locked && needed && (root.roomy || !tools.visible) && (!root.savesRows || root.coversBoard)
            compact: true
            commands: root.commands
        }
        MoveList {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "moves"
        }
        GameOverview {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.tab === "overview"
            commands: root.commands
            showsGraph: !root.roomy
            onChoosingChanged: root.choosing = choosing
        }
    }
    AppText {
        Layout.row: 12
        Layout.fillWidth: true
        visible: root.tab === "moves" && !root.controlsAtBottom && !root.drawingMode && !Theme.touchLayout && root.height >= Theme.px(740)
            && !GameSession.drawing.frozen
        text: qsTr("Rechtsklick markiert ein Feld, Rechtsklick und Ziehen zeichnet einen Pfeil. Umschalt, Alt oder Strg ändern die Farbe, ein Linksklick löscht alles.")
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }
}
