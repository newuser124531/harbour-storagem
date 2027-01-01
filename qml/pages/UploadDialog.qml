import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../layout.js" as Layout

Dialog {
    id: dialog
    property string initialFolder: ""
    property string targetFolder: ""
    property string targetName: ""
    property var directories: []
    property var selected: []
    property var files: []
    property bool initialized: false
    property int locationIndex: 0
    property bool sharedDestination: false
    property bool restoringDestination: false
    property var systemPicker: null
    readonly property bool canAddSelection: !sharedDestination || selected.length === 0
    readonly property bool containsFolders: selected.some(function(item) { return item.directory })
    readonly property var currentFolder: directories.length ? directories[directories.length - 1] : null
    readonly property bool destinationReady: liveAccount.sharedFileCount === 0 &&
        (sharedDestination ? liveAccount.canWriteShared && liveAccount.viewTerm === targetFolder :
         liveAccount.canMutate && liveAccount.folderId === targetFolder)

    canAccept: destinationReady && selected.length > 0
    onAccepted: liveAccount.uploadDeviceFiles(selected.map(function(item) { return item.path }), targetFolder)

    function pickSystemFile() {
        if (systemPicker === null)
            systemPicker = Qt.createComponent(Qt.resolvedUrl("../components/SystemFilePicker.qml"))
        if (systemPicker.status !== Component.Ready) return
        pageStack.push(systemPicker, {pickedFileCallback: function(path) {
            if (!dialog.destinationReady) return
            var item = liveAccount.pickedDeviceFile(path)
            if (item.path) dialog.choose(item)
        }})
    }

    function refresh() {
        if (!initialized) return
        var path = directories.length ? directories[directories.length - 1].path : ""
        files = liveAccount.deviceUploadItems(locationIndex, path)
        picker.positionViewAtBeginning()
    }

    function choose(item) {
        if (sharedDestination && item.directory) return
        var next = selected.slice(0)
        var at = -1
        for (var i = 0; i < next.length; i++) {
            if (next[i].path === item.path) at = i
            else if (next[i].name === item.name) return
        }
        if (at >= 0) next.splice(at, 1)
        else if (canAddSelection) next.push(item)
        selected = next
    }

    onDirectoriesChanged: refresh()
    onStatusChanged: if (status === PageStatus.Active) {
        if (restoringDestination) restoreDestination()
        refresh()
    }

    function restoreDestination() {
        if (status !== PageStatus.Active || !restoringDestination || liveAccount.busy) return
        restoringDestination = false
        if (!sharedDestination && targetFolder !== "" && liveAccount.active && !destinationReady)
            liveAccount.revisitFolder(targetFolder)
    }
    Component.onCompleted: {
        sharedDestination = initialFolder === "" && liveAccount.viewMode === "SHARED"
        targetFolder = initialFolder || (sharedDestination ? liveAccount.viewTerm : liveAccount.folderId)
        targetName = initialFolder ? qsTranslate("CloudWorkspace", "Cloud drive") : liveAccount.driveTitle
        restoringDestination = initialFolder !== ""
        restoreDestination()
        initialized = true
        refresh()
        systemPicker = Qt.createComponent(Qt.resolvedUrl("../components/SystemFilePicker.qml"))
    }
    Connections {
        target: liveAccount
        onChanged: dialog.restoreDestination()
        onClearInput: if (!liveAccount.active) {
            dialog.targetFolder = ""
            dialog.targetName = ""
            dialog.directories = []
            dialog.selected = []
            dialog.files = []
        }
    }

    SilicaListView {
        id: picker
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        clip: true
        model: dialog.files
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
            MenuItem {
                text: qsTr("Import MEGA link")
                visible: !dialog.sharedDestination
                enabled: dialog.destinationReady
                onClicked: pageStack.replace(Qt.resolvedUrl("CloudActionDialog.qml"),
                                             {importing: true, targetName: dialog.targetName})
            }
            MenuItem {
                text: qsTr("Add selection to transfer queue")
                visible: liveAccount.offlineReady && !dialog.sharedDestination
                enabled: dialog.canAccept && !dialog.containsFolders && !liveAccount.queueRunning
                onClicked: {
                    if (liveAccount.queueDeviceUploads(dialog.selected.map(function(item) { return item.path }),
                                                       dialog.targetFolder))
                        app.showTransfers()
                }
            }
            MenuItem { text: qsTr("Refresh"); onClicked: dialog.refresh() }
        }
        header: Column {
            width: picker.width
            spacing: Theme.paddingSmall
            Item {
                width: parent.width
                height: app.units(12)
                Rectangle {
                    anchors { top: parent.top; topMargin: app.units(8); horizontalCenter: parent.horizontalCenter }
                    width: app.units(24)
                    height: Math.max(1, app.units(2))
                    radius: height / 2
                    color: app.accent
                    opacity: 0.72
                }
            }
            DialogHeader {
                title: dialog.sharedDestination ? qsTr("Upload to shared folder") : qsTr("Upload")
                acceptText: dialog.selected.length ? qsTr("Upload %1").arg(dialog.selected.length) : qsTr("Upload")
            }
            HubRow {
                kind: "folder"
                title: qsTr("Destination")
                detail: dialog.targetName
                enabled: !dialog.sharedDestination && liveAccount.active && !liveAccount.busy
                arrow: !dialog.sharedDestination
                onClicked: {
                    dialog.restoringDestination = true
                    pageStack.push(Qt.resolvedUrl("CloudBrowserPage.qml"), {
                        destinationMode: "upload", uploadDialog: dialog
                    })
                }
            }
            DeviceLocations {
                currentIndex: dialog.locationIndex
                onCurrentIndexChanged: if (currentIndex >= 0 && currentIndex !== dialog.locationIndex) {
                    dialog.locationIndex = currentIndex
                    dialog.directories = []
                }
            }
            HubRow {
                kind: "document"
                title: qsTr("Choose a file in Sailfish")
                visible: dialog.systemPicker !== null && dialog.systemPicker.status === Component.Ready
                enabled: dialog.destinationReady && dialog.canAddSelection
                onClicked: dialog.pickSystemFile()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                color: app.muted
                font.pixelSize: app.fileMetaSize
                text: liveAccount.status
                visible: text !== ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            HubRow {
                kind: "back"; title: qsTr("Up one folder")
                visible: dialog.directories.length > 0
                onClicked: dialog.directories = dialog.directories.slice(0, -1)
            }
            ActionControl {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: !dialog.sharedDestination && !!dialog.currentFolder
                enabled: dialog.destinationReady && dialog.currentFolder !== null
                kind: "folder"
                text: dialog.currentFolder && dialog.selected.some(function(item) { return item.path === dialog.currentFolder.path }) ?
                      qsTr("Deselect this folder") : qsTr("Select this folder")
                onClicked: dialog.choose(dialog.currentFolder)
            }
            SectionHeader {
                visible: picker.count > 0
                text: dialog.directories.length ? dialog.directories[dialog.directories.length - 1].name : qsTr("Files and folders")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: picker.count === 0 ? qsTr("No eligible files here.") :
                      dialog.sharedDestination ? qsTr("Select a file up to 8 GiB.") :
                      qsTr("Open a folder to browse it, or tap its selection icon.")
                color: app.muted
                font.pixelSize: app.fileMetaSize
                wrapMode: Text.Wrap
            }
            HubRow {
                kind: "close"; title: qsTr("Clear %1 selected").arg(dialog.selected.length)
                visible: dialog.selected.length > 0
                onClicked: dialog.selected = []
            }
        }
        delegate: Item {
            width: picker.width
            height: entry.height
            readonly property bool chosen: dialog.selected.some(function(item) { return item.path === modelData.path })
            readonly property bool nameTaken: dialog.selected.some(function(item) { return item.name === modelData.name })
            readonly property bool canChoose: dialog.destinationReady && (chosen ||
                                               (!nameTaken && dialog.canAddSelection))
            HubRow {
                id: entry
                width: parent.width - (selectFolder.visible ? selectFolder.width + Theme.horizontalPageMargin : 0)
                kind: parent.chosen ? "check" : Layout.fileKind(modelData)
                tint: parent.chosen || modelData.directory ? app.accent : app.muted
                title: modelData.name
                detail: parent.chosen ? qsTr("Selected") : modelData.size
                arrow: modelData.directory && dialog.sharedDestination
                enabled: modelData.directory || parent.canChoose
                onClicked: {
                    if (modelData.directory) dialog.directories = dialog.directories.concat([modelData])
                    else dialog.choose(modelData)
                }
            }
            HeaderAction {
                id: selectFolder
                anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                visible: modelData.directory && !dialog.sharedDestination
                kind: parent.chosen ? "circle-check" : "plus"
                description: parent.chosen ? qsTr("Deselect folder") : qsTr("Select folder")
                enabled: parent.canChoose
                onClicked: dialog.choose(modelData)
            }
        }
        VerticalScrollDecorator {}
    }
}
