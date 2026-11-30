import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The selected monitor: on or off, resolution, scale and rotation.
ColumnLayout {
    id: panel
    spacing: 10
    Material.roundedScale: theme.radius

    readonly property var m: backend.monitors[backend.selected] ?? ({})

    function decimal(value, digits) {
        translator.language;  // re-render when the language changes
        const point = Qt.locale().decimalPoint;
        let text = Number(value).toLocaleString(Qt.locale(), 'f', digits);
        if (text.indexOf(point) >= 0)
            text = text.replace(/0+$/, "").replace(new RegExp("\\" + point + "$"), "");
        return text;
    }

    Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.pixelSize: 16
        font.bold: true
        text: panel.m.name ?? ""
    }
    Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        opacity: 0.7
        text: panel.m.desc ?? ""
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 8
        rowSpacing: 8

        Label { text: qsTr("Enabled") }
        Switch {
            id: enabledSwitch
            checked: panel.m.enabled === true
            onToggled: {
                backend.setEnabled(checked);
                // The Backend may refuse (the last enabled display): show what it decided.
                checked = Qt.binding(() => panel.m.enabled === true);
            }
        }

        Label { text: qsTr("Resolution") }
        ComboBox {
            id: modeBox
            Layout.fillWidth: true
            enabled: panel.m.enabled === true
            model: (panel.m.modes ?? []).map(mode => qsTr("%1×%2 @ %3 Hz").arg(mode.width).arg(mode.height)
                                                     .arg(panel.decimal(mode.refresh, 2)))
            currentIndex: panel.m.mode ?? -1
            onActivated: (index) => {
                backend.setMode(index);
                currentIndex = Qt.binding(() => panel.m.mode ?? -1);
            }
        }

        Label { text: qsTr("Scale") }
        ComboBox {
            Layout.fillWidth: true
            enabled: panel.m.enabled === true
            model: (panel.m.scales ?? []).map(scale => qsTr("%1×").arg(panel.decimal(scale, 6)))
            currentIndex: panel.m.scale ?? -1
            onActivated: (index) => {
                backend.setScale(panel.m.scales[index]);
                currentIndex = Qt.binding(() => panel.m.scale ?? -1);
            }
        }

        Label { text: qsTr("Rotation") }
        ComboBox {
            Layout.fillWidth: true
            enabled: panel.m.enabled === true
            model: ["0°", "90°", "180°", "270°"]
            currentIndex: panel.m.rotation ?? 0
            onActivated: (index) => {
                backend.setRotation(index);
                currentIndex = Qt.binding(() => panel.m.rotation ?? 0);
            }
        }
    }
}
