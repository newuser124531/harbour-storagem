import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog
    property string itemId
    property bool supportsResume: false
    property string initialName
    property string localFolder: ""
    canAccept: liveAccount.active && !liveAccount.busy && fileName.text.trim() !== ""
    onAccepted: liveAccount.downloadTo(itemId, localFolder, fileName.text.trim(), supportsResume && keepProgress.checked)

    RemorsePopup { id: discard }
    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        PullDownMenu {
            MenuItem {
                text: qsTr("Discard saved download progress")
                visible: dialog.supportsResume
                enabled: dialog.canAccept
                onClicked: {
                    var name = fileName.text.trim()
                    var folder = dialog.localFolder
                    var id = dialog.itemId
                    discard.execute(qsTr("Discarding download progress"), function() {
                        liveAccount.discardDownloadProgress(id, folder, name)
                    })
                }
            }
        }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            DialogHeader { title: qsTr("Save a copy"); acceptText: qsTr("Download") }
            TextField {
                id: fileName
                width: parent.width
                text: dialog.initialName
                label: qsTr("Filename")
            }
            TextSwitch {
                id: keepProgress
                visible: dialog.supportsResume
                text: qsTr("Keep download progress")
                description: qsTr("Keep a private partial file in the destination so this download can continue after an interruption.")
            }
            HubRow {
                kind: "folder"; title: qsTr("Choose destination")
                detail: dialog.localFolder || uiPrefs.downloadFolder || qsTr("Downloads")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {ownerDialog: dialog})
            }
            HubRow {
                kind: "back"; title: qsTr("Use default folder")
                visible: dialog.localFolder !== ""
                onClicked: dialog.localFolder = ""
            }
        }
        VerticalScrollDecorator {}
    }
}
