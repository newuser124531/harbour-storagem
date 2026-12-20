import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    Component.onCompleted: liveAccount.fetchDeviceBackups()
    RemorsePopup { id: confirm }

    function change(row, pause) {
        var id = row.id
        confirm.execute(pause ? qsTr("Pausing backup") : qsTr("Resuming backup"), function() {
            if (page.status === PageStatus.Active) liveAccount.changeDeviceBackup(id, pause)
        })
    }

    SilicaListView {
        anchors.fill: parent
        model: liveAccount.deviceBackups
        PullDownMenu {
            MenuItem {
                text: qsTr("Refresh")
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: liveAccount.fetchDeviceBackups(liveAccount.deviceBackupPage)
            }
        }
        footer: Row {
            width: parent.width
            spacing: Theme.paddingSmall
            visible: liveAccount.deviceBackupPage > 0 || liveAccount.deviceBackupsMore
            Button {
                width: (parent.width - parent.spacing) / 2
                text: qsTr("Previous")
                enabled: liveAccount.deviceBackupPage > 0 && !liveAccount.busy
                onClicked: liveAccount.fetchDeviceBackups(liveAccount.deviceBackupPage - 1)
            }
            Button {
                width: (parent.width - parent.spacing) / 2
                text: qsTr("Next")
                enabled: liveAccount.deviceBackupsMore && !liveAccount.busy
                onClicked: liveAccount.fetchDeviceBackups(liveAccount.deviceBackupPage + 1)
            }
        }
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("Device Centre") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                visible: liveAccount.status !== ""
                text: liveAccount.status
            }
        }
        delegate: ListItem {
            width: parent.width
            contentHeight: row.height + 2*Theme.paddingSmall
            enabled: !liveAccount.busy
            onClicked: openMenu()
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Pause backup")
                    visible: modelData.state === 1
                    onClicked: page.change(modelData, true)
                }
                MenuItem {
                    text: qsTr("Resume backup")
                    visible: modelData.state >= 4 && modelData.state <= 7
                    onClicked: page.change(modelData, false)
                }
            }
            Column {
                id: row
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: modelData.name
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Label {
                    width: parent.width
                    text: [modelData.device, modelData.updated].filter(function(value) { return value !== "" }).join(" · ")
                    textFormat: Text.PlainText
                    color: app.muted
                    elide: Text.ElideRight
                }
                Label {
                    text: [qsTr("Not initialized"), qsTr("Active"), qsTr("Failed"), qsTr("Temporarily disabled"),
                           qsTr("Disabled"), qsTr("Uploads paused"), qsTr("Downloads paused"),
                           qsTr("Paused"), qsTr("Removed")][modelData.state]
                    color: app.accent
                }
            }
        }
        ViewPlaceholder {
            enabled: !liveAccount.busy && liveAccount.deviceBackups.length === 0 && liveAccount.status === ""
            text: qsTr("No registered device backups")
        }
        VerticalScrollDecorator {}
    }
}
