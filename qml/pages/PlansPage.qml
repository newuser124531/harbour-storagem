import QtQuick 2.0
import Sailfish.Silica 1.0
import "../components"

Page {
    Component.onCompleted: liveAccount.fetchMegaPlans()
    SilicaListView {
        anchors.fill: parent
        model: liveAccount.megaPlans
        PullDownMenu {
            MenuItem { text: qsTr("Refresh account"); enabled: !liveAccount.busy; onClicked: liveAccount.refreshAccount() }
            MenuItem { text: qsTr("Refresh plans"); enabled: !liveAccount.busy; onClicked: liveAccount.fetchMegaPlans() }
        }
        header: Column {
            width: parent.width
            PageHeader { title: qsTr("Plans and billing") }
            DetailItem { label: qsTr("Current plan"); value: liveAccount.accountInfo.plan || "" }
            DetailItem {
                label: qsTr("Plan expiry")
                value: liveAccount.accountInfo.expiration || ""
                visible: value !== ""
            }
            Repeater {
                model: liveAccount.accountInfo.subscriptions || []
                delegate: Column {
                    width: parent.width
                    property var subscription: modelData
                    SectionHeader { text: subscription.plan }
                    DetailItem { label: qsTr("Subscription status"); value: subscription.status }
                    DetailItem { label: qsTr("Billing cycle"); value: subscription.cycle; visible: value !== "" }
                    DetailItem { label: qsTr("Next renewal"); value: subscription.renewal; visible: value !== "" }
                    DetailItem { label: qsTr("Payment provider"); value: subscription.method; visible: value !== "" }
                    DetailItem { label: qsTr("Subscription type"); value: qsTr("Trial"); visible: subscription.trial }
                    HubRow {
                        kind: "link"
                        title: subscription.store === "google" ? qsTr("Manage on Google Play") : qsTr("Manage with Apple")
                        visible: subscription.store === "apple" || subscription.store === "google"
                        onClicked: Qt.openUrlExternally(subscription.store === "google"
                            ? "https://play.google.com/store/account/subscriptions"
                            : "https://support.apple.com/en-gb/118428")
                    }
                }
            }
            HubRow {
                kind: "settings"
                title: qsTr("Manage subscription on MEGA")
                onClicked: Qt.openUrlExternally("https://mega.nz/fm/account/plan")
            }
            HubRow {
                kind: "link"
                title: qsTr("Open MEGA checkout")
                onClicked: Qt.openUrlExternally("https://mega.nz/pro")
            }
            SectionHeader { text: qsTr("Available plans") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2*x
                visible: liveAccount.status !== ""
                text: liveAccount.status
                wrapMode: Text.Wrap
            }
        }
        delegate: Column {
            width: parent.width
            DetailItem { label: modelData.name; value: qsTr("%1 per %2").arg(modelData.price).arg(modelData.period) }
            DetailItem { visible: modelData.storage !== ""; label: qsTr("Storage"); value: modelData.storage }
        }
        VerticalScrollDecorator {}
    }
}
