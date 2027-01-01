import QtQuick 2.0
import Sailfish.Silica 1.0

Rectangle {
    id: controls
    property var browser
    height: visible ? commands.height + app.units(17) : 0
    color: app.dockColor

    Rectangle { width: parent.width; height: Math.max(1, app.units(1)); color: app.lineColor }

    Row {
        id: commands
        x: app.units(13)
        y: app.units(6)
        width: parent.width - 2 * x
        height: Math.max(all.preferredHeight, clear.preferredHeight, actions.preferredHeight)
        spacing: app.units(6)
        readonly property real buttonsWidth: width - exitSelection.width - 3 * spacing

        HeaderAction {
            id: exitSelection
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(app.controlSize, Theme.itemSizeSmall)
            glyphSize: app.iconUnits(25)
            kind: "close"
            description: qsTr("Exit selection")
            onClicked: controls.browser.clearFields()
        }
        ActionControl {
            id: all
            quiet: true
            width: commands.buttonsWidth * 0.26
            height: commands.height
            horizontalPadding: app.units(6)
            text: qsTr("All")
            Accessible.description: controls.browser.selectAllLabel
            enabled: controls.browser.canSelectMore
            onClicked: controls.browser.selectVisible()
        }
        ActionControl {
            id: clear
            quiet: true
            width: commands.buttonsWidth * 0.28
            height: commands.height
            horizontalPadding: app.units(6)
            text: qsTr("Clear")
            enabled: controls.browser.batchIds.length > 0
            onClicked: controls.browser.clearSelection()
        }
        ActionControl {
            id: actions
            width: commands.buttonsWidth - all.width - clear.width
            height: commands.height
            horizontalPadding: app.units(6)
            text: qsTr("Actions")
            primary: true
            enabled: controls.browser.canSelect && controls.browser.batchIds.length > 0
            onClicked: controls.browser.selectionActions()
        }
    }
}
