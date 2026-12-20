import QtQuick 2.0
import Sailfish.Silica 1.0

Item {
    id: segments
    property var choices: []
    property string currentKey: ""
    signal selected(string key)
    height: Math.max(app.controlSize, options.implicitHeight)

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: app.lineColor
    }
    Row {
        id: options
        width: parent.width
        Repeater {
            model: segments.choices
            delegate: Item {
                width: options.width / Math.max(1, segments.choices.length)
                height: Math.max(app.controlSize, title.implicitHeight + 2 * Theme.paddingSmall)

                BackgroundItem {
                    id: choice
                    readonly property bool chosen: segments.currentKey === modelData.key
                    width: parent.width
                    height: segments.height
                    Accessible.name: modelData.title
                    onClicked: if (!chosen) segments.selected(modelData.key)

                    Label {
                        id: title
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Theme.paddingSmall }
                        text: modelData.title
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        font.pixelSize: app.fileTitleSize
                        font.weight: choice.chosen ? Font.DemiBold : Font.Normal
                        color: choice.chosen || choice.highlighted ? app.accent : app.ink
                    }
                    Rectangle {
                        width: parent.width - 2 * Theme.paddingSmall
                        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
                        height: Math.max(2, Theme.paddingSmall / 3)
                        visible: choice.chosen
                        color: app.accent
                    }
                }
            }
        }
    }
}
