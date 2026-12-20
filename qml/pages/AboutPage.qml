import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

WorkspacePage {
    id: page
    resumeSource: Qt.resolvedUrl("AboutPage.qml")
    readonly property var build: liveAccount.aboutInfo
    property bool copied: false

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: page.tabBottomInset }
        contentHeight: content.height + Theme.paddingLarge
        clip: true

        Column {
            id: content
            width: parent.width

            WorkspaceHeading { title: qsTranslate("SettingsPage", "About"); backButton: true }

            Column {
                x: app.workspaceMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingSmall

                Label {
                    width: parent.width
                    text: qsTranslate("SettingsPage", "DriveFish for MEGA %1").arg(Qt.application.version)
                    font.pixelSize: app.fileTitleSize
                    color: app.ink
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    visible: page.build.packageVersion !== ""
                    text: page.build.packageVersion
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    text: [page.build.system, page.build.architecture, "Qt " + page.build.qt].join(" · ")
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    text: qsTranslate("SettingsPage", "Private development candidate")
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
                    wrapMode: Text.Wrap
                }
            }

            Item { width: parent.width; height: Theme.paddingLarge }

            HubRow {
                kind: "copy"
                title: qsTranslate("SettingsPage", "Copy diagnostic report")
                detail: page.copied ? qsTr("Diagnostic report copied") : ""
                arrow: false
                onClicked: page.copied = liveAccount.copySupportReport()
            }
            HubRow {
                kind: "settings"
                title: qsTranslate("SettingsPage", "Advanced diagnostics")
                enabled: liveAccount.idle && !liveAccount.storageBusy
                onClicked: pageStack.push(Qt.resolvedUrl("DiagnosticsPage.qml"))
            }
        }
        VerticalScrollDecorator {}
    }
}
