import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    canAccept: downloadLimit.acceptableInput && uploadLimit.acceptableInput
    onAccepted: uiPrefs.setBandwidth(Number(downloadLimit.text), Number(uploadLimit.text))

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: form.height + Theme.paddingLarge
        Column {
            id: form
            width: parent.width
            DialogHeader { title: qsTr("Transfer speed limits"); acceptText: qsTr("Save") }
            TextField {
                id: downloadLimit
                width: parent.width
                text: uiPrefs.downloadLimitKiB.toString()
                label: qsTr("Download limit (KiB/s)")
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 0; top: 65536 }
            }
            TextField {
                id: uploadLimit
                width: parent.width
                text: uiPrefs.uploadLimitKiB.toString()
                label: qsTr("Upload limit (KiB/s)")
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 0; top: 65536 }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Enter 0 for unlimited speed. Changes apply when the next file starts.")
                wrapMode: Text.Wrap
                color: app.muted
            }
        }
        VerticalScrollDecorator {}
    }
}
