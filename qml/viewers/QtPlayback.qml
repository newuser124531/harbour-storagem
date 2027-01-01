import QtQuick 2.0
import QtMultimedia 5.6

Item {
    id: playback
    property alias source: media.source
    property bool video
    readonly property bool failed: media.error !== MediaPlayer.NoError || media.status === MediaPlayer.InvalidMedia
    readonly property bool playing: media.playbackState === MediaPlayer.PlayingState
    readonly property bool loading: media.status === MediaPlayer.Loading || media.status === MediaPlayer.Buffering
    readonly property alias seekable: media.seekable
    readonly property alias position: media.position
    readonly property alias duration: media.duration

    function play() { media.play() }
    function pause() { media.pause() }
    function seek(positionMs) { media.seek(positionMs) }

    MediaPlayer { id: media }
    VideoOutput {
        anchors.fill: parent
        source: playback.video ? media : null
    }
    Component.onDestruction: media.stop()
}
