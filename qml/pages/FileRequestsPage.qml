import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string folderId
    property string folderName
    readonly property bool ready: liveAccount.active && !liveAccount.busy
    Component.onCompleted: if (ready) liveAccount.refreshFileRequests()

    Connections {
        target: liveAccount
        onFileRequestSettingsReady: {
            if (page.status === PageStatus.Active)
                pageStack.push(Qt.resolvedUrl("EditFileRequestDialog.qml"), {settings: settings})
        }
    }

    RemorsePopup { id: stop }
    SilicaListView {
        anchors.fill: parent
        model: liveAccount.fileRequests
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("File Requests") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: liveAccount.status || qsTr("Tap a request to check and copy its upload link.")
            }
        }
        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh requests")
                enabled: page.ready
                onClicked: liveAccount.refreshFileRequests()
            }
            MenuItem {
                text: qsTr("Open all requests on MEGA")
                onClicked: liveAccount.openWebFileRequests()
            }
            MenuItem {
                text: qsTr("Create request in this folder")
                visible: page.folderId !== ""
                enabled: liveAccount.canCreateFileRequest(page.folderId)
                onClicked: pageStack.push(Qt.resolvedUrl("NewFileRequestDialog.qml"), {
                    folderId: page.folderId, folderName: page.folderName
                })
            }
        }
        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            enabled: page.ready
            onClicked: {
                if (modelData.folder === "") liveAccount.editFileRequest(modelData.page, true)
                else liveAccount.copyFileRequest(modelData.folder)
            }
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Check and copy upload link")
                    onClicked: {
                        if (modelData.folder === "") liveAccount.editFileRequest(modelData.page, true)
                        else liveAccount.copyFileRequest(modelData.folder)
                    }
                }
                MenuItem { text: qsTr("Edit request"); onClicked: liveAccount.editFileRequest(modelData.page) }
                MenuItem {
                    text: qsTr("Stop file request")
                    onClicked: {
                        var folder = modelData.folder
                        var request = modelData.page
                        stop.execute(qsTr("Stopping file request"), function() {
                            if (!page.ready) return
                            if (folder === "") liveAccount.stopListedFileRequest(request)
                            else liveAccount.stopFileRequest(folder)
                        })
                    }
                }
            }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: modelData.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Label {
                    width: parent.width
                    text: modelData.name
                    textFormat: Text.PlainText
                    color: app.muted
                    font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideRight
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
