import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property bool history: false
    property string historyFilter: "all"
    property string historyQuery: ""
    property string statusAtOpen
    readonly property var rows: !history ? liveAccount.transferQueue : liveAccount.transferHistory.filter(function(row) {
        return (historyFilter === "all" || row.kind === historyFilter) &&
            row.name.toLowerCase().indexOf(historyQuery.trim().toLowerCase()) >= 0
    })
    Component.onCompleted: statusAtOpen = liveAccount.status

    RemorsePopup { id: clearHistory }
    RemorsePopup { id: forgetCopy }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaListView {
        id: transfers
        anchors {
            fill: parent
            topMargin: app.topSafeInset
            bottomMargin: app.bottomSafeInset
        }
        clip: true
        model: page.rows

        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem {
                text: qsTr("Remove interrupted folder copy")
                visible: !page.history && liveAccount.pendingFolderCopy !== ""
                enabled: liveAccount.canSync
                onClicked: forgetCopy.execute(text, function() { liveAccount.forgetFolderCopy() })
            }
            MenuItem {
                text: qsTr("Stop waiting for a connection")
                visible: !page.history && liveAccount.queueWaitingForNetwork
                onClicked: liveAccount.pauseTransferQueue()
            }
            MenuItem {
                text: liveAccount.queueRunning ? qsTr("Pause after active files") : qsTr("Run queue")
                visible: !page.history && !liveAccount.queueWaitingForNetwork && liveAccount.transferQueue.length > 0
                enabled: liveAccount.queueRunning || liveAccount.canSync
                onClicked: {
                    if (liveAccount.queueRunning) liveAccount.pauseTransferQueue()
                    else liveAccount.runTransferQueue()
                }
            }
            MenuItem {
                text: qsTr("Clear transfer history")
                visible: page.history && liveAccount.transferHistory.length > 0
                enabled: !liveAccount.busy
                onClicked: clearHistory.execute(qsTr("Clearing transfer history"), function() { liveAccount.clearTransferHistory() })
            }
        }

        header: Column {
            width: transfers.width
            spacing: Theme.paddingSmall

            WorkspaceHeading { title: qsTr("Transfers"); pulley: true; backButton: true }
            SegmentedControl {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                choices: [{key: "queue", title: qsTr("Queue")}, {key: "history", title: qsTr("History")}]
                currentKey: page.history ? "history" : "queue"
                onSelected: {
                    page.history = key === "history"
                    transfers.positionViewAtBeginning()
                }
            }
            ComboBox {
                width: parent.width
                visible: page.history
                label: qsTr("Transfer type")
                onCurrentIndexChanged: page.historyFilter = ["all", "download", "upload"][currentIndex] || "all"
                menu: ContextMenu {
                    MenuItem { text: qsTr("All transfers") }
                    MenuItem { text: qsTr("Downloads") }
                    MenuItem { text: qsTr("Uploads") }
                }
            }
            SearchField {
                width: parent.width
                visible: page.history
                placeholderText: qsTr("Filter by filename")
                text: page.historyQuery
                onTextChanged: page.historyQuery = text
                EnterKey.onClicked: focus = false
            }
            Column {
                width: parent.width
                visible: !page.history
                spacing: Theme.paddingSmall

                WorkspaceSection { visible: liveAccount.transferring; text: qsTr("Current transfer") }
                TransferSummary { width: parent.width; visible: liveAccount.transferring }
                HubRow {
                    kind: liveAccount.filePauseRequested ? "next" : "media-pause"
                    title: liveAccount.filePauseRequested ? qsTr("Resume file") : qsTr("Pause file")
                    visible: liveAccount.canPauseFileTransfer
                    onClicked: liveAccount.toggleFilePause()
                }
                HubRow {
                    visible: liveAccount.canCancelTransfer
                    kind: "close"
                    title: qsTr("Cancel transfer")
                    onClicked: pageStack.push(Qt.resolvedUrl("FileActionDialog.qml"), {operation: "cancel"})
                }
                HubRow {
                    kind: "close"
                    title: qsTr("Cancel transfer")
                    detail: qsTr("The download will continue when the connection returns.")
                    visible: liveAccount.downloadWaitingForNetwork
                    onClicked: liveAccount.cancelDeferredDownload()
                }
                HubRow {
                    kind: "folder"
                    visible: liveAccount.pendingFolderCopy !== ""
                    enabled: liveAccount.canSync
                    title: qsTr("Resume folder copy")
                    detail: liveAccount.pendingFolderCopy
                    onClicked: liveAccount.resumeFolderCopy(false)
                }
                HubRow {
                    kind: "upload"
                    visible: liveAccount.pendingFolderUpload
                    enabled: liveAccount.canSync
                    title: qsTr("Allow upload retry")
                    detail: qsTr("Check cloud destination")
                    onClicked: forgetCopy.execute(title, function() { liveAccount.resumeFolderCopy(true) })
                }
                ActionControl {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    visible: page.rows.length > 0 || liveAccount.queueRunning
                    enabled: liveAccount.queueRunning || liveAccount.canSync
                    text: liveAccount.queueRunning ? qsTr("Pause queue") : qsTr("Run queue")
                    Accessible.description: liveAccount.queueRunning ? qsTr("Pause after active files") : ""
                    onClicked: {
                        if (liveAccount.queueRunning) liveAccount.pauseTransferQueue()
                        else liveAccount.runTransferQueue()
                    }
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    text: liveAccount.status
                    visible: text !== "" && text !== page.statusAtOpen && !liveAccount.transferring
                    color: app.accent
                    textFormat: Text.PlainText
                    font.pixelSize: app.fileMetaSize
                    wrapMode: Text.Wrap
                }
            }
            WorkspaceSection {
                visible: page.rows.length > 0
                text: page.history ? qsTr("Recent transfers") : qsTr("Queue · %1").arg(page.rows.length)
            }
        }

        delegate: HubRow {
            width: transfers.width
            kind: modelData.kind
            title: modelData.name
            detail: page.history ? modelData.result :
                    (modelData.lastError || (index < liveAccount.activeQueueTransfers ?
                     qsTr("Current transfer") : qsTr("Queued")))
            enabled: !page.history || liveAccount.active
            onClicked: {
                if (page.history) {
                    pageStack.push(Qt.resolvedUrl("TransferDetailsPage.qml"), {
                        transferId: modelData.id, name: modelData.name, result: modelData.result,
                        direction: modelData.kind, openable: modelData.openable, when: modelData.when || ""
                    })
                } else pageStack.push(Qt.resolvedUrl("QueuedTransferPage.qml"), {job: modelData})
            }
        }

        footer: Column {
            width: transfers.width
            spacing: Theme.paddingSmall

            Item { width: 1; height: Theme.paddingLarge; visible: page.rows.length === 0 }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: page.rows.length === 0
                text: page.history ? (liveAccount.transferHistory.length ? qsTr("No matching transfers.") :
                      qsTr("Finished transfers appear here.")) :
                      liveAccount.offlineReady ? qsTr("No files in the queue.") :
                      qsTr("Unlock offline storage to use the transfer queue.")
                color: app.muted
                wrapMode: Text.Wrap
            }
            Item { width: 1; height: Theme.paddingLarge; visible: page.rows.length === 0 }
            Item { width: 1; height: Theme.paddingLarge }
        }
        VerticalScrollDecorator {}
    }
}
