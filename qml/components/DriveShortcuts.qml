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
                {kind: "trash", title: qsTr("Rubbish Bin"), key: "rubbish"},
                {kind: "photos", title: qsTr("Photos"), key: "photos"},
                {kind: "settings", title: qsTr("Settings"), key: "settings"}
            ]
            delegate: ActionControl {
                width: shortcuts.columnWidth
                leading: true
                iconColor: app.accent
                kind: modelData.kind
                text: modelData.title
                enabled: shortcuts.available && (modelData.key === "settings" || !liveAccount.busy)
                onClicked: shortcuts.activated(modelData.key)
            }
        }
    }
}
