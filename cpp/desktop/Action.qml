import QtQuick
Rectangle {
    id: btn
    property string label
    property string glyph
    property string hint: label
    property bool active: false
    property bool filled: false
    property bool outline: false
    property bool leftAligned: false
    property bool solid: false
    property color ink: filled?"white":active?"#5148d5":"#454958"
    property int iconSize: 18
    signal clicked()
    width: label ? content.width+32 : 34
    height: 34
    radius: 8
    color: filled ? (hover.hovered?"#4840c7":"#5a51dc") : active?"#eae8ff":hover.hovered?"#eceef5":"transparent"
    border.width: outline || activeFocus ? 1 : 0
    border.color: activeFocus?"#6159dd":"#dfe1e9"
    opacity: enabled?1:0.4
    activeFocusOnTab: enabled
    Accessible.role: Accessible.Button
    Accessible.name: hint
    Accessible.onPressAction: if(enabled) clicked()
    Keys.onReturnPressed: clicked()
    Keys.onSpacePressed: clicked()
    Row {
        id: content
        x: btn.leftAligned ? 14 : (parent.width-width)/2
        anchors.verticalCenter: parent.verticalCenter
        spacing: 9
        Glyph { visible: !!btn.glyph; glyph: btn.glyph; ink:btn.ink; width:btn.iconSize; solid:btn.solid; anchors.verticalCenter:parent.verticalCenter }
        Text { visible: !!btn.label; text:btn.label; color:btn.ink; font.pixelSize:14; font.bold:btn.active; anchors.verticalCenter:parent.verticalCenter }
    }
    HoverHandler {id:hover;cursorShape:Qt.PointingHandCursor}
    TapHandler {onTapped: {btn.forceActiveFocus();btn.clicked()}}
}
