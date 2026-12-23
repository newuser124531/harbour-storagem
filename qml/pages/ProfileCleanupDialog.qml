import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string profile
    property string profileLabel
    canAccept: liveAccount.canCleanUpSavedProfile && profile === liveAccount.selectedAccount
    onAccepted: liveAccount.cleanUpSavedProfile(profile, deleteCopies.checked)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium

            DialogHeader {
                title: qsTr("Clean up saved profile")
                acceptText: qsTr("Continue")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Remove %1 from this phone. Sailfish will ask for your device security code. Your files in MEGA stay in your account.").arg(dialog.profileLabel)
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            TextSwitch {
                id: deleteCopies
                width: parent.width
                checked: false
                text: qsTr("Delete encrypted offline copies")
                description: qsTr("Leave unticked to keep the encrypted files on disk. They will be unreadable without the offline key removed with this profile.")
            }
        }
    }
}
