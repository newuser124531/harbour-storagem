.pragma library

function appearanceScales(density, text, icons) {
    return {
        density: [0.72, 1, 1.35][density],
        text: [0.82, 1, 1.26][text],
        icons: [1, 1.45, 1.85][icons]
    };
}
// Rectangles are expressed in native portrait screen coordinates. A portrait
// inversion swaps the obstructed edges; landscape is handled by the window.
function safeInsets(portrait, inverted, height, upper, lower) {
    if (!portrait || !(height > 0)) return {top: 0, bottom: 0}
    function inset(rect, trailing) {
        if (!rect || !(rect.width > 0) || !(rect.height > 0) || !isFinite(rect.y) || !isFinite(rect.height)) return 0
        var value = trailing ? height - rect.y : rect.y + rect.height
        return Math.min(height, Math.max(0, value))
    }
    var first = inset(upper, false), last = inset(lower, true)
    return inverted ? {top: last, bottom: first} : {top: first, bottom: last}
}
function fileKind(entry) {
    if (entry.directory) return "folder"
    var n = String(entry.name || "").toLowerCase()
    if (/\.(jpg|jpeg|png|gif|webp|heic|heif|hif|avif|dng|cr2|cr3|crw|nef|nrw|arw|raf|rw2|orf|pef|srw|raw|bmp|tif|tiff|svg)$/.test(n)) return "image"
    if (/\.(mp4|mkv|webm|mov|avi|m4v|hevc|h265)$/.test(n)) return "video"
    if (/\.(mp3|flac|ogg|wav|m4a|aac|opus)$/.test(n)) return "audio"
    if (/\.(xlsx|xls|ods|csv)$/.test(n)) return "sheet"
    if (/\.pdf$/.test(n)) return "pdf"
    if (/\.(zip|gz|tar|7z|rar|bz2)$/.test(n)) return "archive"
    return "document"
}
function gridColumns(width, minimum) {
    return Math.max(2, Math.min(5, Math.floor(width / Math.max(1, minimum))))
}
function groupedEntries(entries) {
    var folders = [], files = []
    for (var i = 0; i < entries.length; ++i) {
        if (entries[i].directory) folders.push(entries[i])
        else files.push(entries[i])
    }
    return folders.concat(files)
}
function fileColor(kind) {
    if (kind === "folder") return "#d5a04b"
    if (kind === "pdf") return "#d96962"
    if (kind === "sheet") return "#56a681"
    if (kind === "image" || kind === "video") return "#7899d4"
    if (kind === "audio") return "#a18acd"
    return "#8999ad"
}

function extendSelection(selected, entries, limit) {
    var result = selected.slice(0, limit)
    for (var index = 0; index < entries.length && result.length < limit; ++index) {
        var id = entries[index].id
        if (id && result.indexOf(id) < 0) result.push(id)
    }
    return result
}
