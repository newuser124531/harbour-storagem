import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

WorkspacePage {
    id: page
    workspaceTabRoot: "drive"
    readonly property string workspaceFolderName: qsTr("Cloud drive")
    showQuickTabs: !workspaceLoader.item || !workspaceLoader.item.selecting
    property bool passwordSignIn: false
    readonly property bool showPasswordForm: (!liveAccount.hasSavedSession || passwordSignIn) &&
                                              !liveAccount.storageBusy && (liveAccount.idle || liveAccount.ready)
    objectName: "liveAccountPage"
    Rectangle { anchors.fill: parent; color: app.canvasColor; z: -1 }
    function clearFields() {
        email.text = ""; password.text = ""; mfaCode.text = ""
        if(workspaceLoader.item && !liveAccount.sessionActive) workspaceLoader.item.clearFields()
    }
    property bool hadSession: false
    onStatusChanged: if (status === PageStatus.Active && !hadSession && !passwordSignIn) liveAccount.restoreSilently()
    Connections {
        target: liveAccount
        onClearInput: page.clearFields()
        onChanged: {
            if (page.hadSession && !liveAccount.sessionActive && pageStack.currentPage !== page)
                pageStack.pop(page, PageStackAction.Immediate)
            page.hadSession = liveAccount.sessionActive
        }
    }
    // Internal dialogs do not end the session. The C++ foreground boundary
    // remains authoritative when the application is hidden or locked.
    SilicaFlickable {
        id: signIn
        anchors { fill: parent; topMargin: app.topSafeInset; bottomMargin: app.bottomSafeInset }
        visible: !liveAccount.sessionActive
        contentHeight: form.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        PullDownMenu {
            MenuItem {
                visible: page.showPasswordForm && !liveAccount.busy
                text: qsTr("Create MEGA account")
                onClicked: pageStack.push(Qt.resolvedUrl("AccountAccessPage.qml"))
            }
            MenuItem {
                visible: (page.showPasswordForm || liveAccount.idle) && !liveAccount.busy
                text: qsTr("Recover MEGA account")
                onClicked: pageStack.push(Qt.resolvedUrl("AccountAccessPage.qml"), {recovery: true})
            }
            MenuItem {
                visible: liveAccount.idle && liveAccount.hasSavedSession
                enabled: liveAccount.canForgetSaved
                text: qsTr("Remove saved sign-in")
                onClicked: pageStack.push(Qt.resolvedUrl("SessionDialog.qml"), {operation: "forget"})
            }
            MenuItem {
                text: qsTr("Settings and diagnostics")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
        }
        Column {
            id: form
            width: Math.min(signIn.width, 6 * Theme.itemSizeLarge)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingMedium
            PageHeader {
                title: liveAccount.mfa ? qsTr("Two-step verification") :
                       liveAccount.hasSavedSession && !page.passwordSignIn ? qsTr("Reconnect") : qsTr("Sign in to MEGA")
                description: qsTr("DriveFish for MEGA")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: liveAccount.sharedFileCount > 0
                text: qsTr("Sign in to upload your shared files.")
                color: app.accent
                wrapMode: Text.Wrap
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width-2*Theme.horizontalPageMargin
                visible: liveAccount.idle && liveAccount.hasSavedSession && !page.passwordSignIn
                enabled: liveAccount.canRestoreSaved && !accountPreview.busy
                text: qsTr("Retry saved sign-in"); onClicked: liveAccount.restoreSaved()
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: liveAccount.unlockingSavedSignIn
                text: qsTr("Use password instead")
                onClicked: {
                    page.passwordSignIn = true
                    liveAccount.cancelSavedUnlock()
                }
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: liveAccount.idle && liveAccount.hasSavedSession
                enabled: !liveAccount.storageBusy && !accountPreview.busy
                text: page.passwordSignIn ? qsTr("Use saved sign-in") : qsTr("Sign in with password")
                onClicked: {
                    page.passwordSignIn = !page.passwordSignIn
                    if (!page.passwordSignIn) {
                        email.text = ""
                        password.text = ""
                    }
                }
            }
            TextField {
                id: email; width: parent.width; visible: page.showPasswordForm
                label: qsTr("Email address"); placeholderText: label
                echoMode: TextInput.Normal
                inputMethodHints: Qt.ImhEmailCharactersOnly | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: password.forceActiveFocus()
            }
            TextField {
                id: password; width: parent.width; visible: page.showPasswordForm
                label: qsTr("Password"); placeholderText: label; echoMode: TextInput.Password
                inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
                EnterKey.enabled: email.text.length>0 && text.length>0
                EnterKey.onClicked: liveAccount.login(email.text,password.text,page.passwordSignIn)
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width-2*Theme.horizontalPageMargin
                visible: page.showPasswordForm; enabled: !accountPreview.busy && page.status === PageStatus.Active && email.text.length>0 && password.text.length>0
                text: qsTr("Sign in"); onClicked: liveAccount.login(email.text,password.text,page.passwordSignIn)
            }
            TextField {
                id: mfaCode; width: parent.width; visible: liveAccount.mfa
                label: qsTr("Authentication code"); placeholderText: label; echoMode: TextInput.Password
                inputMethodHints: Qt.ImhDigitsOnly | Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                EnterKey.enabled: text.length>0; EnterKey.onClicked: liveAccount.confirmMfa(text)
            }
            Button { anchors.horizontalCenter: parent.horizontalCenter; visible: liveAccount.mfa; enabled: mfaCode.text.length>0; text: qsTr("Verify"); onClicked: liveAccount.confirmMfa(mfaCode.text) }
            Label { x:Theme.horizontalPageMargin; width:parent.width-2*x; visible:liveAccount.storageMessage!==""; text:liveAccount.storageMessage; textFormat:Text.PlainText; wrapMode:Text.Wrap; color:app.muted; font.pixelSize:Theme.fontSizeSmall }
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: liveAccount.busy || liveAccount.storageBusy; visible: running; size: BusyIndicatorSize.Medium }
            Label { x: Theme.horizontalPageMargin; width: parent.width-2*x; visible: text!=="" && text!==liveAccount.storageMessage; text: liveAccount.status; textFormat: Text.PlainText; color: app.muted; font.pixelSize: Theme.fontSizeSmall; wrapMode: Text.WordWrap }
            Button { anchors.horizontalCenter: parent.horizontalCenter; visible: !liveAccount.idle && !liveAccount.unlockingSavedSignIn; text: qsTr("Cancel sign-in"); onClicked: liveAccount.cancel() }
            HubRow {
                kind: "download"
                visible: liveAccount.hasSavedSession || liveAccount.offlineReady
                title: qsTr("Offline files")
                onClicked: pageStack.push(Qt.resolvedUrl("OfflinePage.qml"))
            }
            HubRow {
                kind: "user"
                visible: liveAccount.idle && !liveAccount.storageBusy && liveAccount.savedAccounts.length > 0
                title: qsTr("MEGA accounts")
                onClicked: pageStack.push(Qt.resolvedUrl("SavedAccountsPage.qml"))
            }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width-2*x
                visible: liveAccount.idle
                text: qsTr("Private preview. Use a disposable test account.")
                color: app.muted; wrapMode: Text.WordWrap; font.pixelSize: Theme.fontSizeSmall
            }
        }
    }
    // Load the authenticated workspace independently of the sign-in form.
    // Keep the loaded item while the session is retained during app switching.
    Loader {
        id: workspaceLoader
        anchors.fill: parent
        active: liveAccount.sessionActive
        visible: liveAccount.active && status === Loader.Ready
        source: Qt.resolvedUrl("CloudWorkspace.qml")
        onLoaded: item.ownerPage = page
    }
    Column {
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
        visible: liveAccount.active && workspaceLoader.status === Loader.Error
        spacing: Theme.paddingLarge
        Label {
            x: Theme.horizontalPageMargin; width: parent.width-2*x
            text: qsTr("The cloud drive could not load.")
            font.pixelSize: Theme.fontSizeLarge; wrapMode: Text.WordWrap; color: app.ink
        }
        Label {
            x: Theme.horizontalPageMargin; width: parent.width-2*x
            text: qsTr("Sign out and reopen DriveFish after updating. Error: QML_WORKSPACE.")
            color: app.muted; wrapMode: Text.WordWrap
        }
        Button { anchors.horizontalCenter: parent.horizontalCenter; enabled: !liveAccount.busy; text: qsTr("Sign out"); onClicked: liveAccount.logout() }
    }
}
