import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

WorkspacePage {
    id: page
    resumeSource: Qt.resolvedUrl("AppearancePage.qml")

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: page.tabBottomInset }
        contentHeight: contents.height + app.units(18)
        clip: true

        Column {
            id: contents
            width: parent.width

            WorkspaceHeading { title: qsTr("Appearance"); backButton: true }

            WorkspaceSection { text: qsTr("Preview") }
            HubRow {
                kind: "folder"
                title: qsTr("Documents")
                detail: qsTr("Folder")
                arrow: false
                enabled: false
            }

            ComboBox {
                width: parent.width
                label: qsTr("Background")
                currentIndex: uiPrefs.appearance === 0 ? 1 : 0
                menu: ContextMenu {
                    MenuItem { text: qsTr("Sailfish Ambience"); onClicked: uiPrefs.appearance = 1 }
                    MenuItem { text: qsTr("Plain"); onClicked: uiPrefs.appearance = 0 }
                }
            }
            ComboBox {
                width: parent.width
                label: qsTr("List density")
                currentIndex: uiPrefs.density
                menu: ContextMenu {
                    MenuItem { text: qsTr("Compact"); onClicked: uiPrefs.density = 0 }
                    MenuItem { text: qsTr("Standard"); onClicked: uiPrefs.density = 1 }
                    MenuItem { text: qsTr("Comfortable"); onClicked: uiPrefs.density = 2 }
                }
            }
            ComboBox {
                width: parent.width
                label: qsTr("Text size")
                currentIndex: uiPrefs.textSize
                menu: ContextMenu {
                    MenuItem { text: qsTr("Small"); onClicked: uiPrefs.textSize = 0 }
                    MenuItem { text: qsTr("Standard"); onClicked: uiPrefs.textSize = 1 }
                    MenuItem { text: qsTr("Large"); onClicked: uiPrefs.textSize = 2 }
                }
            }
            ComboBox {
                width: parent.width
                label: qsTr("Icon size")
                currentIndex: uiPrefs.iconSize
                menu: ContextMenu {
                    MenuItem { text: qsTr("Small"); onClicked: uiPrefs.iconSize = 0 }
                    MenuItem { text: qsTr("Standard"); onClicked: uiPrefs.iconSize = 1 }
                    MenuItem { text: qsTr("Large"); onClicked: uiPrefs.iconSize = 2 }
                }
            }
            ComboBox {
                width: parent.width
                label: qsTr("Icon style")
                currentIndex: uiPrefs.outlineIcons ? 1 : 0
                menu: ContextMenu {
                    MenuItem { text: qsTr("Sailfish"); onClicked: uiPrefs.outlineIcons = false }
                    MenuItem { text: qsTr("Outline"); onClicked: uiPrefs.outlineIcons = true }
                }
            }
            HubRow {
                kind: "sync"
                title: qsTr("Reset size and spacing")
                arrow: false
                enabled: uiPrefs.textSize !== 1 || uiPrefs.iconSize !== uiPrefs.defaultIconSize || uiPrefs.density !== 1
                onClicked: uiPrefs.resetAppearanceSizing()
            }

            WorkspaceSection { text: qsTr("Files") }
            TextSwitch {
                width: parent.width
                leftMargin: app.workspaceMargin
                rightMargin: app.workspaceMargin
                text: qsTr("Grid view in Drive")
                checked: uiPrefs.grid
                automaticCheck: false
                onClicked: uiPrefs.grid = !checked
            }
        }
        VerticalScrollDecorator {}
    }
}
