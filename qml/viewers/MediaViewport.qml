import QtQuick 2.0
import DriveFish.Media 1.0
import Sailfish.Silica 1.0
import "../components"

Item {
    id: surface
    property url documentUrl
    property string kind
    property bool closed: false
    readonly property bool failed: !closed && player.failed
    readonly property bool playing: player.playing
    readonly property bool loading: player.loading

    function close() {
        closed = true
    }

    function elapsed(ms) {
        var seconds = Math.floor(ms / 1000)
        return Math.floor(seconds / 60) + ":" + ("0" + seconds % 60).slice(-2)
    }

    VideoPreview {
        id: player
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: controls.top }
        video: surface.kind === "video"
        source: surface.closed ? "" : surface.documentUrl
    }
    Column {
        id: controls
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.paddingMedium }
        ProgressBar {
            width: parent.width
            maximumValue: Math.max(1, player.duration)
            value: player.position
            valueText: qsTr("%1 / %2").arg(surface.elapsed(player.position)).arg(surface.elapsed(player.duration))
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
                enabled: player.seekable && !surface.loading
                onClicked: player.seek(Math.max(0, player.position - 15000))
            }
            ActionControl {
                width: Math.max(app.controlSize, Math.min(Theme.itemSizeLarge * 2,
                           controls.width - 2 * app.controlSize - 2 * parent.spacing))
                text: surface.playing ? qsTr("Pause") : qsTr("Play")
                primary: true
                enabled: !surface.loading
                kind: surface.playing ? "media-pause" : "media-play"
                onClicked: if (surface.playing) player.pause(); else player.play()
            }
            HeaderAction {
                kind: "next"
                description: qsTr("Forward 15 seconds")
                enabled: player.seekable && !surface.loading
                onClicked: player.seek(Math.min(player.duration, player.position + 15000))
            }
        }
    }
}
