import QtQuick

// Reusable, entirely synthetic page previews. All artwork stays local.
Item {
    id: scene
    property int kind: 0
    property int variant: 0
    property string heading
    clip:true
    Rectangle {
        width: 900; height: 510
        scale: scene.width / 900
        transformOrigin: Item.TopLeft
        color: "#faf9f5"
        Loader {
            anchors.fill:parent
            sourceComponent: scene.kind===0 ? landscape : scene.kind===1 ? editor : scene.kind===2 ? notes : graph
        }
    }
    Component {
        id:landscape
        Item {
            Canvas {
                id:art
                anchors.fill:parent
                property bool night: scene.variant===1
                onNightChanged: requestPaint()
                onPaint: {
                    let c=getContext("2d")
                    let g=c.createLinearGradient(0,0,0,430)
                    g.addColorStop(0,night?"#172648":"#739fae")
                    g.addColorStop(0.47,night?"#646791":"#d4d7c9")
                    g.addColorStop(0.79,night?"#ecac97":"#ffe1af")
                    g.addColorStop(1,"#f0a786")
                    c.fillStyle=g;c.fillRect(0,0,900,510)
                    function circle(x,y,r,col) {
                        c.fillStyle=col;c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fill()
                    }
                    circle(623,198,48,"#fff4ce")
                    if(night)circle(608,183,45,"#666b91")
                    let seed=893
                    function rand(){seed=(seed*16807)%2147483647;return seed/2147483647}
                    for(let j=0;j<45;j++){
                        let x=rand()*900,y=rand()*240
                        c.fillStyle="rgba(255,255,255,0.18)"
                        if(night)circle(x,y,rand()*1.4,"rgba(255,255,255,0.6)")
                        else {c.beginPath();c.ellipse(x,y,12+rand()*110,rand()*3);c.fill()}
                    }
                    let colors=["#cdada1","#b79994","#8c868b","#637d86","#486a76","#31515e","#1b3b44","#102d35"]
                    let ridges=[
                      [215,255,204,176,233,246,218,258,236,264,228,198,183,168],
                      [190,211,200,236,260,244,218,258,269,280,251,240,197,213],
                      [163,205,221,249,240,270,289,282,308,275,242,249,183,145],
                      [213,247,281,301,274,294,325,316,290,277,289,245,225,208],
                      [148,186,243,286,322,314,339,354,326,304,262,222,183,172],
                      [245,268,304,317,353,336,361,377,352,341,312,280,271,227],
                      [240,292,329,341,377,388,405,371,341,327,323,310,261,232],
                      [319,360,375,402,419,428,458,434,418,402,371,358,336,282]]
                    for(let j=0;j<8;++j){
                        c.fillStyle=colors[j]
                        c.beginPath(); c.moveTo(0,510)
                        for(let x=0;x<=900;x+=2) {
                            let u=x/70,i=Math.floor(u),r=ridges[j]
                            let h=r[i]+(r[i+1]-r[i])*(u-i)+4*Math.sin(x/12+j*3)+2*Math.sin(x/4)+rand()*5
                            c.lineTo(x,h)
                            if(j>=5 && rand()<0.68){
                                let size=(j-4)*rand()*(6+Math.abs(x-450)/45)
                                c.lineTo(x+1,h-size);c.lineTo(x+3,h+2)
                            }
                        }
                        c.lineTo(900,510);c.fill()
                    }
                    for(let i=0;i<32;++i) {
                        let x=i%2?rand()*180:900-rand()*195
                        let h=120+rand()*160-Math.min(x,900-x)*0.67
                        c.fillStyle="#10282e";c.beginPath()
                        for(let j=0;j<16;++j) {
                            let w=(j+1)*h/120,y=510-h+j*h/16
                            c.moveTo(x,y-22);c.lineTo(x-w,y+8);c.lineTo(x+w,y+7)
                        }
                        c.fill()
                    }
                }
            }
            Text {x:44;y:30;text:"△   A L P I N E";color:"white";font.bold:true;font.pixelSize:20}
            Text {anchors.right:parent.right;anchors.rightMargin:46;y:34;text:"STORIES          PLACES          JOURNAL";font.letterSpacing:2;color:"white";font.pixelSize:13}
            Text {x:58;y:281;text:"F I E L D    N O T E S     /     0 "+(scene.variant+1);color:"white";font.pixelSize:14;font.bold:true}
            Text {x:55;y:305;text:scene.variant===1?"After Dusk":"Into the Wild";font.family:"Georgia";font.pixelSize:76;color:"#fffdf5"}
            Text {x:60;y:410;text:scene.heading+"      /      ALPINE JOURNAL";font.pixelSize:18;color:"white"}
        }
    }
    Component {
        id:editor
        Rectangle {
            color:"#202538"
            Rectangle {width:196;height:510;color:"#191d2d"}
            Text {x:24;y:30;color:"#a4afce";font.pixelSize:18;lineHeight:1.7;text:"EXPLORER\n\n⌄  timelens\n    ⌄  desktop\n        Home.qml\n        policy.h\n        worker.cpp\n    ⌄  tests\n        policy_test.cpp"}
            Text {x:224;y:30;color:"#bbc7f9";text:scene.heading;font.pixelSize:21}
            Column {
                x:222;y:88;spacing:13
                Repeater {
                    model:["#include <QString>","","namespace privacy {","    enum Mode { Denied, Activity, Snapshot };","","    Mode decide(const Window& app) {","        if (!app.visible) return Denied;","        return app.grantedMode();","    }","}"]
                    Text {font.family:"Consolas";font.pixelSize:21;color:["#9cdfea","#f7cd9e","#cbb2ff"][index%3];text:(index+1)+"    "+modelData}
                }
            }
        }
    }
    Component {
        id:notes
        Rectangle {
            color:"#fdfbf6"
            Text {x:112;y:54;text:"PROJECT     /     TIMELENS";font.letterSpacing:2;font.pixelSize:16;color:"#887969"}
            Text {x:110;y:102;text:scene.heading;font.bold:true;font.pixelSize:45;color:"#292a2f"}
            Text {x:112;y:201;text:"01    明确权限边界\n\n02    为每个应用独立配置记录规则\n\n03    检查窗口切换与暂停流程";font.pixelSize:24;lineHeight:1.35;color:"#524d45"}
            Rectangle {x:72;y:100;width:6;height:61;color:"#e9ac61"}
        }
    }
    Component {
        id:graph
        Rectangle {
            color:"#f5f6fc"
            Text {x:66;y:54;text:scene.heading;font.bold:true;font.pixelSize:34;color:"#353958"}
            Text {x:68;y:126;text:"WEEKLY OVERVIEW    /    07 DAYS";font.pixelSize:16;color:"#6b7090"}
            Row {x:70;y:176;spacing:26
                Repeater {model:[116,170,103,215,182,130,204]
                    Item {width:86;height:260
                        Rectangle {width:86;y:222-modelData;height:modelData;radius:6;color:index===3?"#655ad6":"#c9c6fc"}
                        Text {y:235;text:"周"+"一二三四五六日"[index];font.pixelSize:18;anchors.horizontalCenter:parent.horizontalCenter}
                    }
                }
            }
        }
    }
}
