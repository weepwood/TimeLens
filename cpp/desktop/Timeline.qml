import QtQuick
import QtQuick.Controls.Basic as Controls

Item {
    id: tl
    required property var host
    property alias query: search.text
    property string program: ""
    property int offset: -1
    property int hour: -1
    property int speedIndex: 0
    readonly property var speeds: [1,1.5,2,0.5]
    readonly property bool dayOpen: offset>=0 && !expanded && !host.offline
    readonly property int topOfResults: dayOpen ? 208 : 146
    function selectDay(value) {
        offset=value
        hour=-1
        apply()
    }
    function selectHour(value) {
        hour=hour===value ? -1 : value
        apply()
    }
    function clock(h) { return (h<10?"0":"")+h+":00" }
    property bool pictures: false
    property bool expanded: false
    property bool playing: false
    property int pendingTurn: 0
    property bool resumeOnTurn: false
    readonly property bool earlier: viewing && (index+1<rows.length || library.more)
    readonly property bool later: viewing && (index>0 || library.page>1)
    property bool reading: false
    property bool following: true
    property int index: 0
    property var selectedId: 0
    property var fullId: 0
    readonly property var rows: library.rows
    readonly property var current: rows[index] || ({ id:0, app:"", name:"", date:"", time:"", picture:false })
    readonly property bool showZoom: expanded && current.picture && !reading
    readonly property bool compact: host.compact
    readonly property bool viewing: !!rows.length
    readonly property bool filtered: query.length || program.length || host.favorites || offset>=0 || pictures
    readonly property bool firstRun: !viewing && !filtered && !library.loading && !library.error && !host.offline
    readonly property bool canSeek: visible && viewing && !search.activeFocus && !paper.editing && !host.dialogOpen && !dates.visible && !appMenu.visible
    readonly property var datesList: ["全部日期","今天","昨天","前天"]
    function dayLabel(value) {
        if (value<3) return datesList[value+1]
        let d=new Date()
        d.setDate(d.getDate()-value)
        return Qt.formatDate(d,"M 月 d 日")
    }
    function friendly(app) {
        return ({"code.exe":"VS Code","notepad.exe":"记事本","mspaint.exe":"画图","winword.exe":"Word",
            "powerpnt.exe":"PowerPoint","timelenssample.exe":"TimeLens 测试卡"})[app.toLowerCase()] || app.replace(/\.exe$/i,"")
    }
    function imageUrl(id, variant) {
        return id ? ("image://history/" + library.epoch + "/" + id + "/" + variant) : ""
    }
    function reset() {
        stop()
        program=""
        offset=-1
        hour=-1
        pictures=false
        search.clear()
        apply()
    }
    function stop() {
        pendingTurn=0
        resumeOnTurn=false
        playing=false
        reading=false
        expanded=false
        dates.close()
        appMenu.close()
        library.showText(0)
    }
    function apply() {
        selectedId=0
        following=true
        stop()
        library.filter(query,host.favorites,pictures,offset,program,hour)
        if (rows.length) select(0)
    }
    function select(i,automatic) {
        if (i<0 || i>=rows.length) return
        if (!automatic) { playing=false; following=i===0 }
        index=i
        selectedId=rows[i].id
        if (!rows[i].picture && reading) { reading=false; library.showText(0) }
        if (reading) library.showText(selectedId)
        if (fullId!==selectedId) {
            fullId=0
            if (rows[i].picture) detailTimer.restart()
        }
        if (!automatic && !search.activeFocus) tl.forceActiveFocus()
    }
    function turn(delta,resume) {
        if (pendingTurn || library.loading || !rows.length) return
        if (delta>0 ? !library.more : library.page<=1) { playing=false; return }
        pendingTurn=delta
        resumeOnTurn=!!resume
        playing=false
        following=false
        reading=false
        library.showText(0)
        if (delta>0) library.older()
        else library.newer()
    }
    function move(delta) {
        if (!rows.length) return
        if (index+delta<0 || index+delta>=rows.length) turn(delta,false)
        else select(index+delta)
    }
    function toggleExpanded() {
        playing=false
        following=false
        expanded=!expanded
        tl.forceActiveFocus()
    }
    function zoomBy(factor) {
        if (!showZoom) return
        photo.zoomTo(photo.zoom*factor)
    }
    function testZoom() {
        if (!photo.ready) return false
        if (!expanded) toggleExpanded()
        photo.zoomTo(2)
        return photo.zoom===2
    }
    function testHit() { return reading && paper.selection==="山野" }
    function togglePlay() {
        if (playing) { playing=false; return }
        if (index===0 && library.page===1) select(rows.length-1)
        if (reading) library.showText(0)
        reading=false
        following=false
        playing=true
    }
    function toggleText() {
        if (!current.picture) return
        playing=false
        following=false
        reading=!reading
        library.showText(reading ? selectedId : 0)
    }
    function pin() {
        if (selectedId) control.pin(selectedId,!current.pinned)
    }
    onRowsChanged: {
        if (!rows.length) {
            if (!pendingTurn || host.offline || !visible) stop()
            selectedId=0
            index=0
            fullId=0
            return
        }
        if (pendingTurn) {
            const destination=pendingTurn>0 ? 0 : rows.length-1
            pendingTurn=0
            select(destination,true)
            playing=resumeOnTurn
            resumeOnTurn=false
            return
        }
        let i=following && !reading && !expanded ? 0 : rows.findIndex(r => r.id===selectedId)
        if (i<0) {
            i=Math.min(index,rows.length-1)
            playing=false
            reading=false
            library.showText(0)
        }
        if (selectedId!==rows[i].id || index!==i) select(i,true)
    }
    Connections {
        target: library
        function onStatusChanged() {
            if (tl.pendingTurn && !library.loading && library.error) tl.stop()
        }
    }
    Timer { id: detailTimer; interval: 75; onTriggered: tl.fullId=tl.current.picture ? tl.current.id : 0 }
    Timer {
        interval: Math.round(2600/tl.speeds[tl.speedIndex]); repeat: true; running: tl.playing && tl.visible
        onTriggered: {
            if (tl.index>0) tl.select(tl.index-1,true)
            else if (library.page>1) { tl.turn(-1,true); return }
            if (tl.index===0 && library.page===1) tl.playing=false
        }
    }
    Shortcut {
        sequence: "Ctrl+F"; enabled: tl.visible && !tl.host.dialogOpen
        onActivated: { tl.stop(); search.forceActiveFocus(); search.selectAll() }
    }
    Shortcut { sequence: "Ctrl+="; enabled: tl.canSeek && tl.showZoom; onActivated: tl.zoomBy(1.25) }
    Shortcut { sequence: "Ctrl+-"; enabled: tl.canSeek && tl.showZoom; onActivated: tl.zoomBy(.8) }
    Shortcut { sequence: "Ctrl+0"; enabled: tl.canSeek && tl.showZoom; onActivated: photo.fitWindow() }
    Keys.onSpacePressed: event => {
        if (tl.activeFocus && tl.canSeek && !tl.reading && !tl.expanded && (tl.rows.length>1 || library.page>1)) {
            if (!event.isAutoRepeat) tl.togglePlay()
        } else event.accepted=false
    }
    Shortcut { sequence: "Home"; enabled: tl.canSeek; onActivated: tl.select(0) }
    Shortcut { sequence: "End"; enabled: tl.canSeek; onActivated: tl.select(tl.rows.length-1) }
    Shortcut { sequence: "Left"; enabled: tl.canSeek; onActivated: tl.move(1) }
    Shortcut { sequence: "Right"; enabled: tl.canSeek; onActivated: tl.move(-1) }
    Shortcut {
        sequence: "Escape"; enabled: tl.visible && !tl.host.dialogOpen && !dates.visible && !appMenu.visible
        onActivated: {
            if (tl.expanded) tl.expanded=false
            else if (tl.reading) tl.toggleText()
            else { tl.playing=false; search.clear(); tl.forceActiveFocus() }
        }
    }
    Rectangle {
        anchors.right: parent.right; y: 21; width: Math.min(parent.width*0.46,362); height: 39
        visible: !tl.expanded; radius: 10
        color: search.activeFocus ? "#fff" : "#f7f8fb"
        border.color: search.activeFocus ? "#6558da" : "#e6e8f1"
        Glyph { x: 13; glyph: "search"; ink: "#72788f"; anchors.verticalCenter: parent.verticalCenter }
        TextInput {
            id: search
            x: 40; width: parent.width-(text.length ? 82 : 104); height: parent.height
            verticalAlignment: TextInput.AlignVCenter; clip: true; maximumLength: 128
            selectByMouse: true; activeFocusOnTab: true; color: "#1d2437"; font.pixelSize: 14
            selectionColor: "#564bd6"; font.family: "Microsoft YaHei UI"
            Accessible.name: "搜索应用或画面文字"
            Txt {
                text: "搜索应用或画面文字"; font.pixelSize: 13; quiet: true
                visible: !search.text.length; anchors.verticalCenter: parent.verticalCenter
            }
            onAccepted: tl.forceActiveFocus()
            onTextChanged: tl.apply()
        }
        Txt {
            visible: !search.text.length; anchors.right: parent.right; anchors.rightMargin: 13
            anchors.verticalCenter: parent.verticalCenter; font.pixelSize: 12; quiet: true; text: "Ctrl F"
        }
        Action { visible: !!search.text.length; x: parent.width-37; y: 1; hint: "清除搜索"; glyph: "close"; onClicked: search.clear() }
    }
    Item {
        y: 96; width: parent.width; height: 35; visible: !tl.expanded && !tl.firstRun && !tl.host.offline
        Row {
            spacing: 6
            Action {
                glyph: "calendar"; label: tl.dayLabel(tl.offset); outline: true; active: tl.offset>=0; typeSize: 13; padding: 12; height: 33
                onClicked: dates.open()
                Controls.Popup {
                    id: dates
                    y: 40; x: 0; width: 160; height: 320; padding: 7; focus: true
                    background: Rectangle { color: "white"; border.color: "#dde0eb"; radius: 10 }
                    contentItem: Column {
                        Repeater {
                            model: 9
                            Action {
                                required property int index
                                width: parent.width; height: 34; typeSize: 13; leftAligned: true
                                label: tl.dayLabel(index-1); active: tl.offset===index-1
                                onClicked: { dates.close(); tl.selectDay(index-1) }
                            }
                        }
                    }
                }
            }
            Action {
                glyph: "window"; label: !tl.program ? "全部应用" : tl.friendly(tl.program).length>10 ?
                    tl.friendly(tl.program).slice(0,9)+"…" : tl.friendly(tl.program)
                active: !!tl.program; outline: true; padding: 10; typeSize: 13; height: 33
                onClicked: { library.readApplications(); appMenu.open() }
                Controls.Popup {
                    id: appMenu
                    x: 0; y: 40; width: 255; height: Math.min(320,(library.applications.length+1)*36+14)
                    padding: 7; focus: true
                    background: Rectangle { color: "white"; border.color: "#dde0eb"; radius: 10 }
                    contentItem: ListView {
                        clip: true; model: [""].concat(Array.from(library.applications))
                        Controls.ScrollBar.vertical: Controls.ScrollBar {}
                        delegate: Action {
                            required property string modelData
                            width: ListView.view.width-8; height: 36; typeSize: 13; leftAligned: true
                            label: !modelData ? "全部应用" : tl.friendly(modelData).length>20 ?
                                tl.friendly(modelData).slice(0,19)+"…" : tl.friendly(modelData)
                            hint: modelData || label; active: tl.program===modelData
                            onClicked: { appMenu.close(); tl.program=modelData; tl.apply() }
                        }
                    }
                }
            }
            Action {
                glyph: "picture"; label: "仅截图"; active: tl.pictures; typeSize: 13; height: 33; padding: 12
                onClicked: { tl.pictures = !tl.pictures; tl.apply() }
            }
        }
        Row {
            anchors.right: parent.right; spacing: 6
            Action {
                visible: tl.viewing && !tl.following && !tl.playing && library.page===1 && (!tl.compact || !library.more)
                label: "回到最新"; typeSize: 13; padding: 10; height: 33; ink: "#5045c4"
                onClicked: { tl.stop(); tl.select(0) }
            }
            Txt {
                anchors.verticalCenter: parent.verticalCenter; text: (library.page>1||library.more ? "第 "+library.page+" 页    ·    " : "") + tl.rows.length+" 条记录"
                quiet: true; font.pixelSize: 13
            }
            Action { visible: library.more || library.page>1; enabled: library.page>1 && !library.loading; glyph: "left"; hint: "较新一页"; height: 33; onClicked: library.newer() }
            Action { visible: library.more || library.page>1; enabled: library.more && !library.loading; glyph: "right"; hint: "较早一页"; height: 33; onClicked: library.older() }
        }
    }

    Rectangle {
        id: hours
        visible: tl.dayOpen
        width: parent.width; y: 141; height: 55; radius: 9; color: "#f7f8fc"
        property int hoverHour: -1
        readonly property int focusHour: hoverHour>=0 ? hoverHour : tl.hour
        readonly property int maximum: Math.max(1,...library.hours)
        readonly property int total: Array.from(library.hours).reduce((n,x)=>n+x,0)
        onVisibleChanged: if (!visible) hoverHour=-1
        Action {
            x: 8; anchors.verticalCenter: parent.verticalCenter; height: 32; width: 74
            label: tl.hour<0 ? "全天" : "返回全天"
            active: tl.hour<0; typeSize: 12; hint: "查看全天的匹配记录"
            onClicked: tl.selectHour(-1)
        }
        Row {
            x: 96; width: parent.width-228; height: parent.height
            Repeater {
                model: 24
                Item {
                    id: column
                    required property int index
                    width: parent.width/24; height: parent.height
                    readonly property int count: library.hours[index] || 0
                    readonly property bool chosen: tl.hour===index
                    readonly property bool hover: hours.hoverHour===index
                    Rectangle {
                        x: 2; width: parent.width-4; y: 32-height
                        radius: 3; height: column.count ? 6+Math.round(18*Math.sqrt(column.count/hours.maximum)) : 3
                        color: column.chosen || column.hover ? "#5448cb" : !column.count ? "#dfe2ee" :
                               tl.hour>=0 ? "#c4c0eb" : "#8b82e1"
                    }
                    Txt {
                        y: 34; font.pixelSize: 10; anchors.horizontalCenter: parent.horizontalCenter
                        text: column.index%3===0 || column.chosen ? (column.index<10?"0":"")+column.index : ""
                        color: column.chosen ? "#5145bb" : "#656b85"; font.bold: column.chosen
                    }
                    HoverHandler {
                        cursorShape: column.count || column.chosen ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onHoveredChanged: {
                            if (hovered) hours.hoverHour=column.index
                            else if (hours.hoverHour===column.index) hours.hoverHour=-1
                        }
                    }
                    TapHandler { enabled: column.count || column.chosen; onTapped: tl.selectHour(column.index) }
                    Accessible.role: Accessible.Button
                    Accessible.name: tl.clock(index)+" 起 "+count+" 条"
                    Accessible.onPressAction: if (count || chosen) tl.selectHour(index)
                    activeFocusOnTab: count>0
                    Keys.onReturnPressed: tl.selectHour(index)
                    Rectangle {
                        anchors.fill: parent; anchors.margins: 1; radius: 4; color: "transparent"
                        visible: column.activeFocus; border.color: "#6156cb"
                    }
                }
            }
        }
        Column {
            anchors.right: parent.right; anchors.rightMargin: 14; anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Txt {
                anchors.right: parent.right; font.pixelSize: 12; font.bold: true
                text: hours.focusHour<0 ? "全天分布" : tl.clock(hours.focusHour)+" – "+tl.clock(hours.focusHour+1)
            }
            Txt {
                anchors.right: parent.right; font.pixelSize: 11; quiet: true
                text: library.loading ? "正在读取…" : (hours.focusHour<0 ? hours.total : (library.hours[hours.focusHour] || 0))+" 条匹配"
            }
        }
    }
    Item {
        y: tl.filtered ? tl.topOfResults : 80; width: parent.width; height: parent.height-y; visible: !tl.viewing
        Column {
            width: parent.width; spacing: 15; anchors.verticalCenter: parent.verticalCenter
            visible: !tl.firstRun && !tl.host.offline
            Glyph { anchors.horizontalCenter: parent.horizontalCenter; width: 38; ink: "#736acb"; glyph: library.error ? "info" : tl.host.favorites ? "star" : "search" }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 20; font.bold: true
                text: library.error || (library.loading ? "正在读取本机记录…" : tl.host.favorites && !tl.query.length ? "还没有匹配的收藏" : "没有找到匹配记录")
            }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; quiet: true; visible: !library.loading && !library.error
                text: tl.host.favorites && !tl.query.length ? "在时间轴点亮星标，就能在这里找到它。" : "试试缩短关键词，或调整日期与截图筛选。"
            }
            Action {
                anchors.horizontalCenter: parent.horizontalCenter; outline: true; visible: !library.loading
                label: library.error && !tl.query ? "重新读取" : "查看全部记录"
                onClicked: library.error && !tl.query ? library.refresh() : tl.host.navigate(0)
            }
        }
        Column {
            visible: tl.host.offline
            anchors.centerIn: parent; spacing: 16
            Glyph { width: 42; anchors.horizontalCenter: parent.horizontalCenter; glyph: "info"; ink: "#b33244" }
            Txt { anchors.horizontalCenter: parent.horizontalCenter; font.bold: true; font.pixelSize: 20; text: tl.host.detail }
            Txt { anchors.horizontalCenter: parent.horizontalCenter; quiet: true; text: "记录已停止。恢复连接后，需要你重新确认才能开始。" }
            Action { anchors.horizontalCenter: parent.horizontalCenter; filled: true; label: "重新连接"; glyph: "refresh"; onClicked: control.reconnect() }
        }
        Column {
            visible: tl.firstRun
            anchors.centerIn: parent; width: Math.min(parent.width-36,660); spacing: 17
            Item {
                height: tl.host.height<680 ? 145 : 188; width: parent.width
                Item {
                    anchors.centerIn: parent; width: parent.height*1.42; height: parent.height*0.86
                    Repeater {
                        model: [1,3,0]
                        Rectangle {
                            required property int index
                            required property int modelData
                            width: parent.width; height: parent.height; radius: 10
                            x: (index===0 ? -0.45 : index===1 ? 0.45 : 0)*width
                            rotation: index===0 ? -11 : index===1 ? 11 : -1
                            y: index===2 ? -3 : 9; color: "white"; border.color: "#dfe3ef"
                            Image { anchors.fill: parent; anchors.margins: 6; mipmap: true; smooth: true; source: "qrc:/desktop/fixtures/scene"+parent.modelData+".png"; fillMode: Image.PreserveAspectCrop; clip: true }
                        }
                    }
                    Rectangle {
                        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: -12
                        width: 50; height: 50; radius: 16; color: "#564bd6"; border.width: 4; border.color: "white"
                        Glyph { anchors.centerIn: parent; glyph: "shield"; ink: "white"; width: 25 }
                    }
                }
            }
            Item { height: 1; width: 1 }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 24; font.bold: true
                text: platformUi.demo ? "示例记录已清空" : tl.host.activeRecord ? "等待第一条记录" :
                     policy.allowed ? "准备好开始记录了" : "想找回哪些应用里的画面？"
            }
            Txt {
                anchors.horizontalCenter: parent.horizontalCenter; horizontalAlignment: Text.AlignHCenter
                quiet: true; lineHeight: 1.55; width: parent.width; wrapMode: Text.Wrap
                text: platformUi.demo ? "关闭示例空间后，个人时间轴不会受到影响。" :
                    tl.host.activeRecord ? "切换到已授权的应用并停留片刻，记录会出现在这里。\n未授权的应用会直接跳过。" :
                    policy.allowed ? "已授权 " + policy.allowed + " 个应用。确认后才会开始记录。\n关闭窗口会暂停记录。" :
                    "先选应用，再决定只记使用时段，还是同时保存截图和文字。\n记录在本机加密保存 7 天，随时可以暂停或删除。"
            }
            Item { height: 0; width: 1 }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter; spacing: 12
                Action {
                    visible: !platformUi.demo; filled: true; height: 42
                    enabled: tl.host.ready || tl.host.activeRecord
                    glyph: tl.host.activeRecord ? "pause" : policy.allowed ? "play" : "shield"
                    label: tl.host.activeRecord ? "暂停记录" : policy.allowed ? "确认授权并开始" : "设置应用权限"
                    onClicked: {
                        if (tl.host.activeRecord) platformUi.stopNow()
                        else if (policy.allowed) tl.host.ask("start")
                        else tl.host.navigate(1)
                    }
                }
                Action {
                    visible: !platformUi.demo && !tl.host.activeRecord; height: 42; label: "查看示例"; outline: true
                    onClicked: if (!platformUi.launchExample()) tl.host.toast("无法启动示例空间")
                }
                Action {
                    visible: tl.host.activeRecord && policy.items.some(r => r.mode && r.name.toLowerCase()==="timelenssample.exe")
                    height: 42; label: "打开测试卡"; outline: true
                    onClicked: if (!platformUi.openCard()) tl.host.toast("找不到随附的测试卡")
                }
                Action { visible: platformUi.demo; height: 42; label: "退出示例"; outline: true; onClicked: Qt.quit() }
            }
        }
    }

    Item {
        id: viewer
        y: tl.expanded ? 16 : tl.topOfResults
        width: parent.width - (tl.expanded ? 0 : tl.compact ? 220 : 268)
        height: parent.height-y-(tl.expanded ? 8 : 132)
        visible: tl.viewing
        Rectangle {
            id: canvas
            width: parent.width; height: parent.height-68; radius: 10; clip: true
            color: tl.reading ? "#f7f8fc" : "#f1f3f8"
            PhotoView {
                id: photo
                anchors.fill: parent
                visible: tl.current.picture && !tl.reading
                original: visible && tl.current.id===tl.fullId ? tl.imageUrl(tl.fullId,"full") : ""
                preview: visible ? tl.imageUrl(tl.current.id,"thumb") : ""
                expanded: tl.expanded
                onToggleRequested: tl.toggleExpanded()
            }
            ReadingPane {
                id: paper
                anchors.fill: parent
                visible: tl.reading && tl.current.picture
            }
            Column {
                visible: !tl.current.picture; anchors.centerIn: parent; spacing: 14
                AppMark { anchors.horizontalCenter: parent.horizontalCenter; width: tl.compact ? 52 : 64; appName: tl.current.app }
                Txt {
                    anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 21; font.bold: true
                    width: Math.min(implicitWidth,canvas.width-60); text: tl.friendly(tl.current.app)
                }
                Txt {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: tl.current.time + "   –   " + (tl.current.until || "") + "     ·     " + tl.current.name
                }
                Txt { anchors.horizontalCenter: parent.horizontalCenter; quiet: true; font.pixelSize: 13; text: "这条记录只包含应用和使用时段" }
            }
        }
        Item {
            anchors.bottom: parent.bottom; width: parent.width; height: 63
            AppMark { y: 13; width: 36; appName: tl.current.app }
            Txt { x: 46; y: 10; width: parent.width-(tl.showZoom?366:212); font.bold: true; text: tl.current.name }
            Txt {
                x: 46; y: 34; width: parent.width-(tl.showZoom?366:196); quiet: true; font.pixelSize: 12
                text: tl.friendly(tl.current.app) + "   ·   " + tl.current.date + "   " + tl.current.time
            }
            Row {
                anchors.right: parent.right; y: 12; spacing: 2
                Action {
                    visible: tl.showZoom; glyph: "minus"; hint: "缩小  Ctrl+−"; enabled: photo.zoom>1
                    onClicked: tl.zoomBy(.8)
                }
                Action {
                    visible: tl.showZoom; label: photo.zoom===1 ? "适应" : Math.round(photo.zoom*100)+"%"
                    width: 66; hint: "恢复适应窗口  Ctrl+0"; typeSize: 13
                    onClicked: photo.fitWindow()
                }
                Action {
                    visible: tl.showZoom; glyph: "plus"; hint: "放大  Ctrl+="; enabled: photo.ready && photo.zoom<6
                    onClicked: tl.zoomBy(1.25)
                }
                Item { visible: tl.showZoom; width: 10; height: 36 }
                Action {
                    visible: tl.current.picture; glyph: tl.reading ? "picture" : "text"; active: tl.reading
                    hint: tl.reading ? "查看截图" : "查看识别文字"; onClicked: tl.toggleText()
                }
                Action {
                    glyph: "star"; solid: !!tl.current.pinned; ink: solid ? "#c6841e" : "#626981"
                    hint: solid ? "取消收藏" : "收藏"; onClicked: tl.pin()
                }
                Action { objectName: "deleteButton"; glyph: "trash"; hint: "删除这条记录"; onClicked: tl.host.ask("remove",tl.current.id,tl.current.app+"   ·   "+tl.current.date+"   "+tl.current.time) }
                Action {
                    glyph: tl.expanded ? "back" : "expand"; hint: tl.expanded ? "退出放大" : "放大查看"
                    onClicked: tl.toggleExpanded()
                }
            }
        }
    }
    ListView {
        id: list
        visible: tl.viewing && !tl.expanded
        y: viewer.y; height: viewer.height; anchors.right: parent.right
        width: tl.compact ? 204 : 246
        model: tl.rows; currentIndex: tl.index
        boundsBehavior: Flickable.StopAtBounds; reuseItems: true; clip: true; spacing: 4
        highlightMoveDuration: 110
        onCurrentIndexChanged: if (currentIndex>=0) positionViewAtIndex(currentIndex,ListView.Contain)
        Controls.ScrollBar.vertical: Controls.ScrollBar {}
        delegate: Rectangle {
            id: row
            required property int index
            required property var modelData
            readonly property bool chosen: tl.index===index
            width: list.width-6; height: Math.max(56,Math.min(74,(list.height-24)/7)); radius: 10
            color: chosen ? "#f0efff" : onRow.hovered ? "#f6f7fb" : "white"; border.color: chosen ? "#dad7fa" : "transparent"
            AppMark { x: 10; anchors.verticalCenter: parent.verticalCenter; width: 31; appName: row.modelData.app }
            Txt {
                x: 51; y: (parent.height-40)/2; font.pixelSize: 13; font.bold: true; width: parent.width-104
                text: tl.friendly(row.modelData.app); color: row.chosen ? "#4d42c4" : "#1d2437"
            }
            Txt {
                anchors.right: parent.right; anchors.rightMargin: 10; y: (parent.height-40)/2
                text: row.modelData.date===tl.current.date ? row.modelData.time.slice(0,5) : row.modelData.date.slice(5)
                color: row.chosen ? "#4d42c4" : "#626981"; font.pixelSize: 12
            }
            Glyph { visible: !!row.modelData.pinned; x: 51; y: (parent.height-40)/2+24; width: 13; glyph:"star"; solid:true; ink:"#c6841e" }
            Txt {
                x: row.modelData.pinned ? 69 : 51; y: (parent.height-40)/2+22; width: parent.width-x-11
                text: row.modelData.name; quiet: true; font.pixelSize: 12
            }
            HoverHandler { id: onRow; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: { tl.forceActiveFocus(); tl.select(row.index) } }
            Accessible.role: Accessible.ListItem
            Accessible.name: row.modelData.app+" "+row.modelData.time
            Accessible.onPressAction: tl.select(row.index)
        }
    }

    Item {
        y: parent.height-123; height: 120; width: parent.width
        visible: tl.viewing && !tl.expanded
        Rectangle { width: parent.width; height: 1; color: "#e7e9f1" }
        Action {
            visible: tl.rows.length>1 || library.page>1; x: 15; y: 75; height: 28; width: 88; typeSize: 12
            label: tl.speeds[tl.speedIndex]+"× 回放"; hint: "切换回放速度"
            ink: tl.speedIndex ? "#5145bb" : "#626981"
            onClicked: { tl.speedIndex=(tl.speedIndex+1)%tl.speeds.length; tl.forceActiveFocus() }
        }
        Row {
            y: tl.rows.length>1 || library.page>1 ? 24 : 36; spacing: 4
            Action { y: 3; glyph: "prev"; hint: "更早一条  ←"; enabled: tl.earlier; onClicked: tl.move(1) }
            Action {
                width: 42; height: 42; radius: 21; glyph: tl.playing ? "pause" : "play"
                hint: tl.playing ? "暂停回放" : "按时间回放至最新"; enabled: tl.rows.length>1 || library.page>1
                filled: true; solid: !tl.playing; onClicked: {tl.forceActiveFocus(); tl.togglePlay()}
            }
            Action { y: 3; glyph: "next"; hint: "更晚一条  →"; enabled: tl.later; onClicked: tl.move(-1) }
        }
        ListView {
            id: strip
            x: tl.compact ? 126 : 144; y: 16; width: parent.width-x; height: 104; clip: true
            orientation: ListView.Horizontal; layoutDirection: Qt.RightToLeft; boundsBehavior: Flickable.StopAtBounds
            model: tl.rows; currentIndex: tl.index; highlightMoveDuration: 80; reuseItems: true
            onCurrentIndexChanged: if (currentIndex>=0) positionViewAtIndex(currentIndex,ListView.Contain)
            Controls.ScrollBar.horizontal: Controls.ScrollBar { policy: Controls.ScrollBar.AsNeeded }
            delegate: Item {
                id: tile
                required property var modelData
                required property int index
                readonly property bool chosen: index===tl.index
                width: Math.min(130,Math.max(78,strip.width/Math.max(1,strip.count))); height: strip.height-10
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: parent.width-6; height: Math.min(65,width*0.57+4); radius: 7; y: (65-height)/2
                    border.color: tile.chosen ? "#5b4ed9" : "#e4e7ef"; border.width: 2
                    Image {
                        anchors.fill: parent; anchors.margins: 5; fillMode: Image.PreserveAspectFit
                        visible: tile.modelData.picture; cache: false; asynchronous: true
                        source: tile.modelData.picture ? tl.imageUrl(tile.modelData.id,"thumb") : ""
                    }
                    Rectangle {
                        anchors.fill: parent; anchors.margins: 5; radius: 3
                        visible: !tile.modelData.picture; color: "#f2f4f9"
                        AppMark { anchors.centerIn: parent; appName: tile.modelData.app; width: 28 }
                    }
                }
                Txt {
                    y: 70; anchors.horizontalCenter: parent.horizontalCenter; text: tile.modelData.time.slice(0,5)
                    font.pixelSize: 12; font.bold: tile.chosen; color: tile.chosen ? "#4d42c4" : "#626981"
                }
            }
            MouseArea {
                parent: strip
                width: strip.width; height: strip.height-10; cursorShape: Qt.PointingHandCursor
                function seek(x) {
                    const idx=strip.indexAt(x+strip.contentX,20)
                    if (idx>=0 && idx!==tl.index) tl.select(idx)
                }
                onPressed: mouse => { tl.forceActiveFocus(); tl.playing=false; seek(mouse.x) }
                onPositionChanged: mouse => { if (pressed) seek(mouse.x) }
            }
        }
    }
}
