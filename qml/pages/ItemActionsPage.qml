import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Page {
    id:page
    property var entry: ({id:"",name:"",detail:"",directory:false,canDownload:false})
    property var browser
    property bool regular: liveAccount.viewMode===""
    readonly property bool mediaCollection: liveAccount.viewMode === "PHOTOS" ||
                                            liveAccount.viewMode === "VIDEOS" ||
                                            liveAccount.viewMode === "ALBUM"
    property bool shared: browser ? browser.sharedView : liveAccount.viewMode === "SHARED" || liveAccount.viewMode === "INCOMING"
    readonly property bool renameShared: liveAccount.canRenameShared
    property bool rubbish: liveAccount.viewMode==="RUBBISH"
    property string itemId: entry.id
    readonly property bool offline: browser ? browser.hasOfflineCopy(itemId) : false
    readonly property var localPair: entry.directory && regular ? liveAccount.syncPairs.filter(function(pair) {
        return !pair.camera && pair.cloud === itemId
    })[0] : null
    function closeThen(action){if(!liveAccount.active||liveAccount.busy)return;pageStack.pop();action()}
    function dialog(action){if(liveAccount.active&&!liveAccount.busy)pageStack.replace(Qt.resolvedUrl("FileActionDialog.qml"),{operation:action,itemId:itemId,itemName:entry.name})}
    Connections { target:liveAccount;onChanged:if(!liveAccount.sessionActive){page.entry=({id:"",name:"",detail:"",directory:false,canDownload:false});if(page.status===PageStatus.Active)pageStack.pop()} }
    Connections {
        target: liveAccount
        onSharedMoveReady: if (page.status === PageStatus.Active && !pageStack.busy)
            pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                folder: root, view: "SHARED", destinationMode: "shared-move",
                moveReturn: page.browser && page.browser.ownerPage ? page.browser.ownerPage : page
            })
    }
    Rectangle { anchors.fill:parent;color:app.canvasColor;z:-1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: actions.height + Theme.paddingLarge
        Column {
            id:actions;width:parent.width;spacing:app.units(5 * app.density)
            WorkspaceHeading { title: qsTr("Actions"); backButton: true }
            Row {
                x:Theme.horizontalPageMargin;width:parent.width-2*x;spacing:Theme.paddingMedium
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width:app.iconUnits(29);height:width;radius:Theme.paddingMedium;color:Theme.rgba(app.accent,0.12)
                    MFIcon { anchors.centerIn:parent;width:parent.width*0.6;kind:Layout.fileKind(entry);ink:app.accent }
                }
                Column { anchors.verticalCenter:parent.verticalCenter;width:parent.width-app.iconUnits(29)-parent.spacing
                    Label { width:parent.width;text:entry.name;textFormat:Text.PlainText;wrapMode:Text.WrapAnywhere;font.pixelSize:app.fileTitleSize;font.weight:Font.DemiBold }
                    Label { width:parent.width;text:entry.detail || "";textFormat:Text.PlainText;color:app.muted;font.pixelSize:app.fileMetaSize;wrapMode:Text.Wrap }
                }
            }
            Column {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                spacing: app.units(2)
                HubRow {
                    compactAction: true; arrow: false
                    visible: !!page.browser && page.browser.supportsSelection
                    enabled: liveAccount.active && !liveAccount.busy && !pageStack.busy
                    kind: "select"
                    title: qsTr("Select item")
                    onClicked: {
                        page.browser.selectAfterReturning(page.itemId)
                        pageStack.pop()
                    }
                }
                HubRow { compactAction: true; arrow: false; visible:rubbish;kind:"sync";title:qsTr("Restore to original folder");onClicked:page.dialog("restore") }
                HubRow { compactAction: true; arrow: false; visible:rubbish;kind:"folder";title:qsTr("Restore to cloud root");onClicked:page.dialog("restoreRoot") }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && liveAccount.canPreview(entry)
                    kind: Layout.fileKind(entry)
                    title: qsTr("Preview")
                    onClicked: page.closeThen(function() { liveAccount.previewCloud(itemId) })
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !entry.directory && entry.canDownload
                    kind: "document"
                    title: qsTr("Open with…")
                    onClicked: page.closeThen(function() { liveAccount.openWithCloud(itemId) })
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !entry.directory && entry.canDownload
                    kind: "download"
                    title: qsTranslate("SaveDownloadDialog", "Download") + "…"
                    onClicked: pageStack.replace(Qt.resolvedUrl("SaveDownloadDialog.qml"),
                                                 {itemId: itemId, initialName: entry.name, supportsResume: Number(entry.bytes) > 0})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: regular && entry.directory
                    kind: "download"
                    title: qsTr("Download folder")
                    onClicked: pageStack.replace(Qt.resolvedUrl("FolderTransferDialog.qml"), {folderId: itemId, folderName: entry.name})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !entry.directory && entry.canDownload
                    kind: "document"
                    title: qsTr("Share file…")
                    onClicked: page.closeThen(function() { liveAccount.shareFile(itemId) })
                }
                HubRow { compactAction: true; arrow: false;
                    visible: regular && (entry.directory || entry.canDownload)
                    kind: "sync"
                    title: page.offline ? qsTr("View offline copy") : qsTr("Make available offline")
                    detail: !liveAccount.offlineReady ? qsTr("Requires a remembered sign-in with offline storage") : ""
                    enabled: page.offline || liveAccount.canSync
                    onClicked: {
                        if (page.offline) app.showOffline(itemId)
                        else {
                            liveAccount.pinOffline(itemId)
                            app.showOffline()
                        }
                    }
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !!page.localPair
                    kind: "folder"
                    title: qsTr("Open local folder")
                    detail: page.localPair ? page.localPair.local : ""
                    onClicked: if (page.localPair) liveAccount.openSyncDirectory(page.localPair.id)
                }
                HubRow { compactAction: true; arrow: false; visible:!regular&&!rubbish&&!shared;kind:"folder";title:qsTr("Open location");onClicked:pageStack.replace(Qt.resolvedUrl("CloudBrowserPage.qml"), {location: itemId}) }
                HubRow { compactAction: true; arrow: false;
                    visible: !shared && !rubbish && liveAccount.canAddToAlbum(entry)
                    kind: "image"; title: qsTr("Add to album")
                    onClicked: pageStack.replace(Qt.resolvedUrl("AlbumsPage.qml"), {itemId: itemId, itemName: entry.name})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: liveAccount.viewMode === "ALBUM"
                    kind: "close"; title: qsTr("Remove from album")
                    enabled: liveAccount.active && !liveAccount.busy
                    onClicked: {
                        liveAccount.changeAlbum("REMOVE", liveAccount.viewTerm, itemId)
                        pageStack.pop()
                    }
                }
                HubRow { compactAction: true; arrow: false;
                    visible: liveAccount.viewMode === "ALBUM"
                    kind: "image"; title: qsTr("Set as album cover")
                    onClicked: page.closeThen(function() { liveAccount.changeAlbum("COVER", liveAccount.viewTerm, itemId) })
                }
                HubRow { compactAction: true; arrow: false; visible:regular||page.renameShared;kind:"edit";title:qsTr("Rename");onClicked:page.dialog("rename") }
                HubRow { compactAction: true; arrow: false; visible:regular;kind:"move";title:qsTr("Move to…");onClicked:page.closeThen(function(){liveAccount.pick(itemId,false)}) }
                HubRow { compactAction: true; arrow: false; visible:regular;kind:"copy";title:qsTr("Copy to…");onClicked:page.closeThen(function(){liveAccount.pick(itemId,true)}) }
                HubRow { compactAction: true; arrow: false;
                    visible: page.renameShared
                    kind: "move"
                    title: qsTr("Move within shared folder")
                    onClicked: liveAccount.pickSharedMove(itemId)
                }
                HubRow { compactAction: true; arrow: false;
                    visible: regular && entry.canDownload && liveAccount.offlineReady
                    kind: "download"; title: qsTr("Add to transfer queue")
                    onClicked: page.closeThen(function() { liveAccount.queueDownloads([itemId]) })
                }
                HubRow { compactAction: true; arrow: false; visible:!rubbish&&!shared;kind:"heart";title:entry.favourite?qsTr("Remove favourite"):qsTr("Add to favourites");onClicked:page.closeThen(function(){liveAccount.favourite(itemId,!entry.favourite)}) }
                HubRow { compactAction: true; arrow: false; kind:"info";title:qsTr("Details");onClicked:pageStack.push(Qt.resolvedUrl("ItemDetailsPage.qml"), {entry: entry}) }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !!entry.canStage && liveAccount.canStream(entry)
                    kind: Layout.fileKind(entry)
                    title: qsTr("Stream from MEGA")
                    onClicked: page.closeThen(function() { liveAccount.streamCloud(itemId) })
                }
                HubRow { compactAction: true; arrow: false;
                    visible: regular && entry.directory
                    kind: "sync"
                    title: qsTr("Set up sync")
                    enabled: liveAccount.canSync
                    onClicked: pageStack.replace(Qt.resolvedUrl("SyncConfigDialog.qml"), {folderId: itemId})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !shared && !entry.directory
                    kind: "info"; title: qsTr("Version history")
                    onClicked: pageStack.replace(Qt.resolvedUrl("VersionsPage.qml"), {itemId: itemId, itemName: entry.name})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !shared && entry.directory
                    kind: "user"; title: qsTr("Folder access")
                    onClicked: pageStack.replace(Qt.resolvedUrl("FolderAccessPage.qml"),
                                                 {itemId: itemId, folderName: entry.name})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !shared
                    kind: "link"
                    title: entry.linked ? qsTr("Open public link") : qsTr("Create public link")
                    onClicked: pageStack.replace(Qt.resolvedUrl("LinkDialog.qml"), {itemId: itemId})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: !rubbish && !shared && !!entry.linked
                    kind: "close"
                    title: qsTr("Remove public link")
                    onClicked: pageStack.replace(Qt.resolvedUrl("LinkDialog.qml"), {itemId: itemId, remove: true})
                }
                HubRow { compactAction: true; arrow: false;
                    visible: page.renameShared
                    kind: "trash"
                    title: qsTr("Delete from shared folder")
                    onClicked: page.dialog("sharedDelete")
                }
                HubRow { compactAction: true; arrow: false;
                    visible: regular || page.mediaCollection
                    kind: "trash"
                    destructive: true
                    title: qsTr("Move to Rubbish Bin")
                    enabled: liveAccount.canTrash
                    onClicked: {
                        liveAccount.trashNode(page.itemId)
                        pageStack.pop()
                    }
                }
                HubRow { compactAction: true; arrow: false; visible:rubbish;kind:"trash";destructive:true;title:qsTr("Delete permanently");onClicked:page.dialog("purgeRubbish") }
            }
        }
        VerticalScrollDecorator {}
    }
}
