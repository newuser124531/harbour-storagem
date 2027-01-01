import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    readonly property int pinHints: Qt.ImhDigitsOnly | Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
    function save(remove) {
        var old = previous.text
        var value = remove ? "" : first.text
        previous.text = ""
        first.text = ""
        second.text = ""
        if (liveAccount.changeAppPasscode(old, value)) pageStack.pop()
    }
    Connections {
        target: liveAccount
        onProtectedContentClosed: { previous.text = ""; first.text = ""; second.text = "" }
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: form.height + Theme.paddingLarge
        Column {
            id: form
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("App passcode") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Use 8 to 32 digits. Newuser Storage M locks when you leave it or lock your phone.")
                wrapMode: Text.Wrap
            }
            TextField {
                id: previous
                width: parent.width
                visible: liveAccount.appPasscodeEnabled
                label: qsTr("Current app passcode")
                placeholderText: label
                echoMode: TextInput.Password
                maximumLength: 32
                inputMethodHints: page.pinHints
            }
            TextField {
                id: first
                width: parent.width
                label: qsTr("New app passcode")
                placeholderText: label
                echoMode: TextInput.Password
                maximumLength: 32
                inputMethodHints: page.pinHints
            }
            TextField {
                id: second
                width: parent.width
                label: qsTr("Confirm app passcode")
                placeholderText: label
                echoMode: TextInput.Password
                maximumLength: 32
                inputMethodHints: page.pinHints
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: liveAccount.appPasscodeMessage
                visible: text !== ""
                wrapMode: Text.Wrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Save app passcode")
                enabled: liveAccount.appForeground && !liveAccount.busy && first.text.length >= 8 &&
                    first.text === second.text && (!liveAccount.appPasscodeEnabled || previous.text.length >= 8)
                onClicked: page.save(false)
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Remove app passcode")
                visible: liveAccount.appPasscodeEnabled
                enabled: liveAccount.appForeground && !liveAccount.busy && previous.text.length >= 8
                onClicked: page.save(true)
            }
        }
        VerticalScrollDecorator {}
    }
}
