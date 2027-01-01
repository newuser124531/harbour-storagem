import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Page {
    id: page
    property var browser: null
    property string folderId
    property bool rubbish: false
    property bool mediaCollection: false
    property string viewMode
    property string viewTerm
    property var selectedEntries: []
    readonly property var ids: selectedEntries.map(function(entry) { return entry.id })
    readonly property bool ready: !!browser && liveAccount.folderId === folderId && ids.length > 0 &&
        liveAccount.viewMode === viewMode && liveAccount.viewTerm === viewTerm &&
        (rubbish ? liveAccount.active && !liveAccount.busy && liveAccount.viewMode === "RUBBISH" : liveAccount.canMutate)
    readonly property bool mediaReady: !!browser && mediaCollection && ids.length > 0 &&
        liveAccount.viewMode === viewMode && liveAccount.viewTerm === viewTerm && liveAccount.canTrash
    readonly property bool albumEligible: selectedEntries.length > 0 && selectedEntries.every(function(entry) {
        return liveAccount.canAddToAlbum(entry)
    })
    readonly property var downloads: selectedEntries.filter(function(entry) { return entry.canDownload })
    readonly property var offlineEntries: selectedEntries.filter(function(entry) { return entry.canSaveOffline })
    readonly property bool hasFavourites: selectedEntries.some(function(entry) { return entry.favourite })
    readonly property bool hasUnfavourited: selectedEntries.some(function(entry) { return !entry.favourite })

    function changeFavourites(value) {
        if (!ready) return
        liveAccount.favouriteMany(ids, value)
        pageStack.pop()
    }

    function chooseDestination(copy) {
        if (!ready) return
        liveAccount.pickMany(ids, copy)
        browser.clearFields()
        pageStack.pop()
    }

    function confirm(operation) {
        if (!ready && !mediaReady) return
        var snapshot = ids.slice(0)
        pageStack.replace(Qt.resolvedUrl("FileActionDialog.qml"), {
            operation: operation, selectedIds: snapshot, albumId: viewMode === "ALBUM" ? viewTerm : ""
        })
    }

    function chooseAlbum() {
        if (!mediaReady || !albumEligible) return
        var snapshot = ids.slice(0)
        pageStack.replace(Qt.resolvedUrl("AlbumsPage.qml"), {
            itemIds: snapshot, sourceView: viewMode, sourceTerm: viewTerm
        })
    }

    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive) { page.selectedEntries = []; page.folderId = "" }
    }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            WorkspaceHeading { title: qsTr("%1 selected").arg(page.ids.length); backButton: true }
            HubRow {
                kind: "copy"; title: qsTr("Copy to…")
                visible: !page.rubbish && !page.mediaCollection
                enabled: page.ready
                onClicked: page.chooseDestination(true)
            }
            HubRow {
                kind: "move"; title: qsTr("Move to…")
                visible: !page.rubbish && !page.mediaCollection
                enabled: page.ready
                onClicked: page.chooseDestination(false)
            }
            HubRow {
                kind: "download"; title: qsTr("Queue downloads")
                detail: qsTr("%1 downloadable").arg(page.downloads.length)
                visible: !page.rubbish && !page.mediaCollection && liveAccount.offlineReady && page.downloads.length > 0
                enabled: page.ready && !liveAccount.queueRunning
                onClicked: {
                    liveAccount.queueDownloads(page.downloads.map(function(entry) { return entry.id }))
                    browser.clearFields()
                    app.showTransfers()
                }
            }
            HubRow {
                kind: "sync"; title: qsTr("Make available offline")
                visible: !page.rubbish && !page.mediaCollection && liveAccount.offlineReady && page.offlineEntries.length > 0
                enabled: page.ready && liveAccount.canSync
                onClicked: {
                    liveAccount.pinOfflineSelection(page.offlineEntries.map(function(entry) { return entry.id }))
                    browser.clearFields()
                    app.showOffline()
                }
            }
            HubRow {
                kind: "heart"; title: qsTr("Add to favourites")
                visible: !page.rubbish && !page.mediaCollection && page.hasUnfavourited
                enabled: page.ready
                onClicked: page.changeFavourites(true)
            }
            HubRow {
                kind: "heart"; title: qsTr("Remove from favourites")
                visible: !page.rubbish && !page.mediaCollection && page.hasFavourites
                enabled: page.ready
                onClicked: page.changeFavourites(false)
            }
            HubRow {
                kind: "image"; title: qsTranslate("ItemActionsPage", "Add to album")
                visible: page.mediaCollection && page.albumEligible
                enabled: page.mediaReady
                onClicked: page.chooseAlbum()
            }
            HubRow {
                kind: "close"; title: qsTranslate("ItemActionsPage", "Remove from album")
                visible: page.viewMode === "ALBUM"
                enabled: page.mediaReady
                onClicked: page.confirm("albumRemove")
            }
            HubRow {
                kind: "trash"; title: qsTr("Move to Rubbish Bin")
                destructive: true
                visible: !page.rubbish
                enabled: page.ready || page.mediaReady
                onClicked: page.confirm("batch")
            }
            HubRow {
                kind: "sync"; title: qsTr("Restore to original folders")
                visible: page.rubbish
                enabled: page.ready
                onClicked: page.confirm("restoreBatch")
            }
            HubRow {
                kind: "folder"; title: qsTr("Restore to cloud root")
                visible: page.rubbish
                enabled: page.ready
                onClicked: page.confirm("restoreBatchRoot")
            }
            HubRow {
                kind: "trash"; title: qsTr("Delete permanently")
                destructive: true
                visible: page.rubbish
                enabled: page.ready
                onClicked: page.confirm("purgeRubbish")
            }
            WorkspaceSection { text: qsTr("Items") }
            Repeater {
                model: page.selectedEntries
                delegate: HubRow {
                    kind: Layout.fileKind(modelData)
                    title: modelData.name
                    detail: modelData.detail || ""
                    arrow: false
                    enabled: false
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
