import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    readonly property string workspaceFolderName: qsTr("Cloud drive")
    property bool passwordSignIn: false

    function submitPassword() {
        if (status !== PageStatus.Active || !showPasswordForm || !email.text || !password.text)
            return
        var remember = rememberOption.enabled && rememberOption.checked
        rememberOption.checked = false
        liveAccount.login(email.text, password.text, passwordSignIn, remember)
    }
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
        clip: true
        contentHeight: form.height + Theme.paddingLarge
        VerticalScrollDecorator {}
        PullDownMenu {
            highlightColor: active ? app.accent : "transparent"
            backgroundColor: app.dockColor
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
                text: qsTranslate("SettingsPage", "Settings")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
        }
        Column {
            id: form
            width: Math.min(signIn.width, 6 * Theme.itemSizeLarge)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingMedium
            WorkspaceHeading {
                pulley: true
                title: liveAccount.mfa ? qsTr("Two-step verification") :
                       liveAccount.hasSavedSession && !page.passwordSignIn ? qsTr("Reconnect") : qsTr("Sign in to MEGA")
                description: qsTr("Newuser Storage M")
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
                enabled: liveAccount.canRestoreSaved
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
                enabled: !liveAccount.storageBusy
                text: page.passwordSignIn ? qsTr("Use saved sign-in") : qsTr("Sign in with password")
                onClicked: {
                    page.passwordSignIn = !page.passwordSignIn
                    if (!page.passwordSignIn) {
                        email.text = ""
                        password.text = ""
                        rememberOption.checked = false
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
                EnterKey.onClicked: page.submitPassword()
            }
            TextSwitch {
                id: rememberOption
                width: parent.width
                visible: page.showPasswordForm
                enabled: liveAccount.canRememberOnSignIn
                text: qsTr("Remember sign-in")
                description: liveAccount.hasSavedSession && !enabled && liveAccount.sharedFileCount === 0
                    ? qsTranslate("RememberedSignInPage", "Unlock offline storage") : ""
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width-2*Theme.horizontalPageMargin
                visible: page.showPasswordForm; enabled: page.status === PageStatus.Active && email.text.length>0 && password.text.length>0
                text: qsTr("Sign in"); onClicked: page.submitPassword()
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
                kind: "trash"
                visible: liveAccount.idle && liveAccount.hasSavedSession
                enabled: liveAccount.canCleanUpSavedProfile
                title: qsTr("Clean up saved profile")
                onClicked: {
                    var accounts = liveAccount.savedAccounts
                    for (var i = 0; i < accounts.length; ++i) {
                        if (accounts[i].selected) {
                            pageStack.push(Qt.resolvedUrl("ProfileCleanupDialog.qml"),
                                           {profile: accounts[i].id, profileLabel: accounts[i].label})
                            return
                        }
                    }
                }
            }
            HubRow {
                kind: "user"
                visible: liveAccount.canStartFreshSignIn
                title: qsTr("Start a fresh sign-in")
                onClicked: liveAccount.selectAccount("")
            }
            HubRow {
                kind: "lock"
                visible: liveAccount.idle && liveAccount.hasSavedSession && !liveAccount.offlineReady
                enabled: liveAccount.canUnlockOfflineStorage
                title: qsTranslate("OfflinePage", "Unlock offline storage")
                onClicked: liveAccount.unlockOfflineStorage()
            }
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
        onStatusChanged: if (status === Loader.Error) console.warn("DRIVEFISH_WORKSPACE_LOAD_FAILED")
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
        Button { anchors.horizontalCenter: parent.horizontalCenter; enabled: !liveAccount.busy; text: qsTr("Sign out"); onClicked: liveAccount.logout() }
    }
}
