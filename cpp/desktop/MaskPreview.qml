import QtQuick
import QtQuick.Controls.Basic as Controls

Item {
    id: root
    property bool compact: false
    property bool enabling: false
    property var regions: []
    property var previous: []
    property string initialRegions: ""
    property string app: ""
    property int selected: -1
    readonly property bool isCard: app.toLowerCase() === "timelenssample.exe"
    readonly property bool presetApplied: regions.some(r => r.left===0 && r.right===1 &&
        (isCard ? r.top<=.73 && r.bottom===1 : r.top===0 && r.bottom>=.15))
    readonly property bool dirty: initialRegions !== JSON.stringify(regions)
    signal saveRequested()
    signal backRequested()
    function begin(value, name) {
        app = name
        regions = JSON.parse(JSON.stringify(value))
        initialRegions = JSON.stringify(regions)
        selected = regions.length - 1
        previous = []
    }
    function change(value) {
        previous = previous.slice(-23).concat([regions])
        regions = value
        selected = regions.length - 1
    }
    function clearAll() { if (regions.length) change([]) }
    function addRect(x1,y1,x2,y2) {
        const left = Math.max(0,Math.min(x1,x2)), top = Math.max(0,Math.min(y1,y2))
        const right = Math.min(1,Math.max(x1,x2)), bottom = Math.min(1,Math.max(y1,y2))
        if (regions.length >= 12 || !(right>left && bottom>top)) return
        const twin = regions.findIndex(r => r.left===left && r.top===top && r.right===right && r.bottom===bottom)
        if (twin>=0) { selected=twin; return }
        change(regions.concat([{left, top, right, bottom}]))
    }
    function undo() {
        if (!previous.length) return
        regions = previous[previous.length-1]
        previous = previous.slice(0,-1)
        selected = regions.length-1
    }
    function pct(v) { return Math.round(v*1000)/10 + "%" }
    function remove(i) { change(regions.filter((region,idx) => idx !== i)) }
    Row {
        y: 22; anchors.right: parent.right; spacing: 10
        Action { glyph: "left"; label: "返回规则"; onClicked: root.backRequested() }
        Action {
            objectName: "saveMaskButton"; glyph: "check"; label: root.enabling ? "保存并授权截图" : "保存遮罩"
            filled: true; enabled: root.dirty || root.enabling
            onClicked: root.saveRequested()
        }
    }
    AppMark { x: 0; y: 103; appName: root.app }
    Txt { x: 46; y: 101; text: root.app; font.bold: true; font.pixelSize: 16; width: parent.width-95 }
    Txt { x: 46; y: 127; quiet: true; font.pixelSize: 13; text: "在示意图上拖动框选。遮罩会按窗口比例缩放，在识别和保存前覆盖为黑色。" }
    Rectangle {
        id: mat
        y: 167; width: parent.width - (root.compact ? 210 : 242); height: parent.height - y - 87
        radius: 12; color: "#f0f2f8"
        Item {
            id: canvas
            anchors.centerIn: parent
            width: Math.min(parent.width-30,(parent.height-30)*(root.isCard ? 720/420 : 900/510))
            height: width * (root.isCard ? 420/720 : 510/900)
            Scene { visible: !root.isCard; anchors.fill: parent; kind: 2; heading: "私人工作笔记" }
            Rectangle {
                visible: root.isCard; width: 720; height: 420; scale: canvas.width/720; transformOrigin: Item.TopLeft
                Rectangle { width: parent.width; height: 58; color: "#29284c" }
                Txt { x: 28; y: 15; text: "TimeLens    /    测试卡"; color: "white"; font.pixelSize: 18 }
                Txt { x: 38; y: 89; text: "TIMELENS 7429"; font.family: "Arial"; font.bold: true; font.pixelSize: 48 }
                Txt { x: 38; y: 170; text: "个人电脑时光机"; font.pixelSize: 42 }
                Txt { x: 40; y: 250; text: "建议遮住下方色块，验证隐私区域"; font.pixelSize: 18 }
                Rectangle { width: 720; y: 315; height: 105; color: "#ffc89a" }
                Txt { x: 40; y: 341; text: "PRIVATE 9382"; font.family: "Arial"; font.bold: true; font.pixelSize: 40 }
            }
            Repeater {
                model: root.regions
                Rectangle {
                    required property var modelData
                    required property int index
                    readonly property real d: Screen.devicePixelRatio
                    x: Math.floor(modelData.left*canvas.width*d)/d
                    y: Math.floor(modelData.top*canvas.height*d)/d
                    width: Math.ceil(modelData.right*canvas.width*d)/d-x
                    height: Math.ceil(modelData.bottom*canvas.height*d)/d-y
                    color: "#111321"; border.color: root.selected === index ? "#8377ef" : "#111321"
                    Txt {
                        visible: parent.width>25 && parent.height>25; anchors.centerIn: parent
                        font.bold: true; font.pixelSize: 13; text: parent.index+1; color: "#edeaff"
                    }
                }
            }
            Rectangle {
                visible: drag.pressed; color: "#885549d6"; border.color: "#5046c8"
                x: Math.min(drag.sx,drag.ex); y: Math.min(drag.sy,drag.ey)
                width: Math.abs(drag.ex-drag.sx); height: Math.abs(drag.ey-drag.sy)
            }
            MouseArea {
                id: drag
                anchors.fill: parent; cursorShape: Qt.CrossCursor; enabled: root.regions.length<12
                property real sx
                property real sy
                readonly property real ex: Math.min(width,Math.max(0,mouseX))
                readonly property real ey: Math.min(height,Math.max(0,mouseY))
                onPressed: { sx=ex; sy=ey }
                onReleased: {
                    if (Math.abs(ex-sx)<3 || Math.abs(ey-sy)<3) return
                    root.addRect(sx/width,sy/height,ex/width,ey/height)
                }
            }
        }
    }
    Item {
        x: mat.width+20; y: mat.y; width: parent.width-x; height: mat.height
        Txt { y: 4; font.bold: true; text: "遮罩区域   " + root.regions.length + " / 12" }
        ListView {
            id: masks
            y: 39; height: parent.height-y-113; width: parent.width
            model: root.regions; clip: true; spacing: 4; currentIndex: root.selected
            Controls.ScrollBar.vertical: Controls.ScrollBar {}
            delegate: Rectangle {
                id: region
                required property int index
                required property var modelData
                width: masks.width-6; height: 56; radius: 8
                color: root.selected === index ? "#f0efff" : "#f7f8fa"
                Txt { x: 10; y: 8; font.bold: true; font.pixelSize: 13; text: "区域 " + (region.index+1) }
                Txt {
                    x: 10; y: 29; font.pixelSize: 12; quiet: true
                    text: root.pct(region.modelData.right-region.modelData.left) + " × " + root.pct(region.modelData.bottom-region.modelData.top)
                }
                MouseArea { anchors.fill: parent; anchors.rightMargin: 40; cursorShape: Qt.PointingHandCursor; onClicked: root.selected = region.index }
                Action { anchors.right: parent.right; anchors.rightMargin: 4; y: 10; glyph: "close"; hint: "删除这个区域"; onClicked: root.remove(region.index) }
            }
            Txt {
                visible: !masks.count; width: parent.width-8; wrapMode: Text.Wrap; lineHeight: 1.45
                font.pixelSize: 13; color: "#9a501c"; text: "尚未添加遮罩。允许截图后，整个窗口都可能被保存。"
            }
        }
        Column {
            width: parent.width; anchors.bottom: parent.bottom; spacing: 6
            Action {
                width: parent.width-5; outline: true; typeSize: 13
                objectName: "presetButton"; label: root.presetApplied ? "已应用预设" : root.isCard ? "遮住底部测试区" : "遮住顶部 15%"
                enabled: root.regions.length<12 && !root.presetApplied
                onClicked: root.isCard ? root.addRect(0,.73,1,1) : root.addRect(0,0,1,.15)
            }
            Row {
                spacing: 4
                Action { label: "撤销"; typeSize: 13; enabled: root.previous.length>0; onClicked: root.undo() }
                Action { label: "清空"; typeSize: 13; enabled: root.regions.length>0; onClicked: root.clearAll() }
            }
        }
    }
    Txt {
        x: 0; y: parent.height-64; quiet: true; font.pixelSize: 13; width: parent.width
        wrapMode: Text.Wrap; lineHeight: 1.45
        text: "这里显示的是示意图。遮罩不会跟随文字移动，窗口布局变化后请重新检查。修改只影响之后的截图。"
    }
}
