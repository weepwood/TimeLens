import QtQuick
Window {
    visible: true
    width: 980
    height: 150
    title: "TimeLens · 100 000"
    color: "#122137"
    property int step: 0
    property int last: 0
    onStepChanged: {
        last = Math.floor(step / 210) * 48000 + step % 210
        list.positionViewAtIndex(last, ListView.Beginning)
    }
    ListView {
        id: list
        anchors.fill: parent
        model: 100000
        orientation: ListView.Horizontal
        cacheBuffer: 320
        reuseItems: true
        spacing: 6
        delegate: Image {
            required property int index
            width: 240; height: 136
            asynchronous: true
            cache: false
            source: "image://tiles/" + index
        }
    }
}
