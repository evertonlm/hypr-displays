import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

// The monitors drawn to scale. Dragging one moves it with the Backend's snap;
// the view stays frozen during the drag, like the Python app
// (hypr-displays:284-305), so the screen does not slide under the pointer.
Item {
    id: canvas
    clip: true
    Material.roundedScale: theme.radius

    property var frozenView: null
    // Reading backend.monitors makes the binding follow every change.
    readonly property var fitted: backend.monitors.length >= 0 ? backend.fitView(width, height) : null
    readonly property var view: frozenView ? frozenView : fitted

    function decimal(value, digits) {
        translator.language;  // re-render when the language changes
        const point = Qt.locale().decimalPoint;
        let text = Number(value).toLocaleString(Qt.locale(), 'f', digits);
        if (text.indexOf(point) >= 0)
            text = text.replace(/0+$/, "").replace(new RegExp("\\" + point + "$"), "");
        return text;
    }

    function finishDrag() {
        if (frozenView) {
            backend.endDrag();
            frozenView = null;
        }
    }

    // By count, not by list: the items must survive every change during a drag.
    Repeater {
        model: backend.monitors.length

        delegate: Rectangle {
            id: screen
            required property int index
            readonly property var m: backend.monitors[index] ?? ({})
            readonly property bool selected: index === backend.selected
            readonly property var mode: (m.modes ?? [])[m.mode] ?? ({})

            visible: m.enabled === true
            x: canvas.view.x + m.x * canvas.view.scale
            y: canvas.view.y + m.y * canvas.view.scale
            width: m.width * canvas.view.scale
            height: m.height * canvas.view.scale
            radius: Math.min(4, theme.radius)
            color: Qt.rgba(Material.accent.r, Material.accent.g, Material.accent.b, selected ? 0.45 : 0.18)
            border.color: Qt.rgba(Material.accent.r, Material.accent.g, Material.accent.b, selected ? 1 : 0.6)
            border.width: selected ? 3 : 1.5

            Column {
                anchors.centerIn: parent
                width: parent.width - 12
                spacing: 4

                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    font.pixelSize: 16
                    font.bold: true
                    text: screen.m.name ?? ""
                }
                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    font.pixelSize: 11
                    text: screen.m.desc ?? ""
                }
                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    font.pixelSize: 11
                    text: qsTr("%1×%2 · %3× · %4, %5").arg(screen.mode.width).arg(screen.mode.height)
                              .arg(canvas.decimal((screen.m.scales ?? [])[screen.m.scale] ?? 1, 6))
                              .arg(Math.trunc(screen.m.x)).arg(Math.trunc(screen.m.y))
                }
                Label {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    // Wraps instead of cutting the list: longer words in some languages.
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    font.bold: true
                    visible: !backend.workspacesManagedByOmarchy
                    text: qsTr("Workspaces: %1").arg((screen.m.workspaces ?? []).length ? screen.m.workspaces.join(", ") : "—")
                }
            }

            MouseArea {
                anchors.fill: parent
                // Keeps the drag when the pointer moves fast (omarchy-app, "Qt Quick traps").
                preventStealing: true
                property point start

                onPressed: (mouse) => {
                    canvas.frozenView = canvas.fitted;
                    start = mapToItem(canvas, mouse.x, mouse.y);
                    backend.beginDrag(screen.index);
                }
                onPositionChanged: (mouse) => {
                    if (!canvas.frozenView)
                        return;
                    const p = mapToItem(canvas, mouse.x, mouse.y);
                    backend.dragTo(p.x - start.x, p.y - start.y, canvas.frozenView.scale);
                }
                onReleased: canvas.finishDrag()
                onCanceled: canvas.finishDrag()
            }
        }
    }
}
