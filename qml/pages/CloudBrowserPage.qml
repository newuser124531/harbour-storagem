import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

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
    property bool focusSearchOnOpen: false
    property string cameraRule: ""
    property var ancestorTrail: []
    property var uploadDialog: null
    property var moveReturn: null

    readonly property string workspaceFolderName: browser.folderListing || browser.targetView === "SHARED" ?
        (title || qsTr("Cloud drive")) : ""

    onStatusChanged: {
        if (status !== PageStatus.Active) return
        if (focusSearchOnOpen) {
            focusSearchOnOpen = false
            browser.focusSearch()
        }
        if (!browserState || ancestorTrail.length > 0 || !parentTitle) return
        var trail = []
        var ancestor = pageStack.previousPage(page)
        while (ancestor && ancestor.workspaceFolderName) {
            trail.unshift({page: ancestor, name: ancestor.workspaceFolderName})
            ancestor = pageStack.previousPage(ancestor)
        }
        ancestorTrail = trail
    }

    Connections {
        target: liveAccount
        onCurrentFolderTrashed: {
            if (browser.folderRoute !== folderId) return
            var top = pageStack.currentPage
            if (top !== page && (!top || top.folderPage !== page)) return
            var previous = pageStack.previousPage(page)
            if (previous && page.ancestorTrail.length > 0) {
                pageStack.pop(previous, PageStackAction.Immediate)
            } else {
                page.folder = parentId
                browser.folderRoute = parentId
                page.title = ""
                if (top !== page) pageStack.pop(page, PageStackAction.Immediate)
            }
        }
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
