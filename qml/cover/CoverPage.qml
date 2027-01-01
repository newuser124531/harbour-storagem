import QtQuick 2.0
import Sailfish.Silica 1.0

CoverBackground {
    id: cover
    readonly property bool unlockedSession: liveAccount.sessionActive && !liveAccount.appLocked
    readonly property bool transferring: unlockedSession && liveAccount.transferring
    readonly property bool syncing: unlockedSession && liveAccount.syncing

    Column {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -Theme.iconSizeSmall / 2
        width: parent.width - 2 * Theme.paddingMedium
        spacing: Theme.paddingSmall

        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.iconSizeLarge
            height: width
            fillMode: Image.PreserveAspectFit
            source: "file:///usr/share/icons/hicolor/128x128/apps/harbour-storagem.png"
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Newuser Storage M"
            wrapMode: Text.WordWrap
            font.pixelSize: Theme.fontSizeLarge
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: cover.syncing ? qsTr("Sync and backup") : cover.transferring ?
                  (liveAccount.transferIsDownload ? qsTr("Downloading") : qsTr("Uploading")) : qsTr("Cloud drive")
            color: Theme.secondaryColor
            font.pixelSize: Theme.fontSizeSmall
            wrapMode: Text.WordWrap
        }
        ProgressBar {
            width: parent.width
            visible: cover.transferring && liveAccount.transferPercent >= 0
            maximumValue: 100
            value: visible ? liveAccount.transferPercent : 0
        }
    }

    CoverActionList {
        CoverAction {
            iconSource: "image://theme/icon-cover-new"
            onTriggered: app.openCoverAction("upload")
        }
        CoverAction {
            iconSource: "image://theme/icon-cover-search"
            onTriggered: app.openCoverAction("search")
        }
    }
}
