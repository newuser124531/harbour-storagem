import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property string itemId
    property string itemName
    Component.onCompleted: liveAccount.fetchFileVersions(itemId)

    Connections {
        target: liveAccount
        onVersionRestored: if (page.status === PageStatus.Active) pageStack.pop()
        onChanged: if (!liveAccount.sessionActive && page.status === PageStatus.Active) pageStack.pop()
    }
    RemorsePopup { id: confirmVersionChange }
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height
        Column {
            id: content
            width: parent.width
            PageHeader { title: qsTr("Version history") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: page.itemName
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: liveAccount.status
                visible: text !== ""
                wrapMode: Text.Wrap
            }
            Repeater {
                model: liveAccount.fileVersions
                delegate: ListItem {
                    id: versionRow
                    width: content.width
                    contentHeight: row.height
                    enabled: !liveAccount.busy
                    onClicked: openMenu()
                    menu: ContextMenu {
                        MenuItem {
                            text: qsTr("Preview earlier version")
                            enabled: modelData.eligible
                            onClicked: liveAccount.viewFileVersion(page.itemId, modelData.id, true)
                        }
                        MenuItem {
                            text: qsTr("Save earlier version")
                            enabled: modelData.canSave
                            onClicked: liveAccount.viewFileVersion(page.itemId, modelData.id, false)
                        }
                        MenuItem {
                            text: qsTr("Restore this version")
                            onClicked: {
                                var versionId = modelData.id
                                confirmVersionChange.execute(qsTr("Restoring earlier version"), function() {
                                    liveAccount.changeFileVersion(page.itemId, versionId, false)
                                })
                            }
                        }
                        MenuItem {
                            text: qsTr("Permanently delete this version")
                            onClicked: {
                                var versionId = modelData.id
                                confirmVersionChange.execute(qsTr("Deleting earlier version"), function() {
                                    liveAccount.changeFileVersion(page.itemId, versionId, true)
                                })
                            }
                        }
                    }
                    HubRow {
                        id: row
                        width: versionRow.width
                        kind: "document"
                        title: modelData.date
                        detail: modelData.size
                        enabled: false
                    }
                }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.paddingMedium
                visible: liveAccount.versionPage > 0 || liveAccount.moreVersions
                ActionControl {
                    text: qsTr("Previous")
                    enabled: !liveAccount.busy && liveAccount.versionPage > 0
                    onClicked: liveAccount.fetchFileVersions(page.itemId, liveAccount.versionPage - 1)
                }
                ActionControl {
                    text: qsTr("Next")
                    enabled: !liveAccount.busy && liveAccount.moreVersions
                    onClicked: liveAccount.fetchFileVersions(page.itemId, liveAccount.versionPage + 1)
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
