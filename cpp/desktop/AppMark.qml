import QtQuick

Rectangle {
    id: mark
    property string appName: ""
    readonly property string name: appName.toLowerCase()
    readonly property int kind: name.includes("code") || name.includes("sublime") ? 1
        : name.includes("excel") ? 3 : name.includes("obsidian") || name.includes("typora") ? 0
        : name.includes("notepad") || name.includes("word") ? 2 : name.includes("timelens") ? 4 : 5
    readonly property color ink: ["#157573", "#2f67ba", "#a15c12", "#24714c", "#564bd6", "#556075"][kind]
    width: 34
    height: width
    radius: width * 0.28
    color: Qt.alpha(ink, 0.10)
    Glyph {
        anchors.centerIn: parent
        width: Math.round(mark.width * 0.55)
        ink: mark.ink
        glyph: ["book", "code", "note", "chart", "clock", "window"][mark.kind]
    }
}
