import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    property string itemId
    property bool remove: false
    canAccept: liveAccount.active && !liveAccount.busy
    onAccepted: liveAccount.shareLink(itemId, remove)
    Column {
        width: parent.width
        spacing: Theme.paddingLarge
        DialogHeader {
            title: remove ? qsTr("Remove public link") : qsTr("Share a public link")
            acceptText: remove ? qsTr("Remove") : qsTr("Continue")
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2*x
            text: remove ? qsTr("Anyone using the existing link will lose access.") :
                qsTr("Anyone who gets this link can open the file or folder. You can remove the link from Item actions.")
            wrapMode: Text.Wrap
        }
    }
}
