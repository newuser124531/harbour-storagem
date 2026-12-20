import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var job: ({})
    readonly property var jobs: liveAccount.transferQueue
    readonly property int jobIndex: {
        for (var i = 0; i < jobs.length; ++i) {
            var row = jobs[i]
            if (row.kind === job.kind && row.folder === job.folder && row.id === job.id && row.name === job.name)
                return i
        }
        return -1
    }
    readonly property bool canChange: jobIndex >= 0 && liveAccount.active && !liveAccount.queueRunning
    readonly property bool upload: job.kind === "upload"
    readonly property var currentJob: jobIndex >= 0 ? jobs[jobIndex] : job
    RemorsePopup { id: discard }

    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.active) page.job = ({})
    }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: page.upload ? qsTr("Queued upload") : qsTr("Queued download") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.job.name || ""
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            DetailItem { label: qsTr("Size"); value: liveAccount.transferSize(page.job.bytes || "") }
            DetailItem {
                label: qsTr("From")
                value: page.upload ? (page.job.path || qsTr("Downloads")) : (page.job.folderName || qsTr("Cloud drive"))
            }
            DetailItem {
                label: qsTr("To")
                value: page.upload ? (page.job.folderName || qsTr("Cloud drive")) : qsTr("Downloads")
            }
            DetailItem {
                label: qsTr("Status")
                value: page.jobIndex < 0 ? qsTr("Finished or removed") : page.currentJob.lastError ||
                       (page.jobIndex < liveAccount.activeQueueTransfers ? qsTr("Current transfer") : qsTr("Queued"))
            }
            HubRow {
                kind: "trash"; title: qsTr("Discard saved download progress")
                visible: !page.upload && Number(page.currentJob.bytes) > 0
                enabled: page.canChange && liveAccount.canSync
                onClicked: discard.execute(qsTr("Discarding download progress"), function() {
                    if (page.canChange) liveAccount.discardQueuedDownloadProgress(page.jobIndex)
                })
            }
            HubRow {
                kind: "transfers"
                title: page.currentJob.checkStamp ? qsTr("Check cloud destination") :
                    page.currentJob.lastError ? qsTr("Retry now") : qsTr("Run this transfer next")
                enabled: page.canChange && liveAccount.canSync
                onClicked: if (liveAccount.moveQueuedTransfer(page.jobIndex, 0)) liveAccount.runTransferQueue()
            }
            HubRow {
                kind: "upload"
                title: qsTr("Allow upload retry")
                visible: page.upload && !!page.currentJob.checkStamp && !!page.currentJob.checked
                enabled: page.canChange && liveAccount.canSync
                onClicked: discard.execute(qsTr("Allow upload retry"), function() {
                    if (page.canChange) liveAccount.allowQueuedUploadRetry(page.jobIndex)
                })
            }
            HubRow {
                kind: "move"; title: qsTr("Move to front")
                enabled: page.canChange && page.jobIndex > 0
                onClicked: liveAccount.moveQueuedTransfer(page.jobIndex, 0)
            }
            HubRow {
                kind: "move"; title: qsTr("Move to end")
                enabled: page.canChange && page.jobIndex + 1 < page.jobs.length
                onClicked: liveAccount.moveQueuedTransfer(page.jobIndex, page.jobs.length - 1)
            }
            HubRow {
                kind: "close"; title: qsTr("Remove from queue")
                enabled: page.canChange
                onClicked: { liveAccount.removeQueuedTransfer(page.jobIndex); pageStack.pop() }
            }
        }
        VerticalScrollDecorator {}
    }
}
