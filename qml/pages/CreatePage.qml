import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    property var browser
    Rectangle { anchors.fill:parent;color:app.canvasColor;z:-1 }
    SilicaFlickable {
        anchors.fill:parent;contentHeight:body.height+Theme.paddingLarge
        Column {
            id:body;width:parent.width
            PageHeader { title:qsTr("Add to cloud drive") }
            HubRow { kind:"folder";title:qsTr("New folder");enabled:liveAccount.canMutate;onClicked:pageStack.replace(Qt.resolvedUrl("FileActionDialog.qml"),{operation:"folder"}) }
            HubRow { kind:"upload";title:qsTr("Upload file");enabled:liveAccount.canMutate;onClicked:pageStack.replace(Qt.resolvedUrl("UploadDialog.qml")) }
        }
    }
}
