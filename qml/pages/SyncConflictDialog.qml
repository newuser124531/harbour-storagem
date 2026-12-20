import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string path
    property string ruleId
    property bool deletion
    property bool deletedLocally
    property bool downloadOnly
    property string localBytes
    property string cloudBytes
    property string localModified
    property string cloudModified
    readonly property int resolution: deletion ? 2 : choice.currentIndex === 2 ? 3 : choice.currentIndex
    canAccept: liveAccount.canSync
    onAccepted: liveAccount.resolveSyncConflict(path, resolution)
    Column {
        width: parent.width
        DialogHeader { title: dialog.deletion ? qsTr("Apply file deletion") : qsTr("Resolve sync conflict"); acceptText: qsTr("Apply") }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: path
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
        ComboBox {
            id: choice
            width: parent.width
            visible: !dialog.deletion
            label: qsTr("Use")
            currentIndex: dialog.downloadOnly ? 1 : 0
            menu: ContextMenu {
                MenuItem { text: qsTr("Local copy"); visible: !dialog.downloadOnly }
                MenuItem { text: qsTr("Cloud copy") }
                MenuItem { text: qsTr("Keep both in the sync folder") }
            }
        }
        DetailItem {
            visible: dialog.localBytes !== "" && !dialog.deletion
            label: qsTr("Local size"); value: liveAccount.transferSize(dialog.localBytes)
        }
        DetailItem {
            visible: dialog.cloudBytes !== "" && !dialog.deletion
            label: qsTr("Cloud size"); value: liveAccount.transferSize(dialog.cloudBytes)
        }
        DetailItem {
            visible: !dialog.deletion && Number(dialog.localModified) > 0
            label: qsTr("Local modified")
            value: Qt.formatDateTime(new Date(Number(dialog.localModified)), Qt.DefaultLocaleShortDate)
        }
        DetailItem {
            visible: !dialog.deletion && Number(dialog.cloudModified) > 0
            label: qsTr("Cloud modified")
            value: Qt.formatDateTime(new Date(Number(dialog.cloudModified)), Qt.DefaultLocaleShortDate)
        }
        Button {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: !dialog.deletion
            enabled: liveAccount.canSync
            text: qsTr("Compare copies")
            onClicked: pageStack.push(Qt.resolvedUrl("SyncComparisonPage.qml"), {ruleId: dialog.ruleId, path: dialog.path})
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: dialog.deletion ? (dialog.deletedLocally ?
                qsTr("Move the remaining cloud copy to the MEGA Rubbish Bin.") :
                qsTr("Move the remaining local copy to Downloads.")) : choice.currentIndex === 0 ?
                qsTr("MEGA file versioning must be enabled to preserve the current cloud copy.") :
                choice.currentIndex === 2 ? qsTr("The local version gets a separate filename. The MEGA version keeps the original name.") :
                qsTr("The local copy is saved in Downloads before the cloud copy replaces it.")
            wrapMode: Text.Wrap
        }
    }
}
