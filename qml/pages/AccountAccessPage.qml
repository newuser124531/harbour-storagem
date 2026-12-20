import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property bool recovery
    readonly property int secretHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
    readonly property bool available: liveAccount.appForeground && !liveAccount.busy && (liveAccount.idle || liveAccount.ready)

    function clearSecrets() {
        link.text = ""
        key.text = ""
        password.text = ""
        confirmation.text = ""
    }
    Connections {
        target: liveAccount
        onProtectedContentClosed: page.clearSecrets()
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: form.height + Theme.paddingLarge
        Column {
            id: form
            width: parent.width
            spacing: Theme.paddingSmall
            PageHeader { title: page.recovery ? qsTr("Recover MEGA account") : qsTr("Create MEGA account") }
            SectionHeader { text: qsTr("Request an email from MEGA") }
            TextField { id: given; width: parent.width; visible: !page.recovery; label: qsTr("First name"); placeholderText: label; maximumLength: 128 }
            TextField { id: family; width: parent.width; visible: !page.recovery; label: qsTr("Last name"); placeholderText: label; maximumLength: 128 }
            TextField {
                id: email
                width: parent.width
                label: qsTr("Email address")
                placeholderText: label
                maximumLength: 254
                inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhNoAutoUppercase
            }
            TextField {
                id: password
                width: parent.width
                label: qsTr("New password")
                placeholderText: label
                maximumLength: 1024
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            TextField {
                id: confirmation
                width: parent.width
                label: qsTr("Confirm new password")
                placeholderText: label
                maximumLength: 1024
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.recovery ? qsTr("Send recovery email") : qsTr("Create account and send email")
                enabled: page.available && email.text.length > 0 && (page.recovery ||
                    (given.text.length > 0 && family.text.length > 0 && password.text.length >= 8 && password.text === confirmation.text))
                onClicked: {
                    if (page.recovery) liveAccount.accountAccess("RECOVERY-EMAIL", email.text, "", "", "")
                    else {
                        liveAccount.accountAccess("ENROL", email.text, password.text, given.text, family.text)
                        page.clearSecrets()
                    }
                }
            }
            SectionHeader { text: page.recovery ? qsTr("Reset with recovery key") : qsTr("Confirm email address") }
            TextField {
                id: link
                width: parent.width
                label: qsTr("Link from MEGA email")
                placeholderText: label
                maximumLength: 1024
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            TextField {
                id: key
                width: parent.width
                label: qsTr("MEGA recovery key")
                placeholderText: label
                visible: page.recovery
                maximumLength: 32
                echoMode: TextInput.Password
                inputMethodHints: page.secretHints
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.recovery ? qsTr("Reset password") : qsTr("Confirm account")
                enabled: page.available && link.text.length > 0 && (!page.recovery ||
                    (key.text.length >= 22 && password.text.length >= 8 && password.text === confirmation.text))
                onClicked: {
                    liveAccount.accountAccess(page.recovery ? "RECOVERY-KEY" : "ENROL-CONFIRM",
                        link.text, page.recovery ? key.text : "", page.recovery ? password.text : "", "")
                    page.clearSecrets()
                }
            }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: liveAccount.busy; visible: running; size: BusyIndicatorSize.Medium }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: liveAccount.status
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Continue on MEGA website")
                enabled: page.available
                onClicked: Qt.openUrlExternally(page.recovery ? "https://mega.nz/recovery" : "https://mega.nz/register")
            }
        }
        VerticalScrollDecorator {}
    }
}
