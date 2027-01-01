import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string operation
    property string itemId: ""
    property string itemName: ""
    property string albumId: ""
    property Item folderPage
    property var selectedIds: []
    property bool nameAction: operation==="rename"||operation==="folderRename"||operation==="folder"
    property bool sortAction: operation==="sort"
    property bool detailsAction: operation==="details"
    property bool downloadAllowed: false
    readonly property var moveTargets: operation === "sharedMove" ? liveAccount.browserEntries.filter(function(row) {
        return row.directory && row.id !== dialog.itemId
    }) : []
    readonly property bool sharedChange: operation === "sharedMove" || operation === "sharedDelete"
    readonly property bool currentFolderChange: operation === "folderRename" || operation === "folderTrash"
    readonly property bool rubbishChange: operation==="emptyRubbish" || operation==="purgeRubbish" ||
        operation==="restoreBatch" || operation==="restoreBatchRoot"
    canAccept: liveAccount.active && (operation==="cancel"?liveAccount.canCancelTransfer:!liveAccount.busy) &&
        (!nameAction||nameField.text.trim().length>0) && (!detailsAction||downloadAllowed) &&
        (!rubbishChange || liveAccount.viewMode==="RUBBISH") && (!sharedChange || liveAccount.canRenameShared) &&
        (!currentFolderChange || (liveAccount.canMutate && liveAccount.folderId===itemId && liveAccount.hasParent)) &&
        (operation!=="folderRename" || nameField.text.trim()!==itemName) &&
        (operation!=="batch" || liveAccount.canTrash) &&
        (operation!=="albumRemove" || (liveAccount.canTrash && liveAccount.viewMode==="ALBUM" &&
                                      liveAccount.viewTerm===albumId)) &&
        (operation !== "sharedMove" || (destination.currentIndex >= 0 && destination.currentIndex < moveTargets.length))
    function caption() {
        if(operation==="folder")return qsTr("New folder")
        if(operation==="rename"||operation==="folderRename")return qsTr("Rename")
        if(operation==="sharedMove")return qsTr("Move within shared folder")
        if(operation==="sharedDelete")return qsTr("Delete from shared folder")
        if(operation==="sort")return qsTr("Sort and view")
        if(operation==="restore")return qsTr("Restore item")
        if(operation==="restoreRoot")return qsTr("Restore to cloud root")
        if(operation==="details")return qsTr("Download file")
        if(operation==="cancel")return qsTr("Cancel transfer")
        if(operation==="emptyRubbish")return qsTr("Empty Rubbish Bin")
        if(operation==="purgeRubbish")return qsTr("Delete permanently")
        if(operation==="albumRemove")return qsTranslate("ItemActionsPage", "Remove from album")
        if(operation==="restoreBatch"||operation==="restoreBatchRoot")return qsTr("Restore selected items")
        return qsTr("Move to Rubbish Bin")
    }
    Component.onCompleted: {
        if(operation==="rename"||operation==="folderRename")nameField.text=itemName
        var rows=liveAccount.browserEntries
        for(var i=0;i<rows.length;i++)if(rows[i].id===itemId)downloadAllowed=rows[i].canDownload&&liveAccount.viewMode!=="RUBBISH"
    }
    Connections { target: liveAccount; onClearInput: { if(!liveAccount.active){nameField.text="";dialog.itemName="";dialog.itemId="";dialog.selectedIds=[];dialog.downloadAllowed=false} } }
    onAccepted: {
        if(operation==="folder")liveAccount.makeFolder(nameField.text)
        else if(operation==="rename")liveAccount.renameNode(itemId,nameField.text)
        else if(operation==="folderRename")liveAccount.renameCurrentFolder(itemId,nameField.text.trim())
        else if(operation==="folderTrash")liveAccount.trashCurrentFolder(itemId)
        else if(operation==="trash"||operation==="sharedDelete")liveAccount.trashNode(itemId)
        else if(operation==="sharedMove")liveAccount.moveNode(itemId, moveTargets[destination.currentIndex].id)
        else if(operation==="batch")liveAccount.trashMany(selectedIds)
        else if(operation==="albumRemove")liveAccount.changeAlbumItems("REMOVE",albumId,selectedIds)
        else if(operation==="restore")liveAccount.restore(itemId,false)
        else if(operation==="restoreRoot")liveAccount.restore(itemId,true)
        else if(operation==="emptyRubbish")liveAccount.emptyRubbish()
        else if(operation==="purgeRubbish")liveAccount.changeRubbish(itemId ? [itemId] : selectedIds,"PURGE")
        else if(operation==="restoreBatch")liveAccount.changeRubbish(selectedIds,"ORIGINAL")
        else if(operation==="restoreBatchRoot")liveAccount.changeRubbish(selectedIds,"ROOT")
        else if(operation==="details")liveAccount.download(itemId)
        else if(operation==="cancel")liveAccount.cancelTransfer()
        else if (operation === "sort") {
            liveAccount.setFolderGrid(viewChoice.currentIndex === 1)
            var order = ["NAME", "DESC", "SIZE", "NEWEST"][sortChoice.currentIndex]
            if (order !== liveAccount.sortOrder) liveAccount.setSort(order)
        }
    }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content; width: parent.width; spacing: Theme.paddingLarge
            DialogHeader {
                title: dialog.caption()
                acceptText: operation==="emptyRubbish"||operation==="purgeRubbish"||operation==="sharedDelete"?qsTr("Delete"):
                            dialog.detailsAction?qsTr("Download"):qsTr("Confirm")
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: dialog.itemName!==""; text: dialog.itemName; textFormat: Text.PlainText; color: app.accent; wrapMode: Text.WrapAnywhere }
            TextField { id: nameField; width: parent.width; visible: dialog.nameAction; label: qsTr("Name"); placeholderText: label; inputMethodHints: Qt.ImhNoPredictiveText; EnterKey.enabled: dialog.canAccept; EnterKey.onClicked: dialog.accept() }
            ComboBox {
                id: sortChoice; width: parent.width; visible: dialog.sortAction; label: qsTr("Order")
                currentIndex: Math.max(0, ["NAME","DESC","SIZE","NEWEST"].indexOf(liveAccount.sortOrder))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Name A–Z") }
                    MenuItem { text: qsTr("Name Z–A") }
                    MenuItem { text: qsTr("Size") }
                    MenuItem { text: qsTr("Most recently modified") }
                }
            }
            ComboBox {
                id: viewChoice
                width: parent.width
                visible: dialog.sortAction
                label: qsTr("Layout")
                currentIndex: liveAccount.folderGrid ? 1 : 0
                menu: ContextMenu {
                    MenuItem { text: qsTr("List") }
                    MenuItem { text: qsTr("Grid") }
                }
            }
            ComboBox {
                id: destination
                visible: dialog.operation === "sharedMove"
                width: parent.width
                label: qsTr("Destination")
                currentIndex: 0
                menu: ContextMenu {
                    Repeater {
                        model: dialog.moveTargets
                        MenuItem { text: modelData.name }
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: !dialog.nameAction&&!dialog.sortAction&&operation!=="sharedMove"&&operation!=="albumRemove"
                text: operation==="batch"?qsTr("Move %1 items to Rubbish Bin?").arg(selectedIds.length):
                      (operation==="trash"||operation==="folderTrash")?qsTr("You can restore this item from Rubbish Bin."):
                      operation==="sharedDelete"?qsTr("Permanently delete this item for everyone with access to the share?"):
                      operation==="restore"?qsTr("Restore this item to its original folder?"):
                      operation==="restoreRoot"?qsTr("Restore this item to the top level of your cloud drive?"):
                      operation==="cancel"?qsTr("Stop the active file transfer?"):
                      operation==="emptyRubbish"?qsTr("Permanently delete every item in Rubbish Bin, including items on other pages?"):
                      operation==="purgeRubbish"?qsTr("Permanently delete %1 selected item(s)?").arg(itemId ? 1 : selectedIds.length):
                      operation==="restoreBatch"?qsTr("Return %1 items to their original folders?").arg(selectedIds.length):
                      operation==="restoreBatchRoot"?qsTr("Restore %1 items to the top level of the cloud drive?").arg(selectedIds.length):
                      downloadAllowed?qsTr("Save a copy in Downloads. Existing files are not overwritten."):qsTr("This item cannot be downloaded in this preview.")
                color: app.muted; wrapMode: Text.WordWrap; textFormat: Text.PlainText
            }
        }
        VerticalScrollDecorator {}
    }
}
