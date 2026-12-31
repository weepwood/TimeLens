import QtQuick

Window {
    id: root
    visible: true
    flags: Qt.FramelessWindowHint | Qt.Window
    width: 680
    height: 380
    color: "#ffffff"
    title: "TimeLens M0"
    property int position: strip.currentIndex
    property int delegates: strip.contentItem.children.length
    property int actual: strip.currentItem && strip.currentItem.x >= strip.contentX - 1 && strip.currentItem.x + 108 <= strip.contentX + width + 1 ? strip.currentIndex : -1
    function jump(n: int) {
        strip.currentIndex = n
        strip.positionViewAtIndex(n, ListView.Center)
    }
    Rectangle {
        width: parent.width
        height: 55
        color: "#112844"
        Text {
            x: 32
            anchors.verticalCenter: parent.verticalCenter
            color: "#89e8cd"
            text: "TL     /     WINDOWS     +     M0                                      LOCAL TEST"
            font.family: "Segoe UI"
            font.pixelSize: 16
            font.bold: true
        }
    }
    Text {
        x: 32; y: 68
        text: "TIMELENS 7429"
        font.family: "Arial"; font.pixelSize: 54; font.bold: true
        color: "#112844"
    }
    Text {
        x: 32; y: 142
        text: "个人电脑时光机"
        font.family: "Microsoft YaHei"; font.pixelSize: 46
        color: "#112844"
    }
    ListView {
        id: strip
        x: 0; y: 228; height: 55; width: root.width
        orientation: ListView.Horizontal
        model: 100000
        spacing: 6
        interactive: false
        reuseItems: true
        delegate: Rectangle {
            required property int index
            width: 108; height: 52; radius: 6
            color: ListView.isCurrentItem ? "#176456" : "#e8eff5"
            Text {
                anchors.centerIn: parent
                text: parent.index + 1
                color: parent.ListView.isCurrentItem ? "white" : "#344e65"
                font.pixelSize: 18
            }
        }
    }
    Rectangle {
        y: 310; width: root.width; height: 70
        color: "#ffd0c0"
        // Force new frames without changing pixels outside the mask.
        Rectangle {
            width: 10; height: 10; color: "#ed7751"
            NumberAnimation on x { from: 0; to: 640; duration: 1000; loops: Animation.Infinite }
        }
        Text { anchors.centerIn: parent; text: "PRIVATE 9382"; font.pixelSize: 32 }
    }
}
