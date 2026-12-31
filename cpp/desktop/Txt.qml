import QtQuick
Text {
    property bool quiet: false
    color: quiet ? "#626981" : "#1d2437"
    font.family: "Microsoft YaHei UI"
    font.pixelSize: 14
    elide: Text.ElideRight
    textFormat: Text.PlainText
}
