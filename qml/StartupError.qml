import QtQuick 2.0

// Deliberately independent of Silica and the cloud workspace.
Rectangle {
    width: 480
    height: 800
    color: "#202225"
    Text {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 32 }
        text: qsTr("DriveFish could not load its interface.\n\nClose the app and update to the latest release.\n\nError: QML_STARTUP")
        color: "#ffffff"
        font.pixelSize: 24
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }
}
