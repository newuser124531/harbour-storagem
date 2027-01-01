import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Item {
    id: surface
    property url documentUrl
    property string kind
    property bool closed: false
    readonly property var player: playback.item
    readonly property bool failed: !closed && (playback.status === Loader.Error || (player ? player.failed : false))
    readonly property bool playing: player ? player.playing : false
    readonly property bool loading: player ? player.loading : false

    function close() {
        if (player && player.close) player.close()
        closed = true
    }

    function elapsed(ms) {
        var seconds = Math.floor(ms / 1000)
        return Math.floor(seconds / 60) + ":" + ("0" + seconds % 60).slice(-2)
    }

    Loader {
        id: playback
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: controls.top }
        active: !surface.closed
        source: Qt.resolvedUrl(liveAccount.storeBuild ? "QtPlayback.qml" : "IsolatedPlayback.qml")
        onLoaded: {
            item.video = Qt.binding(function() { return surface.kind === "video" })
            item.source = Qt.binding(function() { return surface.documentUrl })
        }
    }
    Column {
        id: controls
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.paddingMedium }
        Slider {
            id: seekControl
            width: parent.width
            minimumValue: 0
            maximumValue: player ? Math.max(1, player.duration) : 1
            stepSize: 1
            enabled: !!player && player.seekable && !surface.loading
            valueText: qsTr("%1 / %2").arg(surface.elapsed(sliderValue))
                           .arg(surface.elapsed(player ? player.duration : 0))
            onDownChanged: if (!down && enabled) player.seek(Math.round(sliderValue))
            Connections {
                target: surface.player
                onPositionChanged: if (!seekControl.down) seekControl.value = surface.player.position
            }
        }
        Label {
            width: parent.width
            visible: surface.loading
            text: qsTr("Loading media…")
            horizontalAlignment: Text.AlignHCenter
            color: app.muted
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingSmall
            HeaderAction {
                kind: "back"
                description: qsTr("Back 15 seconds")
                enabled: !!player && player.seekable && !surface.loading
                onClicked: player.seek(Math.max(0, player.position - 15000))
            }
            ActionControl {
                width: Math.max(app.controlSize, Math.min(Theme.itemSizeLarge * 2,
                           controls.width - 2 * app.controlSize - 2 * parent.spacing))
                text: surface.playing ? qsTr("Pause") : qsTr("Play")
                primary: true
                enabled: !!player && !surface.loading
                kind: surface.playing ? "media-pause" : "media-play"
                onClicked: if (surface.playing) player.pause(); else player.play()
            }
            HeaderAction {
                kind: "next"
                description: qsTr("Forward 15 seconds")
                enabled: !!player && player.seekable && !surface.loading
                onClicked: player.seek(Math.min(player.duration, player.position + 15000))
            }
        }
    }
}
