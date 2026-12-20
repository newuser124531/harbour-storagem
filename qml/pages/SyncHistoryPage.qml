import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string ruleId
    property string folderName
    property var runs: []
    Component.onCompleted: runs = liveAccount.syncHistory(ruleId)
    Connections {
        target: liveAccount
        onChanged: if (!liveAccount.offlineReady) { page.runs = []; page.folderName = "" }
    }
    function activity(result) {
        if (result === "uploaded") return qsTr("Uploaded")
        if (result === "downloaded") return qsTr("Downloaded")
        if (result === "trashed") return qsTr("Moved to MEGA Rubbish Bin")
        if (result === "local-removed") return qsTr("Moved to Downloads")
        if (result === "skip-excluded") return qsTr("Skipped by an exclusion rule")
        if (result === "skip-backed-up") return qsTr("Already backed up")
        if (result === "skip-local") return qsTr("Local-only item kept")
        if (result === "skip-unchanged") return qsTr("Unchanged")
        if (result === "skip-recent") return qsTr("Recently modified, check next run")
        if (result === "skip-unsupported") return qsTr("Unsupported name or symbolic link")
        if (result === "skip-camera-type") return qsTr("Outside the selected media types")
        if (result === "transfer-refused") return qsTr("MEGA refused the transfer")
        return qsTr("Needs review")
    }

    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            PageHeader { title: qsTr("Sync history"); description: page.folderName }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.runs.length === 0
                text: qsTr("No recorded sync runs.")
                color: app.muted
            }
            Repeater {
                model: page.runs
                delegate: Column {
                    width: body.width
                    property var run: modelData
                    property int runIndex: index
                    SectionHeader { text: Qt.formatDateTime(new Date(run.when), Qt.DefaultLocaleShortDate) }
                    HubRow {
                        kind: "sync"
                        title: run.complete ? qsTr("Finished") : qsTr("Stopped")
                        detail: qsTr("%1 transferred · %2 need review").arg(run.transferred).arg(run.conflicts)
                        onClicked: pageStack.push(Qt.resolvedUrl("SyncRunPage.qml"), {
                            items: liveAccount.syncRunItems(page.ruleId, runIndex, run.when),
                            runTime: run.when, activity: page.activity
                        })
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        visible: run.summary !== undefined && run.summary !== ""
                        text: visible ? run.summary : ""
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        visible: run.omitted > 0
                        text: qsTr("%1 more outcomes are included in the totals.").arg(run.omitted)
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: run.omitted > 0 && run.counts ? Object.keys(run.counts) : []
                        delegate: DetailItem { label: page.activity(modelData); value: String(run.counts[modelData]) }
                    }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
