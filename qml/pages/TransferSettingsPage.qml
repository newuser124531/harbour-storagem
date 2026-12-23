import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill:parent;color:app.canvasColor;z:-1 }
    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: settings.height + Theme.paddingLarge
        Column {
            id:settings;width:parent.width;spacing:Theme.paddingSmall
            PageHeader { title:qsTr("Transfers") }
            HubRow { kind:"storage";title:qsTr("Download location");detail:qsTr("Downloads");arrow:false;enabled:false }
            Label { x:Theme.horizontalPageMargin;width:parent.width-2*x;text:qsTr("Individual uploads and saved downloads support files up to 8 GiB. Keep DriveFish M open during transfers.");font.pixelSize:Theme.fontSizeSmall;color:app.muted;wrapMode:Text.Wrap }
            HubRow {
                kind: "settings"
                title: qsTr("Transfer speed limits")
                onClicked: pageStack.push(Qt.resolvedUrl("TransferLimitsDialog.qml"))
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Manual transfers on Wi-Fi only")
                description: qsTr("Applies to uploads, downloads and the transfer queue.")
                checked: uiPrefs.wifiTransfers
                onCheckedChanged: if (checked !== uiPrefs.wifiTransfers) uiPrefs.wifiTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Continue queue after a failed transfer")
                description: qsTr("Keep failed files in the queue for review.")
                checked: uiPrefs.skipFailedTransfers
                onCheckedChanged: if (checked !== uiPrefs.skipFailedTransfers) uiPrefs.skipFailedTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Parallel queue transfers")
                description: qsTr("Start up to three consecutive uploads or downloads together.")
                checked: uiPrefs.parallelTransfers
                onCheckedChanged: if (checked !== uiPrefs.parallelTransfers) uiPrefs.parallelTransfers = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Keep download progress")
                description: qsTr("Keep a private partial file in the destination so this download can continue after an interruption.")
                checked: uiPrefs.resumeQueuedDownloads
                onCheckedChanged: if (checked !== uiPrefs.resumeQueuedDownloads) uiPrefs.resumeQueuedDownloads = checked
            }
            TextSwitch {
                width: parent.width
                text: qsTr("Keep upload progress")
                description: qsTr("Resume uploads while MEGA still accepts the upload session.")
                checked: uiPrefs.resumeQueuedUploads
                onCheckedChanged: if (checked !== uiPrefs.resumeQueuedUploads) uiPrefs.resumeQueuedUploads = checked
            }
        }
        VerticalScrollDecorator {}
    }
}
