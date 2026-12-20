import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: contents.height + Theme.paddingLarge
        PullDownMenu {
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
            PageHeader { title: qsTr("MEGA account") }
            AccountCard {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                expanded: true
                enabled: !liveAccount.busy
                onClicked: liveAccount.refreshAccount()
            }
            SectionHeader { text: qsTr("Session") }
            HubRow {
                kind: "lock"
                title: qsTr("Remember sign-in")
                detail: liveAccount.hasSavedSession ? qsTr("Saved on this device") : qsTr("Set up protected access")
                onClicked: pageStack.push(Qt.resolvedUrl("RememberedSignInPage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("Active MEGA sessions")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("AccountSessionsPage.qml"))
            }
            HubRow {
                kind: "sync"
                title: qsTr("Device Centre")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceCentrePage.qml"))
            }
            HubRow {
                kind: "lock"
                title: qsTr("Password and two-factor authentication")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("AccountSecurityPage.qml"))
            }
            HubRow {
                kind: "settings"
                title: qsTr("Plans and billing")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("PlansPage.qml"))
            }
            HubRow {
                kind: "back"
                title: qsTr("Sign out")
                enabled: liveAccount.active && !liveAccount.busy && !liveAccount.storageBusy
                onClicked: pageStack.push(Qt.resolvedUrl("SessionDialog.qml"), {operation: "logout"})
            }
        }
        VerticalScrollDecorator {}
    }
}
