import QtQuick 2.0
import QtMultimedia 5.6

Item {
    id: playback
    property url source
    property bool closed: false
    property bool video
    readonly property bool failed: media.error !== MediaPlayer.NoError || media.status === MediaPlayer.InvalidMedia
    readonly property bool playing: media.playbackState === MediaPlayer.PlayingState
    readonly property bool loading: media.status === MediaPlayer.Loading || media.status === MediaPlayer.Buffering
    readonly property alias seekable: media.seekable
    readonly property alias position: media.position
    readonly property alias duration: media.duration

    function play() { media.play() }
    function pause() { media.pause() }
    function seek(positionMs) { if (!closed && media.seekable) media.seek(positionMs) }
    function close() {
        if (closed) return
        media.stop()
        closed = true
    }

    MediaPlayer {
        id: media
        source: playback.closed ? "" : playback.source
    }
    VideoOutput {
        anchors.fill: parent
        source: playback.video && !playback.closed ? media : null
    }
    Component.onDestruction: close()
}
