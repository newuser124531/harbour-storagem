import QtQuick 2.0

Item {
    id: glyph
    property string kind: "document"
    property color ink: "white"
    width: 32
    height: width

    // Code points in the Lucide subset used by the Quick Tabs prototype.
    readonly property var codes: ({
        folder: 0xe0dc, document: 0xe0d0, pdf: 0xe0d0, sheet: 0xe0d0, archive: 0xe30c,
        image: 0xe0f9, photos: 0xe5c8, video: 0xe0d4, search: 0xe154, close: 0xe1b1,
        check: 0xe070, "circle-check": 0xe225, heart: 0xe179, trash: 0xe18d,
        plus: 0xe140, upload: 0xe19d, download: 0xe0b6, transfers: 0xe380, sync: 0xe148,
        user: 0xe46c, people: 0xe1a3, storage: 0xe0f0, copy: 0xe0a2, move: 0xe124,
        edit: 0xe1f8, settings: 0xe157, back: 0xe072, next: 0xe073, more: 0xe0bb,
        menu: 0xe118, history: 0xe1f4, select: 0xe1cf, grid: 0xe503, list: 0xe10b,
        sort: 0xe04a, info: 0xe0fe, link: 0xe107, "media-pause": 0xe131,
        "media-play": 0xe13f, appearance: 0xe1dc, cloud: 0xe08c
    })
    readonly property var nativeIcons: ({
        folder: "file-folder", document: "file-document", pdf: "file-pdf", sheet: "file-spreadsheet",
        archive: "file-compressed", image: "file-image", photos: "image", video: "file-video",
        audio: "file-audio", search: "search", close: "close",
        heart: "favorite", trash: "delete", plus: "add", upload: "cloud-upload",
        download: "cloud-download", transfers: "transfer", sync: "refresh", user: "person",
        people: "users", copy: "clipboard", edit: "edit", settings: "setting",
        back: "left", next: "right", history: "history", info: "about", link: "link",
        "media-pause": "pause", "media-play": "play", appearance: "ambience"
    })
    readonly property bool mirrored: (kind === "back" || kind === "next") &&
                                     Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool useFont: !nativeIcon.visible && !!codes[kind] && app.iconFamily !== ""

    Image {
        id: nativeIcon
        anchors.fill: parent
        source: !app.outlineIcons && glyph.nativeIcons[glyph.kind] ?
                "image://theme/icon-m-" + glyph.nativeIcons[glyph.kind] + "?" + glyph.ink : ""
        fillMode: Image.PreserveAspectFit
        visible: status === Image.Ready
        mirror: glyph.mirrored
    }

    Text {
        anchors.fill: parent
        visible: glyph.useFont
        text: glyph.useFont ? String.fromCharCode(glyph.codes[glyph.kind]) : ""
        font.family: app.iconFamily
        font.pixelSize: Math.max(1, Math.floor(Math.min(width, height)))
        color: glyph.ink
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        transform: Scale {
            origin.x: glyph.width / 2
            xScale: glyph.mirrored ? -1 : 1
        }
    }

    Loader {
        anchors.fill: parent
        active: !nativeIcon.visible && !glyph.useFont
        transform: Scale {
            origin.x: glyph.width / 2
            xScale: glyph.mirrored ? -1 : 1
        }
        sourceComponent: FallbackGlyph { kind: glyph.kind; ink: glyph.ink }
    }
}
