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
            PageHeader { title:qsTr("Sync and backup") }
            TextSwitch {
                width: parent.width
                text: qsTr("Automatic sync")
                checked: uiPrefs.automaticSync
                onCheckedChanged: if (checked !== uiPrefs.automaticSync) uiPrefs.automaticSync = checked
            }
            TextSwitch {
                width: parent.width
                enabled: uiPrefs.automaticSync
                text: qsTr("Sync while minimised")
                checked: uiPrefs.backgroundSync
                onCheckedChanged: if (checked !== uiPrefs.backgroundSync) uiPrefs.backgroundSync = checked
            }
            TextSwitch {
                width: parent.width
                enabled: uiPrefs.automaticSync
                text: qsTr("Automatic sync on Wi-Fi only")
                checked: uiPrefs.syncWifiOnly
                onCheckedChanged: if (checked !== uiPrefs.syncWifiOnly) uiPrefs.syncWifiOnly = checked
            }
            TextSwitch {
                width: parent.width
                text: liveAccount.storeBuild ? qsTr("Sync while closed") : qsTr("Sync while locked or closed")
                checked: liveAccount.unattendedSync
                enabled: !liveAccount.busy && liveAccount.hasSavedSession && liveAccount.secureStorageAvailable
                onClicked: liveAccount.setUnattendedSync(checked)
            }
        }
        VerticalScrollDecorator {}
    }
}
