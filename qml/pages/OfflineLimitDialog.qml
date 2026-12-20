import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog
    property string chosenFolder: ""
    property var storage: liveAccount.offlineStorage(chosenFolder)
    function selectFolder(path) {
        chosenFolder = path
        for (var i = 0; i < drives.length; ++i) {
            if (drives[i].id === path) { drivePicker.currentIndex = i; return }
        }
    }
    property var drives: storage.drives || []
    readonly property var drive: drives[drivePicker.currentIndex] || ({})
    readonly property int minimum: storage.minimum || 512
    readonly property int maximum: drive.maximum || minimum
    canAccept: liveAccount.offlineReady && !liveAccount.busy && !!drive.canMove
    onAccepted: liveAccount.changeOfflineStorage(drive.id, Math.round(Math.min(maximum, capacity.value)))

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingMedium

        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingSmall

            DialogHeader { title: qsTr("Offline storage"); acceptText: dialog.drive.current ? qsTr("Save") : qsTr("Move") }
            ComboBox {
                id: drivePicker
                width: parent.width
                label: qsTr("Storage")
                menu: ContextMenu {
                    Repeater {
                        model: dialog.drives
                        MenuItem { text: modelData.name }
                    }
                }
                Component.onCompleted: {
                    for (var i = 0; i < dialog.drives.length; ++i)
                        if (dialog.drives[i].current) { currentIndex = i; return }
                }
            }
            HubRow {
                kind: "folder"; title: qsTr("Choose a storage folder")
                detail: dialog.drive.id || qsTr("Internal storage")
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {
                    pickedFolder: dialog.selectFolder
                })
            }
            Slider {
                id: capacity
                width: parent.width
                label: qsTr("Maximum saved data")
                minimumValue: dialog.minimum
                maximumValue: Math.max(dialog.minimum + 1, dialog.maximum)
                stepSize: 1
                value: Math.max(dialog.minimum, Math.min(dialog.maximum, dialog.storage.selected || dialog.minimum))
                valueText: liveAccount.transferSize(String(Math.round(Math.min(dialog.maximum, value)) * 1048576))
                enabled: dialog.canAccept && dialog.maximum > dialog.minimum
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("%1 kept free").arg("20 GB")
                color: app.muted
                wrapMode: Text.Wrap
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: !dialog.drive.current && dialog.drive.id !== undefined
                text: dialog.drive.canMove ? qsTr("Move encrypted files locally.") :
                                             qsTr("Not enough free space.")
                color: app.muted
                wrapMode: Text.Wrap
            }
            DetailItem { label: qsTr("Saved offline"); value: dialog.storage.used || "" }
            Repeater {
                model: dialog.drives
                delegate: DetailItem {
                    label: qsTr("Available on %1").arg(modelData.name)
                    value: modelData.free
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
