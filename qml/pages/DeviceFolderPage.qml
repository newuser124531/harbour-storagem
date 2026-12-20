import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var ownerDialog
    property var pickedFolder
    property bool writable: true
    property var folders: []
    property int locationIndex: 6
    property int refreshCount: 0
    readonly property string currentFolder: (liveAccount.appLocked || !refreshCount) ? "" :
        folders.length ? folders[folders.length - 1].path : liveAccount.deviceFolderRoot(locationIndex)
    readonly property var directories: currentFolder ?
        liveAccount.deviceUploadItems(locationIndex, currentFolder).filter(function(row) { return row.directory }) : []

    onStatusChanged: if (status === PageStatus.Active) ++refreshCount

    SilicaListView {
        id: list
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        clip: true
        model: page.directories
        header: Column {
            width: list.width
            spacing: Theme.paddingMedium
            WorkspaceHeading { title: qsTr("Choose folder"); backButton: true }
            DeviceLocations {
                currentIndex: page.locationIndex
                onCurrentIndexChanged: if (currentIndex >= 0 && currentIndex !== page.locationIndex) {
                    page.locationIndex = currentIndex
                    page.folders = []
                    list.positionViewAtBeginning()
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.currentFolder
                textFormat: Text.PlainText
                elide: Text.ElideLeft
                font.pixelSize: app.fileMetaSize
            }
            ActionControl {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Use this folder")
                primary: true
                enabled: liveAccount.selectableDeviceFolder(page.currentFolder, page.writable)
                onClicked: {
                    if (!liveAccount.selectableDeviceFolder(page.currentFolder, page.writable)) return
                    if (page.pickedFolder && page.pickedFolder(page.currentFolder) === false) return
                    if (page.ownerDialog) page.ownerDialog.localFolder = page.currentFolder
                    pageStack.pop()
                }
            }
            HubRow {
                kind: "back"; title: qsTr("Up one folder")
                visible: page.folders.length > 0
                onClicked: {
                    page.folders = page.folders.slice(0, -1)
                    list.positionViewAtBeginning()
                }
            }
        }
        delegate: HubRow {
            width: list.width
            kind: "folder"
            title: modelData.name
            onClicked: { page.folders = page.folders.concat([modelData]); list.positionViewAtBeginning() }
        }
        VerticalScrollDecorator {}
    }
}
