import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    readonly property bool ready: liveAccount.appForeground && !liveAccount.busy &&
                                  !liveAccount.storageBusy && liveAccount.secureStorageAvailable

    Connections {
        target: liveAccount
        onAccountSelectionChanged: if (page.status === PageStatus.Active) pageStack.pop()
    }

    SilicaListView {
        anchors.fill: parent
        model: liveAccount.savedAccounts
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("MEGA accounts") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: liveAccount.storageMessage
                wrapMode: Text.Wrap
                visible: text !== ""
                textFormat: Text.PlainText
            }
        }
        PullDownMenu {
            MenuItem {
                text: qsTr("Sign in to another account")
                enabled: page.ready
                onClicked: liveAccount.selectAccount("")
            }
        }
        delegate: ListItem {
            width: parent.width
            enabled: page.ready
            contentHeight: Theme.itemSizeSmall
            onClicked: liveAccount.selectAccount(modelData.id)
            menu: ContextMenu {
                MenuItem {
                    text: qsTr("Rename on this phone")
                    onClicked: pageStack.push(editor, {profile: modelData.id, initialName: modelData.label})
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.selected ? qsTr("%1 · selected").arg(modelData.label) : modelData.label
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }
        }
        ViewPlaceholder {
            enabled: liveAccount.savedAccounts.length === 0
            text: qsTr("No saved accounts")
            hintText: qsTr("Save a sign-in to switch between accounts on this phone.")
        }
        VerticalScrollDecorator {}
    }

    Component {
        id: editor
        Dialog {
            property string profile
            property string initialName
            canAccept: liveAccount.appForeground && !liveAccount.busy && !liveAccount.storageBusy
            onAccepted: liveAccount.renameSavedAccount(profile, nameField.text)
            Column {
                width: parent.width
                DialogHeader { title: qsTr("Account name on this phone") }
                TextField {
                    id: nameField
                    width: parent.width
                    text: initialName
                    maximumLength: 48
                    label: qsTr("Account name")
                }
            }
        }
    }
}
