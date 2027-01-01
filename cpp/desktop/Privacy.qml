import QtQuick
import QtQuick.Controls.Basic as Controls

Item {
    id: root
    required property var host
    property int editingIndex: -1
    property bool enabling: false
    property string app: ""
    readonly property bool masking: editingIndex >= 0
    readonly property bool dirty: masking && (editor.dirty || enabling)
    readonly property bool picking: picker.visible
    readonly property bool hasCard: policy.items.some(row => row.name.toLowerCase() === "timelenssample.exe")
    readonly property bool editReady: host.editable && !platformUi.demo
    function conceal() {
        picker.close()
        cancelEdit()
    }
    function edit(i, upgrade) {
        const rule = policy.items[i]
        if (!rule || !rule.canSnap) return
        app = rule.name
        editingIndex = i
        enabling = !!upgrade
        editor.begin(rule.masks, app)
    }
    function cancelEdit() {
        editingIndex = -1
        enabling = false
        app = ""
        editor.begin([], "")
    }
    function save() {
        if (!masking || !editReady) return false
        if (!policy.storeMasks(editingIndex,editor.regions,enabling)) {
            host.toast(policy.message || "保存失败。请重新打开隐私中心。")
            return false
        }
        cancelEdit()
        host.toast("已保存应用规则")
        return true
    }
    function testEdit() {
        edit(0)
        editor.clearAll()
        editor.addRect(0.8,0.7,0.2,0.3)
        editor.addRect(0,0,0,0)
        return editor.regions.length === 1 && editor.regions[0].left === 0.2 && save()
    }
    function setMode(i,mode) {
        if (policy.items[i].mode === mode) return
        if (mode === 2) edit(i,true)
        else if (policy.update(i,mode)) host.toast(mode ? "已设为仅活动" : "已排除此应用")
    }
    function openPicker() { picker.open(); policy.discover() }
    Shortcut {
        sequence: "Escape"
        enabled: root.visible && root.masking && !root.host.dialogOpen
        onActivated: root.host.navigate(1)
    }

    Row {
        anchors.right: parent.right; y: 21; spacing: 10; visible: !root.masking
        Action {
            glyph: "refresh"; hint: "重新读取授权文件"
            enabled: root.host.ready || root.host.offline
            onClicked: policy.reload()
        }
        Action {
            glyph: "plus"; label: "添加应用"; filled: true; height: 38
            enabled: root.editReady
            onClicked: root.openPicker()
        }
    }
    Item {
        visible: !root.masking; width: parent.width; y: 104; height: parent.height-y
        Rectangle {
            width: parent.width; height: 82; radius: 12
            color: root.host.activeRecord ? "#fff3f2" : "#f3f3fc"
            Rectangle {
                x: 18; anchors.verticalCenter: parent.verticalCenter; radius: 12
                width: 44; height: width; color: root.host.activeRecord ? "#ffe0dd" : "#e7e6ff"
                Glyph { width: 24; glyph: "shield"; ink: root.host.activeRecord ? "#b32e42" : "#5448c7"; anchors.centerIn: parent }
            }
            Txt {
                x: 78; y: 16; font.bold: true; font.pixelSize: 16
                text: root.host.activeRecord ? "暂停记录后可以修改授权" : "只记录你授权的前台应用"
            }
            Txt {
                x: 78; y: 45; width: parent.width-x-14; quiet: true; font.pixelSize: 13
                text: root.host.activeRecord ? "点击左下角立即暂停，正在处理的截图将被丢弃。"
                   : "仅活动保存应用名和使用时段。截图权限还会保存窗口画面和识别出的文字。"
            }
        }
        Row {
            y: 115; spacing: 10
            Txt { font.bold: true; font.pixelSize: 17; text: "应用规则" }
            Txt {
                quiet: true; anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 13
                text: "已授权 " + policy.allowed + " / " + policy.items.length
            }
        }
        Txt {
            y: 118; anchors.right: parent.right; quiet: true; font.pixelSize: 13
            text: "新添加的应用默认排除"
        }
        Txt {
            visible: !!policy.message; y: 149; width: parent.width - (policy.broken ? 142 : 0); font.pixelSize: 13
            text: policy.message; color: "#b13243"
        }
        Action {
            visible: policy.broken; y: 140; anchors.right: parent.right
            label: "重置授权"; outline: true; danger: true; onClicked: root.host.ask("reset")
        }
        ListView {
            id: rulesList
            y: policy.message ? 189 : 152; width: parent.width
            height: parent.height - y - 114
            clip: true; boundsBehavior: Flickable.StopAtBounds
            model: policy.items
            Controls.ScrollBar.vertical: Controls.ScrollBar {}
            delegate: Item {
                id: ruleItem
                required property var modelData
                required property int index
                width: rulesList.width - 8; height: 86
                readonly property bool photo: modelData.canSnap && modelData.valid
                Rectangle { width: parent.width; height: 1; color: "#e8eaf0" }
                AppMark { x: 2; width: 38; anchors.verticalCenter: parent.verticalCenter; appName: ruleItem.modelData.name }
                Txt {
                    x: 53; y: 19; width: controls.x-x-8; font.bold: true; text: ruleItem.modelData.name
                    font.pixelSize: 15
                }
                Txt {
                    id: pathLabel; x: 53; y: 46; width: controls.x-x-12
                    font.pixelSize: 12; elide: Text.ElideMiddle
                    color: ruleItem.modelData.valid ? "#626981" : "#aa3542"
                    text: ruleItem.modelData.valid ? ruleItem.modelData.path : "应用已变更，请移除后重新添加"
                    HoverHandler { id: pathHover }
                    Controls.ToolTip.text: ruleItem.modelData.path
                    Controls.ToolTip.visible: pathHover.hovered && pathLabel.truncated
                    Controls.ToolTip.delay: 350
                }
                Row {
                    id: controls
                    anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; spacing: 6
                    Rectangle {
                        width: range.width+6; height: 38; color: "#f3f4f8"; radius: 9
                        Row {
                            id: range; anchors.centerIn: parent
                            Repeater {
                                model: ["排除","仅活动","活动与截图"]
                                Action {
                                    required property int index
                                    required property string modelData
                                    label: modelData; typeSize: 13; height: 32
                                    padding: root.host.compact ? 9 : 13; radius: 7
                                    active: ruleItem.modelData.mode === index
                                    enabled: root.editReady && (index === 0 || (ruleItem.modelData.valid &&
                                             (index !== 2 || ruleItem.photo)))
                                    hint: index === 2 && !ruleItem.photo ? "当前版本仅支持部分桌面编辑器截图" : label
                                    onClicked: root.setMode(ruleItem.index,index)
                                }
                            }
                        }
                    }
                    Action {
                        width: root.host.compact ? 82 : 96
                        iconSize: 16; typeSize: 13; glyph: "mask"; enabled: root.editReady && ruleItem.photo
                        label: ruleItem.photo ? ("遮罩 " + ruleItem.modelData.masks.length) : "仅活动"
                        hint: ruleItem.photo ? "编辑此应用的隐私遮罩" : "暂不支持此应用截图"
                        onClicked: root.edit(ruleItem.index)
                    }
                    Action {
                        glyph: "trash"; hint: "移除规则"; enabled: root.editReady
                        onClicked: root.host.ask("forget",ruleItem.index,ruleItem.modelData.name)
                    }
                }
            }
        }
        Column {
            visible: !policy.items.length && !policy.broken
            anchors.horizontalCenter: parent.horizontalCenter
            y: rulesList.y + Math.max(0,(rulesList.height - height)/2)
            spacing: 11
            Glyph { anchors.horizontalCenter: parent.horizontalCenter; width: 38; glyph: "window"; ink: "#817ad8" }
            Txt { anchors.horizontalCenter: parent.horizontalCenter; font.bold: true; font.pixelSize: 17; text: "所有应用都已排除" }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; quiet: true; font.pixelSize: 13
                text: platformUi.demo ? "示例空间无法添加真实应用。" : "点击右上角添加应用，或先用测试卡体验遮罩。"
            }
        }
        Item {
            width: parent.width; height: 104; anchors.bottom: parent.bottom
            Rectangle { width: parent.width; height: 1; color: "#e6e8f1" }
            Txt {
                y: 19; font.pixelSize: 13; quiet: true; width: parent.width-162; wrapMode: Text.Wrap
                text: "浏览器、密码管理器等常见敏感应用已预设排除。部分编辑器支持截图。"
                lineHeight: 1.35
            }
            Txt {
                y: root.host.compact ? 63 : 52; quiet: true; font.pixelSize: 13
                text: "应用更新后需重新添加。规则保存在本机，开始记录前会再次确认。"
            }
            Action {
                anchors.right: parent.right; y: 15; outline: true; glyph: "window"
                enabled: !platformUi.demo && (root.hasCard || root.editReady)
                label: root.hasCard ? "打开测试卡" : "添加测试卡"
                onClicked: {
                    if (root.hasCard) {
                        if (!platformUi.openCard()) root.host.toast("找不到随附的测试卡")
                    } else if (policy.addSample()) root.host.toast("已添加测试卡，点击「活动与截图」设置遮罩")
                }
            }
        }
    }
    MaskPreview {
        id: editor; objectName: "maskEditor"
        visible: root.masking; anchors.fill: parent
        compact: root.host.compact; enabling: root.enabling
        onSaveRequested: root.save()
        onBackRequested: root.host.navigate(1)
    }
    Controls.Popup {
        id: picker
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent; height: 490; width: 570
        padding: 24; modal: true; focus: true
        Controls.Overlay.modal: Rectangle { color: "#660e1630" }
        background: Rectangle { color: "#fff"; radius: 16 }
        onClosed: policy.forgetCandidates()
        contentItem: Item {
            Txt { font.bold: true; font.pixelSize: 20; text: "添加运行中的应用" }
            Action { anchors.right: parent.right; glyph: "close"; hint: "关闭"; onClicked: picker.close() }
            Txt { y: 46; quiet: true; font.pixelSize: 13; text: "仅读取可见应用的路径，不读取窗口标题或画面。添加后默认排除。" }
            ListView {
                id: candidateList
                y: 86; width: parent.width; height: parent.height - y - 70
                model: policy.candidates; clip: true
                Controls.ScrollBar.vertical: Controls.ScrollBar {}
                delegate: Item {
                    id: candidate
                    required property var modelData
                    required property int index
                    width: candidateList.width - 10; height: 66
                    AppMark { x: 4; anchors.verticalCenter: parent.verticalCenter; appName: candidate.modelData.name }
                    Txt { x: 52; y: 11; width: parent.width-150; font.bold: true; text: candidate.modelData.name }
                    Txt { x: 52; y: 35; width: parent.width-150; font.pixelSize: 12; quiet: true; elide: Text.ElideMiddle; text: candidate.modelData.path }
                    Action {
                        anchors.right: parent.right; y: 16; label: "添加"; outline: true; height: 32; typeSize: 13
                        onClicked: { policy.addCandidate(candidate.index); picker.close() }
                    }
                }
            }
            Txt { visible: !candidateList.count; anchors.centerIn: parent; quiet: true; text: "没有其他可添加的窗口，可从本机选择程序。" }
            Action { anchors.bottom: parent.bottom; glyph: "refresh"; label: "刷新"; onClicked: policy.discover() }
            Action {
                anchors.bottom: parent.bottom; anchors.right: parent.right; outline: true; glyph: "folder"; label: "选择本机 .exe"
                onClicked: { picker.close(); policy.choose() }
            }
        }
    }
}
