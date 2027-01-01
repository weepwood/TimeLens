import QtQuick
import QtQuick.Controls.Basic as Controls

Item {
    id: root
    required property var host
    readonly property real bytes: Number(control.info.bytes || 0)
    readonly property bool canDelete: host.ready || host.activeRecord
    readonly property string size: host.offline ? "进程已断开" :
        (bytes < 1048576 ? (bytes/1024).toFixed(0) + " KiB" : (bytes/1048576).toFixed(1) + " MiB") + "  /  5 GiB"
    component BlockTitle: Txt { font.pixelSize: 17; font.bold: true }
    component Setting: Item {
        required property string name
        required property string value
        width: parent.width; height: 44
        Txt { y: 11; text: parent.name; font.pixelSize: 14 }
        Txt { y: 11; x: 152; width: parent.width - x; text: parent.value; horizontalAlignment: Text.AlignRight; quiet: true }
        Rectangle { width: parent.width; height: 1; y: parent.height-1; color: "#eceef4" }
    }
    Txt { anchors.right: parent.right; y: 32; quiet: true; font.pixelSize: 13; text: "Windows    /    Qt    /    M2.1 预览版" }
    Flickable {
        y: 80; width: parent.width; height: parent.height-y
        contentHeight: column.implicitHeight+54; clip: true; boundsBehavior: Flickable.StopAtBounds
        Controls.ScrollBar.vertical: Controls.ScrollBar {}
        Column {
            id: column
            width: parent.width - 16; y: 24; spacing: 0
            BlockTitle { text: "运行控制"; height: 38 }
            Setting { name: "紧急暂停"; value: platformUi.demo ? "示例空间不占用快捷键" : (platformUi.shortcut || "快捷键已被占用，请使用界面或托盘") }
            Setting { name: "关闭窗口"; value: platformUi.trayReady ? "暂停记录并收起到托盘" : "退出应用" }
            Setting { name: "暂停后恢复"; value: "需手动确认授权，重连或解锁不会自动开始" }
            Setting {
                name: "本地文字识别"
                value: root.host.offline ? "等待记录进程" : control.info.packaged ?
                    "Windows OCR  ·  已检测到包身份" : "Windows OCR  ·  便携版兼容性取决于系统"
            }
            Setting { name: "本次记录"; value: (control.info.shots || 0)+" 张已保存    ·    "+(control.info.dropped || 0)+" 张跳过" }
            Item { width: parent.width; height: 37 }
            Item {
                width: parent.width; height: 42
                BlockTitle { text: "本地存储" }
                Txt { anchors.right: parent.right; y: 2; quiet: true; text: root.size }
            }
            Rectangle {
                width: parent.width; height: 7; radius: 4; color: "#eceef5"
                Rectangle {
                    height: 7; radius: 4; color: "#6054d8"
                    width: parent.width*Math.min(1,root.bytes/5368709120)
                }
            }
            Item { width: parent.width; height: 18 }
            Txt {
                width: parent.width; font.pixelSize: 13; lineHeight: 1.5; wrapMode: Text.Wrap; quiet: true
                text: "图片、文字与索引保存在本机加密库。记录保留 7 天，包括收藏。达到容量限制或磁盘可用空间低于 512 MiB 时暂停记录。这里显示数据库已使用的空间，不含临时日志。"
            }
            Item { width: parent.width; height: 22 }
            Row {
                spacing: 12
                Action { enabled: root.canDelete; label: "删除最近 15 分钟"; outline: true; glyph: "trash"; onClicked: root.host.ask("recent") }
                Action { enabled: root.canDelete; label: "清空全部记录"; danger: true; outline: true; onClicked: root.host.ask("clear") }
            }
            Item { width: parent.width; height: 34 }
            BlockTitle { text: "查找与回放"; height: 38 }
            Setting { name: "搜索"; value: "Ctrl+F 搜索应用或文字，多个关键词用空格分隔" }
            Setting { name: "按时间定位"; value: "选择日期后点小时分布图，点同一时段可返回全天" }
            Setting { name: "浏览"; value: "← → 切换记录，Home 和 End 跳转到本页两端" }
            Setting { name: "回放"; value: "选中记录后按空格播放或暂停，点倍速切换快慢" }
            Setting { name: "原图"; value: "双击放大，滚轮缩放，拖动平移，Ctrl+0 复位" }
            Setting { name: "文字"; value: "F3 定位下一处匹配，Shift+F3 返回上一处" }
            Item { width: parent.width; height: 16 }
            Item { width: parent.width; height: 20 }
            Row {
                spacing: 12
                Action {
                    outline: true; label: platformUi.demo ? "退出示例" : "退出 TimeLens"; glyph: "exit"
                    onClicked: { control.pause(); Qt.quit() }
                }
                Action {
                    visible: !platformUi.demo; glyph: "eye"; label: "查看示例"
                    onClicked: if (!platformUi.launchExample()) root.host.toast("无法启动示例空间")
                }
            }
        }
    }
}
