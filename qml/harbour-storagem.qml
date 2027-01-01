import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "components" as Components
import "layout.js" as Layout

ApplicationWindow {
    id: app
    property Item embeddedDocument
    property Item embeddedDocumentReturnPage
    property int embeddedDocumentTicket
    property bool annotatedPdf

    function editPhoto(origin, ticket) {
        if (photoEditor.active || pageStack.busy) return false
        var edit = liveAccount.previewEditInfo(ticket)
        if (!edit.photo || edit.photo.toString() === "") return false
        var target = liveAccount.preparePreviewEdit(ticket)
        if (target.toString() === "") return false
        photoEditor.origin = origin
        photoEditor.ticket = ticket
        photoEditor.original = edit.photo
        photoEditor.output = target
        photoEditor.cancelled = false
        photoEditor.active = true
        return true
    }

    function cancelPhotoEdit() {
        if (!photoEditor.active) return
        photoEditor.cancelled = true
        if (photoEditor.origin && photoEditor.item && pageStack.currentPage === photoEditor.item)
            pageStack.pop(photoEditor.origin, PageStackAction.Immediate)
        // The native editor finishes its worker before the loader is destroyed.
        if (!photoEditor.item || !photoEditor.item.editInProgress) photoEditFinished.start()
    }

    Loader {
        id: photoEditor
        active: false
        property Item origin
        property int ticket
        property url original
        property url output
        property bool cancelled
        source: Qt.resolvedUrl(liveAccount.storeBuild ? "viewers/PhotoEditor.qml" : "viewers/GalleryPhotoEditor.qml")
        onLoaded: {
            item.source = original
            item.target = output
            if (liveAccount.storeBuild) item.ticket = ticket
            item.finished.connect(function() { photoEditFinished.start() })
            pageStack.push(item)
        }
        onStatusChanged: if (status === Loader.Error) photoEditFinished.start()
    }
    Timer {
        id: photoEditFinished
        interval: 0
        onTriggered: {
            var origin = photoEditor.origin
            var ticket = photoEditor.ticket
            var cancelled = photoEditor.cancelled
            var completed = photoEditor.item && photoEditor.item.editSuccessful
            var failed = photoEditor.status === Loader.Error
            if (origin && photoEditor.item && pageStack.currentPage === photoEditor.item)
                pageStack.pop(origin, PageStackAction.Immediate)
            photoEditor.active = false
            photoEditor.origin = null
            photoEditor.original = ""
            photoEditor.output = ""
            if (!cancelled && completed && origin && pageStack.currentPage === origin &&
                    liveAccount.previewEditReady(ticket)) {
                pageStack.push(Qt.resolvedUrl("pages/PreviewEditPage.qml"), {
                    previewTicket: ticket, returnPage: origin, savedReturnPage: pageStack.previousPage(origin)
                })
            } else {
                if (!cancelled && origin && (failed || completed)) origin.editFailed = true
                liveAccount.discardPreviewEdit(ticket)
            }
        }
    }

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
                    if (document.document && document.document.autoSavePath !== undefined)
                        document.document.autoSavePath = ""
                    embeddedDocumentReturnPage = returnPage
                    embeddedDocument = document
                    embeddedDocumentTicket = ticket
                    annotatedPdf = false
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
        embeddedDocumentTicket = 0
        annotatedPdf = false
        if (!document) return
        document.visible = false
        if (returnPage && pageStack.find(function(page) { return page === document })) {
            pageStack.completeAnimation()
            pageStack.pop(returnPage, PageStackAction.Immediate)
        }
    }
    function saveAnnotatedPdf() {
        var page = embeddedDocument
        var pdf = page ? page.document : null
        var returnPage = embeddedDocumentReturnPage
        var ticket = embeddedDocumentTicket
        if (!pdf || !pdf.modified || !returnPage || pageStack.busy || pageStack.currentPage !== page) return
        var target = liveAccount.preparePreviewEdit(ticket)
        if (target.toString() === "") return
        pdf.autoSavePath = target.toString()
        // The installed viewer writes its annotations when its PDF renderer closes.
        closeEmbeddedDocument()
        pageStack.push(Qt.resolvedUrl("pages/PreviewEditPage.qml"), {
            previewTicket: ticket, awaitingPdf: true, returnPage: returnPage, savedReturnPage: returnPage
        }, PageStackAction.Immediate)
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

    property string pendingCoverAction: ""
    function openCoverAction(action) {
        pendingCoverAction = action
        app.activate()
    }
    Timer {
        interval: 0
        // Cover taps arrive before the app becomes active or the session is unlocked.
        running: app.pendingCoverAction !== "" && liveAccount.active && !liveAccount.busy &&
                 !pageStack.busy && !!pageStack.currentPage &&
                 (app.pendingCoverAction !== "upload" ||
                  (liveAccount.cloudDriveRoot !== "" && liveAccount.sharedFileCount === 0))
        onTriggered: {
            var action = app.pendingCoverAction
            app.pendingCoverAction = ""
            if (action === "upload") {
                pageStack.push(Qt.resolvedUrl("pages/UploadDialog.qml"),
                               {initialFolder: liveAccount.cloudDriveRoot})
            } else {
                pageStack.push(Qt.resolvedUrl("pages/CloudBrowserPage.qml"), {
                    view: "SEARCH", title: qsTranslate("CloudWorkspace", "Search"), focusSearchOnOpen: true
                })
            }
        }
    }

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
        onPreviewCleared: {
            app.cancelPhotoEdit()
            app.closeEmbeddedDocument()
        }
    }
    Connections {
        target: app.embeddedDocument ? app.embeddedDocument.document : null
        ignoreUnknownSignals: true
        onPageModified: app.annotatedPdf = true
    }
    Components.HeaderAction {
        anchors { left: parent.left; top: parent.top; leftMargin: Theme.paddingMedium
                  topMargin: app.topSafeInset + Theme.paddingMedium }
        z: 20
        kind: "upload"
        description: qsTranslate("SaveEditDialog", "Save edited copy")
        visible: app.annotatedPdf && !!app.embeddedDocument && pageStack.currentPage === app.embeddedDocument
        enabled: !liveAccount.busy && !pageStack.busy
        onClicked: app.saveAnnotatedPdf()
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
