import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1000
    height: 640
    minimumWidth: 640
    minimumHeight: 460
    visible: true
    title: qsTr("Displays")
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        // Placeholder until the canvas and panels arrive: shows the window
        // title in the theme accent, so the theme and language are visible.
        Label {
            anchors.centerIn: parent
            text: win.title
            textFormat: Text.PlainText
            color: Material.accent
            font.pixelSize: 28
        }
    }
}
