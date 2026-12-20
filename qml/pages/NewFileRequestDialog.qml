import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string folderId
    property string folderName
    canAccept: liveAccount.canCreateFileRequest(folderId) &&
               titleField.text.trim() !== "" && nameField.text.trim() !== ""
    onAccepted: liveAccount.createFileRequest(folderId, titleField.text, descriptionField.text, nameField.text)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: fields.height
        Column {
            id: fields
            width: parent.width
            DialogHeader { title: qsTr("New File Request"); acceptText: qsTr("Create and copy link") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Files will be uploaded to %1. Contributors see the display name and request details.").arg(dialog.folderName)
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            TextField {
                id: titleField
                width: parent.width
                text: dialog.folderName
                label: qsTr("Request title")
                maximumLength: 180
            }
            TextField {
                id: nameField
                width: parent.width
                label: qsTr("Display name")
                placeholderText: label
                maximumLength: 180
            }
            TextField {
                id: descriptionField
                width: parent.width
                label: qsTr("Description")
                placeholderText: label
                maximumLength: 512
            }
        }
        VerticalScrollDecorator {}
    }
}
