import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property bool copying
    readonly property var match: liveAccount.pasteCollision
    readonly property int choice: collision.currentIndex
    canAccept: liveAccount.canPaste && (choice !== 3 || rename.text.trim().length > 0)
    onAccepted: liveAccount.paste(choice, rename.text.trim())

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: form.height
        Column {
            id: form
            width: parent.width
            DialogHeader { acceptText: dialog.copying ? qsTr("Copy here") : qsTr("Move here") }
            ComboBox {
                id: collision
                label: qsTr("If a name already exists")
                menu: ContextMenu {
                    MenuItem { text: qsTr("Stop") }
                    MenuItem { text: qsTr("Skip matching names") }
                    MenuItem { text: qsTr("Keep both with a numbered name") }
                    MenuItem { text: qsTr("Use a different name"); visible: liveAccount.clipboardSingle }
                    MenuItem { text: qsTr("Replace and keep the previous copy"); visible: match.id !== undefined && !match.directory }
                    MenuItem { text: qsTr("Merge folder contents"); visible: match.id !== undefined && match.directory }
                }
            }
            TextField {
                id: rename
                width: parent.width
                visible: dialog.choice === 3
                label: qsTr("New name")
                placeholderText: label
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: dialog.choice >= 4
                text: dialog.choice === 4 ? qsTr("The previous file stays here under a numbered name.") :
                    qsTr("Matching folders are combined. Matching files keep both copies. Moving leaves empty source folders in place.")
                wrapMode: Text.Wrap
            }
        }
    }
}
