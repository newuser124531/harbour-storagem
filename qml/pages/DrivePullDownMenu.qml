import QtQuick 2.0
import Sailfish.Silica 1.0

PullDownMenu {
    id: menu
    highlightColor: active ? app.accent : "transparent"
    backgroundColor: app.dockColor
    property var browser
    readonly property bool normal: !browser.selecting
    readonly property bool rubbish: browser.targetView === "RUBBISH"

    MenuItem {
        text: qsTr("Select items")
        visible: menu.normal && (browser.folderListing && !browser.pickingFolder || menu.rubbish)
        enabled: browser.canSelect && browser.visibleEntries.length > 0
        onClicked: browser.beginSelection(null)
    }
    MenuItem {
        text: qsTr("New folder")
        visible: menu.normal && (browser.writableFolder || browser.writableShare)
        onClicked: browser.action("folder", null)
    }
    MenuItem {
        text: qsTr("Sort and view")
        visible: menu.normal && browser.writableFolder
        onClicked: browser.action("sort", null)
    }
    MenuItem {
        text: qsTr("Folder actions")
        visible: menu.normal && browser.writableFolder && liveAccount.hasParent
        onClicked: pageStack.push(Qt.resolvedUrl("FolderOptionsPage.qml"), {
            folderId: liveAccount.folderId, folderName: liveAccount.driveTitle
        })
    }
    MenuItem {
        text: qsTr("Search shared files")
        visible: menu.normal && browser.sharedView && !browser.searching
        enabled: liveAccount.active && !liveAccount.busy
        onClicked: browser.search()
    }
    MenuItem {
        text: qsTr("Upload to shared folder")
        visible: menu.normal && browser.writableShare
        enabled: liveAccount.sharedFileCount === 0
        onClicked: pageStack.push(Qt.resolvedUrl("UploadDialog.qml"))
    }
    MenuItem {
        text: qsTr("Empty Rubbish Bin")
        visible: menu.normal && menu.rubbish && browser.visibleEntries.length > 0
        enabled: browser.routeReady && !liveAccount.busy
        onClicked: browser.action("emptyRubbish", null)
    }
    MenuItem {
        text: qsTr("Albums")
        visible: menu.normal && browser.media
        enabled: liveAccount.active && !liveAccount.busy
        onClicked: pageStack.push(Qt.resolvedUrl("AlbumsPage.qml"))
    }
    MenuItem {
        text: qsTr("Contacts and notifications")
        visible: menu.normal && browser.sharing
        enabled: liveAccount.active && !liveAccount.busy
        onClicked: pageStack.push(Qt.resolvedUrl("AccountActivityPage.qml"))
    }
    MenuItem {
        text: qsTr("Refresh")
        visible: menu.normal && (!browser.writableFolder || !liveAccount.hasParent)
        enabled: liveAccount.active && !liveAccount.busy
        onClicked: browser.refresh()
    }
    MenuItem {
        text: browser.selectAllLabel
        visible: browser.selecting
        enabled: browser.canSelectMore
        onClicked: browser.selectVisible()
    }
    MenuItem {
        text: qsTr("Clear selection")
        visible: browser.selecting
        enabled: browser.batchIds.length > 0
        onClicked: browser.clearSelection()
    }
    MenuItem {
        text: qsTr("Actions")
        visible: browser.selecting
        enabled: browser.canSelect && browser.batchIds.length > 0
        onClicked: browser.selectionActions()
    }
    MenuItem {
        text: qsTr("Exit selection")
        visible: browser.selecting
        onClicked: browser.clearFields()
    }
}
