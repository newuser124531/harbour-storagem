import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

ListItem {
    id: row
    property var entry: ({id: "", name: "", directory: false, detail: "", canDownload: false})
    property var browser: null
    property string sectionTitle: ""
    readonly property string fileKind: Layout.fileKind(entry)
    readonly property bool selecting: browser !== null && browser.selecting
    readonly property bool selected: browser !== null && browser.batchIds.indexOf(entry.id) >= 0
    readonly property bool offline: browser !== null && !local && browser.hasOfflineCopy(entry.id)
    readonly property bool showActions: browser !== null && !browser.selecting && !browser.pickingFolder
    readonly property bool actionsAvailable: enabled && showActions
    readonly property bool local: browser !== null && browser.offlineBrowser === true
    readonly property bool canToggleSelection: browser !== null && browser.canSelect && !!entry.id

    contentHeight: body.height + (heading.visible ? heading.height : 0)
    enabled: browser !== null && (local ? liveAccount.offlineReady && !liveAccount.syncing :
                                         liveAccount.active && !liveAccount.busy)
    Accessible.name: entry.name
    Accessible.description: selected ? qsTr("Selected") : entry.detail || ""
    openMenuOnPressAndHold: actionsAvailable && !local && !canToggleSelection
    onPressAndHold: {
        if (local && actionsAvailable) browser.showActions(entry)
        else if (canToggleSelection) browser.beginSelection(entry)
    }
    onClicked: if (browser) browser.activateEntry(entry)
    menu: Component {
        ContextMenu {
            MenuItem {
                text: qsTr("Select items")
                visible: row.showActions && row.browser.canSelect
                onClicked: row.browser.beginSelection(row.entry)
            }
            MenuItem {
                text: qsTr("Folder access")
                visible: row.showActions && browser.targetView === "OUTGOING"
                onClicked: pageStack.push(Qt.resolvedUrl("FolderAccessPage.qml"), {itemId: entry.id, folderName: entry.name})
            }
            MenuItem {
                text: qsTr("Open public link")
                visible: row.showActions && browser.targetView === "LINKS"
                onClicked: pageStack.push(Qt.resolvedUrl("LinkDialog.qml"), {itemId: entry.id})
            }
            MenuItem { text: qsTr("Details"); onClicked: browser.showDetails(entry) }
            MenuItem {
                text: row.offline ? qsTr("View offline copy") : qsTr("Make available offline")
                visible: row.showActions && browser.folderListing && (entry.directory || entry.canDownload)
                enabled: row.offline || liveAccount.canSync
                onClicked: {
                    if (row.offline) app.showOffline(entry.id)
                    else browser.availableOffline(entry.id)
                }
            }
            MenuItem {
                text: qsTr("MEGA link")
                visible: row.showActions && browser.folderListing
                onClicked: pageStack.push(Qt.resolvedUrl("LinkDialog.qml"), {itemId: entry.id})
            }
            MenuItem { text: qsTr("More actions"); onClicked: browser.showActions(entry) }
        }
    }

    WorkspaceSection {
        id: heading
        parent: row.contentItem
        width: row.width
        visible: row.sectionTitle !== ""
        text: row.sectionTitle
    }
    Rectangle {
        id: body
        parent: row.contentItem
        width: row.width
        y: heading.visible ? heading.height : 0
        height: Math.max(app.rowHeight, labels.height + app.units(14 * app.density))
        color: "transparent"

        Rectangle {
            anchors.fill: parent
            anchors.leftMargin: app.workspaceMargin
            anchors.rightMargin: app.workspaceMargin
            radius: app.units(7)
            color: row.selected || row.highlighted ? app.accentWash : "transparent"
        }
        Rectangle {
            id: symbol
            anchors { left: parent.left; leftMargin: app.workspaceMargin + app.units(4); verticalCenter: parent.verticalCenter }
            width: app.units(34)
            height: width
            radius: app.units(7)
            color: row.selected ? app.accent : "transparent"

            MFIcon {
                anchors.centerIn: parent
                width: app.iconUnits(20)
                visible: !row.selecting || row.selected
                kind: row.selected ? "check" : row.fileKind
                ink: row.selected ? app.accentForegroundColor : app.accent
            }
            Rectangle {
                anchors.centerIn: parent
                visible: row.selecting && !row.selected
                width: app.units(18)
                height: width
                radius: width / 2
                color: "transparent"
                border.color: app.muted
                border.width: Math.max(1, app.units(1))
            }
        }
        Column {
            id: labels
            anchors { left: symbol.right; leftMargin: app.units(11); right: badge.left
                      rightMargin: app.units(4); verticalCenter: parent.verticalCenter }
            spacing: app.units(4)
            Label {
                width: parent.width
                text: entry.name
                textFormat: Text.PlainText
                color: app.ink
                font.weight: row.selected ? Font.DemiBold : Font.Normal
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                font.pixelSize: app.fileTitleSize
            }
            Label {
                width: parent.width
                visible: text !== ""
                text: row.offline ? (entry.directory ? qsTr("Available offline") :
                      qsTr("%1 · Offline").arg(entry.detail)) : entry.detail || ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 1
                elide: Text.ElideRight
                color: app.muted
                font.pixelSize: app.fileMetaSize
            }
        }
        MFIcon {
            id: badge
            visible: (!!entry.favourite || row.offline) && row.showActions && !row.local
            anchors { right: more.left; rightMargin: visible && more.visible ? app.units(4) : 0
                      verticalCenter: parent.verticalCenter }
            width: visible ? app.iconUnits(15) : 0
            kind: entry.favourite ? "heart" : entry.directory ? "sync" : "circle-check"
            ink: app.muted
        }
        HeaderAction {
            id: more
            anchors { right: parent.right; rightMargin: visible ? app.workspaceMargin - app.units(4) : app.workspaceMargin
                      verticalCenter: parent.verticalCenter }
            width: visible ? app.controlSize : 0
            height: Math.min(app.controlSize, body.height)
            kind: "more"
            description: qsTr("Actions for %1").arg(row.entry.name)
            visible: row.showActions
            enabled: row.actionsAvailable
            onClicked: browser.showActions(entry)
        }
    }
}
