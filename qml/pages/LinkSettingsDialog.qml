import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string itemId
    property bool changePassword: false
    canAccept: liveAccount.active && !liveAccount.busy && (!changePassword || password.text !== "")
    onAccepted: {
        if (changePassword) liveAccount.protectPublicLink(itemId, password.text)
        else liveAccount.expirePublicLink(itemId, [1, 7, 30, 0][expiry.currentIndex])
        password.text = ""
    }
    Connections { target: liveAccount; onClearInput: if (!liveAccount.sessionActive) password.text = "" }

    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            DialogHeader {
                title: dialog.changePassword ? qsTr("Protect link with a password") : qsTr("Public link expiry")
                acceptText: dialog.changePassword ? qsTr("Create link") : qsTr("Apply")
            }
            TextField {
                id: password
                width: parent.width
                visible: dialog.changePassword
                label: qsTr("Password")
                placeholderText: label
                echoMode: TextInput.Password
                maximumLength: 256
            }
            ComboBox {
                id: expiry
                width: parent.width
                visible: !dialog.changePassword
                label: qsTr("Expires in")
                currentIndex: 1
                menu: ContextMenu {
                    MenuItem { text: qsTr("One day") }
                    MenuItem { text: qsTr("One week") }
                    MenuItem { text: qsTr("30 days") }
                    MenuItem { text: qsTr("Never") }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
