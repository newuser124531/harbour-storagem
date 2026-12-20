import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page
    property string workspaceTabRoot: ""
    property bool showQuickTabs: true
    property url resumeSource
    property var resumeProperties: ({})
    readonly property bool quickTabsVisible: showQuickTabs && liveAccount.sessionActive && !liveAccount.appLocked
    readonly property real tabBottomInset: quickTabsVisible ? dock.height : app.bottomSafeInset

    function workspaceRoute() {
        if (resumeSource.toString() === "") return null
        var properties = {}
        for (var key in resumeProperties) properties[key] = resumeProperties[key]
        properties.workspaceTabRoot = workspaceTabRoot
        return {page: resumeSource, properties: properties}
    }

    WorkspaceDock {
        id: dock
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        z: 10
        visible: page.quickTabsVisible
        onActivated: app.switchWorkspaceTab(target)
    }
}
