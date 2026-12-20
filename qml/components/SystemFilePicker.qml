import Sailfish.Pickers 1.0

FilePickerPage {
    property var pickedFileCallback
    onSelectedContentPropertiesChanged: {
        if (!selectedContentProperties || !pickedFileCallback) return
        var path = selectedContentProperties.filePath || selectedContentProperties.url
        if (path) pickedFileCallback(path.toString())
    }
}
