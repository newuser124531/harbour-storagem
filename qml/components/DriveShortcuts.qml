import QtQuick 2.0
import Sailfish.Silica 1.0

Column {
    id: shortcuts
    signal activated(string target)
    readonly property bool available: liveAccount.active && !pageStack.busy
    readonly property real columnWidth: (width - spacing) / 2
    spacing: app.units(5 * app.density)

    Grid {
        columns: 2
        spacing: shortcuts.spacing
        Repeater {
            model: [
                {kind: "heart", title: qsTr("Favourites"), key: "favourites"},
                {kind: "history", title: qsTr("Recent files"), key: "recent"},
                {kind: "people", title: qsTr("Shared"), key: "shared"},
                {kind: "trash", title: qsTr("Rubbish Bin"), key: "rubbish"}
            ]
            delegate: ActionControl {
                width: shortcuts.columnWidth
                leading: true
                iconColor: app.accent
                kind: modelData.kind
                text: modelData.title
                enabled: shortcuts.available && !liveAccount.busy
                onClicked: shortcuts.activated(modelData.key)
            }
        }
    }
    Row {
        width: shortcuts.width
        spacing: shortcuts.spacing
        ActionControl {
            width: shortcuts.columnWidth
            leading: true
            kind: "photos"
            text: qsTr("Photos")
            iconColor: app.accent
            visible: !uiPrefs.photosTab
            enabled: shortcuts.available && !liveAccount.busy
            onClicked: shortcuts.activated("photos")
        }
        ActionControl {
            width: uiPrefs.photosTab ? shortcuts.width : shortcuts.columnWidth
            leading: true
            kind: "settings"
            text: qsTr("Settings")
            iconColor: app.accent
            enabled: shortcuts.available
            onClicked: shortcuts.activated("settings")
        }
    }
}
