import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property string initialName
    property bool writeBack: false
    property string copyId
    property string objectId
    canAccept: liveAccount.offlineReady && !liveAccount.busy && name.text.length > 0 &&
        (!writeBack || liveAccount.canSync)
    onAccepted: {
        if (writeBack) liveAccount.publishOfflineEdit(copyId,objectId,name.text)
        else liveAccount.saveLocalEdit(name.text)
    }
    Column {
        width: parent.width
        DialogHeader {
            title: dialog.writeBack ? qsTr("Update cloud file") : qsTr("Save edited copy")
            acceptText: dialog.writeBack ? qsTranslate("CloudWorkspace", "Upload") : qsTr("Save")
        }
        TextField {
            id: name
            width: parent.width
            label: qsTr("Edited file in Downloads")
            placeholderText: qsTr("Enter the exact filename")
            text: initialName
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            text: dialog.writeBack ?
                qsTr("Uploads the Downloads file as a new version. The original cloud version must still be current and MEGA file versioning must be enabled.") :
                qsTr("Saves the edit as a separate offline file.")
            wrapMode: Text.Wrap
        }
    }
}
