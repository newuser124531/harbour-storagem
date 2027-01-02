import QtQuick 2.0
import Sailfish.Silica 1.0

PullDownMenu {
    id: actions
    property string copyId
    property string itemId
    property bool previewReady: false
    readonly property bool offline: copyId !== ""
    readonly property bool canAct: previewReady && !liveAccount.busy &&
        (offline ? liveAccount.offlineReady : liveAccount.active)
    signal openWithRequested()

    highlightColor: active ? app.accent : "transparent"
    backgroundColor: app.dockColor

    MenuItem {
        text: qsTranslate("NativePreviewPage", "Open with…")
        enabled: actions.canAct
        onClicked: actions.openWithRequested()
    }
    MenuItem {
        text: actions.offline ? qsTranslate("OfflineFilePage", "Save a copy") :
                               qsTranslate("SaveDownloadDialog", "Download")
        visible: actions.itemId !== ""
        enabled: actions.canAct
        onClicked: {
            if (actions.offline) liveAccount.exportOffline(actions.copyId, actions.itemId)
            else liveAccount.download(actions.itemId)
        }
    }
    MenuItem {
        text: actions.offline ? qsTranslate("OfflineFilePage", "Export and share") :
                               qsTranslate("ItemActionsPage", "Share file…")
        visible: actions.itemId !== ""
        enabled: actions.canAct
        onClicked: {
            if (actions.offline) liveAccount.shareOffline(actions.copyId, actions.itemId)
            else liveAccount.shareFile(actions.itemId)
        }
    }
}
