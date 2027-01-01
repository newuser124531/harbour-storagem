import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: contents.height + Theme.paddingLarge
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            visible: liveAccount.active
            MenuItem {
                text: qsTr("Refresh account")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: liveAccount.refreshAccount()
            }
        }
        Column {
            id: contents
            width: parent.width
            spacing: Theme.paddingSmall
            WorkspaceHeading {
                title: qsTr("MEGA Account and Security")
                pulley: liveAccount.active
                backButton: true
            }
            AccountCard {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                expanded: true
                visible: liveAccount.active
                enabled: !liveAccount.busy
                onClicked: liveAccount.refreshAccount()
            }
            HubRow {
                kind: "user"
                title: qsTr("MEGA accounts")
                onClicked: pageStack.push(Qt.resolvedUrl("SavedAccountsPage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("Remember sign-in")
                detail: liveAccount.hasSavedSession ? qsTr("Saved on this device") : qsTr("Not saved")
                onClicked: pageStack.push(Qt.resolvedUrl("RememberedSignInPage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("App passcode")
                detail: liveAccount.appPasscodeEnabled ? qsTr("Enabled") : qsTr("Disabled")
                onClicked: pageStack.push(Qt.resolvedUrl("AppPasscodePage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("Password and two-factor authentication")
                visible: liveAccount.active
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("AccountSecurityPage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("Active MEGA sessions")
                visible: liveAccount.active
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("AccountSessionsPage.qml"))
            }
            HubRow {
                kind: "sync"
                title: qsTr("Device Centre")
                visible: liveAccount.active
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceCentrePage.qml"))
            }
            HubRow {
                kind: "settings"
                title: qsTr("Plans and billing")
                visible: liveAccount.active
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("PlansPage.qml"))
            }
            HubRow {
                kind: "back"
                title: qsTr("Sign out")
                visible: liveAccount.active
                enabled: !liveAccount.busy && !liveAccount.storageBusy
                onClicked: pageStack.push(Qt.resolvedUrl("SessionDialog.qml"), {operation: "logout"})
            }
        }
        VerticalScrollDecorator {}
    }
}
