import QtQuick
import QtQuick.Controls.Basic as Controls

// Zoom is relative to the fitted image. The coordinates are computed from
// the bitmap's aspect ratio, so a tall window never pans across empty margins.
Item {
    id: photo
    required property string original
    required property string preview
    required property bool expanded
    signal toggleRequested()
    property real zoom: 1
    readonly property bool ready: large.status===Image.Ready
    readonly property real fit: ready ? Math.min(width/Math.max(1,large.sourceSize.width),
                                                height/Math.max(1,large.sourceSize.height)) : 1
    function fitWindow() {
        pan.cancelFlick()
        zoom=1
        pan.contentX=0
        pan.contentY=0
    }
    function zoomTo(factor,px,py) {
        if (!expanded || !ready) return
        pan.cancelFlick()
        const x = px===undefined ? width/2 : px
        const y = py===undefined ? height/2 : py
        const rx = (x+pan.contentX-large.x)/Math.max(1,large.width)
        const ry = (y+pan.contentY-large.y)/Math.max(1,large.height)
        zoom = Math.max(1,Math.min(6,factor))
        pan.contentX = Math.max(0,Math.min(pan.contentWidth-width,large.x+large.width*rx-x))
        pan.contentY = Math.max(0,Math.min(pan.contentHeight-height,large.y+large.height*ry-y))
    }
    onOriginalChanged: fitWindow()
    onExpandedChanged: fitWindow()
    onVisibleChanged: if (!visible) fitWindow()
    onWidthChanged: if (zoom>1) fitWindow()
    onHeightChanged: if (zoom>1) fitWindow()

    Image {
        anchors.fill: parent; fillMode: Image.PreserveAspectFit; cache: false; asynchronous: true
        visible: !photo.ready
        source: visible ? photo.preview : ""
    }
    Flickable {
        id: pan
        anchors.fill: parent; clip: true; interactive: photo.zoom>1
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: Math.max(width,large.width); contentHeight: Math.max(height,large.height)
        Image {
            id: large; objectName: "selectedPhoto"
            x: (pan.contentWidth-width)/2; y: (pan.contentHeight-height)/2
            width: photo.ready ? sourceSize.width*photo.fit*photo.zoom : 0
            height: photo.ready ? sourceSize.height*photo.fit*photo.zoom : 0
            cache: false; asynchronous: true
            source: visible ? photo.original : ""
        }
        Controls.ScrollBar.horizontal: Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }
        Controls.ScrollBar.vertical: Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }
    }
    MouseArea {
        anchors.fill: parent; acceptedButtons: Qt.NoButton
        cursorShape: photo.zoom>1 ? (pan.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
        onWheel: event => {
            if (!photo.expanded || !event.angleDelta.y) { event.accepted=false; return }
            photo.zoomTo(photo.zoom * Math.pow(1.25,event.angleDelta.y/120),event.x,event.y)
            event.accepted=true
        }
    }
    TapHandler { onDoubleTapped: photo.toggleRequested() }
    Txt { visible: large.status===Image.Error; text: "无法载入原图"; anchors.centerIn: parent; color: "#a33049" }
}
