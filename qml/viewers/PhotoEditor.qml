import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Dialog {
    id: editor
    property url source
    property url target
    property int ticket
    property int turns
    property rect crop: Qt.rect(0, 0, 1, 1)
    property point start
    property bool editInProgress
    property bool editSuccessful
    signal finished

    canAccept: photo.status === Image.Ready && !editInProgress &&
               (turns !== 0 || crop.width < 1 || crop.height < 1 || light.value !== 0 || contrast.value !== 0)
    onAccepted: {
        editInProgress = liveAccount.renderPhotoEdit(ticket, crop, turns, light.value, contrast.value)
        if (!editInProgress) finished()
    }
    onRejected: finished()
    Connections {
        target: liveAccount
        onPhotoEditRendered: {
            if (editor.ticket !== ticket) return
            editor.editSuccessful = ok
            editor.editInProgress = false
            editor.finished()
        }
    }

    DialogHeader { id: header; title: qsTr("Edit photo") }
    Item {
        id: stage
        anchors { top: header.bottom; bottom: tools.top; left: parent.left; right: parent.right }
        clip: true
        Item {
            anchors.centerIn: parent
            width: editor.turns % 2 ? parent.height : parent.width
            height: editor.turns % 2 ? parent.width : parent.height
            rotation: editor.turns * 90
            Image {
                id: photo
                anchors.fill: parent
                source: editor.source
                asynchronous: true
                autoTransform: true
                cache: false
                fillMode: Image.PreserveAspectFit
                sourceSize.width: 1200
                sourceSize.height: 1200
            }
            ShaderEffect {
                anchors.centerIn: parent
                property variant image: ShaderEffectSource { sourceItem: photo; hideSource: true }
                property real lightLevel: light.value / 255
                property real contrastLevel: 1 + contrast.value / 100
                // The texture includes the letterbox. Render it through a surface of the same size.
                width: parent.width
                height: parent.height
                fragmentShader: "
                    varying highp vec2 qt_TexCoord0;
                    uniform sampler2D image;
                    uniform lowp float qt_Opacity;
                    uniform highp float lightLevel;
                    uniform highp float contrastLevel;
                    void main() {
                        lowp vec4 p = texture2D(image, qt_TexCoord0);
                        lowp vec3 c = (p.rgb - 0.502 * p.a) * contrastLevel + (0.502 + lightLevel) * p.a;
                        gl_FragColor = vec4(clamp(c, 0.0, p.a), p.a) * qt_Opacity;
                    }"
            }
        }
        MouseArea {
            id: imageBounds
            anchors.centerIn: parent
            width: editor.turns % 2 ? photo.paintedHeight : photo.paintedWidth
            height: editor.turns % 2 ? photo.paintedWidth : photo.paintedHeight
            enabled: photo.status === Image.Ready && !editor.editInProgress
            function pointAt(x, y) {
                return Qt.point(Math.max(0, Math.min(1, x / width)), Math.max(0, Math.min(1, y / height)))
            }
            onPressed: editor.start = pointAt(mouse.x, mouse.y)
            onReleased: {
                var end = pointAt(mouse.x, mouse.y)
                var w = Math.abs(end.x - editor.start.x)
                var h = Math.abs(end.y - editor.start.y)
                if (w >= 0.01 && h >= 0.01)
                    editor.crop = Qt.rect(Math.min(editor.start.x, end.x), Math.min(editor.start.y, end.y), w, h)
            }
            Rectangle {
                x: editor.crop.x * parent.width
                y: editor.crop.y * parent.height
                width: editor.crop.width * parent.width
                height: editor.crop.height * parent.height
                visible: editor.crop.width < 1 || editor.crop.height < 1
                color: "transparent"
                border.width: 2
                border.color: Theme.highlightColor
            }
        }
    }
    Column {
        id: tools
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; bottomMargin: app.bottomSafeInset }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingSmall
            ActionControl {
                text: qsTr("Rotate")
                onClicked: {
                    editor.turns = (editor.turns + 1) % 4
                    editor.crop = Qt.rect(0, 0, 1, 1)
                }
            }
            ActionControl {
                text: qsTr("Reset crop")
                onClicked: editor.crop = Qt.rect(0, 0, 1, 1)
            }
        }
        Slider {
            id: light
            width: parent.width
            label: qsTr("Brightness")
            minimumValue: -100
            maximumValue: 100
            stepSize: 1
            value: 0
        }
        Slider {
            id: contrast
            width: parent.width
            label: qsTr("Contrast")
            minimumValue: -100
            maximumValue: 100
            stepSize: 1
            value: 0
        }
    }
}
