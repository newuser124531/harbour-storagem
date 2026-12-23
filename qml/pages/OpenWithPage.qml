import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string fileName
    property string itemId
    property string copyId
    property bool canPreview
    readonly property bool offline: copyId !== ""
    readonly property bool ready: offline
        ? liveAccount.offlineReady && !liveAccount.syncing
        : liveAccount.active && !liveAccount.busy

    Connections {
        target: liveAccount
        onProtectedContentClosed: {
            page.fileName = ""
            page.itemId = ""
        }
    }
    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: options.height + Theme.paddingLarge
        Column {
            id: options
            width: parent.width
            PageHeader { title: qsTr("Open with…") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.fileName
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            HubRow {
                kind: "document"
                title: qsTr("Preview in DriveFish M")
                visible: page.canPreview
                enabled: page.ready && page.itemId !== ""
                onClicked: {
                    if (page.offline) liveAccount.previewOffline(page.copyId, page.itemId, false)
                    else liveAccount.previewCloud(page.itemId, false)
                }
            }
            HubRow {
                kind: "document"
                title: qsTr("Open in Sailfish")
                detail: qsTr("Saves a copy in Downloads")
                enabled: page.ready && page.itemId !== ""
                onClicked: {
                    if (page.offline) liveAccount.exportOffline(page.copyId, page.itemId)
                    else liveAccount.openFile(page.itemId)
                }
            }
            HubRow {
                kind: "link"
                title: qsTr("Send a copy")
                detail: qsTr("Saves a copy in Downloads")
                enabled: page.ready && page.itemId !== ""
                onClicked: {
                    if (page.offline) liveAccount.shareOffline(page.copyId, page.itemId)
                    else liveAccount.shareFile(page.itemId)
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
