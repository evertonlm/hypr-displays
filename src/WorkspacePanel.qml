import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Workspaces 1-10 and their monitor, or a note when Omarchy manages them.
ColumnLayout {
    id: panel
    spacing: 6
    Material.roundedScale: theme.radius

    readonly property var names: backend.monitors.filter(m => m.enabled).map(m => m.name)

    Label {
        text: qsTr("Workspaces")
        font.bold: true
    }
    Label {
        Layout.fillWidth: true
        visible: backend.workspacesManagedByOmarchy
        wrapMode: Text.Wrap
        text: qsTr("Managed per monitor by Omarchy.")
    }

    // A grid, so every dropdown starts at the same place: labels in column 0,
    // dropdowns in column 1, one row per workspace.
    GridLayout {
        Layout.fillWidth: true
        visible: !backend.workspacesManagedByOmarchy
        columns: 2
        columnSpacing: 8
        rowSpacing: 6

        Repeater {
            model: backend.workspaces.length
            delegate: Label {
                required property int index
                Layout.row: index
                Layout.column: 0
                text: qsTr("Workspace %1").arg((backend.workspaces[index] ?? {}).number)
            }
        }

        Repeater {
            model: backend.workspaces.length
            delegate: ComboBox {
                id: box
                required property int index
                readonly property var workspace: backend.workspaces[index] ?? ({})
                Layout.row: index
                Layout.column: 1
                Layout.fillWidth: true
                model: panel.names
                currentIndex: panel.names.indexOf(workspace.monitor)
                onActivated: (choice) => {
                    backend.setWorkspaceMonitor(workspace.number, panel.names[choice]);
                    currentIndex = Qt.binding(() => panel.names.indexOf(box.workspace.monitor));
                }
                // Monitor names come from EDID: shown as plain text, never as markup.
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: box.width
                    highlighted: box.highlightedIndex === index
                    contentItem: Label {
                        text: parent.modelData
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
