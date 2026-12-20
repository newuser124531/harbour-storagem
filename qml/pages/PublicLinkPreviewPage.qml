import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string destinationName
    readonly property var listing: liveAccount.publicPreview
    readonly property bool ready: liveAccount.active && !liveAccount.busy && listing.id !== undefined

    Connections {
        target: liveAccount
        onPublicImportFinished: if (page.status === PageStatus.Active) pageStack.pop()
        onChanged: if (!liveAccount.sessionActive && page.status === PageStatus.Active) pageStack.pop()
    }

    SilicaListView {
        anchors.fill: parent
        model: page.listing.items || []
        PullDownMenu {
            MenuItem {
                text: qsTr("Import entire link")
                enabled: page.ready
                onClicked: liveAccount.importPublicPreview()
            }
            MenuItem {
                text: qsTr("Import this folder")
                visible: !!page.listing.folder && page.listing.parent !== "-"
                enabled: page.ready
                onClicked: liveAccount.importPublicPreview(page.listing.id)
            }
            MenuItem {
                text: qsTr("Parent folder")
                visible: page.listing.parent !== undefined && page.listing.parent !== "-"
                enabled: page.ready
                onClicked: liveAccount.browsePublicPreview(page.listing.parent, 0)
            }
        }
        header: Column {
            width: parent.width
            PageHeader { title: page.listing.name || qsTr("Public MEGA link") }
            Label {
                visible: text !== ""
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: liveAccount.status || qsTr("Import destination: %1").arg(page.destinationName)
            }
        }
        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeSmall
            enabled: page.ready && page.listing.folder
            menu: page.listing.folder ? itemActions : null
            onClicked: {
                if (modelData.directory) liveAccount.browsePublicPreview(modelData.id, 0)
                else openMenu()
            }
            Component {
                id: itemActions
                ContextMenu {
                    MenuItem {
                        text: modelData.directory ? qsTr("Import folder") : qsTr("Import file")
                        onClicked: liveAccount.importPublicPreview(modelData.id)
                    }
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                Label {
                    width: parent.width
                    text: modelData.name
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Label {
                    text: modelData.directory ? qsTr("Folder") : modelData.size
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: app.muted
                }
            }
        }
        footer: Row {
            x: Theme.horizontalPageMargin
            spacing: Theme.paddingMedium
            visible: page.listing.offset > 0 || !!page.listing.more
            Button {
                text: qsTr("Previous")
                enabled: page.ready && page.listing.offset > 0
                onClicked: liveAccount.browsePublicPreview(page.listing.id, page.listing.offset - liveAccount.listingPageSize)
            }
            Button {
                text: qsTr("Next")
                enabled: page.ready && !!page.listing.more
                onClicked: liveAccount.browsePublicPreview(page.listing.id, page.listing.offset + page.listing.items.length)
            }
        }
        VerticalScrollDecorator {}
    }
}
