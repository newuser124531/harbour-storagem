import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

WorkspacePage {
    id: page
    showQuickTabs: destinationMode === "" && !browser.selecting
    resumeSource: destinationMode === "" ? Qt.resolvedUrl("CloudBrowserPage.qml") : ""
    resumeProperties: ({
        section: section, folder: browser.folderRoute, view: view, title: title, parentTitle: parentTitle,
        searchLocation: searchLocation, searchLocationName: searchLocationName, initialSearchScope: initialSearchScope,
        browserState: browser.navigationState()
    })
    property var browserState: null
    property string section: "drive"
    property string destinationMode: ""
    property string folder: ""
    property string view: ""
    property string title: ""
    property string parentTitle: ""
    property string location: ""
    property string searchLocation: ""
    property string searchLocationName: ""
    property string initialSearchScope: "ROOT"
    property string cameraRule: ""
    property var ancestorTrail: []
    property var uploadDialog: null
    property var moveReturn: null

    readonly property string workspaceFolderName: browser.folderListing || browser.targetView === "SHARED" ?
        (title || qsTr("Cloud drive")) : ""

    onStatusChanged: {
        if (status !== PageStatus.Active || !browserState || ancestorTrail.length > 0 || !parentTitle) return
        var trail = []
        var ancestor = pageStack.previousPage(page)
        while (ancestor && ancestor.workspaceFolderName) {
            trail.unshift({page: ancestor, name: ancestor.workspaceFolderName})
            ancestor = pageStack.previousPage(ancestor)
        }
        ancestorTrail = trail
    }

    CloudWorkspace {
        id: browser
        anchors.fill: parent
        ownerPage: page
        section: page.section
        destinationMode: page.destinationMode
        folderRoute: page.folder
        viewRoute: page.view
        pageTitle: page.title
        parentTitle: page.parentTitle
        locateRoute: page.location
        searchLocation: page.searchLocation
        searchLocationName: page.searchLocationName
        initialSearchScope: page.initialSearchScope
        cameraRule: page.cameraRule
        ancestorTrail: page.ancestorTrail
        uploadDialog: page.uploadDialog
        moveReturn: page.moveReturn
        initialState: page.browserState
    }
}
