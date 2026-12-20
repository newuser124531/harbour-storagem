import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog
    property var pair
    property string localFolder: pair.cameraSource || ""
    canAccept: liveAccount.canSync && minutes.acceptableInput
    onAccepted: liveAccount.configureSyncPair(pair.id, Number(minutes.text), wifi.checked, exclusions.text,
                                              cameraFiles.currentIndex, localFolder, chargingOnly.checked)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            DialogHeader { title: qsTr("Sync options") }
            TextField {
                id: minutes
                width: parent.width
                label: qsTr("Minutes between automatic runs")
                placeholderText: qsTr("5–1440 minutes")
                text: String(pair.minutes)
                validator: IntValidator { bottom: 5; top: 1440 }
                inputMethodHints: Qt.ImhDigitsOnly
            }
            TextSwitch {
                id: wifi
                text: qsTr("Wi-Fi only for automatic runs")
                checked: pair.wifiOnly
            }
            TextField {
                id: exclusions
                width: parent.width
                label: qsTr("Exclude filenames or folders")
                placeholderText: qsTr("*.tmp, cache, thumbs-*")
                text: pair.exclusions
                maximumLength: 512
            }
            TextSwitch {
                id: chargingOnly
                width: parent.width
                visible: dialog.pair.camera
                text: qsTr("Camera backup only while charging")
                checked: !!dialog.pair.chargingOnly
            }
            ComboBox {
                id: cameraFiles
                width: parent.width
                visible: dialog.pair.camera
                label: qsTr("Include in camera backup")
                currentIndex: dialog.pair.cameraContents || 0
                menu: ContextMenu {
                    MenuItem { text: qsTr("Photos and videos") }
                    MenuItem { text: qsTr("Photos only") }
                    MenuItem { text: qsTr("Videos only") }
                }
            }
            HubRow {
                visible: dialog.pair.camera
                kind: "folder"; title: qsTr("Choose source folder")
                detail: dialog.localFolder || qsTr("Camera roll")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {ownerDialog: dialog})
            }
            HubRow {
                visible: dialog.pair.camera && dialog.localFolder !== ""
                kind: "close"; title: qsTr("Use camera roll")
                onClicked: dialog.localFolder = ""
            }
        }
        VerticalScrollDecorator {}
    }
}
