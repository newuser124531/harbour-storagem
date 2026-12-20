import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string contactId
    property string contactName
    readonly property var details: liveAccount.contactSecurity
    readonly property bool ready: details.id === contactId
    Component.onCompleted: liveAccount.fetchContactSecurity(contactId)
    Connections {
        target: liveAccount
        onProtectedContentClosed: {
            expected.text = ""
            page.contactName = ""
        }
    }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: body.height
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("Contact fingerprint"); description: page.contactName }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                text: page.ready ? page.details.fingerprint : liveAccount.status
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.ready
                wrapMode: Text.Wrap
                text: page.details.verified ? qsTr("Verified") :
                    qsTr("Ask your contact for their fingerprint over a channel you already trust. Enter it here to verify it.")
            }
            TextField {
                id: expected
                width: parent.width
                visible: page.ready && !page.details.verified
                label: qsTr("Fingerprint from your contact")
                placeholderText: label
                inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Verify")
                visible: expected.visible
                enabled: !liveAccount.busy && expected.text.replace(/\s/g,"").toLowerCase() === page.details.fingerprint
                onClicked: {
                    liveAccount.verifyContactSecurity(page.contactId, expected.text)
                    expected.text = ""
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
