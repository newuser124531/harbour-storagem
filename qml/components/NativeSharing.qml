import QtQuick 2.0
import Sailfish.Share 1.0

Item {
    id: bridge
    property var hostWindow

    ShareProvider {
        method: "upload"
        registerName: false
        onTriggered: {
            var items = []
            for (var i = 0; i < resources.length && items.length < 8; ++i) {
                var resource = resources[i]
                if (resource.type === ShareResource.FilePathType)
                    items.push({"path": resource.filePath})
                else if (resource.type === ShareResource.StringDataType)
                    items.push({"name": resource.name, "text": resource.data})
            }
            liveAccount.receiveSharedItems(items)
            if (bridge.hostWindow) bridge.hostWindow.activate()
        }
    }

    ShareAction { id: fileShare }
    ShareAction { id: linkShare }

    Connections {
        target: liveAccount
        onShareLocalFile: {
            fileShare.resources = [path]
            fileShare.trigger()
        }
    }

    function shareLink(link) {
        linkShare.mimeType = "text/plain"
        linkShare.resources = [{"name": "MEGA link", "data": link}]
        linkShare.trigger()
    }
}
