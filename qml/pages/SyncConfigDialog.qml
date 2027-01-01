import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog
    property string folderId
    property int initialMode: 0
    property bool cameraOnly: false
    property bool driveMirror: false
    property string localFolder: ""
    canAccept: liveAccount.canSync && folderId !== ""
    onAccepted: liveAccount.addSyncPair(folderId, driveMirror ? 3 : modes.currentIndex, localFolder, driveMirror)
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: form.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        Column {
            id: form
            width: parent.width
            spacing: Theme.paddingLarge
            DialogHeader { title: dialog.cameraOnly ? qsTr("Camera backup") : qsTr("Set up sync"); acceptText: qsTr("Add") }
            ComboBox {
                id: modes
                width: parent.width
                label: qsTr("Mode")
                currentIndex: dialog.initialMode
                visible: !dialog.cameraOnly && !dialog.driveMirror
                menu: ContextMenu {
                    MenuItem { text: qsTr("Two-way sync") }
                    MenuItem { text: qsTr("Camera backup") }
                    MenuItem { text: qsTr("Upload-only folder backup") }
                    MenuItem { text: qsTr("Download-only sync") }
                }
            }
            HubRow {
                kind: "folder"; title: qsTr("Choose device or memory card folder")
                detail: dialog.localFolder || (modes.currentIndex === 1 ? qsTr("Camera roll") : (uiPrefs.syncFolder || qsTr("New folder in Documents/Newuser Storage M")))
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {ownerDialog: dialog})
            }
            HubRow {
                kind: "close"; title: qsTr("Use default folder")
                visible: dialog.localFolder !== ""
                onClicked: dialog.localFolder = ""
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: modes.currentIndex === 1 ?
                    qsTr("Upload new media from the camera roll to this cloud folder. Existing cloud files are kept.") :
                    modes.currentIndex === 2 ?
                    qsTr("Back up new and changed files from this phone folder. Cloud edits and deleted local files are kept.") :
                    modes.currentIndex === 3 ? qsTr("Download new and changed cloud files. Local edits and deletions are never uploaded.") :
                    qsTr("Sync changes in both directions. The local folder is readable by other apps. Use Offline files for an encrypted local copy.")
                wrapMode: Text.Wrap
            }
        }
    }
}
