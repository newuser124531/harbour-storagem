import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id: dialog
    property var browser
    readonly property var scopes: browser.searchLocation ? ["ROOT", "INCOMING", browser.searchLocation] : ["ROOT", "INCOMING"]
    readonly property var categories: [0, 1, 3, 2, 11, 5, 10, 7]
    readonly property var ages: [0, 7, 30, 365]
    readonly property var sizes: [0, 1, 10, 100, 1024]
    readonly property bool filesIncluded: browser.searchNodes !== "FOLDERS"

    canAccept: liveAccount.active && !liveAccount.busy
    onAccepted: {
        browser.searchScope = scopes[scope.currentIndex]
        browser.searchCategory = filesIncluded ? categories[category.currentIndex] : 0
        browser.searchDays = filesIncluded ? ages[age.currentIndex] : 0
        browser.searchMinimumMiB = filesIncluded ? sizes[sizeFilter.currentIndex] : 0
        browser.searchLabel = colorLabel.currentIndex
        browser.searchDescriptions = description.checked
        browser.runSearch()
    }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        contentHeight: form.height + Theme.paddingLarge
        Column {
            id: form
            width: parent.width
            spacing: Theme.paddingSmall
            DialogHeader { title: qsTr("Search options"); acceptText: qsTr("Apply") }
            ComboBox {
                id: scope
                width: parent.width
                label: qsTr("Look in")
                currentIndex: Math.max(0, dialog.scopes.indexOf(dialog.browser.searchScope))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Cloud drive") }
                    MenuItem { text: qsTr("Incoming shares") }
                    MenuItem {
                        visible: dialog.browser.searchLocation !== ""
                        text: qsTr("This folder and its subfolders")
                    }
                }
            }
            ComboBox {
                id: category
                width: parent.width
                enabled: dialog.filesIncluded
                label: qsTr("File type")
                currentIndex: Math.max(0, dialog.categories.indexOf(dialog.browser.searchCategory))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Any type") }
                    MenuItem { text: qsTr("Photos") }
                    MenuItem { text: qsTr("Videos") }
                    MenuItem { text: qsTr("Audio") }
                    MenuItem { text: qsTr("Documents") }
                    MenuItem { text: qsTr("PDFs") }
                    MenuItem { text: qsTr("Spreadsheets") }
                    MenuItem { text: qsTr("Archives") }
                }
            }
            ComboBox {
                id: age
                width: parent.width
                enabled: dialog.filesIncluded
                label: qsTr("Last modified")
                currentIndex: Math.max(0, dialog.ages.indexOf(dialog.browser.searchDays))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Any time") }
                    MenuItem { text: qsTr("Last seven days") }
                    MenuItem { text: qsTr("Last 30 days") }
                    MenuItem { text: qsTr("Last year") }
                }
            }
            ComboBox {
                id: sizeFilter
                width: parent.width
                enabled: dialog.filesIncluded
                label: qsTr("Minimum size")
                currentIndex: Math.max(0, dialog.sizes.indexOf(dialog.browser.searchMinimumMiB))
                menu: ContextMenu {
                    MenuItem { text: qsTr("Any size") }
                    MenuItem { text: qsTr("1 MiB") }
                    MenuItem { text: qsTr("10 MiB") }
                    MenuItem { text: qsTr("100 MiB") }
                    MenuItem { text: qsTr("1 GiB") }
                }
            }
            ComboBox {
                id: colorLabel
                width: parent.width
                label: qsTr("Colour label")
                currentIndex: dialog.browser.searchLabel
                menu: ContextMenu {
                    MenuItem { text: qsTr("Any label") }
                    MenuItem { text: qsTr("Red") }
                    MenuItem { text: qsTr("Orange") }
                    MenuItem { text: qsTr("Yellow") }
                    MenuItem { text: qsTr("Green") }
                    MenuItem { text: qsTr("Blue") }
                    MenuItem { text: qsTr("Purple") }
                    MenuItem { text: qsTr("Grey") }
                }
            }
            TextSwitch {
                id: description
                width: parent.width
                text: qsTr("Search descriptions")
                checked: dialog.browser.searchDescriptions
            }
        }
        VerticalScrollDecorator {}
    }
}
