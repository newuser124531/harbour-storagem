import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property int collectionIndex: 0
    readonly property string collection: ["CONTACTS", "REQUESTS", "SENT", "ALERTS"][collectionIndex]
    readonly property var listing: liveAccount.accountActivity
    readonly property bool ready: liveAccount.active && !liveAccount.busy && listing.kind === collection
    property string requestedCollection

    function reload() {
        if (status !== PageStatus.Active || !liveAccount.active || liveAccount.busy ||
            requestedCollection === collection) return
        requestedCollection = collection
        liveAccount.fetchActivity(collection, 0)
    }

    onCollectionChanged: reload()
    onStatusChanged: if (status === PageStatus.Active) reload()
    Connections {
        target: liveAccount
        onChanged: {
            if (!liveAccount.sessionActive && page.status === PageStatus.Active) pageStack.pop()
            else page.reload()
        }
    }

    SilicaListView {
        anchors.fill: parent
        model: page.listing.kind === page.collection ? page.listing.items : []
        PullDownMenu {
            MenuItem {
                text: qsTr("Invite contact")
                visible: page.collection === "CONTACTS"
                enabled: page.ready
                onClicked: pageStack.push(Qt.resolvedUrl("CloudActionDialog.qml"), {addingContact: true})
            }
            MenuItem {
                text: qsTr("Mark all notifications as read")
                visible: page.collection === "ALERTS"
                enabled: page.ready
                onClicked: liveAccount.changeActivity("READ", "")
            }
            MenuItem {
                text: qsTr("Refresh")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: liveAccount.fetchActivity(page.collection, 0)
            }
        }
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("Contacts and notifications") }
            ComboBox {
                currentIndex: page.collectionIndex
                onCurrentIndexChanged: if (currentIndex >= 0) page.collectionIndex = currentIndex
                width: parent.width
                label: qsTr("Show")
                enabled: liveAccount.active && !liveAccount.busy
                menu: ContextMenu {
                    MenuItem { text: qsTr("Contacts") }
                    MenuItem { text: qsTr("Received invitations") }
                    MenuItem { text: qsTr("Sent invitations") }
                    MenuItem { text: qsTr("Notifications") }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text !== ""
                text: liveAccount.status
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }
        delegate: ListItem {
            id: row
            width: parent.width
            contentHeight: Math.max(Theme.itemSizeSmall, details.height + 2 * Theme.paddingSmall)
            enabled: page.ready
            menu: page.collection === "ALERTS" ? null : options
            onClicked: if (page.collection !== "ALERTS") openMenu()
            function confirm(action, message) {
                var id = modelData.id
                remorseAction(message, function() {
                    if (page.ready) liveAccount.changeActivity(action, id)
                })
            }
            Column {
                id: details
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: modelData.title
                    textFormat: Text.PlainText
                    font.weight: modelData.unread ? Font.DemiBold : Font.Normal
                    wrapMode: Text.WrapAnywhere
                }
                Label {
                    visible: text !== ""
                    text: modelData.time
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: app.muted
                }
            }
            Component {
                id: options
                ContextMenu {
                    MenuItem {
                        text: qsTr("Verify fingerprint")
                        visible: page.collection === "CONTACTS"
                        onClicked: pageStack.push(Qt.resolvedUrl("ContactSecurityPage.qml"),
                                                 {contactId: modelData.id, contactName: modelData.title})
                    }
                    MenuItem {
                        text: qsTr("Remove contact")
                        visible: page.collection === "CONTACTS"
                        onClicked: row.confirm("REMOVE", qsTr("Removing contact"))
                    }
                    MenuItem {
                        text: qsTr("Accept")
                        visible: page.collection === "REQUESTS"
                        onClicked: liveAccount.changeActivity("ACCEPT", modelData.id)
                    }
                    MenuItem {
                        text: qsTr("Decline")
                        visible: page.collection === "REQUESTS"
                        onClicked: row.confirm("DECLINE", qsTr("Declining invitation"))
                    }
                    MenuItem {
                        text: qsTr("Ignore")
                        visible: page.collection === "REQUESTS"
                        onClicked: liveAccount.changeActivity("IGNORE", modelData.id)
                    }
                    MenuItem {
                        text: qsTr("Send reminder")
                        visible: page.collection === "SENT"
                        onClicked: liveAccount.changeActivity("REMIND", modelData.id)
                    }
                    MenuItem {
                        text: qsTr("Withdraw invitation")
                        visible: page.collection === "SENT"
                        onClicked: row.confirm("WITHDRAW", qsTr("Withdrawing invitation"))
                    }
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
                onClicked: liveAccount.fetchActivity(page.collection, page.listing.offset - liveAccount.listingPageSize)
            }
            Button {
                text: qsTr("Next")
                enabled: page.ready && !!page.listing.more
                onClicked: liveAccount.fetchActivity(page.collection, page.listing.offset + page.listing.items.length)
            }
        }
        ViewPlaceholder {
            enabled: !liveAccount.busy && page.listing.kind === page.collection && page.listing.items.length === 0
            text: qsTr("Nothing to show")
        }
        VerticalScrollDecorator {}
    }
}
