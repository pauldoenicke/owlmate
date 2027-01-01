// SPDX-License-Identifier: GPL-3.0-or-later
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// New versions of the app: search, what is new, download, check and installation
ScrollPage {
    id: root

    // A question is open, which has to be answered first.
    readonly property bool asking: download.visible
    readonly property bool failed: AppUpdates.state === AppUpdates.Failed

    // Unsaved games have to be decided about first, see Main.qml.
    signal installRequested

    component Heading: AppText {
        Layout.fillWidth: true
        Layout.topMargin: 8
        font.weight: Font.Bold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }
    component Hint: AppText {
        Layout.fillWidth: true
        color: Theme.dim
        font.pixelSize: Theme.px(14)
    }

    title: qsTr("Neue Version von OwlMate")
    canGoBack: true
    backText: qsTr("Zurück zu „Aussehen“")

    DailyCheckQuestion {
        Layout.fillWidth: true
        visible: AppUpdates.asksForChecks
        question: qsTr("Soll OwlMate einmal am Tag nach einer neuen Version der App suchen?")
        onAnswered: yes => AppUpdates.checksDaily = yes
    }

    AppText {
        Layout.fillWidth: true
        text: AppUpdates.text
        color: root.failed ? Theme.warning : Theme.ink
        Accessible.role: root.failed ? Accessible.AlertMessage : Accessible.StaticText
        Accessible.name: text
    }
    ProgressLine {
        Layout.fillWidth: true
        visible: AppUpdates.state === AppUpdates.Downloading
        value: AppUpdates.progress
        Accessible.name: qsTr("Download von OwlMate")
    }
    Hint {
        visible: text && !AppUpdates.busy
        text: AppUpdates.lastCheckText
    }
    Hint {
        visible: text && !AppUpdates.busy
        text: AppUpdates.manualText
        color: Theme.ink
    }

    AppButton {
        Layout.fillWidth: true
        visible: AppUpdates.readyToInstall && !AppUpdates.blocked
        primary: true
        text: AppUpdates.installText
        onClicked: root.installRequested()
    }
    AppButton {
        Layout.fillWidth: true
        visible: AppUpdates.canDownload && !AppUpdates.busy && !AppUpdates.readyToInstall && !AppUpdates.runsElsewhere
        primary: true
        text: (AppUpdates.downloadedSize ? qsTr("Download von OwlMate %1 fortsetzen …") : qsTr("OwlMate %1 laden …")).arg(AppUpdates.offered)
        onClicked: download.open()
    }
    AppButton {
        Layout.fillWidth: true
        visible: AppUpdates.busy && AppUpdates.state !== AppUpdates.Installing
        text: qsTr("Abbrechen")
        onClicked: AppUpdates.cancel()
    }
    AppButton {
        Layout.fillWidth: true
        // A search would forget the loaded version, or offer the one just installed.
        visible: !AppUpdates.busy && !AppUpdates.blocked && !AppUpdates.readyToInstall && !AppUpdates.runsElsewhere
        text: qsTr("Jetzt suchen")
        onClicked: AppUpdates.check()
    }
    AppButton {
        Layout.fillWidth: true
        visible: AppUpdates.offered
        text: qsTr("Seite der Version öffnen")
        onClicked: Qt.openUrlExternally(AppUpdates.page)
    }
    AppButton {
        Layout.fillWidth: true
        // Away from the button that installs, and asked about first: deletes the loaded version, so that a search can
        // find a newer one.
        Layout.topMargin: 16
        visible: AppUpdates.canDiscard
        text: qsTr("Download verwerfen")
        onClicked: discarding.open()
    }

    Heading {
        visible: AppUpdates.notes
        text: qsTr("Neu in OwlMate %1").arg(AppUpdates.offered)
    }
    AppText {
        Layout.fillWidth: true
        visible: text
        text: AppUpdates.notes
        textFormat: Text.PlainText
        font.pixelSize: Theme.px(14)
    }

    SwitchRow {
        Layout.fillWidth: true
        Layout.topMargin: 8
        visible: !AppUpdates.asksForChecks
        text: qsTr("Täglich nach einer neuen Version suchen")
        checked: AppUpdates.checksDaily
        onToggled: AppUpdates.checksDaily = checked
    }
    Hint {
        text: qsTr("OwlMate installiert nur Versionen, deren Signatur und Prüfsumme stimmen, und nie ohne deine Bestätigung.")
    }

    ConfirmQuestion {
        id: download

        title: qsTr("OwlMate %1 laden?").arg(AppUpdates.offered)
        text: qsTr("Die Datei ist %1 groß und kommt von GitHub.").arg(AppUpdates.offeredSize)
        note: qsTr("OwlMate prüft Signatur und Prüfsumme, bevor etwas installiert wird. Installiert wird erst, wenn du es bestätigst. "
                   + "Deine Partien und Einstellungen bleiben.")
        linkText: qsTr("Seite der Version öffnen")
        link: AppUpdates.page
        confirmText: qsTr("Laden")
        onConfirmed: AppUpdates.download()
    }
    ConfirmQuestion {
        id: discarding

        title: qsTr("Download von OwlMate %1 verwerfen?").arg(AppUpdates.offered)
        text: qsTr("Die geladene Datei, %1 groß, wird von diesem Gerät gelöscht. Danach kann OwlMate wieder nach einer neueren Version "
                   + "suchen.").arg(AppUpdates.offeredSize)
        confirmText: qsTr("Verwerfen")
        onConfirmed: AppUpdates.discard()
    }
}
