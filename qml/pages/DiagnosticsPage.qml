import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium
            PageHeader { title: qsTr("DriveFish for MEGA") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Hardened SDK and lock observation")
                color: app.accent
                font.pixelSize: Theme.fontSizeMedium
                wrapMode: Text.WordWrap
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("No account access in this build. Test SDK initialisation, an unauthenticated public SDK request, and encrypted storage.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            SectionHeader { text: qsTr("Secure storage") }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Discover storage plugins")
                enabled: !diagnostics.busy
                onClicked: diagnostics.inspectSecrets()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: diagnostics.nextAction
                enabled: diagnostics.canAdvance
                onClicked: diagnostics.testStorage()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Keep the phone unlocked. Discover plugins, then create, store, read and remove the public fixture using separate taps. Enter any device code only in the system dialogue. If a request fails or stalls, follow the recovery report; do not retry repeatedly.")
                font.pixelSize: Theme.fontSizeSmall
                color: app.muted
                wrapMode: Text.WordWrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Observe device lock")
                enabled: diagnostics.canProbeLock
                onClicked: diagnostics.armLockProbe()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Optional after storing, before reading: start the independent lock observer, tap Observe device lock, then lock when ARMED. No system prompt should be requested by this read. Unlock only when the observer finishes.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("4. Remove test collection")
                enabled: diagnostics.canCleanup
                onClicked: diagnostics.removeTestCollection()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Stop after current request")
                enabled: diagnostics.canStop
                visible: diagnostics.canStop
                onClicked: diagnostics.stopSequence()
            }
            SectionHeader { text: qsTr("Native MEGA SDK") }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Run authentication self-test")
                enabled: !diagnostics.busy
                onClicked: diagnostics.testNativeSdk()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Runs the offline SDK helper in a separate process. No credentials, account files or network commands.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Initialise SDK")
                enabled: !diagnostics.busy
                onClicked: diagnostics.initialiseNativeSdk()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Test SDK public request")
                enabled: !diagnostics.busy
                onClicked: diagnostics.testSdkPublicRequest()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: qsTr("Initialisation creates and destroys a logged-out SDK instance. The public request asks MEGA for general service flags using the SDK itself. No account, password or session is used. The SDK uses an explicit temporary cache on tmpfs.")
                color: app.muted
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSizeSmall
            }
            SectionHeader { text: qsTr("Connectivity") }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Check MEGA API endpoint")
                enabled: !diagnostics.busy
                onClicked: diagnostics.checkConnectivity()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Check Sailfish website")
                enabled: !diagnostics.busy
                onClicked: diagnostics.checkControlConnectivity()
            }
            SectionHeader { text: qsTr("Diagnostic report") }
            Row {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                spacing: Theme.paddingMedium
                BusyIndicator {
                    id: indicator
                    running: diagnostics.busy && !diagnostics.requestTimedOut
                    size: BusyIndicatorSize.Small
                    visible: running
                }
                Label {
                    width: parent.width - (indicator.visible ? indicator.width + parent.spacing : 0)
                    text: diagnostics.status
                    wrapMode: Text.WordWrap
                    color: app.accent
                    font.pixelSize: Theme.fontSizeSmall
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Copy diagnostic report")
                onClicked: diagnostics.copyReport()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                text: diagnostics.report
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                font.pixelSize: Theme.fontSizeExtraSmall
                color: app.muted
            }
        }
    }
}
