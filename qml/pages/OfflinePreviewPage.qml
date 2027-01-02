import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"
import "../SourcePreview.js" as SourcePreview

Page {
    id: page
    property url imageUrl
    property string fileText
    property string fileName
    objectName: "filePreviewPage"
    property string copyId
    property string itemId
    property int previewTicket
    property string requestedPhoto
    property var photoEdit: ({})
    property bool editFailed
    readonly property bool offline: copyId !== ""

    function openWith() {
        if (!previewTicket || !itemId) return
        if (offline) liveAccount.openWithOffline(copyId, itemId)
        else liveAccount.openWithCloud(itemId)
    }
    readonly property bool animated: /\.gif$/i.test(imageUrl.toString())
    readonly property var photos: photo ? (offline ? liveAccount.offlineFiles(copyId) : liveAccount.browserEntries)
        .filter(function(entry) { return liveAccount.canPreviewImage(entry) }) : []
    readonly property int photoIndex: photos.map(function(entry) { return entry.id }).indexOf(itemId)

    function showPhoto(image, name, id, ticket) {
        previewTicket = ticket
        imageUrl = image
        fileName = name
        itemId = id
        requestedPhoto = ""
        editFailed = false
        zoom = 1
        viewer.contentX = 0
        viewer.contentY = 0
        photoEdit = liveAccount.previewEditInfo(ticket)
    }

    function stepPhoto(step) {
        var next = photoIndex + step
        if (liveAccount.busy || photoIndex < 0 || next < 0 || next >= photos.length)
            return
        requestedPhoto = photos[next].id
        if (offline) {
            if (!liveAccount.previewOffline(copyId, requestedPhoto)) requestedPhoto = ""
        } else liveAccount.previewNextPhoto(requestedPhoto, previewTicket)
    }
    readonly property bool photo: imageUrl.toString() !== ""
    readonly property bool canEditPhoto: !!photoEdit.photo &&
                                         photoEdit.photo.toString() !== ""
    readonly property string sourceLanguage: photo ? "" : SourcePreview.languageFor(fileName)
    readonly property bool sourceCode: sourceLanguage !== "" && sourceLanguage !== "markdown"
    readonly property bool invalidJson: !photo && fileText !== "" && SourcePreview.invalidJson(fileName, fileText)
    property real zoom: 1

    function scalePhoto(value, anchorX, anchorY, centerX, centerY) {
        zoom = Math.max(1, Math.min(4, value))
        viewer.contentX = Math.max(0, Math.min(viewer.contentWidth - viewer.width,
                                             anchorX * zoom - centerX))
        viewer.contentY = Math.max(0, Math.min(viewer.contentHeight - viewer.height,
                                             anchorY * zoom - centerY))
    }

    function closePreview() {
        var ticket = previewTicket
        previewTicket = 0
        photoEdit = ({})
        imageUrl = ""
        fileText = ""
        fileName = ""
        requestedPhoto = ""
        liveAccount.releasePreview(ticket)
    }

    Component.onCompleted: if (photo) photoEdit = liveAccount.previewEditInfo(previewTicket)
    onStatusChanged: if (status === PageStatus.Deactivating && !photo) closePreview()
    Component.onDestruction: if (previewTicket) closePreview()
    Connections {
        target: liveAccount
        onChanged: if (!(page.offline ? liveAccount.offlineReady : liveAccount.active)) page.closePreview()
        onPreviewCleared: page.closePreview()
    }

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        id: photoPane
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        visible: page.photo
        contentHeight: height
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.DragOverBounds
        PreviewFileMenu {
            copyId: page.copyId
            itemId: page.itemId
            previewReady: page.previewTicket !== 0 && page.itemId !== ""
            onOpenWithRequested: page.openWith()
        }
        contentWidth: width
        Column {
            id: photoHeader
            width: parent.width
            PageHeader { title: qsTr("Photo") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: page.fileName
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.pixelSize: app.fileTitleSize
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: page.editFailed
                text: qsTranslate("LiveAccount", "Could not prepare the edited file.")
                wrapMode: Text.Wrap
                color: Theme.secondaryColor
            }
        }
        Item {
            id: photoArea
            anchors {
                left: parent.left; right: parent.right; top: photoHeader.bottom
                bottom: photoTools.visible ? photoTools.top : parent.bottom
                margins: Theme.paddingMedium
            }
        }
        Loader {
            id: gallery
            anchors.fill: photoArea
            active: page.photo && !page.animated && !liveAccount.storeBuild
            source: Qt.resolvedUrl("../viewers/GalleryViewport.qml")
            visible: status === Loader.Ready && !!item && !item.error
            onLoaded: {
                item.source = Qt.binding(function() { return page.imageUrl })
                item.active = Qt.binding(function() { return page.status === PageStatus.Active })
            }
        }
        PinchArea {
            anchors.fill: photoArea
            visible: !gallery.visible
            enabled: visible
            property real startZoom
            property point startAnchor
            onPinchStarted: {
                startZoom = page.zoom
                startAnchor = Qt.point((viewer.contentX + pinch.center.x) / startZoom,
                                       (viewer.contentY + pinch.center.y) / startZoom)
            }
            onPinchUpdated: page.scalePhoto(startZoom * pinch.scale, startAnchor.x, startAnchor.y,
                                            pinch.center.x, pinch.center.y)
            Flickable {
                id: viewer
                anchors.fill: parent
                contentWidth: width * page.zoom
                contentHeight: height * page.zoom
                interactive: page.zoom > 1
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                Item {
                    width: viewer.contentWidth
                    height: viewer.contentHeight
                    Image {
                        anchors.fill: parent
                        visible: !page.animated
                        source: visible ? page.imageUrl : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                    }
                    AnimatedImage {
                        anchors.fill: parent
                        visible: page.animated
                        source: visible ? page.imageUrl : ""
                        playing: visible && page.status === PageStatus.Active
                        fillMode: Image.PreserveAspectFit
                        cache: false
                    }
                    MouseArea {
                        anchors.fill: parent
                        property point pressed
                        onPressed: pressed = Qt.point(mouse.x, mouse.y)
                        onReleased: {
                            var dx = mouse.x - pressed.x
                            var dy = mouse.y - pressed.y
                            if (page.zoom === 1 && Math.abs(dx) > Theme.itemSizeSmall && Math.abs(dx) > Math.abs(dy))
                                page.stepPhoto(dx < 0 ? 1 : -1)
                        }
                        onDoubleClicked: page.scalePhoto(page.zoom === 1 ? 2 : 1,
                            mouse.x / page.zoom, mouse.y / page.zoom,
                            mouse.x - viewer.contentX, mouse.y - viewer.contentY)
                    }
                }
            }
        }
        Item {
            id: photoTools
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: app.controlSize
            visible: page.photos.length > 1 || page.canEditPhoto
            Row {
                anchors.centerIn: parent
                spacing: Theme.paddingLarge
                visible: page.photos.length > 1
                HeaderAction {
                    kind: "back"
                    description: qsTr("Previous")
                    enabled: !liveAccount.busy && page.photoIndex > 0
                    opacity: enabled ? 1 : 0.4
                    onClicked: page.stepPhoto(-1)
                }
                HeaderAction {
                    kind: "next"
                    description: qsTr("Next")
                    enabled: !liveAccount.busy && page.photoIndex >= 0 && page.photoIndex + 1 < page.photos.length
                    opacity: enabled ? 1 : 0.4
                    onClicked: page.stepPhoto(1)
                }
            }
            HeaderAction {
                anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin; verticalCenter: parent.verticalCenter }
                kind: "edit"
                description: qsTranslate("SaveEditDialog", "Save edited copy")
                visible: page.canEditPhoto
                enabled: !liveAccount.busy && !pageStack.busy
                onClicked: page.editFailed = !app.editPhoto(page, page.previewTicket)
            }
        }
    }
    Item {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        id: textPane
        visible: !page.photo
        property real textZoom: 1

        function resizeText(value) {
            var limit = Math.max(0, textView.contentHeight - textView.height)
            var position = limit ? textView.contentY / limit : 0
            textZoom = Math.max(0.75, Math.min(3, value))
            textView.contentY = position * Math.max(0, textView.contentHeight - textView.height)
        }

        PinchArea {
            anchors.fill: parent
            property real startZoom
            onPinchStarted: startZoom = textPane.textZoom
            onPinchUpdated: textPane.resizeText(startZoom * pinch.scale)
            onPinchFinished: textView.returnToBounds()
            SilicaFlickable {
                id: textView
                anchors.fill: parent
                clip: true
                contentHeight: content.height + Theme.paddingLarge
                contentWidth: Math.max(width, editor.contentWidth + 2 * Theme.horizontalPageMargin)
                boundsBehavior: Flickable.DragOverBounds
                flickableDirection: page.sourceCode ? Flickable.HorizontalAndVerticalFlick : Flickable.AutoFlickDirection
                PreviewFileMenu {
                    copyId: page.copyId
                    itemId: page.itemId
                    previewReady: page.previewTicket !== 0 && page.itemId !== ""
                    onOpenWithRequested: page.openWith()
                }
                Column {
                    id: content
                    width: textView.width
                    spacing: Theme.paddingMedium
                    PageHeader { title: qsTr("Text preview") }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        text: page.fileName
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        font.pixelSize: app.fileTitleSize
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        text: qsTr("Invalid JSON")
                        visible: page.invalidJson
                        color: palette.errorColor
                        wrapMode: Text.Wrap
                    }
                    TextEdit {
                        id: editor
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2*x
                        height: Math.ceil(contentHeight)
                        readOnly: true
                        text: page.sourceLanguage === "markdown" ? SourcePreview.renderMarkdown(page.fileText) :
                              !page.sourceCode ? page.fileText : SourcePreview.highlight(page.fileText,
                            page.sourceLanguage, {
                                keyword: app.dark ? "#8bc5ec" : "#155890",
                                string: app.dark ? "#b9db9e" : "#35612e",
                                number: app.dark ? "#f1ca8b" : "#8e4e16",
                                comment: "#" + app.muted.toString().slice(-6)
                            })
                        textFormat: page.sourceLanguage === "" ? TextEdit.PlainText : TextEdit.RichText
                        color: app.ink
                        font.family: page.sourceCode ? "monospace" : Theme.fontFamily
                        font.pixelSize: Math.round((page.sourceCode ? app.fileMetaSize : app.fileTitleSize) *
                                                   textPane.textZoom)
                        wrapMode: page.sourceCode ? TextEdit.NoWrap : TextEdit.Wrap
                    }
                }
                VerticalScrollDecorator {}
            }
        }
    }
}
