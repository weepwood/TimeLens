import QtQuick
import QtQuick.Controls.Basic as Controls

Window {
    id: home
    width: 1140; height: 748
    minimumWidth: 920; minimumHeight: 630
    color: "#ffffff"
    title: "TimeLens"
    function previewMask() {page=1; panel.item.checkMask()}
    property bool hasTray: false
    property int page: 0
    property bool enlarged: false
    property bool favorites: false
    property var pinned: []
    property bool playing: false
    readonly property bool compact: width<1030
    readonly property int side: enlarged ? 0 : compact ? 164 : 192
    readonly property int pad: compact?20:30
    readonly property color purple: "#564bd6"
    readonly property bool testing: control.state==="testing"
    readonly property bool offline: control.state==="offline"
    readonly property bool ready: control.state==="paused"
    readonly property var records: [
        {time:"09:12",app:"记事本",name:"产品体验走查",type:2},
        {time:"09:48",app:"VS Code",name:"policy.h · 隐私策略",type:1},
        {time:"10:26",app:"Edge",name:"山野手记 · 晨雾中的山谷",type:0},
        {time:"11:03",app:"Excel",name:"一周工作回顾",type:3},
        {time:"13:15",app:"VS Code",name:"policy_test.cpp · 测试",type:1},
        {time:"14:30",app:"记事本",name:"开发计划与验收清单",type:2},
        {time:"16:42",app:"Edge",name:"山野手记 · 暮色与月光",type:0,night:1}
    ]
    readonly property var icons:["globe","code","note","chart"]
    readonly property var hues:["#158480","#4376c5","#b77829","#29845b"]
    property int selected:2
    readonly property var current:records[selected]
    readonly property var hits: {
        let result=[]
        let q=search.text.trim().toLowerCase()
        for(let i=0;i<records.length;++i) {
            const r=records[i]
            if((!favorites || pinned.includes(i)) && (r.name+" "+r.app+" "+r.time).toLowerCase().includes(q))result.push(i)
        }
        return result
    }
    onHitsChanged: {
        playing=false
        if(hits.length && !hits.includes(selected))selected=hits[0]
        if(!hits.length) enlarged=false
    }
    onPageChanged: { playing=false; enlarged=false; body.forceActiveFocus() }
    onClosing: function(event) {
        playing=false
        control.pause()
        if(hasTray) { event.accepted=false; hide() }
    }
    function exerciseUi() {
        if(hits.length!==7) return false
        search.text="VS Code"
        if(hits.length!==2 || selected!==1) return false
        move(1)
        if(selected!==4) return false
        togglePin()
        navigate(3)
        if(hits.length!==1 || selected!==4) return false
        togglePin()
        if(hits.length!==0) return false
        navigate(0)
        search.text="__missing__"
        if(hits.length) return false
        search.clear()
        navigate(1)
        if (!panel.item || policy.items.length!==1 || policy.items[0].mode!==0) return false
        policy.update(0,1)
        if(policy.items[0].mode!==1) return false
        policy.update(0,2)
        if(policy.items[0].mode!==2) return false
        policy.update(0,-1)
        if(policy.items.length!==0) return false
        if(!panel.item.checkMask()) return false
        navigate(2)
        if (!panel.item) return false
        navigate(0)
        return hits.length===7
    }
    function navigate(i) {
        if(i===0||i===3) {
            favorites=i===3
            search.clear()
        }
        page=i===3?0:i
        playing=false
    }
    function move(d) {
        if(hits.length) selected=hits[(hits.indexOf(selected)+d+hits.length)%hits.length]
    }
    function togglePin() {
        pinned=pinned.includes(selected)?pinned.filter(n=>n!==selected):pinned.concat([selected])
    }
    Timer {interval:2500; running:home.playing;repeat:true;onTriggered:home.move(1)}
    Shortcut {sequence:"Ctrl+F";enabled:page===0;onActivated:{enlarged=false;search.forceActiveFocus();search.selectAll()}}
    Shortcut {sequence:"Left";enabled:page===0&&!search.activeFocus;onActivated:home.move(-1)}
    Shortcut {sequence:"Right";enabled:page===0&&!search.activeFocus;onActivated:home.move(1)}
    Shortcut {sequence:"Escape";onActivated:{enlarged=false;playing=false;search.clear();body.forceActiveFocus()}}
    component Label: Text {
        font.family:"Microsoft YaHei UI";font.pixelSize:14;color:"#202432"
        elide:Text.ElideRight
    }
    component Divider: Rectangle {height:1;color:"#e8e9f0"}
    component Badge: Rectangle {
        property int kind:0
        width:32;height:width;radius:9
        color:Qt.alpha(home.hues[kind],0.10)
        Glyph {anchors.centerIn:parent;ink:home.hues[parent.kind];glyph:home.icons[parent.kind];width:parent.width*0.56}
    }
    Rectangle {
        id:rail
        width:side;height:parent.height;color:"#f6f7fb";visible:!enlarged
        Divider {width:1;height:parent.height;anchors.right:parent.right}
        Rectangle {x:20;y:25; width:32;height:32;radius:10;color:purple
            Glyph {anchors.centerIn:parent;glyph:"clock";width:24;ink:"white"}
        }
        Label {x:62;y:25;text:"TimeLens";font.family:"Segoe UI";font.bold:true;font.pixelSize:21}
        Column {
            x:12;y:94;width:parent.width-24;spacing:5
            Repeater {
                model:[["clock","时间轴",0],["star","我的收藏",3],["shield","隐私与授权",1],["gear","设置",2]]
                Action {
                    width:parent.width;height:43;leftAligned:true
                    glyph:modelData[0];label:modelData[1]
                    active:modelData[2]===(home.page===0&&home.favorites?3:home.page)
                    onClicked:home.navigate(modelData[2])
                }
            }
        }
        Column {
            x:18; width:parent.width-36; anchors.bottom:parent.bottom; anchors.bottomMargin:24;spacing:13
            Divider {width:parent.width}
            Row {spacing:8
                Rectangle {width:8;height:8;radius:4;color:offline?"#c25547":testing?"#cf942d":"#9599a9";anchors.verticalCenter:parent.verticalCenter}
                Label {text:offline?"连接已断开":testing?"控制演练中":ready?"记录已关闭":"正在同步";font.bold:true;font.pixelSize:13}
            }
            Label {text:"未采集屏幕内容";font.pixelSize:12;color:"#747a8d"}
            Action {width:parent.width;outline:true;label:offline?"重新连接":testing?"暂停演练":"开始演练";glyph:testing?"pause":"play"
                enabled:ready||testing||offline
                onClicked:offline?control.reconnect():testing?control.pause():control.exercise()}
        }
    }
    Item {
        id:body
        x:side+pad;width:home.width-side-pad*2;height:parent.height
        Row {
            y:23;spacing:15;visible:!enlarged
            Label {text:page===1?"隐私与授权":page===2?"设置":favorites?"我的收藏":"时间轴";font.pixelSize:24;font.bold:true}
            Rectangle {
                anchors.verticalCenter:parent.verticalCenter; height:25;width:80;radius:6;color:"#f0efff"
                Label {anchors.centerIn:parent;text:page===0?"示例数据":"开发预览";font.pixelSize:12;color:purple}
            }
        }
        Rectangle {
            y:22;anchors.right:parent.right;visible:page===0&&!enlarged
            width:Math.min(parent.width*0.43,318);height:38;radius:10;color:"#f7f8fb"
            border.color:search.activeFocus?purple:"#eaebf0"
            Glyph {x:12;anchors.verticalCenter:parent.verticalCenter;glyph:"search";ink:"#868b9e"}
            TextInput {
                id:search;x:40;y:0;height:parent.height;width:parent.width-98
                verticalAlignment:TextInput.AlignVCenter;font.pixelSize:13;clip:true;selectByMouse:true
                color:"#222634";selectionColor:purple
                Accessible.name:"搜索示例记录"
                Label {visible:!search.text.length;text:"搜索应用、标题或时间";font.pixelSize:13;color:"#868b9e";anchors.verticalCenter:parent.verticalCenter}
                onAccepted:body.forceActiveFocus()
            }
            Label {anchors.right:parent.right;anchors.rightMargin:13;anchors.verticalCenter:parent.verticalCenter;visible:!search.text.length;text:"Ctrl F";color:"#9396a5";font.pixelSize:12}
            Action {visible:!!search.text.length;glyph:"close";hint:"清除搜索";x:parent.width-36;y:2;onClicked:search.clear()}
        }
        Divider {y:80;width:parent.width;visible:!enlarged}
        Item {
            id:timeline
            visible:page===0
            anchors.fill:parent
            Row {y:100;spacing:9;visible:!enlarged
                Glyph {glyph:"calendar";ink:"#606679";anchors.verticalCenter:parent.verticalCenter}
                Label {text:"1 月 1 日   周五";font.bold:true;font.pixelSize:15}
                Label {text:"·    "+hits.length+" 条记录";font.pixelSize:13;color:"#787e91";anchors.verticalCenter:parent.verticalCenter}
            }
            Label {visible:!enlarged;y:100;anchors.right:parent.right;text:"仅预览合成画面";font.pixelSize:13;color:"#767c8e"}
            Item {
                visible:hits.length===0
                anchors.centerIn:parent;width:400;height:114
                Label {anchors.horizontalCenter:parent.horizontalCenter;text:search.text.length?"没有匹配的示例记录":"还没有收藏";font.bold:true;font.pixelSize:20}
                Label {y:41;anchors.horizontalCenter:parent.horizontalCenter;text:search.text.length?"试试搜索「山野」或「VS Code」":"在时间轴中点击星标，收藏会保留到本次退出。";color:"#72798a"}
                Action {y:84;anchors.horizontalCenter:parent.horizontalCenter;outline:true;label:"查看全部记录";onClicked:home.navigate(0)}
            }
            Item {
                id:viewer
                visible:hits.length>0
                y:enlarged?16:142
                width:parent.width-(enlarged?0:(compact?224:262))
                height:parent.height-y-(enlarged?12:140)
                Rectangle {
                    width:parent.width;height:parent.height-62;color:"white";clip:true
                    Scene {
                        id:picture
                        width:Math.min(parent.width,parent.height*900/510)
                        height:width*510/900
                        anchors.centerIn:parent
                        kind:current.type;heading:current.name;variant:current.night||0
                    }
                }
                Row {spacing:10;y:parent.height-47
                    Badge {kind:current.type;width:35}
                    Column {spacing:3
                        Label {text:current.name;font.bold:true;width:viewer.width-148}
                        Label {text:current.app+"   ·   "+current.time;font.pixelSize:12;color:"#747a8b"}
                    }
                }
                Row {y:parent.height-46;anchors.right:parent.right;spacing:4
                    Action {glyph:"star";hint:"切换收藏";solid:pinned.includes(selected);ink:solid?"#df991f":"#686d80";onClicked:home.togglePin()}
                    Action {glyph:enlarged?"back":"expand";hint:enlarged?"返回列表":"放大";onClicked:enlarged=!enlarged}
                }
            }
            ListView {
                id:history
                visible:!enlarged&&hits.length>0
                anchors.right:parent.right;y:viewer.y
                width:compact?206:240;height:viewer.height
                clip:true;spacing:5;model:hits;currentIndex:hits.indexOf(selected)
                highlightMoveDuration:110
                onCurrentIndexChanged: if(currentIndex>=0) positionViewAtIndex(currentIndex,ListView.Contain)
                Controls.ScrollBar.vertical:Controls.ScrollBar {policy:Controls.ScrollBar.AsNeeded}
                delegate: Rectangle {
                    required property int modelData
                    readonly property var rec:home.records[modelData]
                    readonly property bool chosen:home.selected===modelData
                    width:history.width-5;height:Math.max(45,Math.min(69,(history.height-30)/7));radius:10
                    color:chosen?"#f1f0ff":over.hovered?"#f6f7fa":"white";border.color:chosen?"#d6d2ff":"transparent"
                    Badge {x:10;anchors.verticalCenter:parent.verticalCenter;kind:rec.type}
                    Label {x:52;y:(parent.height-39)/2;text:rec.app;font.pixelSize:13;font.bold:true;color:chosen?purple:"#252a39"}
                    Label {anchors.right:parent.right;anchors.rightMargin:12;y:(parent.height-39)/2;text:rec.time;font.pixelSize:12;color:chosen?purple:"#81879a"}
                    Label {x:52;y:(parent.height-39)/2+22;width:parent.width-66;text:rec.name;font.pixelSize:12;color:"#70758a"}
                    HoverHandler {id:over;cursorShape:Qt.PointingHandCursor}
                    TapHandler {onTapped:{body.forceActiveFocus();home.selected=modelData;home.playing=false}}
                }
            }
            Item {
                visible:hits.length>0&&!enlarged
                width:parent.width;y:parent.height-128;height:118
                Divider {width:parent.width}
                Row {y:36;spacing:5
                    Action {glyph:"prev";hint:"上一条";enabled:hits.length>1;onClicked:home.move(-1);y:4}
                    Action {glyph:playing?"pause":"play";solid:!playing;hint:playing?"暂停回放":"播放示例";filled:true;width:42;height:42;radius:21;enabled:hits.length>1;onClicked:playing=!playing}
                    Action {glyph:"next";hint:"下一条";enabled:hits.length>1;onClicked:home.move(1);y:4}
                }
                Item {
                    id:track;x:148;width:parent.width-x-2;y:19;height:92
                    Repeater {
                        model:hits
                        Item {
                            required property int index
                            required property int modelData
                            x:index*width;width:track.width/hits.length
                            height:track.height
                            Rectangle {
                                anchors.horizontalCenter:parent.horizontalCenter
                                y:1; width:Math.min(108,parent.width-6);height:width*0.567+3
                                radius:6;border.width:2;border.color:modelData===selected?purple:"#e7e8ef"
                                Scene {
                                    anchors.centerIn:parent;width:parent.width-8;height:width*510/900
                                    kind:records[modelData].type;variant:records[modelData].night||0
                                    heading:records[modelData].name
                                }
                            }
                            Label {anchors.horizontalCenter:parent.horizontalCenter;y:69;text:records[modelData].time;font.pixelSize:12;font.bold:modelData===selected;color:modelData===selected?purple:"#73788a"}
                        }
                    }
                    MouseArea {
                        anchors.fill:parent;cursorShape:Qt.PointingHandCursor
                        function seek(x) {playing=false;selected=hits[Math.max(0,Math.min(hits.length-1,Math.floor(x/width*hits.length)))]}
                        onPressed:mouse=>seek(mouse.x)
                        onPositionChanged:mouse=>{if(pressed) seek(mouse.x)}
                    }
                }
            }
        }
        Loader {
            id:panel
            active:page!==0
            y:104;width:parent.width;height:parent.height-y-24
            sourceComponent:page===1?privacy:settings
        }
    }
    Component {
        id:privacy
        Item {
            property bool masking:false
            function checkMask() {
                masking=true
                mask.addRect(0.8,0.7,0.2,0.3)
                mask.addRect(0,0,0,0)
                return mask.regions.length===1 && mask.regions[0].left===0.2
            }
            Label {text:parent.masking?"遮罩预览":"应用规则";font.bold:true;font.pixelSize:18}
            Label {visible:!parent.masking;y:37;text:"添加应用后默认排除。仅保存本机规则，当前版本不会启动采集。";color:"#6c7286";font.pixelSize:13}
            Row {anchors.right:parent.right;spacing:10
                Action {label:panel.item.masking?"返回规则":"遮罩预览";outline:true;height:38;onClicked:panel.item.masking=!panel.item.masking}
                Action {visible:!panel.item.masking;glyph:"plus";label:"添加应用";filled:true;height:38;onClicked:policy.choose()}
            }
            Item {
                anchors.fill:parent;visible:!parent.masking
            Label {y:78;text:policy.message||"已配置 "+policy.items.length+" 个应用   ·   未列出的应用均排除";color:policy.message?"#ad412d":"#676b80";font.pixelSize:13}
            Divider {y:111;width:parent.width}
            Column {visible:!policy.items.length;anchors.centerIn:parent;spacing:15
                Rectangle {width:64;height:64;radius:20;color:"#eeecff";anchors.horizontalCenter:parent.horizontalCenter
                    Glyph {width:32;glyph:"shield";ink:purple;anchors.centerIn:parent}}
                Label {anchors.horizontalCenter:parent.horizontalCenter;text:"所有应用均已排除";font.pixelSize:18;font.bold:true}
                Label {text:"选择本机 .exe 文件，再决定允许的范围。";color:"#747a8a"}
            }
            ListView {
                id:rulesList
                y:112;width:parent.width;height:parent.height-176;clip:true;model:policy.items
                Controls.ScrollBar.vertical:Controls.ScrollBar {}
                delegate: Item {
                    required property var modelData
                    required property int index
                    width:rulesList.width-10;height:82
                    Label {y:16;text:modelData.name;font.bold:true;width:parent.width-376}
                    Label {y:43;text:modelData.valid?modelData.path:"应用已变更，请移除并重新添加";elide:Text.ElideMiddle;width:parent.width-376;font.pixelSize:12;color:"#767b8b"}
                    Row {anchors.right:parent.right;y:22;spacing:5
                        Action {label:"排除";active:modelData.mode===0;onClicked:policy.update(index,0)}
                        Action {label:"仅活动";active:modelData.mode===1;enabled:modelData.valid;onClicked:policy.update(index,1)}
                        Action {label:"活动与截图";active:modelData.mode===2;enabled:modelData.valid;onClicked:policy.update(index,2)}
                        Action {glyph:"trash";hint:"移除规则";onClicked:policy.update(index,-1)}
                    }
                    Divider {width:parent.width;y:81}
                }
            }
            Label {anchors.bottom:parent.bottom;width:parent.width;wrapMode:Text.Wrap;text:"仅活动允许记录使用时段。截图需单独授权。应用路径和权限保存在本机，文件变更后需重新添加。";font.pixelSize:13;color:"#6a7185"}
            }
            MaskPreview {id:mask;visible:parent.masking;anchors.fill:parent;anchors.topMargin:56}
        }
    }
    Component {
        id:settings
        Column {
            spacing:18
            Label {text:"控制与运行";font.bold:true;font.pixelSize:18}
            Repeater {model:[["紧急暂停",control.shortcut||"快捷键被占用，请用托盘暂停"],["关闭窗口",hasTray?"暂停演练并收起到托盘":"退出应用"],["恢复连接","保持暂停，手动开始"],["时间轴内容","内置示例，收藏仅在本次运行有效"],["当前版本","Windows  ·  Qt  ·  M1.2 预览"]]
                Item {width:parent.width;height:46
                    Label {text:modelData[0];font.bold:true}
                    Label {text:modelData[1];anchors.right:parent.right;color:"#687086"}
                    Divider {width:parent.width;y:45}
                }
            }
            Action {label:"退出 TimeLens";glyph:"exit";outline:true;onClicked:Qt.quit()}
        }
    }
}
