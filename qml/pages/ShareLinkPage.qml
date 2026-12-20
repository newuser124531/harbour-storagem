import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string link: ""
    property string itemId: ""
    readonly property bool protectedLink: link.indexOf("https://mega.nz/#P!") === 0
    readonly property bool albumLink: link.indexOf("https://mega.nz/collection/") === 0
    Connections {
        target: liveAccount
        onChanged: if (!liveAccount.sessionActive) page.link = ""
    }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: content.height + Theme.paddingLarge
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("MEGA public link") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.protectedLink ? qsTr("Send the password separately. Previously shared links still work until you remove the public link or it expires.") :
                      qsTr("Anyone with this link can access the item until the link expires or is removed.")
                wrapMode: Text.Wrap
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.link
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            HubRow {
                kind: "copy"; title: qsTr("Copy link")
                enabled: page.link !== ""
                onClicked: liveAccount.copyLink(page.link)
            }
            HubRow {
                kind: "link"; title: qsTr("Share link")
                enabled: page.link !== ""
                onClicked: app.shareLink(page.link)
            }
            SectionHeader { visible: !page.protectedLink && !page.albumLink; text: qsTr("Send the key separately") }
            HubRow {
                kind: "copy"; title: qsTr("Copy link without key")
                visible: !page.protectedLink && !page.albumLink
                enabled: page.link !== ""
                onClicked: liveAccount.copyLinkPart(page.link, false)
            }
            HubRow {
                kind: "lock"; title: qsTr("Copy key")
                visible: !page.protectedLink && !page.albumLink
                enabled: page.link !== ""
                onClicked: liveAccount.copyLinkPart(page.link, true)
            }
            SectionHeader { visible: page.itemId !== ""; text: qsTr("Link controls") }
            HubRow {
                kind: "lock"; title: qsTr("Create password-protected link")
                visible: !page.protectedLink && page.itemId !== ""
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("LinkSettingsDialog.qml"),
                                          {itemId: page.itemId, changePassword: true})
            }
            HubRow {
                kind: "settings"; title: qsTr("Set or clear expiry")
                visible: page.itemId !== ""
                enabled: liveAccount.active && !liveAccount.busy
                onClicked: pageStack.push(Qt.resolvedUrl("LinkSettingsDialog.qml"), {itemId: page.itemId})
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !liveAccount.busy && liveAccount.status !== ""
                text: liveAccount.status
                textFormat: Text.PlainText
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
        }
    }
}
