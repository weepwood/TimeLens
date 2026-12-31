import QtQuick
import QtQuick.Controls.Basic as Controls

Rectangle {
    id: btn
    property string label: ""
    property string glyph: ""
    property string hint: label
    property bool active: false
    property bool filled: false
    property bool outline: false
    property bool leftAligned: false
    property bool solid: false
    property bool danger: false
    property int iconSize: 18
    property int typeSize: 14
    property int padding: 16
    property color ink: filled ? "white" : danger ? "#b33244" : active ? "#4b40c6" : "#424a60"
    signal clicked()
    width: label ? content.width + padding * 2 : 34
    height: 36
    radius: 9
    color: filled ? (danger ? (hover.hovered ? "#ac263b" : "#c63649") : (hover.hovered ? "#4439b8" : "#5549d6"))
        : active ? "#eae8ff" : hover.hovered && enabled ? (danger ? "#fff0f2" : "#eceef6") : "transparent"
    border.width: outline || activeFocus ? 1 : 0
    border.color: activeFocus ? "#776be8" : "#dbdeea"
    opacity: enabled ? (tap.pressed ? 0.8 : 1) : 0.43
    activeFocusOnTab: enabled && visible
    Accessible.role: Accessible.Button
    Accessible.name: hint
    Accessible.onPressAction: if (enabled && visible) clicked()
    Keys.onReturnPressed: function(event) { if (enabled && !event.isAutoRepeat) clicked() }
    Keys.onSpacePressed: function(event) { if (enabled && !event.isAutoRepeat) clicked() }
    Controls.ToolTip.visible: hover.hovered && hint.length > 0 && hint !== label
    Controls.ToolTip.text: hint
    Controls.ToolTip.delay: 450
    Controls.ToolTip.timeout: 3500
    Row {
        id: content
        x: btn.leftAligned ? 14 : (parent.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
        Glyph {
            visible: !!btn.glyph; glyph: btn.glyph; ink: btn.ink; width: btn.iconSize
            solid: btn.solid; anchors.verticalCenter: parent.verticalCenter
        }
        Txt {
            visible: !!btn.label; text: btn.label; color: btn.ink
            font.pixelSize: btn.typeSize; font.bold: btn.active || btn.filled
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    HoverHandler { id: hover; cursorShape: btn.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
    TapHandler { id: tap; onTapped: { if (btn.enabled) { btn.forceActiveFocus(); btn.clicked() } } }
}
