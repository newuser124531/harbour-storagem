import QtQuick 2.0
import Sailfish.Silica 1.0

Rectangle {
    id: dock
    signal activated(string target)
    readonly property var tabs: uiPrefs.photosTab ?
        [{key: "drive", title: qsTr("Drive"), icon: "folder"},
         {key: "photos", title: qsTr("Photos"), icon: "photos"},
         {key: "offline", title: qsTr("Offline"), icon: "download"}] :
        [{key: "drive", title: qsTr("Drive"), icon: "folder"},
         {key: "offline", title: qsTr("Offline"), icon: "download"}]
    height: tabRow.height + app.units(5) + app.bottomSafeInset
    color: app.dockColor

    Rectangle { width: parent.width; height: Math.max(1, app.units(1)); color: app.lineColor }

    Row {
        id: tabRow
        x: app.workspaceMargin / 2
        width: parent.width - 2 * x
        spacing: app.units(4)
        height: Math.max(app.controlSize, app.iconUnits(20) + 2 * app.fileMetaSize + app.units(9))
        Repeater {
            model: dock.tabs
            delegate: BackgroundItem {
                id: tab
                readonly property bool selected: modelData.key === app.currentWorkspaceTab
                readonly property color ink: selected || highlighted ? app.accent : app.muted
                width: (tabRow.width - (dock.tabs.length - 1) * tabRow.spacing) / dock.tabs.length
                height: tabRow.height
                Accessible.name: modelData.title
                enabled: liveAccount.active && !pageStack.busy
                onClicked: dock.activated(modelData.key)

                Rectangle {
                    anchors { top: parent.top; horizontalCenter: parent.horizontalCenter }
                    width: app.units(22)
                    height: Math.max(1, app.units(2))
                    radius: height / 2
                    color: app.accent
                    visible: tab.selected
                }
                Column {
                    anchors.centerIn: parent
                    width: parent.width - app.units(4)
                    spacing: app.units(4)
                    MFIcon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: app.iconUnits(20)
                        kind: modelData.icon
                        ink: tab.ink
                    }
                    Label {
                        width: parent.width
                        text: modelData.title
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        font.pixelSize: app.fileMetaSize
                        font.weight: tab.selected ? Font.DemiBold : Font.Normal
                        color: tab.ink
                    }
                }
            }
        }
    }
}
