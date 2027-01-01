import QtQuick 2.0

// Deliberately independent of Silica and the cloud workspace.
Rectangle {
    width: 480
    height: 800
    color: "#202225"
    Text {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 32 }
        text: qsTr("Newuser Storage M could not start.\n\nClose and reopen the app.")
        color: "#ffffff"
        font.pixelSize: 24
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
    }
}
