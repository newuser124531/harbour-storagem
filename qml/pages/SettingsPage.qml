import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property bool preferences: false

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: settings.height + app.units(18)
        clip: true

        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            visible: !page.preferences
            MenuItem {
                text: qsTr("Preferences")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"), {preferences: true})
            }
            MenuItem {
                text: qsTr("Copy diagnostic report")
                onClicked: liveAccount.copySupportReport()
            }
        }

        Column {
            id: settings
            width: parent.width

            WorkspaceHeading {
                title: page.preferences ? qsTr("Preferences") : qsTr("Settings")
                pulley: !page.preferences
                backButton: true
            }

            Column {
                width: parent.width
                visible: !page.preferences

                WorkspaceSection { text: qsTr("Appearance") }
                HubRow {
                    kind: "appearance"
                    title: qsTr("Appearance")
                    detail: qsTr("Ambience, file layout and text size")
                    onClicked: pageStack.push(Qt.resolvedUrl("AppearancePage.qml"))
                }
                HubRow {
                    kind: "storage"
                    title: qsTr("Storage")
                    detail: qsTr("Download and sync folders")
                    onClicked: pageStack.push(Qt.resolvedUrl("StorageSettingsPage.qml"))
                }
                WorkspaceSection { text: qsTr("Account") }
                HubRow {
                    kind: "cloud"
                    title: qsTr("MEGA account")
                    detail: liveAccount.accountInfo.email || qsTr("Cloud storage")
                    enabled: liveAccount.active
                    onClicked: pageStack.push(Qt.resolvedUrl("CloudAccountPage.qml"))
                }
                HubRow {
                    kind: "info"
                    title: qsTr("About")
                    detail: Qt.application.version
                    onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
                }
            }

            Column {
                width: parent.width
                visible: page.preferences

                HubRow {
                    kind: "settings"
                    title: qsTr("Language")
                    onClicked: pageStack.push(Qt.resolvedUrl("LanguagePage.qml"))
                }
                HubRow {
                    kind: "transfers"
                    title: qsTr("Transfers")
                    onClicked: pageStack.push(Qt.resolvedUrl("TransferSettingsPage.qml"))
                }
                WorkspaceSection { text: qsTr("Privacy and security") }
                HubRow {
                    kind: "lock"
                    title: qsTr("App passcode")
                    detail: liveAccount.appPasscodeEnabled ? qsTr("Enabled") : qsTr("Disabled")
                    onClicked: pageStack.push(Qt.resolvedUrl("AppPasscodePage.qml"))
                }
                HubRow {
                    kind: "user"
                    title: qsTr("MEGA accounts")
                    onClicked: pageStack.push(Qt.resolvedUrl("SavedAccountsPage.qml"))
                }
                HubRow {
                    kind: "lock"
                    title: qsTr("Remember sign-in")
                    detail: liveAccount.hasSavedSession ?
                        (liveAccount.offlineReady ? qsTr("Offline storage unlocked") : qsTr("Saved on this device")) :
                        qsTr("Not saved")
                    onClicked: pageStack.push(Qt.resolvedUrl("RememberedSignInPage.qml"))
                }
                Label {
                    x: app.workspaceMargin
                    width: parent.width - 2 * x
                    text: qsTr("Device authentication protects remembered credentials. The worker is cleared on screen-off or touch lock; with automatic background sync off, ordinary app switching retains the worker for up to five minutes.")
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
                    wrapMode: Text.Wrap
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
