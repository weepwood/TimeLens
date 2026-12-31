import QtQuick
Window {
    id: home
    width: 820; height: 540
    minimumWidth: 780; minimumHeight: 520
    color: "#f4f6f3"
    title: "TimeLens · 控制台"
    property bool hasTray: false
    readonly property bool testing: control.state === "testing"
    readonly property bool offline: control.state === "offline"
    readonly property bool ready: control.state === "paused"
    onClosing: function(event) {
        control.pause()
        if (hasTray) { event.accepted = false; hide() }
    }
    component Label: Text {
        font.family: "Microsoft YaHei UI"
        font.pixelSize: 14
        color: "#52665f"
        renderType: Text.NativeRendering
    }
    component Button: Rectangle {
        id: btn
        required property string caption
        property bool subtle: false
        signal clicked()
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: caption
        Accessible.onPressAction: clicked()
        Keys.onReturnPressed: clicked()
        Keys.onSpacePressed: clicked()
        width: 140; height: 44; radius: 9
        color: subtle ? (hover.containsMouse ? "#dfebe6" : "#edf2ef") : (hover.containsMouse ? "#218369" : "#156652")
        opacity: enabled ? 1 : 0.55
        border.width: activeFocus ? 2 : 0
        border.color: "#ecac49"
        Label { anchors.centerIn: parent; text: btn.caption; font.bold: true; color: btn.subtle ? "#215344" : "white" }
        MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: btn.clicked() }
    }
    Rectangle {
        x: 36; y: 28; width: 38; height: 38; radius: 11; color: "#156652"
        Rectangle {
            anchors.centerIn: parent; width: 24; height: 24; radius: 12; color: "transparent"; border.width: 2; border.color: "white"
            Rectangle { x: 11; y: 5; width: 2; height: 8; color: "white" }
            Rectangle { x: 11; y: 12; width: 7; height: 2; color: "white"; rotation: 24 }
        }
    }
    Label { x: 86; y: 29; text: "TimeLens"; font.family: "Segoe UI"; font.pixelSize: 25; font.bold: true; color: "#14362c" }
    Label { anchors.right: parent.right; anchors.rightMargin: 36; y: 39; text: "WINDOWS    /    M1     ·     开发预览"; font.pixelSize: 12 }
    Rectangle {
        x: 36; y: 92; width: parent.width-72; height: 213; radius: 18; color: "#112f29"; clip: true
        Repeater {
            model: 6
            Rectangle {
                required property int index
                x: parent.width - 169 - 28*index; y: 105 - width/2; width: 100+index*56; height:width
                radius:width/2; color:"transparent"; border.width:1; border.color:"#295247"
            }
        }
        Rectangle {x: 30; y: 30; width: 9; height: 9; radius: 5; color: testing ? "#fdcb7e" : "#87dac0"}
        Label {x: 49; y: 23; text: "控制进程   /   "+(offline?"已断开":testing?"演练中":ready?"已连接":"正在同步"); color: "#b6d8ce"}
        Label {x: 28; y: 58; text: testing?"正在演练暂停操作":"屏幕记录已关闭"; font.pixelSize: 31; font.bold: true; color: "white"}
        Label {x: 30; y: 112; text: "此版本只测试控制指令，不读取屏幕，也不保存历史。"; color: "#c1d8d0"}
        Button {
            x: 30; y: 151; height: 40; subtle: true; enabled: ready || testing || offline
            caption: offline?"重新连接":testing?"立即暂停":ready?"开始演练":"正在同步"
            onClicked: offline? control.reconnect() : testing? control.pause() : control.exercise()
        }
    }
    Rectangle {
        x:36; y:323; width:parent.width-72; height:121; color:"white"; radius:14
        Repeater {
            model: ["紧急暂停","关闭窗口时"]
            Item {
                required property int index
                required property string modelData
                x: 24; y:index*60; width:parent.width-48; height:60
                Label { anchors.verticalCenter: parent.verticalCenter; text:modelData; font.bold:true; color:"#163e33" }
                Label { anchors.right:parent.right; anchors.verticalCenter:parent.verticalCenter
                    text:index===0?(control.shortcut?control.shortcut:"快捷键不可用，请用窗口或托盘暂停"):(home.hasTray?"暂停演练并收起到托盘":"退出应用") }
                Rectangle { width:parent.width; height:1; color:"#e5ebe8"; visible:index===1 }
            }
        }
    }
    Label {x: 36; y: parent.height-57; text:"每次启动或恢复连接后都需要手动开始。"; font.pixelSize:13}
    Button {x: parent.width-146; y: parent.height-68; width:110; caption:"退出应用"; subtle:true; onClicked:Qt.quit()}
}
