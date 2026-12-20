import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string transferId
    property string name
    property string result
    property string direction
    property string when
    property bool openable

    Connections {
        target: liveAccount
        onClearInput: if (!liveAccount.sessionActive) { page.name = ""; page.result = ""; page.openable = false }
    }
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: page.direction === "download" ? qsTr("Download") : qsTr("Upload") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.name
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.result
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: app.muted
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.when !== ""
                text: visible ? Qt.formatDateTime(new Date(page.when), Qt.DefaultLocaleShortDate) : ""
                color: app.muted
            }
            ActionControl {
                x: Theme.horizontalPageMargin
                text: page.direction === "download" ? qsTr("Open downloaded file") : qsTr("Open local original")
                kind: "document"
                primary: true
                visible: page.openable
                enabled: liveAccount.active
                onClicked: liveAccount.openTransfer(page.transferId)
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: page.openable
                text: liveAccount.status
                textFormat: Text.PlainText
                color: app.muted
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
        }
        VerticalScrollDecorator {}
    }
}
