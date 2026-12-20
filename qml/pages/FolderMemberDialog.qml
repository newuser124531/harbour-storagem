import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string itemId
    property string email
    property string initialRole
    readonly property var roles: ["READ", "WRITE", "FULL", "REMOVE"]
    canAccept: liveAccount.active && !liveAccount.busy && liveAccount.folderAccessId === itemId &&
               access.currentIndex >= 0 && roles[access.currentIndex] !== initialRole
    onAccepted: liveAccount.setFolderAccess(itemId, email, roles[access.currentIndex])
    Connections { target: liveAccount; onClearInput: if (!liveAccount.sessionActive) dialog.email = "" }

    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            DialogHeader {
                title: qsTr("Change access")
                acceptText: access.currentIndex === 3 ? qsTr("Remove access") : qsTr("Save")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: dialog.email
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            ComboBox {
                id: access
                width: parent.width
                label: qsTr("Access")
                currentIndex: Math.max(0, dialog.roles.indexOf(dialog.initialRole))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Read only") }
                    MenuItem { text: qsTr("Read and write") }
                    MenuItem { text: qsTr("Full access") }
                    MenuItem { text: qsTr("Remove access") }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: access.currentIndex >= 2
                text: access.currentIndex === 3 ? qsTr("This also cancels a pending invitation.") :
                      qsTr("Full access allows this person to manage items in the folder.")
                color: app.muted
                wrapMode: Text.Wrap
            }
        }
        VerticalScrollDecorator {}
    }
}
