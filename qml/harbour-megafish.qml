import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "layout.js" as Layout

ApplicationWindow {
    id: app
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    readonly property bool nativeSharingReady: nativeSharing.status === Loader.Ready
    readonly property bool plain: uiPrefs.appearance === 0
    readonly property bool dark: Theme.colorScheme === Theme.LightOnDark
    readonly property color ink: Theme.primaryColor
    readonly property color muted: Theme.secondaryColor
    readonly property color canvasColor: plain ? (dark ? "#13171d" : "#f7f8fa") : "transparent"
    readonly property color neutralSurface: dark ? "#20232a" : "#f5f6f8"
    readonly property color panelColor: plain ? (dark ? "#22272e" : "#ffffff") :
        Theme.rgba(neutralSurface, 0.78)
    readonly property color dockColor: plain ? panelColor : Theme.rgba(neutralSurface, 0.84)
    readonly property color lineColor: Theme.rgba(ink, 0.14)
    readonly property color accent: Theme.highlightColor
    readonly property color accentWash: Theme.rgba(accent, 0.15)
    readonly property color controlColor: Theme.rgba(ink, plain ? 0.07 : 0.055)
    readonly property color accentForegroundColor:
        0.213 * accent.r + 0.715 * accent.g + 0.072 * accent.b > 0.54 ? "#12151a" : "#ffffff"
    readonly property real layoutScale: Theme.itemSizeSmall / 46
    function units(value) { return Math.round(value * layoutScale) }
    function iconUnits(value) { return units(value * iconScale) }
    readonly property real workspaceMargin: Theme.horizontalPageMargin
    readonly property string iconFamily: workspaceIcons.status === FontLoader.Ready ? workspaceIcons.name : ""
    readonly property bool outlineIcons: uiPrefs.outlineIcons
    readonly property var appearanceScales: Layout.appearanceScales(
        uiPrefs.density, uiPrefs.textSize, uiPrefs.iconSize)
    readonly property real density: appearanceScales.density
    readonly property real textScale: appearanceScales.text
    readonly property real iconScale: appearanceScales.icons
    readonly property real rowHeight: Math.max(units(40), units(56 * density))
    readonly property real actionRowHeight: Math.max(Theme.itemSizeSmall, units(50 * density))
    readonly property real controlSize: Math.max(Theme.itemSizeSmall, units(46 * density))
    readonly property real fileTitleSize: Math.round(Theme.fontSizeMedium * textScale)
    readonly property real fileMetaSize: Math.round(Theme.fontSizeSmall * textScale)
    readonly property real actionTitleSize: Math.round(fileTitleSize * 1.08)
    readonly property real actionMetaSize: Math.round(fileMetaSize * 1.05)
    readonly property var safeInsets: Layout.safeInsets(orientation === Orientation.Portrait || orientation === Orientation.PortraitInverted,
        orientation === Orientation.PortraitInverted,
        typeof Screen !== "undefined" ? Screen.height : height,
        typeof Screen !== "undefined" && Screen.hasCutouts && typeof Screen.topCutout !== "undefined" ? Screen.topCutout : null,
        typeof Screen !== "undefined" && Screen.hasCutouts && typeof Screen.bottomCutout !== "undefined" ? Screen.bottomCutout : null)
    readonly property real topSafeInset: safeInsets.top
    readonly property real bottomSafeInset: safeInsets.bottom
    FontLoader { id: workspaceIcons; source: "assets/lucide.ttf" }
    property var workspaceHistory: ({})
    readonly property string currentWorkspaceTab: {
        var page = pageStack.currentPage
        while (page) {
            if (page.workspaceTabRoot) return page.workspaceTabRoot
            page = pageStack.previousPage(page)
        }
        return "drive"
    }

    function showTransfers() {
        if (pageStack.busy || !liveAccount.active) return
        var url = Qt.resolvedUrl("pages/TransfersPage.qml")
        if (currentWorkspaceTab === "offline") pageStack.replace(url)
        else switchWorkspaceTab("offline", url)
    }

    function showOffline(copyId) {
        if (pageStack.busy || !liveAccount.active) return
        var url = Qt.resolvedUrl("pages/OfflinePage.qml")
        if (currentWorkspaceTab === "offline" && copyId) {
            pageStack.push(url, {copyId: copyId})
            return
        }
        var nextPage = copyId ? {page: url, properties: {copyId: copyId}} : null
        switchWorkspaceTab("offline", nextPage, false)
    }

    function switchWorkspaceTab(target, nextPage, resume) {
        if (!liveAccount.active || pageStack.busy) return
        if (target !== "drive" && target !== "offline" && (target !== "photos" || !uiPrefs.photosTab)) return
        var rootPage = pageStack.find(function(page) { return page.objectName === "liveAccountPage" })
        if (!rootPage) return
        var origin = currentWorkspaceTab
        if (origin === target) {
            var home = pageStack.find(function(page) { return page.workspaceTabRoot === target })
            if (home && home !== pageStack.currentPage) pageStack.pop(home)
            return
        }

        var path = []
        var page = pageStack.currentPage
        while (page && page !== rootPage) {
            var route = page.workspaceRoute ? page.workspaceRoute() : null
            // Folder pickers, prompts and transient actions are not resumed as tab history.
            if (route) path.unshift(route)
            else path = []
            page = pageStack.previousPage(page)
        }
        workspaceHistory[origin] = path
        var destination = nextPage || resume === false ? null : workspaceHistory[target]
        if (!destination || destination.length === 0) {
            if (target === "drive") {
                pageStack.pop(rootPage, PageStackAction.Immediate)
                return
            }
            destination = target === "offline" ?
                [{page: Qt.resolvedUrl("pages/OfflinePage.qml"), properties: {workspaceTabRoot: "offline"}}] :
                [{page: Qt.resolvedUrl("pages/CloudBrowserPage.qml"),
                  properties: {workspaceTabRoot: "photos", section: "media", title: qsTr("Photos")}}]
        }
        if (nextPage) destination.push(typeof nextPage === "object" ? nextPage : {page: nextPage})
        if (pageStack.currentPage === rootPage)
            pageStack.push(destination, {}, PageStackAction.Immediate)
        else
            pageStack.replaceAbove(rootPage, destination, {}, PageStackAction.Immediate)
    }

    Connections {
        target: uiPrefs
        onChanged: if (!uiPrefs.photosTab) delete app.workspaceHistory.photos
    }
    Timer {
        id: typographyLog
        interval: 0
        onTriggered: console.info("MEGAFISH_TYPOGRAPHY version=" + Qt.application.version
            + " preset=" + uiPrefs.textSize + " scale=" + app.textScale
            + " silicaMediumPx=" + Theme.fontSizeMedium + " silicaSmallPx=" + Theme.fontSizeSmall
            + " titlePx=" + app.fileTitleSize + " supportingPx=" + app.fileMetaSize
            + " rowPx=" + app.rowHeight + " actionRowPx=" + app.actionRowHeight
            + " actionTitlePx=" + app.actionTitleSize + " actionSupportingPx=" + app.actionMetaSize)
    }
    onFileTitleSizeChanged: if (typographyLog) typographyLog.restart()
    onFileMetaSizeChanged: if (typographyLog) typographyLog.restart()
    onActionRowHeightChanged: if (typographyLog) typographyLog.restart()
    Component.onCompleted: {
        typographyLog.restart()
        if (typeof app.defaultPageCutoutMode !== "undefined") app.defaultPageCutoutMode = CutoutMode.AvoidLandscapeCutout
    }
    Loader {
        id: nativeSharing
        source: Qt.resolvedUrl("components/NativeSharing.qml")
        onLoaded: item.hostWindow = app
    }
    function shareLink(link) {
        if (nativeSharing.item) nativeSharing.item.shareLink(link)
    }
    property bool sharedUploadPending: false
    function reviewSharedUpload() {
        sharedUploadPending = true
        scheduleSharedUploadReview()
    }
    function scheduleSharedUploadReview() {
        if (sharedUploadPending && !sharedReviewTimer.running) sharedReviewTimer.start()
    }
    Timer {
        id: sharedReviewTimer
        interval: 0
        onTriggered: {
            if (!liveAccount.appForeground || pageStack.busy || !pageStack.currentPage)
                return
            if (liveAccount.sharedFileCount > 0 && !liveAccount.active) {
                var signIn = pageStack.find(function(page) { return page.objectName === "liveAccountPage" })
                if (signIn && pageStack.currentPage !== signIn)
                    pageStack.pop(signIn, PageStackAction.Immediate)
                return
            }
            app.sharedUploadPending = false
            if (pageStack.currentPage.objectName !== "sharedUploadPage")
                pageStack.push(Qt.resolvedUrl("pages/SharedUploadPage.qml"))
        }
    }
    property bool publicPreviewPending: false
    function showIncomingLink() {
        if (linkActivation.pending === "" || !liveAccount.appForeground ||
                pageStack.busy || !pageStack.currentPage) return
        if (!liveAccount.active || liveAccount.busy || liveAccount.folderId === "") return
        if (liveAccount.viewMode !== "") {
            liveAccount.root()
            return
        }
        var link = linkActivation.take()
        pageStack.push(Qt.resolvedUrl("pages/CloudActionDialog.qml"), {importing: true, initialLink: link})
    }
    Timer {
        id: incomingLinkTimer
        interval: 0
        onTriggered: app.showIncomingLink()
    }
    Connections {
        target: linkActivation
        onPendingChanged: if (linkActivation.pending !== "") incomingLinkTimer.start()
    }
    property string publicPreviewDestination: ""
    function showPublicPreview() {
        if (!publicPreviewPending || pageStack.busy || !pageStack.currentPage || !liveAccount.appForeground) return
        publicPreviewPending = false
        if (liveAccount.active && liveAccount.publicPreview.id !== undefined)
            pageStack.push(Qt.resolvedUrl("pages/PublicLinkPreviewPage.qml"), {destinationName: publicPreviewDestination})
        publicPreviewDestination = ""
    }
    Connections {
        target: pageStack
        onBusyChanged: { app.scheduleSharedUploadReview(); app.showPublicPreview(); incomingLinkTimer.start() }
        onCurrentPageChanged: { app.scheduleSharedUploadReview(); app.showPublicPreview() }
    }
    Connections {
        target: liveAccount
        onSharedUploadReviewRequested: app.reviewSharedUpload()
        onChanged: app.scheduleSharedUploadReview()
        onPublicLinkReady: pageStack.push(Qt.resolvedUrl("pages/ShareLinkPage.qml"), {link: link, itemId: itemId})
        onFilePreviewReady: {
            var current = pageStack.currentPage
            if (current && current.objectName === "filePreviewPage" && current.requestedPhoto === itemId) {
                current.showPhoto(image, name, itemId, ticket)
            } else {
                pageStack.push(Qt.resolvedUrl("pages/OfflinePreviewPage.qml"),
                               {imageUrl: image, fileText: text, fileName: name, copyId: copyId, itemId: itemId, previewTicket: ticket})
            }
        }
        onNativePreviewReady: pageStack.push(Qt.resolvedUrl("pages/NativePreviewPage.qml"),
                                            {documentUrl: source, kind: kind, fileName: name, copyId: copyId, itemId: itemId, previewTicket: ticket})
    }
    Connections {
        target: liveAccount
        onChanged: {
            if (!liveAccount.sessionActive || liveAccount.appLocked) app.workspaceHistory = ({})
            app.showPublicPreview()
            incomingLinkTimer.start()
        }
        onPublicPreviewReady: {
            app.publicPreviewDestination = destinationName
            app.publicPreviewPending = true
            app.showPublicPreview()
        }
    }

    Loader {
        anchors.fill: parent
        z: 10000
        active: liveAccount.appLocked
        focus: active
        source: Qt.resolvedUrl("pages/AppUnlock.qml")
        onLoaded: item.forceActiveFocus()
    }

    initialPage: Component { LiveAccountPage {} }
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    allowedOrientations: defaultAllowedOrientations
}
