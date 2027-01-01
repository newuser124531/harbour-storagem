import QtQuick 2.0
import Sailfish.Silica 1.0

FocusScope {
    id: screen
    Rectangle { anchors.fill: parent; color: app.dark ? "#16181c" : "#ffffff" }
    MouseArea { anchors.fill: parent }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: form.height
        Column {
            id: form
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("Unlock Newuser Storage M") }
            TextField {
                id: code
                width: parent.width
                label: qsTr("App passcode")
                placeholderText: label
                maximumLength: 32
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                EnterKey.enabled: text.length >= 8
                EnterKey.onClicked: unlock.clicked()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: liveAccount.appPasscodeMessage
                visible: text !== ""
                wrapMode: Text.Wrap
            }
            Button {
                id: unlock
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Unlock")
                enabled: code.text.length >= 8
                onClicked: {
                    var value = code.text
                    code.text = ""
                    liveAccount.unlockApp(value)
                }
            }
        }
    }
}
