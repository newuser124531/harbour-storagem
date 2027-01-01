import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: dialog
    property string folderId
    property string folderName
    property string localFolder: ""
    property bool upload: false
    canAccept: liveAccount.canMutate && (!upload || (localFolder !== "" && liveAccount.folderId === folderId))
    onAccepted: {
        if (upload) liveAccount.copyFolderFromDevice(folderId, localFolder)
        else liveAccount.copyFolderToDevice(folderId, localFolder)
    }

    SilicaFlickable {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        contentHeight: body.height + Theme.paddingLarge
        Column {
            id: body
            width: parent.width
            DialogHeader {
                title: dialog.upload ? qsTr("Upload a folder") : qsTr("Download folder")
                acceptText: dialog.upload ? qsTr("Upload") : qsTr("Download")
            }
            HubRow {
                kind: "folder"; title: dialog.upload ? qsTr("MEGA destination") : qsTr("MEGA source")
                detail: dialog.folderName
                enabled: false
                arrow: false
            }
            HubRow {
                kind: "folder"; title: dialog.upload ? qsTr("Choose phone source") : qsTr("Choose phone destination")
                detail: dialog.localFolder || (dialog.upload ? "" : uiPrefs.downloadFolder || qsTr("Downloads"))
                onClicked: pageStack.push(Qt.resolvedUrl("DeviceFolderPage.qml"), {ownerDialog: dialog, writable: !dialog.upload})
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Newuser Storage M creates a separate folder and copies the files and subfolders into it. Files can be up to 8 GiB each.")
                color: app.muted
                wrapMode: Text.Wrap
            }
        }
        VerticalScrollDecorator {}
    }
}
