import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string ruleId
    property string path
    readonly property var comparison: liveAccount.syncComparison
    Component.onCompleted: liveAccount.compareSyncConflict(ruleId, path)
    Component.onDestruction: liveAccount.clearSyncComparison()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            PageHeader { title: qsTr("Compare copies"); description: page.comparison.path || "" }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: liveAccount.busy; visible: running; size: BusyIndicatorSize.Medium }
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                spacing: Theme.paddingSmall
                Repeater {
                    model: [{title: qsTr("Local copy"), sample: page.comparison.local},
                            {title: qsTr("Cloud copy"), sample: page.comparison.cloud}]
                    delegate: Column {
                        width: (parent.width - parent.spacing) / 2
                        spacing: Theme.paddingSmall
                        Label { width: parent.width; text: modelData.title; color: app.accent }
                        Image {
                            width: parent.width
                            height: visible ? width : 0
                            visible: source.toString() !== ""
                            source: modelData.sample && modelData.sample.image ? modelData.sample.image : ""
                            cache: false
                            fillMode: Image.PreserveAspectFit
                        }
                        Label {
                            width: parent.width
                            visible: text !== ""
                            text: modelData.sample && modelData.sample.text ? modelData.sample.text :
                                modelData.sample && modelData.sample.image || liveAccount.busy ? "" : qsTr("Preview unavailable")
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontSizeSmall
                        }
                    }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
