import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string profile
    property string profileLabel
    canAccept: liveAccount.canCleanUpSavedProfile && profile === liveAccount.selectedAccount &&
               (!liveAccount.storeBuild || passcode.text.length >= 8)
    onAccepted: {
        if (liveAccount.storeBuild) liveAccount.cleanUpWithAppPasscode(profile, deleteCopies.checked, passcode.text)
        else liveAccount.cleanUpSavedProfile(profile, deleteCopies.checked)
        passcode.text = ""
    }
    onRejected: passcode.text = ""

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
                text: qsTr("Remove %1 from this phone?").arg(dialog.profileLabel)
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            TextSwitch {
                id: deleteCopies
                width: parent.width
                checked: false
                text: qsTr("Delete encrypted offline copies")
                description: qsTr("Removing the offline key makes any remaining copies unreadable.")
            }
            TextField {
                id: passcode
                width: parent.width
                visible: liveAccount.storeBuild
                label: qsTranslate("AppPasscodePage", "App passcode")
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhHiddenText | Qt.ImhSensitiveData
                maximumLength: 32
            }
        }
    }
}
