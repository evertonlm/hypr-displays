import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The window: layout, keys and states. Every rule lives in the Backend.
ApplicationWindow {
    id: win
    width: 1000
    height: 640
    minimumWidth: 760
    minimumHeight: 480
    visible: true
    title: qsTr("Displays")

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool quitConfirmed: false
    readonly property bool ready: backend.loadState === "ready"
    // Editing keys wait while the quit question is open.
    readonly property bool editing: ready && !quitDialog.visible

    // Asks first when the layout has changes that are not saved (Q4).
    function requestQuit() {
        if (backend.unsaved && !quitConfirmed)
            quitDialog.open();
        else
            Qt.quit();
    }

    // The window's close button and Super+W ask too.
    onClosing: (close) => {
        if (backend.unsaved && !quitConfirmed) {
            close.accepted = false;
            quitDialog.open();
        }
    }

    Shortcut { sequences: ["Ctrl+S"]; context: Qt.ApplicationShortcut; enabled: win.editing; onActivated: backend.save() }
    Shortcut { sequences: ["Ctrl+Return", "Ctrl+Enter", "Space"]; context: Qt.ApplicationShortcut; enabled: win.editing; onActivated: backend.apply() }
    Shortcut { sequences: ["Ctrl+R", "F5"]; context: Qt.ApplicationShortcut; enabled: !quitDialog.visible; onActivated: backend.reload() }
    Shortcut { sequences: ["Ctrl+Z"]; context: Qt.ApplicationShortcut; enabled: win.editing; onActivated: backend.undo() }
    Shortcut { sequences: ["Ctrl+Shift+Z"]; context: Qt.ApplicationShortcut; enabled: win.editing; onActivated: backend.redo() }
    Shortcut { sequence: "?"; context: Qt.ApplicationShortcut; enabled: !quitDialog.visible; onActivated: win.helpVisible = !win.helpVisible }
    Shortcut { sequence: "Q"; context: Qt.ApplicationShortcut; enabled: !quitDialog.visible; onActivated: win.requestQuit() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8
            visible: win.ready

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 12

                Frame {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 0
                    MonitorCanvas {
                        anchors.fill: parent
                    }
                }

                ScrollView {
                    id: side
                    Layout.preferredWidth: 320
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true

                    ColumnLayout {
                        width: side.availableWidth
                        spacing: 12
                        MonitorPanel {
                            Layout.fillWidth: true
                        }
                        MenuSeparator {
                            Layout.fillWidth: true
                        }
                        WorkspacePanel {
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: backend.status
                    textFormat: Text.PlainText  // carries monitor names, which come from EDID
                    wrapMode: Text.Wrap
                    color: backend.statusLevel === "error" ? Material.color(Material.Red, Material.Shade300)
                         : backend.statusLevel === "warning" ? Material.color(Material.Orange, Material.Shade300)
                         : Material.foreground
                }
                Button {
                    text: qsTr("Reload")
                    flat: true
                    onClicked: backend.reload()
                }
                Button {
                    text: qsTr("Apply")
                    onClicked: backend.apply()
                }
                // The main button, in the accent. Not `highlighted`: Material takes
                // that text color from the primary color, which can vanish on a
                // light accent; theme.accentForeground always reads on it.
                Button {
                    id: saveButton
                    text: qsTr("Save")
                    Material.foreground: theme.accentForeground
                    // A plain rectangle in the accent: drawn the same by every
                    // renderer, unlike the Material layer effect.
                    background: Rectangle {
                        implicitWidth: 64
                        implicitHeight: saveButton.Material.buttonHeight
                        radius: Math.min(4, theme.radius)
                        color: Material.accent
                        opacity: saveButton.down ? 0.8 : 1
                    }
                    onClicked: backend.save()
                }
            }
        }

        // Loading, no Hyprland, no monitors, or another error.
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(parent.width - 48, 560)
            spacing: 12
            visible: !win.ready

            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                running: backend.loadState === "loading"
                visible: running
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                font.pixelSize: 20
                text: backend.loadState === "loading" ? qsTr("Reading the monitors…")
                    : backend.loadState === "noHyprland" ? qsTr("hypr-displays needs a running Hyprland session.")
                    : backend.loadState === "noMonitors" ? qsTr("Hyprland reports no monitors.")
                    : qsTr("Could not read the monitors.")
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                opacity: 0.7
                textFormat: Text.PlainText
                text: backend.status
                visible: backend.loadState !== "loading" && backend.loadState !== "noMonitors"
            }
            Button {
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Reload")
                visible: backend.loadState !== "loading"
                onClicked: backend.reload()
            }
        }
    }

    Popup {
        id: help
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true  // so Escape closes it
        visible: win.helpVisible
        onClosed: win.helpVisible = false
        padding: 24
        background: Rectangle {
            color: Material.dialogColor
            radius: theme.radius
            border.color: Material.dividerColor
        }

        ColumnLayout {
            spacing: 16
            Label {
                text: qsTr("Keyboard shortcuts")
                font.pixelSize: 18
                font.bold: true
            }
            GridLayout {
                columns: 2
                columnSpacing: 24
                rowSpacing: 8
                // Key, then what it does; keys stay as they are in every language.
                Repeater {
                    model: [
                        "Ctrl+S", qsTr("Save to monitors.lua and apply"),
                        "Ctrl+Return, Space", qsTr("Apply to this session only"),
                        "Ctrl+R, F5", qsTr("Reload from Hyprland"),
                        "Ctrl+Z", qsTr("Undo the last change"),
                        "Ctrl+Shift+Z", qsTr("Redo the change you undid"),
                        "?", qsTr("Show or hide this list"),
                        "Q", qsTr("Quit (asks first when changes are not saved)"),
                    ]
                    delegate: Label {
                        required property var modelData
                        required property int index
                        text: modelData
                        font.bold: index % 2 === 0
                        color: index % 2 === 0 ? Material.accent : Material.foreground
                    }
                }
            }
        }
    }

    Dialog {
        id: quitDialog
        anchors.centerIn: Overlay.overlay
        width: Math.min(win.width - 48, 460)
        modal: true
        focus: true
        title: qsTr("Quit without saving?")
        background: Rectangle {
            color: Material.dialogColor
            radius: theme.radius
            border.color: Material.dividerColor
        }

        Label {
            width: parent.width
            wrapMode: Text.Wrap
            text: backend.unapplied
                ? qsTr("The layout has changes that are neither applied nor saved. They will be lost.")
                : qsTr("The layout is applied to this session but not saved. Hyprland goes back to the saved layout on its next reload.")
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Keep editing")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: qsTr("Quit")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }

        onAccepted: {
            win.quitConfirmed = true;
            Qt.quit();
        }
    }
}
