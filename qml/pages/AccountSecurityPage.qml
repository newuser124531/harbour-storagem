import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    readonly property int twoFactor: liveAccount.accountTwoFactor
    readonly property bool setup: liveAccount.accountTwoFactorSeed !== ""
    readonly property int secretHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
    Component.onCompleted: liveAccount.fetchAccountSecurity()
    Component.onDestruction: liveAccount.clearAccountSecurity()

    function clearInputs() {
        previous.text = ""
        replacement.text = ""
        confirmation.text = ""
        pin.text = ""
        passwordPin.text = ""
    }

    Connections {
        target: liveAccount
        onProtectedContentClosed: page.clearInputs()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("Account security") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: liveAccount.status
                wrapMode: Text.Wrap
            }
            SectionHeader { text: qsTr("Two-factor authentication") }
            Label {
                x: Theme.horizontalPageMargin
                text: page.twoFactor === 1 ? qsTr("Enabled") : page.twoFactor === 0 ? qsTr("Disabled") : qsTr("Status unavailable")
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Set up authenticator")
                visible: page.twoFactor === 0 && !page.setup
                enabled: !liveAccount.busy
                onClicked: liveAccount.startTwoFactorSetup()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.setup
                text: qsTr("Enter this key in your authenticator app, then enter its six-digit code.")
                wrapMode: Text.Wrap
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.setup
                text: liveAccount.accountTwoFactorSeed
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            TextField {
                id: pin
                width: parent.width
                visible: page.setup || page.twoFactor === 1
                label: qsTr("Authentication code")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints | Qt.ImhDigitsOnly
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: pin.visible
                enabled: !liveAccount.busy && /^\d{6}$/.test(pin.text)
                text: page.twoFactor === 1 ? qsTr("Turn off two-factor authentication") : qsTr("Enable two-factor authentication")
                onClicked: {
                    liveAccount.setAccountTwoFactor(page.twoFactor !== 1, pin.text)
                    pin.text = ""
                }
            }
            SectionHeader { text: qsTr("Change password") }
            TextField {
                id: previous
                width: parent.width
                label: qsTr("Current password")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            TextField {
                id: replacement
                width: parent.width
                label: qsTr("New password")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            TextField {
                id: confirmation
                width: parent.width
                label: qsTr("Confirm new password")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            TextField {
                id: passwordPin
                width: parent.width
                visible: page.twoFactor === 1
                label: qsTr("Authentication code")
                placeholderText: label
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints | Qt.ImhDigitsOnly
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Change password")
                enabled: liveAccount.active && !liveAccount.busy && page.twoFactor >= 0 &&
                    previous.text !== "" && replacement.text !== "" && replacement.text === confirmation.text &&
                    (page.twoFactor === 0 || /^\d{6}$/.test(passwordPin.text))
                onClicked: {
                    liveAccount.changeAccountPassword(previous.text, replacement.text, passwordPin.text)
                    page.clearInputs()
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
