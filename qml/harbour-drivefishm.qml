import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "layout.js" as Layout

ApplicationWindow {
    id: app
    property Item embeddedDocument
    property Item embeddedDocumentReturnPage

    // The installed PDF page sends its Delete action to the Documents window.
    QtObject {
        id: window
        readonly property QtObject _mainPage: QtObject {
            function deleteSource(source) {
                if (app.embeddedDocument && app.embeddedDocument.source.toString() === source.toString())
                    app.closeEmbeddedDocument()
            }
        }
    }

    function showNativePreview(source, kind, name, copyId, itemId, ticket) {
        var pdfPage = kind === "pdf" ? liveAccount.sailfishPdfViewer(source) : ""
        if (pdfPage.toString() !== "") {
            var component = Qt.createComponent(pdfPage)
            if (component.status === Component.Ready) {
                pageStack.completeAnimation()
                var returnPage = pageStack.currentPage
                // Documents needs the real page status for its reader, gestures, and attached pages.
                var document = pageStack.push(component, {
                    source: source, title: name.replace(/</g, "‹").replace(/>/g, "›"), mimeType: "application/pdf"
                })
                if (document) {
                    embeddedDocumentReturnPage = returnPage
                    embeddedDocument = document
                    liveAccount.releasePreviewWhenDestroyed(document, ticket)
                    return
                }
            }
        }
        pageStack.push(Qt.resolvedUrl("pages/NativePreviewPage.qml"), {
            documentUrl: source, kind: kind, fileName: name, copyId: copyId, itemId: itemId, previewTicket: ticket
        })
    }

    function closeEmbeddedDocument() {
        var document = embeddedDocument
        var returnPage = embeddedDocumentReturnPage
        embeddedDocument = null
        embeddedDocumentReturnPage = null
        if (!document) return
        document.visible = false
        document.source = ""
        if (returnPage && pageStack.find(function(page) { return page === document })) {
            pageStack.completeAnimation()
            pageStack.pop(returnPage, PageStackAction.Immediate)
        }
    }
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
    function offlineRoot() {
        return pageStack.find(function(page) { return page.objectName === "offlineRoot" })
    }

    function showTransfers() {
        if (pageStack.busy || !liveAccount.active) return
        var route = {page: Qt.resolvedUrl("pages/TransfersPage.qml")}
        var offline = offlineRoot()
        if (offline) {
            if (pageStack.currentPage !== offline) pageStack.pop(offline, PageStackAction.Immediate)
            pageStack.push(route.page)
        } else pageStack.push([{page: Qt.resolvedUrl("pages/OfflinePage.qml")}, route])
    }

    function showOffline(copyId) {
        if (pageStack.busy || !liveAccount.active) return
        var url = Qt.resolvedUrl("pages/OfflinePage.qml")
        var offline = offlineRoot()
        if (offline) {
            if (pageStack.currentPage !== offline) pageStack.pop(offline, PageStackAction.Immediate)
            if (copyId) pageStack.push(url, {copyId: copyId})
        } else if (copyId) {
            pageStack.push([{page: url}, {page: url, properties: {copyId: copyId}}])
        } else pageStack.push(url)
    }

    Component.onCompleted: {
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
        onNativePreviewReady: app.showNativePreview(source, kind, name, copyId, itemId, ticket)
        onPreviewCleared: app.closeEmbeddedDocument()
    }
    Connections {
        target: liveAccount
        onChanged: {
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
