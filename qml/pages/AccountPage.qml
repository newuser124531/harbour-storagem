import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: content.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        PullDownMenu {
            MenuItem { text: qsTr("Open cloud workspace"); onClicked: pageStack.push(Qt.resolvedUrl("LiveAccountPage.qml")) }
            MenuItem { text: qsTr("Diagnostics"); onClicked: pageStack.push(Qt.resolvedUrl("DiagnosticsPage.qml")) }
        }
        Column {
            id: content
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("DriveFish for MEGA") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Cloud workspace · 0.6.0")
                color: app.accent
                font.pixelSize: Theme.fontSizeLarge
                wrapMode: Text.WordWrap
            }
            SectionHeader { text: qsTr("MEGA account") }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: qsTr("Open DriveFish")
                onClicked: pageStack.push(Qt.resolvedUrl("LiveAccountPage.qml"))
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Browse, search, organise and transfer files in your cloud drive. Disposable test accounts only; sessions are not saved.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            TextSwitch { id: showAdvanced; width: parent.width; text: qsTr("Advanced settings and diagnostics") }
            Column {
            width: parent.width; visible: showAdvanced.checked; spacing: Theme.paddingMedium
            SectionHeader { text: qsTr("Demo account") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Independent synthetic account for testing encrypted storage and session restoration.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: accountPreview.state; color: app.accent; wrapMode: Text.WordWrap }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("demo@example.invalid"); visible: accountPreview.canMfa || accountPreview.canSave || accountPreview.canResume || accountPreview.canLogout; color: app.muted; wrapMode: Text.WordWrap }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: accountPreview.busy; visible: running; size: BusyIndicatorSize.Medium }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Start demo sign-in"); visible: accountPreview.canBegin; enabled: visible; onClicked: accountPreview.begin() }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Confirm demo MFA"); visible: accountPreview.canMfa; enabled: visible; onClicked: accountPreview.mfa() }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Save demo session"); visible: accountPreview.canSave; enabled: visible; onClicked: accountPreview.save() }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Unlock demo session"); visible: accountPreview.canResume; enabled: visible; onClicked: accountPreview.resume() }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Sign out of demo"); visible: accountPreview.canLogout; enabled: visible; onClicked: accountPreview.logoutDemo() }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Remove saved demo"); visible: accountPreview.canCleanup; enabled: visible; onClicked: accountPreview.cleanup() }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                text: qsTr("Enter any device code only in the system dialogue. The worker stops before device authentication and when the app leaves the foreground. Public demo storage resumes briefly after the system dialogue closes. No real account is created or revoked.")
                font.pixelSize: Theme.fontSizeSmall
                color: app.muted
                wrapMode: Text.WordWrap
            }
            Column {
                width: parent.width
                visible: accountPreview.accountActive
                spacing: Theme.paddingSmall
                SectionHeader { text: qsTr("Demo cloud drive") }
                Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Open cloud drive"); enabled: accountPreview.canBrowse; visible: accountPreview.driveTitle === ""; onClicked: accountPreview.openDrive() }
                Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: accountPreview.driveTitle; visible: text !== ""; textFormat: Text.PlainText; color: app.accent; wrapMode: Text.WordWrap; font.pixelSize: Theme.fontSizeLarge }
                Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: accountPreview.driveRange; visible: text !== ""; color: app.muted; wrapMode: Text.WordWrap; font.pixelSize: Theme.fontSizeSmall }
                Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Parent folder"); visible: accountPreview.driveHasParent; enabled: accountPreview.canBrowse; onClicked: accountPreview.parentFolder() }
                Repeater {
                    model: accountPreview.driveEntries
                    delegate: BackgroundItem {
                        width: parent.width
                        height: Math.max(Theme.itemSizeMedium, fileInfo.height + 2*Theme.paddingSmall)
                        onClicked: { if (modelData.directory && accountPreview.canBrowse) accountPreview.openFolder(modelData.id) }
                        Column {
                            id: fileInfo
                            x: Theme.horizontalPageMargin
                            width: parent.width - 2*x
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.paddingSmall
                            Label { width: parent.width; text: modelData.name; textFormat: Text.PlainText; elide: Text.ElideRight; color: modelData.directory ? app.accent : app.ink }
                            Label { width: parent.width; text: modelData.detail; textFormat: Text.PlainText; color: app.muted; font.pixelSize: Theme.fontSizeSmall }
                        }
                    }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width - 2*Theme.horizontalPageMargin
                    spacing: Theme.paddingSmall
                    visible: accountPreview.driveHasPrevious || accountPreview.driveHasNext
                    Button { width: (parent.width-parent.spacing)/2; text: qsTr("Previous"); enabled: accountPreview.canBrowse && accountPreview.driveHasPrevious; onClicked: accountPreview.previousPage() }
                    Button { width: (parent.width-parent.spacing)/2; text: qsTr("Next"); enabled: accountPreview.canBrowse && accountPreview.driveHasNext; onClicked: accountPreview.nextPage() }
                }
                Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: qsTr("Public sample files only. No uploads, downloads or real MEGA account data."); wrapMode: Text.WordWrap; color: app.muted; font.pixelSize: Theme.fontSizeSmall }
            }
            SectionHeader { text: qsTr("Development") }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Hardened SDK tests"); onClicked: pageStack.push(Qt.resolvedUrl("DiagnosticsPage.qml")) }
            Button { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Copy account report"); onClicked: accountPreview.copyReport() }
            Label { x: Theme.horizontalPageMargin; width: parent.width - 2*x; text: accountPreview.report; textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere; font.pixelSize: Theme.fontSizeExtraSmall; color: app.muted }
            }
        }
    }
}
