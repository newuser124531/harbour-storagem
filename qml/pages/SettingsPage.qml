import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: settings.height + app.units(18)
        clip: true

        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem {
                text: qsTr("Copy diagnostic report")
                onClicked: liveAccount.copySupportReport()
            }
        }

        Column {
            id: settings
            width: parent.width

            WorkspaceHeading {
                title: qsTr("Settings")
                pulley: true
                backButton: true
            }
            HubRow {
                kind: "appearance"
                title: qsTr("Appearance")
                onClicked: pageStack.push(Qt.resolvedUrl("AppearancePage.qml"))
            }
            HubRow {
                kind: "settings"
                title: qsTr("Language")
                onClicked: pageStack.push(Qt.resolvedUrl("LanguagePage.qml"))
            }
            HubRow {
                kind: "storage"
                title: qsTr("Storage")
                onClicked: pageStack.push(Qt.resolvedUrl("StorageSettingsPage.qml"))
            }
            HubRow {
                kind: "cloud"
                title: qsTranslate("CloudAccountPage", "MEGA Account and Security")
                onClicked: pageStack.push(Qt.resolvedUrl("CloudAccountPage.qml"))
            }
            HubRow {
                kind: "info"
                title: qsTr("About")
                detail: Qt.application.version
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
        }
        VerticalScrollDecorator {}
    }
}
