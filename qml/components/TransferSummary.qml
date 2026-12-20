import QtQuick 2.0
import Sailfish.Silica 1.0

Column {
    id: summary
    property bool compact: false
    readonly property string direction: liveAccount.transferIsDownload ? qsTr("Downloading") : qsTr("Uploading")
    spacing: Theme.paddingSmall / 2

    Row {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x
        spacing: Theme.paddingMedium
        MFIcon {
            id: directionIcon
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.iconSizeSmall
            kind: liveAccount.transferIsDownload ? "download" : "upload"
            ink: app.accent
        }
        Column {
            width: parent.width - directionIcon.width - parent.spacing
            spacing: Theme.paddingSmall / 3
            Label {
                width: parent.width
                text: liveAccount.transferDisplayName || summary.direction
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: summary.compact ? 2 : 2147483647
                elide: Text.ElideRight
                font.pixelSize: summary.compact ? Theme.fontSizeSmall : app.fileTitleSize
            }
            Label {
                width: parent.width
                text: liveAccount.transferDetail || summary.direction
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
                maximumLineCount: summary.compact ? 2 : 2147483647
                elide: Text.ElideRight
            }
        }
    }
    ProgressBar {
        width: parent.width
        minimumValue: 0
        maximumValue: 100
        value: Math.max(0, liveAccount.transferPercent)
        indeterminate: summary.visible && liveAccount.transferPercent < 0
        valueText: indeterminate ? "" : liveAccount.transferPercent + "%"
    }
}
