import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Item {
    id: workspace
    property string section: "drive"
    property string destinationMode: ""
    property string cameraRule: ""
    property var ancestorTrail: []
    property var uploadDialog: null
    property var moveReturn: null
    property var ownerPage: null
    property var initialState: null
    property real pendingPosition: initialState ? initialState.position : -1
    property string mediaView: initialState ? initialState.mediaView : "PHOTOS"
    property string sharingView: initialState ? initialState.sharingView : "INCOMING"
    property string folderRoute: ""
    property string viewRoute: ""
    property string searchDraft: initialState ? initialState.searchDraft : ""
    property string searchTerm: initialState ? initialState.searchTerm : ""
    property string searchLocation: ""
    property string searchLocationName: ""
    property string initialSearchScope: "ROOT"
    property string searchScope: initialState ? initialState.searchScope : initialSearchScope
    property string searchResultScope: initialState ? initialState.searchResultScope : ""
    property string searchNodes: initialState ? initialState.searchNodes : "ALL"
    property int searchCategory: initialState ? initialState.searchCategory : 0
    property int searchDays: initialState ? initialState.searchDays : 0
    property int searchMinimumMiB: initialState ? initialState.searchMinimumMiB : 0
    property int searchLabel: initialState ? initialState.searchLabel : 0
    property bool searchDescriptions: initialState ? initialState.searchDescriptions : false
    property string locateRoute: ""
    property string pageTitle: ""
    property string parentTitle: ""
    property bool routeRequested: false
    property bool locating: false
    property bool selecting: false
    property var batchIds: []
    property string selectionIdentity: ""
    property string pendingSelectionId: ""
    property string pendingSelectionIdentity: ""
    property string scrollAnchor: ""
    property int thumbnailStart: 0
    property string accountStatus: liveAccount.status
    property string statusNotice: ""

    readonly property bool media: section === "media"
    readonly property bool sharing: section === "sharing"
    readonly property bool searching: targetView === "SEARCH"
    readonly property bool sharedView: targetView === "SHARED" || targetView === "INCOMING" ||
        (searching && (searchResultScope === "INCOMING" || searchResultScope.indexOf("SHARED") === 0))
    readonly property bool current: ownerPage !== null && ownerPage.status === PageStatus.Active
    readonly property bool driveHome: ownerPage !== null && ownerPage.objectName === "liveAccountPage"
    readonly property string targetView: media ? mediaView : sharing ? sharingView : viewRoute
    readonly property bool folderListing: targetView === ""
    readonly property string currentFolderTitle: folderListing && routeReady && liveAccount.hasParent ?
        liveAccount.driveTitle : pageTitle
    readonly property bool pickingFolder: destinationMode !== ""
    readonly property bool gridMode: media || targetView === "ALBUM" || (folderListing && !pickingFolder && liveAccount.folderGrid)
    readonly property bool routeReady: !liveAccount.syncing && !locating && locateRoute === "" &&
        liveAccount.folderId !== "" && liveAccount.viewMode === targetView &&
        (searching ? liveAccount.viewTerm === searchTerm :
         (targetView === "SHARED" || targetView === "ALBUM") ? liveAccount.viewTerm === folderRoute :
         !folderListing || (folderRoute !== "" ? liveAccount.folderId === folderRoute : !liveAccount.hasParent))
    readonly property bool canRefreshAfterReconnect: current && routeReady && liveAccount.reconnectRefreshReady &&
        !pickingFolder && !selecting && scrollAnchor === "" && !(gridMode ? grid.moving : list.moving)
    readonly property bool writableShare: current && !pickingFolder && targetView === "SHARED" &&
        routeReady && liveAccount.canWriteShared
    readonly property bool writableFolder: current && !pickingFolder && folderListing && routeReady && liveAccount.canMutate
    readonly property bool mediaCollection: media || targetView === "ALBUM"
    readonly property bool supportsSelection: !pickingFolder && (folderListing || mediaCollection || targetView === "RUBBISH")
    readonly property bool canSelect: current && routeReady && supportsSelection &&
        (folderListing ? liveAccount.canMutate : liveAccount.active && !liveAccount.busy)
    readonly property var visibleEntries: !routeReady ? [] :
        pickingFolder ? liveAccount.entries.filter(function(entry) { return entry.directory }) :
        folderListing ? Layout.groupedEntries(liveAccount.browserEntries) : liveAccount.browserEntries
    readonly property string viewIdentity: liveAccount.folderId + "/" + liveAccount.viewMode + "/" + liveAccount.viewTerm

    readonly property bool selectionNeedsLimit: visibleEntries.length > liveAccount.selectionLimit ||
        liveAccount.earlierBrowserWindow || liveAccount.canAppendBrowserPage
    readonly property string selectAllLabel: selectionNeedsLimit ?
        qsTr("Select up to %1 items").arg(liveAccount.selectionLimit) : qsTr("Select all")
    readonly property bool canSelectMore: canSelect && batchIds.length < liveAccount.selectionLimit &&
        visibleEntries.some(function(entry) { return batchIds.indexOf(entry.id) < 0 })

    function viewPosition() {
        var view = gridMode ? grid : list
        return Math.max(0, view.contentY - view.originY)
    }

    function navigationState() {
        return {
            position: pendingPosition >= 0 ? pendingPosition : viewPosition(),
            mediaView: mediaView, sharingView: sharingView, searchDraft: searchDraft, searchTerm: searchTerm,
            searchScope: searchScope, searchResultScope: searchResultScope, searchNodes: searchNodes,
            searchCategory: searchCategory, searchDays: searchDays, searchMinimumMiB: searchMinimumMiB,
            searchLabel: searchLabel, searchDescriptions: searchDescriptions
        }
    }

    function openShortcut(target) {
        if (target === "settings") {
            pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            return
        }
        var views = {
            favourites: {view: "FAVOURITES", title: qsTr("Favourites")},
            recent: {view: "RECENT", title: qsTr("Recent files")},
            shared: {section: "sharing", title: qsTr("Shared")},
            rubbish: {view: "RUBBISH", title: qsTr("Rubbish Bin")},
            photos: {section: "media", title: qsTr("Photos")}
        }
        if (views[target]) pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), views[target])
    }

    function clearFields() {
        selecting = false
        selectionIdentity = ""
        pendingSelectionId = ""
        clearSelection()
    }

    function clearSelection() {
        batchIds = []
    }

    function loadRoute() {
        if (!current || !liveAccount.active || liveAccount.busy) return
        if (locating) {
            locating = false
            if (liveAccount.viewMode === "") folderRoute = liveAccount.folderId
            return
        }
        if (routeRequested || routeReady || (searching && searchTerm === "")) return
        routeRequested = true
        if (locateRoute !== "") {
            locating = true
            var id = locateRoute
            locateRoute = ""
            liveAccount.locate(id)
        } else if (targetView === "SHARED" || targetView === "ALBUM") liveAccount.openView(targetView, folderRoute)
        else if (targetView !== "") liveAccount.openView(targetView, searchTerm)
        else if (folderRoute !== "") liveAccount.revisitFolder(folderRoute)
        else liveAccount.root()
    }

    onCurrentChanged: {
        if (!current && routeReady) pendingPosition = viewPosition()
        if (current && routeReady && pendingPosition >= 0) resumePosition.restart()
        routeRequested = false
        if (current && sharing && routeReady && !liveAccount.busy) refresh()
        else loadRoute()
        if (!current) liveAccount.setThumbnailCandidates([])
    }
    onRouteReadyChanged: if (routeReady && current && pendingPosition >= 0) resumePosition.restart()
    Timer {
        interval: 120
        running: workspace.canRefreshAfterReconnect
        onTriggered: workspace.refreshAfterReconnect()
    }
    Timer {
        id: resumePosition
        interval: 0
        onTriggered: {
            if (!workspace.current || !workspace.routeReady || workspace.pendingPosition < 0) return
            var view = workspace.gridMode ? grid : list
            view.positionViewAtBeginning()
            view.contentY += Math.min(workspace.pendingPosition, Math.max(0, view.contentHeight - view.height))
            workspace.pendingPosition = -1
        }
    }
    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive || liveAccount.appLocked) {
            workspace.clearFields()
            workspace.pendingPosition = -1
        }
        onChanged: {
            workspace.loadRoute()
            if (workspace.scrollAnchor !== "" && !liveAccount.busy) restorePosition.restart()
            if (workspace.current && workspace.selecting && workspace.routeReady && !liveAccount.busy) {
                if (workspace.selectionIdentity !== workspace.viewIdentity) {
                    workspace.clearFields()
                    return
                }
                var ids = liveAccount.selectedBrowserEntries(workspace.batchIds).map(function(row) { return row.id })
                if (ids.length !== workspace.batchIds.length) workspace.batchIds = ids
            }
        }
        onBatchItemsCompleted: workspace.finishBatchSelection(folderId, mode, term, completed, message)
    }

    Timer {
        id: restorePosition
        interval: 0
        onTriggered: {
            var anchor = workspace.scrollAnchor
            workspace.scrollAnchor = ""
            if (!workspace.current || !workspace.routeReady) return
            for (var i = 0; i < workspace.visibleEntries.length; ++i) {
                if (workspace.visibleEntries[i].id !== anchor) continue
                if (grid.visible) grid.positionViewAtIndex(i, GridView.Beginning)
                else list.positionViewAtIndex(i, ListView.Beginning)
                break
            }
        }
    }

    function nextPage(automatic) {
        if (pickingFolder) {
            if (automatic || !current || !routeReady || liveAccount.busy || !liveAccount.hasNext) return
            liveAccount.next()
            resetScroll()
            return
        }
        scrollPage(true)
    }

    function scrollPage(forward) {
        if (!current || !routeReady || pickingFolder || liveAccount.busy || scrollAnchor !== "" ||
                (forward ? !liveAccount.canAppendBrowserPage : !liveAccount.earlierBrowserWindow)) return
        var view = grid.visible ? grid : list
        var index = view.indexAt(view.contentX + 1, view.contentY + 1)
        if (visibleEntries.length > 0)
            scrollAnchor = visibleEntries[index >= 0 ? index : forward ? visibleEntries.length - 1 : 0].id
        liveAccount.scrollBrowser(forward, batchIds)
    }

    function resetScroll() {
        thumbnailStart = 0
        if (list.visible) list.positionViewAtBeginning()
        if (grid.visible) grid.positionViewAtBeginning()
    }

    function refresh() {
        if (liveAccount.busy) return
        if (routeReady) liveAccount.refresh()
        else {
            routeRequested = false
            loadRoute()
        }
    }

    function refreshAfterReconnect() {
        if (!canRefreshAfterReconnect) return
        var view = gridMode ? grid : list
        var index = view.indexAt(view.contentX + 1, view.contentY + 1)
        if (index >= 0 && index < visibleEntries.length)
            scrollAnchor = visibleEntries[index].id
        liveAccount.refreshAfterReconnect()
    }

    function search() {
        if (!liveAccount.active || liveAccount.busy) return
        var scope = targetView === "INCOMING" ? "INCOMING" :
                    targetView === "SHARED" ? "SHARED" + folderRoute : "ROOT"
        var folder = folderListing && routeReady && liveAccount.hasParent ? liveAccount.folderId :
                     targetView === "SHARED" ? scope : ""
        pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {view: "SEARCH", title: qsTr("Search"),
                       searchLocation: folder, searchLocationName: folder ? liveAccount.driveTitle : "",
                       initialSearchScope: scope})
    }

    property bool searchFocusPending: false
    function focusSearch() { searchFocusPending = true }

    Timer {
        interval: 0
        running: workspace.searchFocusPending && workspace.current && !!list.headerItem
        onTriggered: {
            workspace.searchFocusPending = false
            list.headerItem.focusSearch()
        }
    }

    function runSearch() {
        if (liveAccount.busy) return
        var query = liveAccount.searchParameters(searchDraft, searchScope, searchNodes, searchCategory,
                                                 searchDays, searchMinimumMiB, searchLabel, searchDescriptions)
        if (query === "") return
        searchResultScope = searchScope
        searchTerm = query
        routeRequested = false
        resetScroll()
        if (routeReady) liveAccount.refresh()
        else loadRoute()
    }

    function changeCollection(view) {
        if (targetView === view || liveAccount.busy) return
        clearFields()
        if (media) mediaView = view
        else if (sharing) sharingView = view
        routeRequested = false
        resetScroll()
        loadRoute()
    }

    function beginSelection(entry) {
        if (!canSelect || (entry && !entry.id)) return
        if (!selecting) {
            selectionIdentity = viewIdentity
            selecting = true
            statusNotice = ""
        }
        if (entry) toggleItem(entry.id)
    }

    function selectAfterReturning(id) {
        if (!supportsSelection || !routeReady || !id) return
        pendingSelectionIdentity = viewIdentity
        pendingSelectionId = id
        applyPendingSelection()
    }

    function applyPendingSelection() {
        if (!canSelect || pendingSelectionId === "") return
        var id = pendingSelectionId
        pendingSelectionId = ""
        if (pendingSelectionIdentity !== viewIdentity || batchIds.indexOf(id) >= 0) return
        var entries = liveAccount.selectedBrowserEntries([id])
        if (entries.length === 1) beginSelection(entries[0])
    }

    onCanSelectChanged: applyPendingSelection()

    function finishBatchSelection(folder, mode, term, completed, message) {
        if (!selecting || selectionIdentity !== folder + "/" + mode + "/" + term) return
        batchIds = batchIds.filter(function(id) { return completed.indexOf(id) < 0 })
        if (batchIds.length === 0) clearFields()
        if (message !== "") {
            statusNotice = message
            noticeTimer.restart()
        }
    }

    function toggleItem(id) {
        var next = batchIds.slice(0)
        var at = next.indexOf(id)
        if (at >= 0) next.splice(at, 1)
        else if (next.length < liveAccount.selectionLimit) next.push(id)
        batchIds = next
    }

    function selectVisible() {
        if (canSelectMore) batchIds = Layout.extendSelection(batchIds, visibleEntries, liveAccount.selectionLimit)
    }

    function selectionActions() {
        if (!canSelect || batchIds.length === 0) return
        var selected = liveAccount.selectedBrowserEntries(batchIds)
        if (selected.length !== batchIds.length) {
            batchIds = selected.map(function(row) { return row.id })
            if (batchIds.length === 0) return
        }
        pageStack.push(Qt.resolvedUrl("SelectionActionsPage.qml"), {
            browser: workspace, folderId: liveAccount.folderId, rubbish: targetView === "RUBBISH",
            mediaCollection: mediaCollection, viewMode: targetView, viewTerm: liveAccount.viewTerm,
            selectedEntries: selected
        })
    }

    function activateEntry(entry) {
        if (!routeReady || !liveAccount.active || liveAccount.busy) return
        if (selecting) {
            toggleItem(entry.id)
        } else if (targetView === "RUBBISH") {
            showActions(entry)
        } else if (entry.directory) {
            var shared = sharedView
            pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"),
                           {folder: entry.id, title: entry.name, view: shared ? "SHARED" : "", destinationMode: destinationMode,
                            parentTitle: currentFolderTitle || qsTr("Cloud drive"), cameraRule: cameraRule, uploadDialog: uploadDialog, moveReturn: moveReturn,
                            ancestorTrail: ancestorTrail.concat([{ page: ownerPage, name: currentFolderTitle || qsTr("Cloud drive") }])})
        } else if (liveAccount.canPreview(entry)) {
            liveAccount.previewCloud(entry.id)
        } else {
            showActions(entry)
        }
    }

    function showActions(entry) {
        if (routeReady && liveAccount.active && !liveAccount.busy)
            pageStack.push(Qt.resolvedUrl("ItemActionsPage.qml"), {entry: entry, browser: workspace})
    }

    function showDetails(entry) {
        if (routeReady && liveAccount.active && !liveAccount.busy)
            pageStack.push(Qt.resolvedUrl("ItemDetailsPage.qml"), {entry: entry})
    }

    function action(operation, entry) {
        if (!liveAccount.active || liveAccount.busy) return
        pageStack.push(Qt.resolvedUrl("FileActionDialog.qml"), {operation: operation,
            itemId: entry ? entry.id : "", itemName: entry ? entry.name : "", selectedIds: batchIds.slice(0)})
    }

    function availableOffline(id) {
        if (!routeReady || !liveAccount.canSync) return
        liveAccount.pinOffline(id)
        app.showOffline()
    }

    function hasOfflineCopy(id) {
        return liveAccount.offlineCopies.some(function(copy) { return copy.id === id && !copy.localEdit })
    }

    onViewIdentityChanged: if (current && routeReady) resetScroll()
    onAccountStatusChanged: {
        if (!current || !routeReady || selecting || pickingFolder || liveAccount.busy) return
        statusNotice = accountStatus
        noticeTimer.restart()
    }
    Timer {
        id: noticeTimer
        interval: 4200
        onTriggered: workspace.statusNotice = ""
    }
    Component.onCompleted: if (gridMode) layoutPosition.start()
    onGridModeChanged: if (layoutPosition) layoutPosition.restart()
    Timer {
        id: layoutPosition
        interval: 0
        onTriggered: workspace.resetScroll()
    }
    readonly property var thumbnailIds: {
        if (!gridMode || !current || !routeReady || targetView === "RUBBISH") return []
        var ids = []
        for (var i = thumbnailStart; i < visibleEntries.length && ids.length < 12; ++i) {
            var row = visibleEntries[i]
            var kind = Layout.fileKind(row)
            if (kind === "image" || kind === "video") ids.push(row.id)
        }
        return ids
    }
    onThumbnailIdsChanged: if (current) liveAccount.setThumbnailCandidates(thumbnailIds)

    Rectangle { anchors.fill: parent; color: app.canvasColor }
    Item {
        id: safe
        anchors {
            fill: parent
            topMargin: app.topSafeInset
            bottomMargin: app.bottomSafeInset
        }

        Component {
            id: workspaceHeader
            Column {
                function focusSearch() { driveSearch.forceActiveFocus() }
                width: workspace.width
                spacing: 0
                WorkspaceHeading {
                    pulley: true
                    backButton: !workspace.driveHome && !workspace.selecting && !workspace.pickingFolder
                    title: workspace.moveReturn ? qsTr("Move within shared folder") :
                           workspace.uploadDialog ? qsTr("Upload destination") :
                           workspace.destinationMode === "mirror" ? qsTr("Cloud drive") :
                           workspace.destinationMode === "camera" ? qsTr("Camera backup destination") :
                           workspace.selecting ? qsTr("%1 selected").arg(workspace.batchIds.length) :
                           workspace.currentFolderTitle || qsTr("Cloud drive")
                    description: workspace.selecting && workspace.selectionNeedsLimit ? workspace.selectAllLabel :
                                 workspace.pickingFolder && workspace.routeReady ? liveAccount.driveTitle : ""
                }
                SilicaFlickable {
                    id: breadcrumbs
                    width: parent.width
                    height: visible ? Theme.itemSizeSmall : 0
                    visible: workspace.ancestorTrail.length > 0 && !workspace.selecting &&
                             (workspace.folderListing || workspace.targetView === "SHARED")
                    clip: true
                    contentWidth: path.width + 2 * Theme.horizontalPageMargin
                    contentHeight: height
                    flickableDirection: Flickable.HorizontalFlick
                    onContentWidthChanged: contentX = Math.max(0, contentWidth - width)
                    Row {
                        id: path
                        x: Theme.horizontalPageMargin
                        spacing: Theme.paddingSmall
                        Repeater {
                            model: workspace.ancestorTrail
                            delegate: BackgroundItem {
                                id: crumb
                                height: breadcrumbs.height
                                width: Math.min(breadcrumbs.width * 0.6, crumbText.implicitWidth +
                                                Theme.iconSizeSmall + 2 * Theme.paddingSmall)
                                Accessible.name: modelData.name
                                enabled: !pageStack.busy && !liveAccount.busy
                                onClicked: pageStack.pop(modelData.page)

                                Label {
                                    id: crumbText
                                    anchors {
                                        left: parent.left
                                        right: separator.left
                                        rightMargin: Theme.paddingSmall
                                        verticalCenter: parent.verticalCenter
                                    }
                                    text: modelData.name
                                    textFormat: Text.PlainText
                                    font.pixelSize: app.fileMetaSize
                                    color: crumb.highlighted ? app.accent : app.ink
                                    elide: Text.ElideRight
                                }
                                MFIcon {
                                    id: separator
                                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                                    kind: "next"
                                    width: Theme.iconSizeSmall * 0.62
                                    ink: app.muted
                                }
                            }
                        }
                    }
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: qsTr("Use folder")
                    visible: workspace.pickingFolder
                    enabled: workspace.routeReady && (workspace.moveReturn ? liveAccount.canPlaceSharedMove :
                        workspace.uploadDialog ? liveAccount.canMutate : liveAccount.canSync)
                    onClicked: {
                        if (workspace.moveReturn) {
                            if (liveAccount.placeSharedMove()) pageStack.pop(workspace.moveReturn)
                        } else if (workspace.uploadDialog) {
                            workspace.uploadDialog.targetFolder = liveAccount.folderId
                            workspace.uploadDialog.targetName = liveAccount.driveTitle
                            pageStack.pop(workspace.uploadDialog)
                        } else if (workspace.cameraRule !== "") {
                            liveAccount.retargetCameraBackup(workspace.cameraRule, liveAccount.folderId)
                            pageStack.pop()
                        } else if (workspace.destinationMode === "mirror") {
                            pageStack.push(Qt.resolvedUrl("SyncConfigDialog.qml"), {
                                folderId: liveAccount.folderId, initialMode: 3, driveMirror: true
                            })
                        } else if (workspace.destinationMode === "sync") {
                            pageStack.push(Qt.resolvedUrl("SyncConfigDialog.qml"), {folderId: liveAccount.folderId})
                        } else pageStack.push(Qt.resolvedUrl("SyncConfigDialog.qml"), {
                            folderId: liveAccount.folderId, initialMode: 1, cameraOnly: true
                        })
                    }
                }
                Flow {
                    id: driveCommands
                    x: app.workspaceMargin
                    width: parent.width - 2*x
                    spacing: app.units(8)
                    visible: workspace.folderListing && !workspace.pickingFolder && !workspace.selecting
                    readonly property bool sideBySide: upload.visible &&
                        Math.ceil(searchControl.implicitWidth) + Math.ceil(upload.implicitWidth) + spacing <= width

                    ActionControl {
                        id: searchControl
                        width: driveCommands.width - (driveCommands.sideBySide ? upload.width + driveCommands.spacing : 0)
                        text: qsTr("Search")
                        Accessible.name: qsTr("Search files")
                        kind: "search"
                        leading: true
                        cornerRadius: app.units(8)
                        iconColor: app.muted
                        labelColor: app.muted
                        enabled: liveAccount.active && !liveAccount.busy
                        onClicked: workspace.search()
                    }
                    ActionControl {
                        id: upload
                        width: driveCommands.sideBySide ? Math.ceil(implicitWidth) : driveCommands.width
                        visible: workspace.writableFolder
                        text: qsTr("Upload")
                        kind: "plus"
                        horizontalPadding: app.units(13)
                        cornerRadius: app.units(8)
                        primary: true
                        enabled: liveAccount.sharedFileCount === 0
                        onClicked: pageStack.push(Qt.resolvedUrl("UploadDialog.qml"))
                    }
                }
                Item { width: 1; height: app.units(8 * app.density); visible: driveCommands.visible }
                ActionControl {
                    x: app.workspaceMargin
                    width: parent.width - 2*x
                    visible: workspace.driveHome && !workspace.selecting && !workspace.pickingFolder
                    text: qsTr("Offline")
                    kind: "download"
                    leading: true
                    iconColor: app.accent
                    enabled: liveAccount.active && !pageStack.busy
                    onClicked: app.showOffline()
                }
                Item { width: 1; height: app.units(8 * app.density); visible: workspace.driveHome && !workspace.selecting }
                DriveShortcuts {
                    x: app.workspaceMargin
                    width: parent.width - 2*x
                    visible: workspace.driveHome && !workspace.selecting && !workspace.pickingFolder
                    onActivated: workspace.openShortcut(target)
                }
                Item { width: 1; height: app.units(6 * app.density); visible: workspace.driveHome && !workspace.selecting }
                HubRow {
                    visible: workspace.targetView === "RUBBISH" && !workspace.selecting &&
                             workspace.visibleEntries.length > 0
                    kind: "select"
                    title: qsTr("Select items")
                    enabled: workspace.canSelect
                    onClicked: workspace.beginSelection(null)
                }
                SearchField {
                    id: driveSearch
                    width: parent.width
                    visible: workspace.searching
                    text: workspace.searchDraft
                    placeholderText: qsTr("Search cloud drive")
                    inputMethodHints: Qt.ImhNoPredictiveText
                    onTextChanged: if (visible) workspace.searchDraft = text
                    EnterKey.enabled: text.trim().length > 0 && !liveAccount.busy
                    EnterKey.onClicked: {
                        focus = false
                        workspace.runSearch()
                    }
                }
                SegmentedControl {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: workspace.searching
                    choices: [{title: qsTr("All"), key: "ALL"}, {title: qsTr("Files"), key: "FILES"},
                              {title: qsTr("Folders"), key: "FOLDERS"}]
                    currentKey: workspace.searchNodes
                    enabled: !liveAccount.busy
                    onSelected: {
                        workspace.searchNodes = key
                        if (key === "FOLDERS") {
                            workspace.searchCategory = 0
                            workspace.searchDays = 0
                            workspace.searchMinimumMiB = 0
                        }
                        if (workspace.searchTerm !== "") workspace.runSearch()
                    }
                }
                Row {
                    x: app.workspaceMargin
                    width: parent.width - 2*x
                    visible: workspace.searching
                    spacing: Theme.paddingSmall
                    ActionControl {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("Filters")
                        kind: "sort"
                        enabled: !liveAccount.busy
                        onClicked: pageStack.push(Qt.resolvedUrl("SearchOptionsDialog.qml"), {browser: workspace})
                    }
                    ActionControl {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("Search")
                        kind: "search"
                        primary: true
                        enabled: !liveAccount.busy && (workspace.searchDraft.trim() !== "" ||
                            workspace.searchScope !== "ROOT" || workspace.searchNodes !== "ALL" ||
                            workspace.searchCategory || workspace.searchDays || workspace.searchMinimumMiB ||
                            workspace.searchLabel || workspace.searchDescriptions)
                        onClicked: {
                            driveSearch.focus = false
                            workspace.runSearch()
                        }
                    }
                }
                SegmentedControl {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: workspace.media
                    choices: [{title: qsTr("Photos"), key: "PHOTOS"}, {title: qsTr("Videos"), key: "VIDEOS"}]
                    currentKey: workspace.mediaView
                    enabled: !liveAccount.busy
                    onSelected: workspace.changeCollection(key)
                }
                SegmentedControl {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: workspace.sharing
                    choices: [{title: qsTr("Incoming"), key: "INCOMING"}, {title: qsTr("Outgoing"), key: "OUTGOING"},
                              {title: qsTr("Links"), key: "LINKS"}]
                    currentKey: workspace.sharingView
                    enabled: !liveAccount.busy
                    onSelected: workspace.changeCollection(key)
                }
                HubRow {
                    visible: workspace.sharing
                    kind: "upload"
                    title: qsTr("File Requests")
                    enabled: liveAccount.active && !liveAccount.busy
                    onClicked: pageStack.push(Qt.resolvedUrl("FileRequestsPage.qml"))
                }
                Rectangle {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    height: pasteBody.height + 2 * Theme.paddingSmall
                    radius: Theme.paddingMedium
                    color: app.accentWash
                    visible: workspace.folderListing && !workspace.pickingFolder && !workspace.selecting &&
                             liveAccount.clipboardLabel !== ""
                    Column {
                        id: pasteBody
                        x: Theme.paddingSmall
                        y: Theme.paddingSmall
                        width: parent.width - 2*x
                        spacing: Theme.paddingSmall
                        Label {
                            width: parent.width - 2 * Theme.paddingSmall
                            x: Theme.paddingSmall
                            text: liveAccount.clipboardLabel
                            textFormat: Text.PlainText
                            font.pixelSize: app.fileTitleSize
                            elide: Text.ElideRight
                        }
                        Label {
                            x: Theme.paddingSmall
                            width: parent.width - 2*x
                            visible: !liveAccount.busy && !liveAccount.canPaste
                            text: qsTr("Open a different destination folder.")
                            color: app.muted
                            font.pixelSize: app.fileMetaSize
                            wrapMode: Text.Wrap
                        }
                        Row {
                            width: parent.width
                            spacing: Theme.paddingSmall
                            ActionControl {
                                width: parent.width - cancelPick.width - parent.spacing
                                text: liveAccount.clipboardCopies ? qsTr("Copy here") : qsTr("Move here")
                                primary: true
                                enabled: workspace.routeReady && liveAccount.canPaste
                                onClicked: pageStack.push(Qt.resolvedUrl("PasteDialog.qml"), {
                                    copying: liveAccount.clipboardCopies
                                })
                            }
                            HeaderAction {
                                id: cancelPick
                                kind: "close"
                                description: qsTr("Cancel copy or move")
                                enabled: !liveAccount.busy
                                onClicked: liveAccount.dropPick()
                            }
                        }
                    }
                }
                HubRow {
                    visible: !workspace.pickingFolder && liveAccount.sharedFileCount > 0
                    kind: "upload"
                    title: qsTr("Review pending upload")
                    onClicked: app.reviewSharedUpload()
                }
            }
        }

        Component {
            id: workspaceFooter
            Column {
                width: workspace.width
                spacing: Theme.paddingMedium
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: !liveAccount.busy && workspace.visibleEntries.length === 0
                    text: workspace.searching && workspace.searchTerm === "" ? qsTr("Enter a filename to search.") :
                          workspace.searching && workspace.routeReady ? qsTr("No matching files") :
                          workspace.routeReady && workspace.targetView === "INCOMING" ? qsTr("No folders shared with you.") :
                          workspace.routeReady && workspace.targetView === "OUTGOING" ? qsTr("You haven’t shared any folders.") :
                          workspace.routeReady && workspace.targetView === "LINKS" ? qsTr("You haven’t created any public links.") :
                          workspace.routeReady ? qsTr("Nothing here yet.") : qsTr("Pull down to retry.")
                    color: app.muted
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: workspace.writableFolder && !workspace.selecting && workspace.visibleEntries.length === 0
                    text: qsTr("Upload")
                    enabled: liveAccount.sharedFileCount === 0
                    onClicked: pageStack.push(Qt.resolvedUrl("UploadDialog.qml"))
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2*x
                    visible: workspace.routeReady && liveAccount.hasNext && workspace.visibleEntries.length > 0
                    text: liveAccount.driveRange
                    color: app.muted
                    font.pixelSize: app.fileMetaSize
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                Row {
                    width: parent.width - 2*Theme.horizontalPageMargin
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: Theme.paddingSmall
                    visible: workspace.routeReady && (workspace.pickingFolder ? liveAccount.hasNext || liveAccount.hasPrevious :
                             liveAccount.canAppendBrowserPage || liveAccount.earlierBrowserWindow)
                    ActionControl {
                        width: (parent.width - parent.spacing) / 2
                        text: qsTr("Previous")
                        enabled: (workspace.pickingFolder ? liveAccount.hasPrevious : liveAccount.earlierBrowserWindow) &&
                                 !liveAccount.busy
                        onClicked: {
                            if (workspace.pickingFolder) {
                                liveAccount.previous()
                                workspace.resetScroll()
                            } else workspace.scrollPage(false)
                        }
                    }
                    ActionControl {
                        width: (parent.width - parent.spacing) / 2
                        text: workspace.pickingFolder ? qsTr("Next") : qsTr("Load more")
                        enabled: (workspace.pickingFolder ? liveAccount.hasNext : liveAccount.canAppendBrowserPage) && !liveAccount.busy
                        onClicked: workspace.nextPage(false)
                    }
                }
                Item { width: parent.width; height: Theme.paddingLarge }
            }
        }

        SilicaListView {
            id: list
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: selectionControls.top }
            visible: !workspace.gridMode
            clip: true
            model: visible ? workspace.visibleEntries : []
            onMovementEnded: {
                if (atYEnd) workspace.nextPage(true)
                else if (atYBeginning) workspace.scrollPage(false)
            }
            DrivePullDownMenu { browser: workspace }
            header: workspaceHeader
            footer: workspaceFooter
            delegate: CloudFileRow {
                width: list.width
                entry: modelData
                browser: workspace
                sectionTitle: workspace.folderListing && !workspace.pickingFolder &&
                    (index === 0 || (index > 0 && index < workspace.visibleEntries.length &&
                     workspace.visibleEntries[index - 1].directory !== modelData.directory)) ?
                    (modelData.directory ? qsTr("Folders") : qsTr("Files")) : ""
            }
            VerticalScrollDecorator {}
        }

        // Reserve up to three title lines and one detail line at the current sizes.
        Label {
            id: gridTitleMetrics
            visible: false
            text: "Mg\nMg\nMg"
            font.pixelSize: app.fileTitleSize
        }
        Label {
            id: gridDetailMetrics
            visible: false
            text: "Mg"
            font.pixelSize: app.fileMetaSize
        }
        SilicaGridView {
            id: grid
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: selectionControls.top }
            visible: workspace.gridMode
            clip: true
            model: visible ? workspace.visibleEntries : []
            onMovementEnded: {
                var leading = indexAt(contentX + 1, contentY + 1)
                if (leading >= 0) workspace.thumbnailStart = leading
                if (atYEnd) workspace.nextPage(true)
                else if (atYBeginning) workspace.scrollPage(false)
            }
            cellWidth: width / Layout.gridColumns(width, app.units(168))
            readonly property real captionHeight: gridTitleMetrics.implicitHeight + gridDetailMetrics.implicitHeight +
                                                  Theme.paddingSmall * (3 + 1 / 3)
            readonly property real minimumThumbnailHeight: Math.min(cellWidth * 0.46, app.units(70))
            cellHeight: Math.max(Math.min(cellWidth * 0.78, app.units(138)) + app.units(46),
                                 minimumThumbnailHeight + captionHeight)
            DrivePullDownMenu { browser: workspace }
            header: workspaceHeader
            footer: workspaceFooter
            delegate: CloudGridTile { entry: modelData; browser: workspace }
            VerticalScrollDecorator {}
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: workspace.current && liveAccount.busy && !liveAccount.transferring && !workspace.routeReady
            size: BusyIndicatorSize.Medium
        }

        SelectionControls {
            id: selectionControls
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            visible: workspace.selecting && workspace.routeReady
            browser: workspace
        }

        Rectangle {
            anchors { left: parent.left; right: parent.right; bottom: selectionControls.top
                      margins: app.workspaceMargin }
            visible: workspace.current && workspace.statusNotice !== ""
            height: notice.height + app.units(16)
            radius: app.units(10)
            color: app.dockColor
            border.color: app.lineColor

            Label {
                id: notice
                x: app.units(12)
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: workspace.statusNotice
                textFormat: Text.PlainText
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
                color: app.ink
            }
        }
    }
}
