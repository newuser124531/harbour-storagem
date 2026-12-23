import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    readonly property var build: liveAccount.aboutInfo
    property bool copied: false

    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }

    SilicaFlickable {
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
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
                    text: qsTranslate("SettingsPage", "DriveFish M %1").arg(Qt.application.version)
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
                    text: "An unofficial Sailfish OS client for MEGA cloud storage."
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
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
                    text: "Developed independently, without endorsement by MEGA. Use of MEGA is subject to its Terms of Service."
                    font.pixelSize: app.fileMetaSize
                    color: app.muted
                    wrapMode: Text.Wrap
                }
            }

            Item { width: parent.width; height: Theme.paddingLarge }

            HubRow {
                kind: "link"
                title: page.build.sdkVersion ? "MEGA SDK " + page.build.sdkVersion : "MEGA SDK"
                detail: "BSD-2-Clause · Copyright © 2013, Mega Limited"
                onClicked: Qt.openUrlExternally("https://github.com/meganz/sdk/blob/master/LICENSE")
            }
            HubRow {
                kind: "link"
                title: "MEGA Terms of Service"
                onClicked: Qt.openUrlExternally("https://mega.io/terms")
            }
            HubRow {
                kind: "copy"
                title: qsTranslate("SettingsPage", "Copy diagnostic report")
                detail: page.copied ? qsTr("Diagnostic report copied") : ""
                arrow: false
                onClicked: page.copied = liveAccount.copySupportReport()
            }
        }
        VerticalScrollDecorator {}
    }
}
