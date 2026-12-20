import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: card
    property var info: liveAccount.accountInfo
    property bool expanded: false
    property bool navigable: false
    height: panel.height + 2 * Theme.paddingMedium
    Accessible.name: qsTr("Account and storage")
    Column {
        id: panel
        y: Theme.paddingMedium
        width: parent.width
        spacing: Theme.paddingSmall
        Row {
            width: parent.width; spacing: Theme.paddingMedium
            MFIcon {
                id: accountIcon
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.iconSizeMedium
                kind: "user"
                ink: card.highlighted ? app.accent : app.muted
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - accountIcon.width - parent.spacing - (card.navigable ? chevron.width + parent.spacing : 0)
                Label { width: parent.width; text: info.email || qsTr("My account"); color: card.highlighted ? app.accent : app.ink; font.pixelSize: Theme.fontSizeMedium; wrapMode: Text.Wrap; textFormat: Text.PlainText }
                Label { width: parent.width; text: info.plan || qsTr("Account details unavailable"); color: app.muted; font.pixelSize: Theme.fontSizeExtraSmall; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            }
            MFIcon {
                id: chevron
                anchors.verticalCenter: parent.verticalCenter
                visible: card.navigable
                width: Theme.iconSizeSmall
                kind: "next"
                ink: app.muted
            }
        }
        Label { width: parent.width; text: info.storage || qsTr("Storage usage not loaded"); color: app.muted; font.pixelSize: Theme.fontSizeSmall; wrapMode: Text.Wrap; textFormat: Text.PlainText }
        Rectangle {
            width: parent.width; height: Math.max(3,Theme.paddingSmall/2); radius: height/2; color: app.lineColor
            visible: info.capacity>0
            Rectangle { height: parent.height; width: parent.width * Math.max(0,Math.min(1,info.ratio || 0)); radius: height/2; color: app.accent }
        }
        Label { width: parent.width; visible: card.expanded && !!info.transfer; text: info.transfer || ""; font.pixelSize: Theme.fontSizeSmall; color: app.muted; wrapMode: Text.Wrap; textFormat: Text.PlainText }
    }
}
