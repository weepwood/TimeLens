import QtQuick
Window {
    visible: true
    width: 980
    height: 150
    title: "TimeLens · 100 000"
    color: "#122137"
    property int step: 0
    property int last: 0
    property int requested: 0
    property int ready: 0
    property int errors: 0
    property int superseded: 0
    function visibleReady() {
        for (let i = last; i <= last + 3; ++i) {
            const tile = list.itemAtIndex(i)
            if (!tile || tile.status !== Image.Ready || tile.index !== i ||
                tile.source.toString() !== "image://tiles/" + i ||
                tile.x < list.contentX - 1 || tile.x + tile.width > list.contentX + list.width + 1)
                return false
        }
        return true
    }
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
            property bool pending: false
            onStatusChanged: {
                if (status === Image.Loading) {
                    if (pending) superseded++
                    pending = true
                    requested++
                } else if (status === Image.Ready) {
                    ready++
                    pending = false
                } else if (status === Image.Error) errors++
            }
            ListView.onPooled: {
                if (pending) superseded++
                pending = false
            }
            source: "image://tiles/" + index
        }
    }
}
