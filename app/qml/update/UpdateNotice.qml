// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Tells that a search nobody waited for has found a new version. Main.qml reaches AppUpdates only through this, because
// the browser version has none.
MessageBox {
    id: root

    // The user wants to see the new version.
    signal openRequested
    signal installEnded(quits: bool)

    function install() {
        AppUpdates.install();
    }
    // The menu entry is called „Nach Updates suchen“.
    function searchIfIdle() {
        if (!AppUpdates.busy && !AppUpdates.readyToInstall)
            AppUpdates.check();
    }

    text: AppUpdates.notice
    action: qsTr("Ansehen")
    onActed: {
        AppUpdates.dismissNotice();
        root.openRequested();
    }
    onDismissed: AppUpdates.dismissNotice()

    Connections {
        target: AppUpdates

        function onInstallEnded(quits) {
            root.installEnded(quits);
        }
    }
}
