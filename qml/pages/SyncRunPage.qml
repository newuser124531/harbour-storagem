import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var items: []
    property string runTime
    property var activity
    Connections {
        target: liveAccount
        onChanged: if (!liveAccount.offlineReady) { page.items = []; page.runTime = "" }
    }
    SilicaListView {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        model: page.items
        header: PageHeader {
            title: qsTr("Sync activity")
            description: page.runTime ? Qt.formatDateTime(new Date(page.runTime), Qt.DefaultLocaleShortDate) : ""
        }
        delegate: DetailItem {
            label: page.activity(modelData.result)
            value: modelData.path
        }
        ViewPlaceholder { enabled: page.items.length === 0; text: qsTr("No file outcomes were recorded.") }
        VerticalScrollDecorator {}
    }
}
