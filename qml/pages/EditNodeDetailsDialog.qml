import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string itemId
    property string initialDescription
    property int initialLabel
    canAccept: liveAccount.active && !liveAccount.busy && liveAccount.nodeInfoId === itemId &&
        description.text.length <= 3000 && (description.text !== initialDescription || labelChoice.currentIndex !== initialLabel)
    onAccepted: liveAccount.setNodeInfo(itemId, labelChoice.currentIndex, description.text)
    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive) {
            dialog.initialDescription = ""
            description.text = ""
        }
    }

    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            DialogHeader { title: qsTr("Edit details") }
            TextArea {
                id: description
                width: parent.width
                label: qsTr("Description")
                placeholderText: label
                text: dialog.initialDescription
            }
            ComboBox {
                id: labelChoice
                width: parent.width
                label: qsTr("Colour label")
                currentIndex: dialog.initialLabel
                menu: ContextMenu {
                    MenuItem { text: qsTr("None") }
                    MenuItem { text: qsTr("Red") }
                    MenuItem { text: qsTr("Orange") }
                    MenuItem { text: qsTr("Yellow") }
                    MenuItem { text: qsTr("Green") }
                    MenuItem { text: qsTr("Blue") }
                    MenuItem { text: qsTr("Purple") }
                    MenuItem { text: qsTr("Grey") }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
