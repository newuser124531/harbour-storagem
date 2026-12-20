import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader { title: qsTr("Remember sign-in") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: (liveAccount.hasSavedSession && !liveAccount.offlineReady ? liveAccount.offlineStorageMessage :
                       liveAccount.storageMessage) || (liveAccount.hasSavedSession
                    ? liveAccount.offlineStorageMessage
                    : !liveAccount.secureStorageAvailable ? qsTr("Secure storage is unavailable.")
                    : !liveAccount.sessionActive ? qsTr("Sign in to MEGA first, then return here.")
                    : liveAccount.busy ? qsTr("Wait for the current operation to finish.")
                    : qsTr("Save a protected session and enable encrypted offline storage."))
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: liveAccount.storageBusy || liveAccount.restoringSavedSignIn
                visible: running
                size: BusyIndicatorSize.Medium
            }

            HubRow {
                kind: "lock"
                title: liveAccount.hasSavedSession ? qsTr("Update saved sign-in") : qsTr("Save this sign-in")
                visible: !liveAccount.hasSavedSession || (liveAccount.sessionActive && !liveAccount.usingSavedSignIn)
                enabled: liveAccount.canRemember
                onClicked: pageStack.push(Qt.resolvedUrl("SessionDialog.qml"), {operation: "remember"})
            }

            HubRow {
                kind: "lock"
                title: qsTr("Unlock offline storage")
                visible: liveAccount.hasSavedSession && !liveAccount.offlineReady
                enabled: liveAccount.canUnlockOfflineStorage
                onClicked: liveAccount.unlockOfflineStorage()
            }
            HubRow {
                kind: "download"
                title: qsTr("Open Offline files")
                visible: liveAccount.offlineReady
                onClicked: pageStack.push(Qt.resolvedUrl("OfflinePage.qml"))
            }
            HubRow {
                kind: "sync"
                title: qsTr("Reconnect to MEGA")
                visible: liveAccount.hasSavedSession && liveAccount.idle
                enabled: liveAccount.canRestoreSaved
                onClicked: liveAccount.restoreSaved()
            }

            HubRow {
                kind: "close"
                title: qsTr("Cancel unlock")
                visible: liveAccount.unlockingSavedSignIn
                onClicked: liveAccount.cancelSavedUnlock()
            }

            HubRow {
                kind: "trash"
                title: qsTr("Remove saved sign-in")
                visible: liveAccount.hasSavedSession
                enabled: liveAccount.canForgetSaved
                onClicked: pageStack.push(Qt.resolvedUrl("SessionDialog.qml"), {operation: "forget"})
            }
        }
        VerticalScrollDecorator {}
    }
}
