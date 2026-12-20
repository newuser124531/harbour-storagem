import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property var settings
    readonly property bool validExpiry: expiry.text.trim() === "" ||
        /^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$/.test(expiry.text.trim())
    canAccept: liveAccount.active && !liveAccount.busy && validExpiry &&
        titleField.text.trim() !== "" && nameField.text.trim() !== "" &&
        (limit.text.trim() === "" || /^\d{1,13}$/.test(limit.text.trim()))
    onAccepted: liveAccount.updateFileRequest(settings.page, titleField.text, descriptionField.text,
        nameField.text, expiry.text, limit.text, noFolders.checked)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: fields.height
        Column {
            id: fields
            width: parent.width
            DialogHeader { title: qsTr("Edit File Request") }
            TextField {
                id: titleField
                width: parent.width
                text: dialog.settings.title
                label: qsTr("Request title")
                maximumLength: 180
            }
            TextField {
                id: nameField
                width: parent.width
                text: dialog.settings.name
                label: qsTr("Display name")
                maximumLength: 180
            }
            TextArea {
                id: descriptionField
                width: parent.width
                text: dialog.settings.description
                label: qsTr("Description")
            }
            TextField {
                id: expiry
                width: parent.width
                text: dialog.settings.expiry
                label: qsTr("Expiry in UTC")
                placeholderText: qsTr("YYYY-MM-DDThh:mm:ssZ")
                errorHighlight: !dialog.validExpiry
                maximumLength: 20
            }
            TextField {
                id: limit
                width: parent.width
                text: dialog.settings.bytes
                label: qsTr("Maximum file size in bytes")
                placeholderText: qsTr("No file size limit")
                inputMethodHints: Qt.ImhDigitsOnly
                maximumLength: 13
            }
            TextSwitch {
                id: noFolders
                width: parent.width
                text: qsTr("Accept files only")
                description: qsTr("Contributors can upload files individually.")
                checked: dialog.settings.filesOnly
            }
        }
        VerticalScrollDecorator {}
    }
}
