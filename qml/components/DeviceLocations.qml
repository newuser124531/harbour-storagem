import QtQuick 2.0
import Sailfish.Silica 1.0

ComboBox {
    width: parent.width
    label: qsTr("Location")
    menu: ContextMenu {
        MenuItem { text: qsTr("Downloads") }
        MenuItem { text: qsTr("Documents") }
        MenuItem { text: qsTr("Pictures") }
        MenuItem { text: qsTr("Videos") }
        MenuItem { text: qsTr("Music") }
        MenuItem { text: qsTr("Memory card"); enabled: liveAccount.deviceFolderRoot(5) !== "" }
        MenuItem { text: qsTr("Internal storage"); enabled: liveAccount.deviceFolderRoot(6) !== "" }
        MenuItem { text: qsTr("Public"); enabled: liveAccount.deviceFolderRoot(7) !== "" }
    }
}
