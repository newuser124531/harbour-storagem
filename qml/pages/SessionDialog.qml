import QtQuick 2.0
import Sailfish.Silica 1.0

Dialog {
    id:dialog
    property string operation:"remember"
    canAccept:!liveAccount.storageBusy&&!liveAccount.busy&&(operation==="remember"?liveAccount.canRemember:operation==="logout"?liveAccount.active:liveAccount.canForgetSaved)
    onAccepted:if(operation==="remember")liveAccount.remember();else if(operation==="logout")liveAccount.logout();else liveAccount.forgetSaved()
    SilicaFlickable {
        anchors.fill:parent;contentHeight:body.height+Theme.paddingLarge
        Column {
            id:body;width:parent.width;spacing:Theme.paddingLarge
            DialogHeader { title:operation==="remember"?(liveAccount.hasSavedSession?qsTr("Update saved sign-in"):qsTr("Remember sign-in")):operation==="logout"?qsTr("Sign out"):qsTr("Remove saved sign-in");acceptText:qsTr("Confirm") }
            Label {
                x: Theme.horizontalPageMargin; width: parent.width - 2*x; wrapMode: Text.Wrap
                visible: text !== ""
                text: operation === "forget"
                    ? qsTr("Remove the saved credential and offline key from this phone. The remote MEGA session stays active.") +
                      " " + qsTranslate("ProfileCleanupDialog", "Removing the offline key makes any remaining copies unreadable.")
                    : ""
                color: app.muted
            }
        }
    }
}
