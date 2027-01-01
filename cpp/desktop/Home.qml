import QtQuick
import QtQuick.Controls.Basic as Controls

Window {
    id: home
    width: 1184
    height: 764
    minimumWidth: 920
    minimumHeight: 630
    color: "#ffffff"
    title: platformUi.demo ? "TimeLens  ·  示例空间" : "TimeLens"
    readonly property bool compact: width < 1060
    readonly property int side: compact ? 166 : 196
    readonly property int pad: compact ? 20 : 30
    readonly property bool ready: control.state === "paused"
    readonly property bool offline: control.state === "offline"
    readonly property bool activeRecord: control.state === "running" || control.state === "starting"
    readonly property bool editing: page === 1 && privacy.masking
    readonly property bool expanded: page === 0 && timeline.expanded
    readonly property bool editable: (ready || offline) && !policy.broken
    readonly property bool canStart: ready && !control.busy && !editing && !platformUi.demo
    readonly property bool dialogOpen: concealed || confirm.visible || privacy.picking
    readonly property string reason: control.info.reason || ""
    readonly property string stateLabel: ({
        "offline": "进程已断开", "connecting": "正在连接", "starting": "正在启动",
        "paused": control.busy ? "正在清理" : "记录已暂停", "running": "记录已开启",
        "stopping": "正在暂停", "erasing": "正在删除"
    })[control.state] || "未连接"
    readonly property var reasonMap: ({
        expired:"定时记录已结束", waiting:"等待授权应用进入前台", settling:"等待窗口稳定", processing:"正在本机识别", saved:"已保存一张画面",
        duplicate:"画面相似，已跳过", sensitive:"检测到敏感信息，已丢弃", blank:"未读到文字，已跳过",
        unavailable:"无法获取此窗口，已跳过", limit:"画面过大，已跳过", activity:"正在记录前台时段",
        idle:"空闲中，已停止采样", policy:"授权文件已变更，请重新读取", identity:"应用已更新，请重新添加",
        empty:"尚未选择授权应用", ocr:"识别失败，请检查中英文 OCR 语言组件",
        session:"当前会话不可用，请检查锁屏或远程连接", full:"已达到存储上限或磁盘空间不足",
        storage:"无法打开加密库，请检查密钥、文件与磁盘", connection:"与记录进程的连接已断开",
        resources:"系统资源达到上限，已停止。请重新连接并确认授权。", timeout:"记录进程响应超时", disconnected:"记录进程连接中断", busy:"仍在释放上次采集资源"
    })
    readonly property string detail: control.state === "connecting" ? "连接本机记录进程"
        : control.state === "erasing" ? "请稍候" : control.state === "stopping" ? "已撤回采集授权"
        : control.busy && ready ? "正在丢弃在途画面" : reasonMap[reason] ||
          (policy.allowed ? "已授权 " + policy.allowed + " 个应用" : "默认排除所有应用")
    readonly property bool attention: offline || (ready &&
        ["policy","identity","session","full","empty","ocr","busy","storage"].includes(reason))
    property bool concealed: false
    property int minutes: 60
    property int page: 0
    property bool favorites: false
    property string prompt: ""
    property var targetId: 0
    property string targetName: ""
    property int pendingPage: -1
    property string toastText: ""
    function toast(message) {
        toastText = message
        toastTimer.restart()
    }
    function navigate(destination) {
        if (editing && privacy.dirty) {
            pendingPage = destination
            ask("discard")
            return
        }
        privacy.cancelEdit()
        timeline.stop()
        if (destination === 1) {
            control.pause()
            policy.cancel()
        }
        favorites = destination === 3
        page = favorites ? 0 : destination
        if (page === 0) timeline.reset()
        workspace.forceActiveFocus()
    }
    function ask(kind, id, title) {
        if (confirm.visible) return
        timeline.stop()
        if (["remove", "recent", "clear"].includes(kind)) control.pause()
        if (kind === "start") {
            minutes = 60
            if (!canStart || !policy.prepare()) {
                navigate(1)
                if (policy.message.length) toast(policy.message)
                return
            }
        }
        targetId = id || 0
        targetName = title || ""
        prompt = kind
        confirm.open()
    }
    function commit() {
        const kind = prompt
        if (kind === "start") {
            if (policy.activate(minutes)) navigate(0)
            else { navigate(1); toast(policy.message) }
        } else if (kind === "discard") {
            privacy.cancelEdit()
            if (pendingPage !== -1) navigate(pendingPage)
            pendingPage = -1
        } else if (kind === "reset") {
            if (policy.resetBroken()) toast("授权已重置，所有应用都已排除")
        } else if (kind === "forget") {
            if (policy.update(targetId, -1)) toast("已移除应用规则")
        } else if (["remove", "recent", "clear"].includes(kind)) {
            if (!ready || control.busy) return
            control.erase(targetId, kind)
        }
        confirm.close()
    }
    function hideContents() {
        confirm.close()
        policy.cancel()
        privacy.conceal()
        timeline.stop()
        library.setVisible(false)
        timeline.reset()
        toastTimer.stop()
    }
    onVisibleChanged: {
        if (!visible) hideContents()
        else library.setVisible(page === 0 && !concealed)
    }
    onPageChanged: library.setVisible(visible && page === 0 && !concealed)
    onVisibilityChanged: {
        if (home.visibility === Window.Minimized && !platformUi.trayReady && activeRecord) control.pause()
    }
    onClosing: function(event) {
        control.pause()
        if (platformUi.trayReady) { event.accepted = false; hide() }
    }
    Connections {
        target: platformUi
        function onPrivacyRequested() {
            home.concealed=true
            home.hideContents()
        }
        function onStopRequested() {
            confirm.close()
            policy.cancel()
            timeline.stop()
            if (home.visible) home.toast("已请求暂停记录")
        }
    }
    Connections {
        target: control
        function onErased(count) { home.toast(count ? "已删除 " + count + " 条记录" : "没有需要删除的记录") }
        function onTransportFailure() {
            confirm.close()
            timeline.stop()
            policy.cancel()
        }
    }
    // Self-test and preview invoke the same handlers as the normal buttons.
    function exercise(step) {
        switch(step) {
        case "day": case "preview-day": timeline.selectDay(0); return true
        case "hour": case "preview-hour": timeline.selectHour(9); return true
        case "playPair":
            if (timeline.rows.length!==2) return false
            timeline.speedIndex=2
            timeline.togglePlay()
            return timeline.playing && timeline.index===1
        case "playedPair": return !timeline.playing && timeline.index===0
        case "olderBoundary": timeline.select(timeline.rows.length-1); timeline.move(1); return true
        case "newerBoundary": timeline.select(0); timeline.move(-1); return true
        case "resumeBoundary": timeline.select(0); timeline.speedIndex=2; timeline.togglePlay(); return true
        case "resumed": return timeline.playing && timeline.selectedId===58
        case "halt": timeline.stop(); return !timeline.playing
        case "apps": library.readApplications(); return true
        case "oneApp": timeline.program="Code.exe"; timeline.apply(); return true
        case "allApps": timeline.reset(); return true
        case "wideQuery": timeline.query="ＡＬＰＩＮＥ"; return true
        case "begin": timeline.query = "山野"; return true
        case "move":
            timeline.select(1)
            timeline.move(-1)
            if (timeline.index !== 0) return false
            timeline.toggleText()
            return true
        case "hit": return timeline.testHit()
        case "photo": timeline.toggleText(); return !timeline.reading
        case "preview-zoom": case "zoom": return timeline.testZoom()
        case "shrink": timeline.toggleExpanded(); return !timeline.expanded
        case "star": timeline.pin(); navigate(3); return true
        case "miss": timeline.query = "NO_MATCH_2468"; return true
        case "rules": navigate(1); return page === 1
        case "mask": return privacy.testEdit()
        case "settings": case "preview-settings": navigate(2); return page === 2
        case "return": navigate(0); return !favorites
        case "empty": return !timeline.rows.length && !timeline.expanded
        case "conceal": case "preview-curtain": platformUi.conceal(); return concealed
        case "reveal": reveal(); return !concealed
        case "preview-privacy": navigate(1); return true
        case "preview-mask": navigate(1); privacy.edit(0); return editing
        case "preview-confirm": navigate(1); ask("start"); return prompt === "start"
        case "preview-text": timeline.toggleText(); return true
        case "preview-search": timeline.query = "山野"; return true
        case "preview-enlarge": timeline.expanded = true; return true
        case "preview-favorite": navigate(3); return true
        case "preview-activity": timeline.select(2); return true
        }
        return false
    }

    function reveal() {
        if (!platformUi.canReveal()) return
        concealed=false
        navigate(0)
        library.setVisible(visible)
    }
    Shortcut { sequence: "Ctrl+Shift+L"; enabled: !home.concealed; onActivated: platformUi.conceal() }
    Column {
        visible: home.concealed; anchors.centerIn: parent; spacing: 18
        Glyph { width: 42; anchors.horizontalCenter: parent.horizontalCenter; glyph: "lock"; ink: "#564bd6" }
        Txt { anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 22; font.bold: true; text: "历史已隐藏" }
        Txt { anchors.horizontalCenter: parent.horizontalCenter; quiet: true; text: "重新显示后仍会保持暂停。" }
        Action { anchors.horizontalCenter: parent.horizontalCenter; outline: true; label: "显示时间轴"; glyph: "eye"; onClicked: home.reveal() }
    }
    Rectangle {
        id: rail
        visible: !home.expanded && !home.concealed
        width: home.side; height: parent.height; color: "#f6f7fb"
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: "#e7e9f1" }
        Rectangle {
            x: home.compact ? 16 : 21; y: 24; width: 34; height: 34; radius: 10; color: "#5549d6"
            Glyph { anchors.centerIn: parent; glyph: "clock"; width: 25; ink: "white" }
            Txt { x: 44; anchors.verticalCenter: parent.verticalCenter; font.family: "Segoe UI"; font.pixelSize: 21; font.bold: true; text: "TimeLens" }
        }
        Column {
            x: 12; y: 94; width: parent.width - 24; spacing: 5
            Repeater {
                model: [["clock","时间轴",0],["star","我的收藏",3],["shield","隐私中心",1],["gear","设置",2]]
                Action {
                    required property var modelData
                    width: parent.width; height: 44; leftAligned: true
                    glyph: modelData[0]; label: modelData[1]
                    active: modelData[2] === (home.page === 0 && home.favorites ? 3 : home.page)
                    onClicked: home.navigate(modelData[2])
                }
            }
        }
        Action {
            visible: !platformUi.demo
            x: 12; y: status.y - 50; width: parent.width-24
            typeSize: 13; glyph: "lock"; label: "隐藏历史"; hint: "暂停并隐藏  Ctrl + Shift + L"; leftAligned: true
            enabled: !home.editing
            onClicked: platformUi.conceal()
        }
        Column {
            id: status
            x: home.compact ? 14 : 18; width: parent.width - x*2
            anchors.bottom: parent.bottom; anchors.bottomMargin: 22; spacing: 12
            Rectangle { width: parent.width; height: 1; color: "#e1e4ee" }
            Row {
                spacing: 8
                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 16; glyph: platformUi.demo ? "eye" : home.activeRecord ? "dot" : home.offline ? "info" : "pause"
                    solid: home.activeRecord; ink: home.activeRecord ? "#c3354a" : home.offline ? "#bb463a" : "#626981"
                }
                Txt { text: platformUi.demo ? "示例空间" : home.stateLabel; font.bold: true }
            }
            Txt {
                width: parent.width; quiet: !home.attention; color: home.attention && !platformUi.demo ? "#a33440" : "#626981"
                font.pixelSize: 12; elide: Text.ElideNone; wrapMode: Text.Wrap; lineHeight: 1.28
                text: platformUi.demo ? "仅包含合成画面，关闭后清空。"
                    : (home.activeRecord && control.info.app ? control.info.app + "\n" : "") + home.detail
            }
            Txt {
                visible: home.activeRecord && !!control.info.remaining
                width: parent.width; font.pixelSize: 12; quiet: true
                text: "约 " + (control.info.remaining || 0) + " 分钟后暂停"
            }
            Action {
                width: parent.width; height: 38
                objectName: "recordButton"
                filled: home.activeRecord; danger: home.activeRecord; outline: !filled
                label: platformUi.demo ? "退出示例" : home.offline ? "重新连接" : home.activeRecord ? "立即暂停"
                        : !policy.allowed ? "设置授权" : "开始记录"
                glyph: platformUi.demo ? "exit" : home.offline ? "refresh" : home.activeRecord ? "pause" : !policy.allowed ? "shield" : "play"
                enabled: platformUi.demo || home.offline || home.canStart || home.activeRecord
                onClicked: {
                    if (platformUi.demo) Qt.quit()
                    else if (home.offline) control.reconnect()
                    else if (home.activeRecord) platformUi.stopNow()
                    else if (!policy.allowed) home.navigate(1)
                    else home.ask("start")
                }
            }
        }
    }

    Item {
        id: workspace
        visible: !home.concealed
        x: home.expanded ? 16 : home.side + home.pad
        width: home.width - x - (home.expanded ? 16 : home.pad)
        height: home.height
        Row {
            visible: !home.expanded; y: 23; spacing: 12
            Txt {
                text: home.page === 1 ? (home.editing ? "隐私遮罩" : "隐私中心") :
                    home.page === 2 ? "设置" : home.favorites ? "我的收藏" : "时间轴"
                font.bold: true; font.pixelSize: 24
            }
            Rectangle {
                visible: platformUi.demo; anchors.verticalCenter: parent.verticalCenter
                width: 74; height: 24; radius: 6; color: "#efeeff"
                Txt { text: "示例数据"; color: "#5449c9"; font.pixelSize: 12; anchors.centerIn: parent }
            }
        }
        Rectangle { y: 79; width: parent.width; height: 1; color: "#e7e9f1"; visible: !home.expanded }
        Timeline { objectName: "historyView"; id: timeline; host: home; anchors.fill: parent; visible: home.page === 0 }
        Privacy { objectName: "privacyView"; id: privacy; host: home; anchors.fill: parent; visible: home.page === 1 }
        Preferences { host: home; anchors.fill: parent; visible: home.page === 2 }
    }
    Controls.Popup {
        id: confirm
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        property bool start: home.prompt === "start"
        property bool deleting: ["remove","recent","clear"].includes(home.prompt)
        property var approvals: policy.items.filter(row => row.mode > 0)
        property var titles: ({"start":"确认本次记录", "remove":"删除这条记录？", "recent":"删除最近 15 分钟？",
            "clear":"清空全部记录？", "discard":"放弃遮罩修改？","reset":"重置应用授权？","forget":"移除这条规则？"})
        property var copy: ({
            start:"授权适用于下列应用的所有合格前台窗口。截图覆盖整个窗口，遮罩后在本机识别文字。敏感信息可能漏检。",
            remove:"将删除选中的记录和关联图片、识别文字及收藏。此操作无法撤销。",
            recent:"将删除最近 15 分钟的所有记录，包括这段时间内仍在进行的完整活动时段和收藏。此操作无法撤销。",
            clear:"将删除此设备上的所有时间轴记录、图片、识别文字和收藏。应用规则会保留。此操作无法撤销。",
            discard:"尚未保存的修改将丢失。原来的遮罩仍会保留。",
            reset:"将覆盖损坏的授权文件并排除所有应用。已保存的时间轴不受影响。",
            forget:"将移除此应用的规则和遮罩，以后默认排除。历史记录会保留。"
        })
        width: 500; height: start ? 354 + Math.min(198, approvals.length*62) : 252
        padding: 26
        modal: true; focus: true; closePolicy: Controls.Popup.CloseOnEscape
        Controls.Overlay.modal: Rectangle { color: "#660e1630" }
        background: Rectangle { color: "white"; radius: 16 }
        onOpened: cancelBtn.forceActiveFocus()
        onClosed: policy.cancel()
        contentItem: Item {
            Txt { font.bold: true; font.pixelSize: 20; text: confirm.titles[home.prompt] || "" }
            Txt {
                y: 44; width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.4; quiet: true
                text: confirm.copy[home.prompt] || ""
            }
            ListView {
                visible: confirm.start; y: 112; width: parent.width; height: Math.min(198,confirm.approvals.length*62)
                clip: true; model: confirm.approvals
                Controls.ScrollBar.vertical: Controls.ScrollBar {}
                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width - 8; height: 60; radius: 8; color: "#f7f8fb"
                    AppMark { x: 10; anchors.verticalCenter: parent.verticalCenter; appName: modelData.name }
                    Txt { x: 56; y: 9; width: parent.width - 244; font.bold: true; text: modelData.name }
                    Txt {
                        id: appPath; x: 56; y: 32; width: parent.width - 66; font.pixelSize: 12; elide: Text.ElideMiddle
                        quiet: true; text: modelData.path
                        HoverHandler { id: pathHover }
                        Controls.ToolTip {
                            visible: pathHover.hovered && appPath.truncated && confirm.visible
                            text: appPath.text; delay: 350; width: Math.min(implicitWidth,home.width-110)
                            contentItem: Text { text: appPath.text; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText; color: "#303756" }
                        }
                    }
                    Txt {
                        anchors.right: parent.right; anchors.rightMargin: 12; y: 9; font.pixelSize: 13
                        color: modelData.mode === 2 && !modelData.masks.length ? "#a34d13" : "#5045c4"
                        text: modelData.mode === 2 ? "截图与文字  ·  " + (modelData.masks.length ? modelData.masks.length+" 处遮罩" : "无遮罩") : "仅活动"
                    }
                }
            }
            Row {
                visible: confirm.start; y: parent.height-150; spacing: 4
                Txt { anchors.verticalCenter: parent.verticalCenter; text: "自动暂停"; font.bold: true; font.pixelSize: 13; width: 72 }
                Repeater {
                    model: [[15,"15 分钟"],[30,"30 分钟"],[60,"1 小时"],[120,"2 小时"],[0,"手动"]]
                    Action {
                        required property var modelData
                        label: modelData[1]; active: home.minutes===modelData[0]
                        typeSize: 13; padding: 10; height: 33
                        onClicked: home.minutes=modelData[0]
                    }
                }
            }
            Txt {
                width: parent.width; y: parent.height-96; quiet: true; font.pixelSize: 13
                wrapMode: Text.Wrap; maximumLineCount: 2; lineHeight: 1.3
                text: confirm.start ? "历史保留 7 天，达到 5 GiB 会暂停。可用左下角或托盘随时暂停。"
                    : home.targetName || (confirm.deleting ? "删除期间将保持暂停。" : "")
            }
            Row {
                anchors.bottom: parent.bottom; anchors.right: parent.right; spacing: 10
                Action { id: cancelBtn; label: "取消"; outline: true; onClicked: confirm.close() }
                Action {
                    objectName: "confirmButton"
                    filled: true; danger: !confirm.start
                    label: confirm.start ? "确认并开始" : home.prompt === "discard" ? "放弃修改" :
                           home.prompt === "reset" ? "重置授权" : home.prompt === "forget" ? "移除规则" : "确认删除"
                    enabled: confirm.start ? home.canStart : !confirm.deleting || (home.ready && !control.busy)
                    onClicked: home.commit()
                }
            }
        }
    }
    Action {
        visible: home.expanded && home.activeRecord && !home.concealed
        x: 25; y: 25; filled: true; danger: true; glyph: "pause"; label: "立即暂停"; onClicked: platformUi.stopNow()
    }
    Timer { id: toastTimer; interval: 3200 }
    Rectangle {
        visible: toastTimer.running && !home.dialogOpen
        anchors.horizontalCenter: parent.horizontalCenter; y: parent.height-72
        width: Math.min(home.width-80, toastLabel.implicitWidth+40); height: 42; radius: 10; color: "#25304b"
        Txt { id: toastLabel; anchors.centerIn: parent; color: "white"; font.pixelSize: 13; text: home.toastText }
    }
}
