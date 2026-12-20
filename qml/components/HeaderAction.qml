import QtQuick 2.0
import Sailfish.Silica 1.0

BackgroundItem {
    id: action
    property string kind: "more"
    property string description: ""
    width: app.controlSize; height: app.controlSize
    Accessible.name: description
    MFIcon { anchors.centerIn: parent; width: app.iconUnits(20); kind: action.kind; ink: action.highlighted ? app.accent : app.muted }
}
