import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

GridItem {
    id: tile
    property var entry: ({id: "", name: "", directory: false, detail: ""})
    property var browser: null
    readonly property string kind: Layout.fileKind(entry)
    readonly property bool selecting: browser !== null && browser.selecting
    readonly property bool selected: browser !== null && browser.batchIds.indexOf(entry.id) >= 0
    readonly property bool offline: browser !== null && browser.hasOfflineCopy(entry.id)
    readonly property bool showActions: browser !== null && !selecting && !browser.pickingFolder
    readonly property bool canToggleSelection: browser !== null && browser.canSelect && !!entry.id
    readonly property bool albumMenu: showActions && browser.targetView === "ALBUM"

    enabled: browser !== null && liveAccount.active && !liveAccount.busy
    Accessible.name: entry.name
    Accessible.description: selected ? qsTr("Selected") : entry.detail || ""
    openMenuOnPressAndHold: enabled && showActions && (albumMenu || !canToggleSelection)
    onPressAndHold: if (canToggleSelection && !albumMenu) browser.beginSelection(entry)
    onClicked: if (browser) browser.activateEntry(entry)
    menu: Component {
        ContextMenu {
            MenuItem {
                text: qsTr("Select items")
                visible: tile.showActions && tile.browser.canSelect
                onClicked: tile.browser.beginSelection(tile.entry)
            }
            MenuItem {
                text: qsTranslate("ItemActionsPage", "Remove from album")
                visible: tile.albumMenu
                enabled: tile.enabled
                onClicked: liveAccount.changeAlbum("REMOVE", liveAccount.viewTerm, tile.entry.id)
            }
            MenuItem {
                text: qsTranslate("ItemActionsPage", "Move to Rubbish Bin")
                visible: tile.albumMenu
                enabled: liveAccount.canTrash
                onClicked: liveAccount.trashNode(tile.entry.id)
            }
            MenuItem {
                text: qsTranslate("ItemActionsPage", "Add to album")
                visible: tile.albumMenu && liveAccount.canAddToAlbum(tile.entry)
                onClicked: pageStack.push(Qt.resolvedUrl("AlbumsPage.qml"), {
                    itemId: tile.entry.id, itemName: tile.entry.name
                })
            }
            MenuItem {
                text: qsTranslate("ItemActionsPage", "Set as album cover")
                visible: tile.albumMenu
                onClicked: liveAccount.changeAlbum("COVER", liveAccount.viewTerm, tile.entry.id)
            }
            MenuItem { text: qsTr("Details"); onClicked: tile.browser.showDetails(tile.entry) }
            MenuItem {
                text: tile.offline ? qsTr("View offline copy") : qsTr("Make available offline")
                visible: tile.showActions && tile.browser.folderListing && (tile.entry.directory || !!tile.entry.canDownload)
                enabled: tile.offline || liveAccount.canSync
                onClicked: {
                    if (tile.offline) app.showOffline(tile.entry.id)
                    else tile.browser.availableOffline(tile.entry.id)
                }
            }
            MenuItem { text: qsTr("More actions"); onClicked: tile.browser.showActions(tile.entry) }
        }
    }

    Item {
        parent: tile.contentItem
        anchors { fill: parent; margins: Theme.paddingSmall }
        Rectangle {
            id: preview
            anchors { left: parent.left; right: parent.right; top: parent.top; bottom: labels.top; bottomMargin: Theme.paddingSmall }
            color: tile.selected ? app.accentWash : tile.entry.directory ? "transparent" : app.controlColor
            radius: app.units(8)
            clip: true
            Image {
                id: photo
                anchors.fill: parent
                cache: false
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                function refresh() {
                    source = tile.kind === "image" || tile.kind === "video" ? liveAccount.thumbnail(tile.entry.id) : ""
                }
                Component.onCompleted: refresh()
            }
            MFIcon {
                anchors.centerIn: parent
                visible: photo.status !== Image.Ready
                width: Math.min(Theme.iconSizeLarge * app.iconScale, Math.max(0, parent.height * 0.46))
                kind: tile.kind
                ink: tile.entry.directory ? app.accent : app.muted
            }
            Rectangle {
                anchors.fill: parent
                visible: tile.selected
                border.width: Math.max(2, Theme.paddingSmall / 3)
                border.color: app.accent
                color: "transparent"
            }
            Rectangle {
                anchors { left: parent.left; top: parent.top; margins: Theme.paddingSmall }
                visible: tile.selecting || !!tile.entry.favourite
                width: Theme.iconSizeSmall + Theme.paddingSmall
                height: width
                radius: width / 2
                color: tile.selected ? app.accent : app.dockColor

                MFIcon {
                    anchors.centerIn: parent
                    visible: !tile.selecting || tile.selected
                    width: Theme.iconSizeSmall * 0.72 * app.iconScale
                    kind: tile.selected ? "check" : "heart"
                    ink: tile.selected ? app.accentForegroundColor : app.accent
                }
                Rectangle {
                    anchors.centerIn: parent
                    visible: tile.selecting && !tile.selected
                    width: parent.width / 2
                    height: width
                    radius: width / 2
                    color: "transparent"
                    border.color: app.ink
                }
            }
            Rectangle {
                visible: tile.kind === "video" && photo.status === Image.Ready
                anchors { left: parent.left; bottom: parent.bottom; margins: Theme.paddingSmall }
                width: Theme.iconSizeSmall + Theme.paddingSmall
                height: width
                radius: width / 2
                color: app.dockColor
                MFIcon { anchors.centerIn: parent; width: Theme.iconSizeSmall * 0.73; kind: "media-play"; ink: app.ink }
            }
            HeaderAction {
                anchors { right: parent.right; top: parent.top }
                kind: "more"
                description: qsTr("Actions for %1").arg(tile.entry.name)
                visible: tile.showActions
                enabled: tile.enabled
                onClicked: tile.browser.showActions(tile.entry)
                Rectangle {
                    anchors.centerIn: parent
                    width: Theme.iconSizeSmall + Theme.paddingSmall
                    height: width
                    z: -1
                    radius: width / 2
                    color: app.dockColor
                }
            }

        }
        Column {
            id: labels
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            spacing: Theme.paddingSmall / 3
            Label {
                width: parent.width
                text: tile.entry.name
                textFormat: Text.PlainText
                color: tile.highlighted || tile.selected ? app.accent : app.ink
                font.pixelSize: app.fileTitleSize
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }
            Label {
                width: parent.width
                text: tile.offline ? qsTr("Available offline") : tile.entry.detail || ""
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileMetaSize
                elide: Text.ElideRight
            }
        }
    }
    Connections { target: liveAccount; onThumbnailsChanged: photo.refresh() }
    onEntryChanged: if (photo) photo.refresh()
}
