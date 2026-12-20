import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property bool importing: false
    property bool addingContact: false
    property string itemId
    property string targetName
    property string initialLink
    readonly property string pastedLink: importing ? linkActivation.normalize(value.text) : ""
    readonly property bool protectedLink: pastedLink.indexOf("https://mega.nz/#P!") === 0
    readonly property bool needsKey: importing && pastedLink !== "" && pastedLink.indexOf("#") < 0
    canAccept: liveAccount.active && !liveAccount.busy &&
               (importing ? liveAccount.canMutate && pastedLink !== "" &&
                (!protectedLink || password.text.length > 0) && (!needsKey || key.text.trim().length > 0) :
                            value.text.indexOf("@") > 0)
    onAccepted: {
        if (importing) liveAccount.previewPublicLink(pastedLink, key.text, password.text)
        else if (addingContact) liveAccount.changeActivity("INVITE", value.text)
        else liveAccount.inviteToFolder(itemId, value.text, ["READ", "WRITE", "FULL"][access.currentIndex])
        value.text = ""
        key.text = ""
        password.text = ""
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            DialogHeader {
                title: dialog.importing ? qsTr("Import MEGA link") : dialog.addingContact ? qsTr("Invite contact") : qsTr("Invite to folder")
                acceptText: dialog.importing ? qsTr("Open link") : qsTr("Send invitation")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: dialog.targetName !== ""
                text: dialog.targetName
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            TextField {
                id: value
                width: parent.width
                text: dialog.initialLink
                placeholderText: dialog.importing ? qsTr("Public MEGA file or folder link") : qsTr("Email address")
                inputMethodHints: dialog.importing ? Qt.ImhUrlCharactersOnly : Qt.ImhEmailCharactersOnly
                maximumLength: 256
            }
            TextField {
                id: key
                width: parent.width
                visible: dialog.needsKey
                label: qsTr("Decryption key")
                placeholderText: label
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                maximumLength: 43
            }
            TextField {
                id: password
                width: parent.width
                visible: dialog.importing && dialog.protectedLink
                label: qsTr("Link password")
                placeholderText: label
                echoMode: TextInput.Password
                maximumLength: 256
            }
            ComboBox {
                id: access
                width: parent.width
                visible: !dialog.importing && !dialog.addingContact
                label: qsTr("Access")
                currentIndex: 0
                menu: ContextMenu {
                    MenuItem { text: qsTr("Read only") }
                    MenuItem { text: qsTr("Read and write") }
                    MenuItem { text: qsTr("Full access") }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
