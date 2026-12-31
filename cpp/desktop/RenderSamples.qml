// Developer-only asset generator. Captures only the local synthetic Scene item.
// Run with Qt's qml tool at 100% scale. The .png files are bundled for demo mode.
import QtQuick
Window {
    visible: true
    width: 900
    height: 510
    flags: Qt.Window | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    property int step: 0
    readonly property var titles: ["山野手记 · 晨雾中的山谷", "policy.h  ·  隐私策略", "开发计划与验收清单", "一周工作回顾", "山野手记 · 暮色与月光"]
    Scene {
        id: picture
        anchors.fill: parent
        kind: step % 4
        heading: titles[step]
        variant: step === 4 ? 1 : 0
    }
    Timer {
        interval: 450
        running: true
        id: timer
        onTriggered: {
            picture.grabToImage(function (result) {
                if (!result.saveToFile(Qt.resolvedUrl("fixtures/scene" + step + ".png"))) {
                    console.error("Could not save sample")
                    Qt.exit(1)
                    return
                }
                if (step === 4) Qt.quit()
                else {
                    ++step
                    timer.restart()
                }
            }, Qt.size(900,510))
        }
    }
}
