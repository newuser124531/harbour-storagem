import QtQuick 2.0
import Sailfish.Silica 1.0

Rectangle {
    id: controls
    property var browser
    height: visible ? commands.height + app.units(17) : 0
    color: app.dockColor

    Rectangle { width: parent.width; height: Math.max(1, app.units(1)); color: app.lineColor }

    Flow {
        id: commands
        x: app.units(13)
        y: app.units(6)
        width: parent.width - 2 * x
        spacing: app.units(6)
        readonly property real buttonsWidth: width - exitSelection.width - 3 * spacing
        readonly property real spareWidth: buttonsWidth - Math.ceil(all.implicitWidth) -
                                           Math.ceil(clear.implicitWidth) - Math.ceil(actions.implicitWidth)
        readonly property bool singleRow: spareWidth >= 0
        readonly property real rowHeight: Math.max(app.controlSize, all.preferredHeight,
                                                   clear.preferredHeight, actions.preferredHeight)

        HeaderAction {
            id: exitSelection
            width: Math.max(app.controlSize, Theme.itemSizeSmall)
            height: commands.rowHeight
            glyphSize: app.iconUnits(25)
            kind: "close"
            description: qsTr("Exit selection")
            onClicked: controls.browser.clearFields()
        }
        ActionControl {
            id: all
            quiet: true
            width: commands.singleRow ? Math.ceil(implicitWidth) + Math.floor(commands.spareWidth * 0.26) :
                                        Math.max(0, commands.width - exitSelection.width - commands.spacing)
            height: commands.rowHeight
            horizontalPadding: app.units(6)
            text: qsTr("All")
            Accessible.description: controls.browser.selectAllLabel
            enabled: controls.browser.canSelectMore
            onClicked: controls.browser.selectVisible()
        }
        ActionControl {
            id: clear
            quiet: true
            width: commands.singleRow ? Math.ceil(implicitWidth) + Math.floor(commands.spareWidth * 0.28) :
                                        Math.max(0, Math.floor((commands.width - commands.spacing) / 2))
            height: commands.rowHeight
            horizontalPadding: app.units(6)
            text: qsTr("Clear")
            Accessible.description: qsTranslate("DrivePullDownMenu", "Clear selection")
            enabled: controls.browser.batchIds.length > 0
            onClicked: controls.browser.clearSelection()
        }
        ActionControl {
            id: actions
            width: commands.singleRow ? commands.buttonsWidth - all.width - clear.width :
                                        Math.max(0, commands.width - clear.width - commands.spacing)
            height: commands.rowHeight
            horizontalPadding: app.units(6)
            text: qsTr("Actions")
            primary: true
            enabled: controls.browser.canSelect && controls.browser.batchIds.length > 0
            onClicked: controls.browser.selectionActions()
        }
    }
}
