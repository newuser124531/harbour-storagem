import QtQuick 2.0
import Sailfish.Silica 1.0

Item {
    id: heading
    property string title: ""
    property string description: ""
    property bool pulley: false
    property bool backButton: false

    width: parent.width
    height: Math.max(app.units(76), copy.height + app.units(37))

    Rectangle {
        visible: heading.pulley
        anchors { top: parent.top; topMargin: app.units(8); horizontalCenter: parent.horizontalCenter }
        width: app.units(24)
        height: Math.max(1, app.units(2))
        radius: height / 2
        color: app.accent
        opacity: 0.72
    }

    HeaderAction {
        id: back
        anchors { left: parent.left; leftMargin: app.workspaceMargin - app.units(10); verticalCenter: copy.verticalCenter }
        kind: "back"
        description: qsTr("Back")
        visible: heading.backButton
        enabled: !pageStack.busy
        onClicked: pageStack.pop()
    }

    Column {
        id: copy
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: heading.backButton ? app.workspaceMargin + back.width : app.workspaceMargin
            rightMargin: app.workspaceMargin
            bottomMargin: app.units(14)
        }
        spacing: app.units(4)

        Label {
            width: parent.width
            text: heading.title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
            font.pixelSize: Math.round(Theme.fontSizeLarge * app.textScale)
            font.weight: Font.Light
            color: app.accent
        }
        Label {
            width: parent.width
            visible: heading.description !== ""
            text: heading.description
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
            font.pixelSize: app.fileMetaSize
            color: app.muted
        }
    }
}
