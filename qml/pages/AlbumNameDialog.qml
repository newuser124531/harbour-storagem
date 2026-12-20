import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string albumId
    property string initialName
    canAccept: liveAccount.active && !liveAccount.busy && nameField.text.trim().length > 0
    onAccepted: liveAccount.changeAlbum(albumId ? "RENAME" : "CREATE", albumId, nameField.text)
    Column {
        width: parent.width
        DialogHeader {
            title: dialog.albumId ? qsTr("Rename album") : qsTr("New album")
            acceptText: dialog.albumId ? qsTr("Rename") : qsTr("Create")
        }
        TextField {
            id: nameField
            width: parent.width
            text: dialog.initialName
            label: qsTr("Album name")
            placeholderText: label
            maximumLength: 180
        }
    }
}
