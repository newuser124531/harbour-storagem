import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    SilicaListView {
        anchors { fill: parent; bottomMargin: app.bottomSafeInset }
        model: uiPrefs.languages
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("Language") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Close and reopen Newuser Storage M to apply a new language.")
                color: app.muted
                wrapMode: Text.Wrap
            }
            HubRow {
                kind: uiPrefs.language === "" ? "check" : "settings"
                title: qsTr("Follow Sailfish language")
                arrow: false
                onClicked: uiPrefs.language = ""
            }
        }
        delegate: HubRow {
            kind: uiPrefs.language === modelData.code ? "check" : "settings"
            title: modelData.name
            tint: uiPrefs.activeLanguage === modelData.code ? app.accent : app.muted
            arrow: false
            onClicked: uiPrefs.language = modelData.code
        }
        VerticalScrollDecorator {}
    }
}
