import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Page {
    id: page

    objectName: offlineHome ? "offlineRoot" : "offlineFolder"
    readonly property bool offlineHome: copyId === ""
    property string copyId: ""
    property string query: ""
    property string fileType: "all"
    readonly property bool filtering: fileType !== "all"
    readonly property var fileTypes: [
        {key: "all", title: qsTr("All files")}, {key: "image", title: qsTr("Photos")},
        {key: "video", title: qsTr("Videos")}, {key: "audio", title: qsTr("Audio")},
        {key: "document", title: qsTr("Documents")}, {key: "archive", title: qsTr("Archives")}
    ]
    function matchesType(name) {
        var kind = Layout.fileKind({name: name})
        return !filtering || kind === fileType ||
            (fileType === "document" && (kind === "pdf" || kind === "sheet"))
    }
    property bool searchOpen: false
    property var folderPath: []
    readonly property bool offlineBrowser: true
    readonly property bool canSelect: false
    readonly property bool selecting: false
    readonly property bool pickingFolder: false
    readonly property var batchIds: []
    readonly property bool showCopies: copyId === "" && query.trim() === "" && !filtering
    readonly property bool copyRoot: copyId !== "" && folderPath.length === 0
    readonly property var copies: liveAccount.offlineCopies
    readonly property var snapshotRows: Layout.groupedEntries(copies.map(function(copy) {
        return {
            id: copy.folder ? copy.id : copy.objectId, copy: copy.id,
            name: copy.name, directory: copy.folder, previewable: copy.previewable,
            path: [], root: true, detail: copy.localEdit ? qsTr("Local edit") :
                copy.folder ? qsTr("%1 files · %2").arg(copy.count).arg(liveAccount.transferSize(copy.bytes)) :
                liveAccount.transferSize(copy.bytes) + " · " + qsTr("Available offline")
        }
    }))
    readonly property int syncConflicts: liveAccount.syncPairs.reduce(function(total, pair) {
        return total + pair.conflicts
    }, 0)
    readonly property bool folderCopy: {
        for (var i = 0; i < copies.length; ++i) {
            if (copies[i].id === copyId) return copies[i].folder
        }
        return false
    }
    readonly property bool localEdit: {
        for (var i = 0; i < copies.length; ++i) {
            if (copies[i].id === copyId) return copies[i].localEdit
        }
        return false
    }
    readonly property string copyName: {
        for (var i = 0; i < copies.length; ++i) {
            if (copies[i].id === copyId) return copies[i].name
        }
        return ""
    }
    readonly property var files: {
        var currentCopies = copies
        return currentCopies.length && copyId !== "" ? liveAccount.offlineFiles(copyId) : []
    }
    readonly property var displayedFiles: {
        var term = query.trim().toLowerCase()
        var rows = []
        if (term.length > 0 || filtering) {
            var scope = folderPath.length ? folderPath.join("/") + "/" : ""
            var searchable = copyId !== "" ? copies.filter(function(copy) { return copy.id === copyId }) : copies
            for (var c = 0; c < searchable.length; ++c) {
                var copy = searchable[c]
                var contents = liveAccount.offlineFiles(copy.id)
                for (var i = 0; i < contents.length; ++i) {
                    var item = contents[i]
                    if (item.name.indexOf(scope) === 0 && matchesType(item.name) &&
                        (item.name.toLowerCase().indexOf(term) >= 0 || copy.name.toLowerCase().indexOf(term) >= 0))
                        rows.push({id: item.id, copy: copy.id, name: item.path[item.path.length - 1],
                                   detail: item.path.length > 1 ? item.path.slice(0, -1).join("/") :
                                           liveAccount.transferSize(item.bytes),
                                   previewable: item.previewable, directory: false})
                }
            }
            return rows
        }
        var seen = ({})
        var prefix = folderPath.join("/")
        if (prefix !== "") prefix += "/"
        for (var j = 0; j < files.length; ++j) {
            var file = files[j]
            if (file.name.indexOf(prefix) !== 0) continue
            var child = file.path[folderPath.length]
            if (file.path.length > folderPath.length + 1) {
                if (!seen["/" + child]) {
                    seen["/" + child] = true
                    rows.push({id: child, copy: copyId, name: child, directory: true,
                               path: folderPath.concat([child]), detail: ""})
                }
            } else if (child) rows.push({id: file.id, copy: copyId, name: child,
                                         detail: liveAccount.transferSize(file.bytes),
                                         previewable: file.previewable, directory: false})
        }
        return Layout.groupedEntries(rows)
    }

    function activateEntry(entry) {
        if (!liveAccount.offlineReady || liveAccount.syncing || pageStack.busy) return
        if (entry.directory) {
            pageStack.push(Qt.resolvedUrl("OfflinePage.qml"), {copyId: entry.copy, folderPath: entry.path})
        } else if (!entry.previewable || !liveAccount.previewOffline(entry.copy, entry.id)) {
            showActions(entry)
        }
    }

    function showActions(entry) {
        if (!liveAccount.offlineReady || liveAccount.syncing || pageStack.busy) return
        pageStack.push(Qt.resolvedUrl("OfflineFilePage.qml"), {entry: entry})
    }

    Connections {
        target: liveAccount
        onChanged: if (!liveAccount.offlineReady) { page.query = ""; page.folderPath = []; page.searchOpen = false; page.fileType = "all" }
    }

    RemorsePopup { id: actionRemorse }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaListView {
        id: items
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        clip: true
        model: liveAccount.offlineReady ? (page.showCopies ? page.snapshotRows : page.displayedFiles) : []
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem {
                text: qsTr("Search offline files")
                visible: liveAccount.offlineReady && page.copies.length > 0 && !page.searchOpen
                onClicked: {
                    page.searchOpen = true
                    offlineSearch.forceActiveFocus()
                }
            }
            MenuItem {
                text: qsTr("Clear search")
                visible: page.searchOpen
                onClicked: {
                    offlineSearch.focus = false
                    page.query = ""
                    page.searchOpen = false
                }
            }
            MenuItem {
                text: qsTr("Sync now")
                visible: page.copyRoot && liveAccount.offlineReady && !page.localEdit
                enabled: liveAccount.canSync
                onClicked: liveAccount.syncOffline(page.copyId)
            }
            MenuItem {
                text: qsTr("Export folder to Downloads")
                visible: page.copyRoot && page.folderCopy && liveAccount.offlineReady
                enabled: !liveAccount.syncing
                onClicked: actionRemorse.execute(qsTr("Exporting offline folder"), function() {
                    liveAccount.exportOfflineFolder(page.copyId)
                })
            }
            MenuItem {
                text: qsTr("Remove offline copy")
                visible: page.copyRoot && liveAccount.offlineReady
                enabled: !liveAccount.syncing
                onClicked: actionRemorse.execute(qsTr("Removing offline copy"), function() {
                    liveAccount.removeOffline(page.copyId)
                    pageStack.pop()
                })
            }
            MenuItem {
                text: qsTr("Offline storage")
                visible: liveAccount.offlineReady && page.copyId === ""
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("OfflineLimitDialog.qml"))
            }
            MenuItem {
                text: qsTr("Copy diagnostic report")
                visible: page.copyId === ""
                onClicked: liveAccount.copyReport()
            }
        }

        header: Column {
            width: items.width
            spacing: 0

            WorkspaceHeading {
                pulley: true
                backButton: true
                title: page.offlineHome ? qsTr("Offline") :
                       page.copyRoot ? page.copyName : page.folderPath[page.folderPath.length - 1]
                description: page.folderPath.length > 0 ? page.copyName : ""
            }
            Column {
                width: parent.width
                visible: page.offlineHome
                HubRow {
                    kind: "transfers"
                    title: qsTr("Transfers")
                    detail: liveAccount.queueWaitingForNetwork ? qsTr("The queue will retry when the connection returns.") :
                            liveAccount.downloadWaitingForNetwork ? qsTr("The download will continue when the connection returns.") :
                            liveAccount.transferring ? liveAccount.transferDetail :
                            liveAccount.transferQueue.length > 0 ? qsTr("Queue · %1").arg(liveAccount.transferQueue.length) :
                            qsTr("Queue and history")
                    onClicked: pageStack.push(Qt.resolvedUrl("TransfersPage.qml"))
                }
                Rectangle {
                    x: app.workspaceMargin
                    width: parent.width - 2 * x
                    height: Math.max(1, app.units(1))
                    color: app.lineColor
                }
                HubRow {
                    kind: "sync"
                    title: qsTr("Sync and backup")
                    detail: liveAccount.syncing ? liveAccount.status :
                            page.syncConflicts > 0 ? qsTr("%1 conflicts to review").arg(page.syncConflicts) :
                            qsTr("Two-way sync") + " · " + qsTr("Camera backup")
                    onClicked: pageStack.push(Qt.resolvedUrl("SyncsPage.qml"))
                }
            }
            Item { width: 1; height: app.units(17); visible: page.offlineHome }
            Label {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                text: liveAccount.offlineStorageMessage
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileTitleSize
                wrapMode: Text.Wrap
                visible: !liveAccount.offlineReady && text !== ""
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: page.copyId === "" && !liveAccount.offlineReady && !liveAccount.storageBusy
                text: liveAccount.hasSavedSession ? qsTr("Unlock offline storage") : qsTr("Remember sign-in")
                enabled: !liveAccount.hasSavedSession || liveAccount.canUnlockOfflineStorage
                onClicked: {
                    if (liveAccount.hasSavedSession) liveAccount.unlockOfflineStorage()
                    else pageStack.push(Qt.resolvedUrl("RememberedSignInPage.qml"))
                }
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: !liveAccount.offlineReady && liveAccount.storageBusy
                visible: running
                size: BusyIndicatorSize.Medium
            }
            ProgressBar {
                width: parent.width
                visible: liveAccount.syncing && liveAccount.downloading
                minimumValue: 0
                maximumValue: 100
                value: Math.max(0, liveAccount.transferPercent)
                indeterminate: visible && liveAccount.transferPercent < 0
                valueText: liveAccount.transferDetail
            }
            SearchField {
                id: offlineSearch
                width: parent.width
                visible: liveAccount.offlineReady && page.searchOpen
                placeholderText: qsTr("Search offline files")
                text: page.query
                onTextChanged: if (visible) page.query = text
                EnterKey.onClicked: focus = false
            }
            ComboBox {
                width: parent.width
                visible: liveAccount.offlineReady && page.copies.length > 0
                label: qsTr("File type")
                currentIndex: 0
                onCurrentIndexChanged: if (currentIndex >= 0) page.fileType = page.fileTypes[currentIndex].key
                menu: ContextMenu {
                    Repeater {
                        model: page.fileTypes
                        MenuItem { text: modelData.title }
                    }
                }
            }
            WorkspaceSection {
                visible: page.showCopies && items.count > 0
                text: qsTr("Saved on this phone")
            }
        }

        delegate: CloudFileRow {
            width: items.width
            entry: modelData
            browser: page
        }
        footer: Column {
            width: items.width
            spacing: app.units(8)
            Label {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                visible: liveAccount.offlineReady && items.count === 0
                text: (page.query.trim() !== "" || page.filtering) ? qsTr("No matching offline files.") :
                      page.showCopies ? qsTr("In Drive, use an item's actions to save it for offline access. Tap Sync now here to refresh a copy.") :
                      qsTr("Nothing here yet.")
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileTitleSize
                wrapMode: Text.Wrap
            }
            Item { width: 1; height: app.units(12); visible: page.showCopies && liveAccount.offlineReady }
            WorkspaceSection {
                visible: page.showCopies && liveAccount.offlineReady
                text: qsTr("Storage")
            }
            HubRow {
                visible: page.showCopies && liveAccount.offlineReady
                kind: "storage"
                title: qsTr("Offline storage")
                detail: liveAccount.offlineUsageText
                enabled: !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("OfflineLimitDialog.qml"))
            }
            Item { width: 1; height: app.units(16) }
        }
        VerticalScrollDecorator {}
    }
}
