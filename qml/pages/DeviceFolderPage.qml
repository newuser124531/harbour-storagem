import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var ownerDialog
    property var folders: []
    property int locationIndex: 1
    readonly property string currentFolder: !liveAccount.active ? "" : folders.length ?
        folders[folders.length - 1].path : liveAccount.deviceFolderRoot(locationIndex)
    readonly property var directories: currentFolder ?
        liveAccount.deviceUploadItems(locationIndex, currentFolder).filter(function(row) { return row.directory }) : []

    SilicaListView {
        id: list
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        clip: true
        model: page.directories
        header: Column {
            width: list.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("Phone folder") }
            ComboBox {
                id: location
                width: parent.width
                label: qsTr("Location")
                currentIndex: page.locationIndex
                onCurrentIndexChanged: if (currentIndex >= 0 && currentIndex !== page.locationIndex) {
                    page.locationIndex = currentIndex
                    page.folders = []
                }
                menu: ContextMenu {
                    MenuItem { text: qsTr("Downloads") }
                    MenuItem { text: qsTr("Documents") }
                    MenuItem { text: qsTr("Pictures") }
                    MenuItem { text: qsTr("Videos") }
                    MenuItem { text: qsTr("Music") }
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
                text: qsTr("Use this folder")
                primary: true
                enabled: page.currentFolder !== "" && liveAccount.active
                onClicked: {
                    page.ownerDialog.localFolder = page.currentFolder
                    pageStack.pop()
                }
            }
            HubRow {
                kind: "back"; title: qsTr("Up one folder")
                visible: page.folders.length > 0
                onClicked: page.folders = page.folders.slice(0,-1)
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
