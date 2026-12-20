import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    Component.onCompleted: liveAccount.fetchAccountSessions()
    RemorsePopup { id: revoke }

    SilicaListView {
        anchors.fill: parent
        model: liveAccount.accountSessions
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("Active MEGA sessions") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: liveAccount.status
                visible: text !== ""
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }
        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: liveAccount.fetchAccountSessions()
            }
        }
        delegate: ListItem {
            width: parent.width
            contentHeight: Theme.itemSizeMedium
            enabled: liveAccount.active && !liveAccount.busy && !modelData.current
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Sign out this session")
                    onClicked: {
                        var id = modelData.id
                        revoke.execute(qsTr("Signing out session"), function() {
                            if (page.status === PageStatus.Active) liveAccount.revokeAccountSession(id)
                        })
                    }
                }
            }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: modelData.current ? qsTr("This session") : modelData.agent
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Label {
                    width: parent.width
                    text: [modelData.country, modelData.used].filter(function(value) { return value !== "" }).join(" · ")
                    textFormat: Text.PlainText
                    color: app.muted
                    font.pixelSize: Theme.fontSizeSmall
                    elide: Text.ElideRight
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
