import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string itemId
    property string itemName
    readonly property bool picking: itemId !== ""
    property bool requested: false

    function reload() {
        if (status !== PageStatus.Active || !liveAccount.active || liveAccount.busy || requested) return
        requested = true
        liveAccount.fetchAlbums(0)
    }

    onStatusChanged: {
        if (status === PageStatus.Active) {
            requested = false
            reload()
        }
    }
    Connections {
        target: liveAccount
        onChanged: {
            if (!liveAccount.sessionActive) {
                page.itemName = ""
                page.itemId = ""
                if (page.status === PageStatus.Active) pageStack.pop()
            } else page.reload()
        }
    }

    SilicaListView {
        anchors.fill: parent
        model: page.requested ? liveAccount.albums : []
        spacing: Theme.paddingSmall
        header: Column {
            width: parent.width
            PageHeader { title: page.picking ? qsTr("Add to album") : qsTr("Albums") }
            Label {
                visible: page.picking
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                textFormat: Text.PlainText
                text: page.itemName
                elide: Text.ElideRight
            }
        }
        PullDownMenu {
            MenuItem {
                text: qsTr("New album")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("AlbumNameDialog.qml"))
            }
            MenuItem {
                text: qsTr("Refresh")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: liveAccount.fetchAlbums(0)
            }
        }
        delegate: ListItem {
            id: row
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            enabled: liveAccount.active && !liveAccount.busy
            function removeAlbum() {
                var albumId = modelData.id
                remorseAction(qsTr("Deleting album"), function() {
                    if (page.status === PageStatus.Active) liveAccount.changeAlbum("DELETE", albumId, "")
                })
            }
            onClicked: {
                if (page.picking) {
                    liveAccount.changeAlbum("ADD", modelData.id, page.itemId)
                    pageStack.pop()
                } else pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                    view: "ALBUM", folder: modelData.id, title: modelData.name
                })
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.name
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }
            menu: page.picking ? null : options
            Component {
                id: options
                ContextMenu {
                    MenuItem {
                        text: qsTr("Rename")
                        onClicked: pageStack.push(Qt.resolvedUrl("AlbumNameDialog.qml"), {
                            albumId: modelData.id, initialName: modelData.name
                        })
                    }
                    MenuItem {
                        text: qsTr("Share public album link")
                        onClicked: liveAccount.shareAlbum(modelData.id, false)
                    }
                    MenuItem {
                        text: qsTr("Remove public album link")
                        onClicked: {
                            var id = modelData.id
                            row.remorseAction(qsTr("Removing album link"), function() { liveAccount.shareAlbum(id, true) })
                        }
                    }
                    MenuItem { text: qsTr("Delete album"); onClicked: row.removeAlbum() }
                }
            }
        }
        footer: Row {
            x: Theme.horizontalPageMargin
            spacing: Theme.paddingMedium
            visible: liveAccount.albumOffset > 0 || liveAccount.moreAlbums
            Button {
                text: qsTr("Previous")
                enabled: !liveAccount.busy && liveAccount.albumOffset > 0
                onClicked: liveAccount.fetchAlbums(liveAccount.albumOffset - liveAccount.listingPageSize)
            }
            Button {
                text: qsTr("Next")
                enabled: !liveAccount.busy && liveAccount.moreAlbums
                onClicked: liveAccount.fetchAlbums(liveAccount.albumOffset + liveAccount.albums.length)
            }
        }
        ViewPlaceholder {
            enabled: page.requested && !liveAccount.busy && liveAccount.albums.length === 0
            text: qsTr("No albums")
            hintText: qsTr("Pull down to create an album.")
        }
        VerticalScrollDecorator {}
    }
}
