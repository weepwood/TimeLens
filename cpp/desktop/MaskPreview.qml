import QtQuick

Item {
    id: root
    property var regions: []
    function addRect(x1,y1,x2,y2) {
        const left=Math.max(0,Math.min(x1,x2)),top=Math.max(0,Math.min(y1,y2))
        const right=Math.min(1,Math.max(x1,x2)),bottom=Math.min(1,Math.max(y1,y2))
        if(regions.length>=12 || !(right>left && bottom>top)) return
        regions=regions.concat([{left,top,right,bottom}])
    }
    Text {
        width:parent.width;wrapMode:Text.Wrap;color:"#687087";font.pixelSize:13
        text:"在示例窗口上拖动添加遮罩，最多 12 处。仅演示遮罩范围，关闭此页后不保存。"
    }
    Rectangle {
        y:46;width:parent.width;height:parent.height-114;color:"#f5f6fa";radius:10
        Scene {
            id:canvas
            anchors.centerIn:parent
            width:Math.min(parent.width-32,(parent.height-32)*900/510)
            height:width*510/900
            kind:2; heading:"私人工作笔记"
            Repeater {
                model:root.regions
                Rectangle {
                    property real d: Screen.devicePixelRatio
                    x:Math.floor(modelData.left*canvas.width*d)/d
                    y:Math.floor(modelData.top*canvas.height*d)/d
                    width:Math.ceil(modelData.right*canvas.width*d)/d-x
                    height:Math.ceil(modelData.bottom*canvas.height*d)/d-y
                    color:"#161827"
                }
            }
            Rectangle {
                visible:drag.pressed
                color:"#ab5b51df";border.color:"#493bc8"
                x:Math.min(drag.startX,drag.endX);y:Math.min(drag.startY,drag.endY)
                width:Math.abs(drag.endX-drag.startX);height:Math.abs(drag.endY-drag.startY)
            }
            MouseArea {
                id:drag;anchors.fill:parent;cursorShape:Qt.CrossCursor
                enabled:root.regions.length<12
                property real startX
                property real startY
                readonly property real endX: Math.min(width,Math.max(0,mouseX))
                readonly property real endY: Math.min(height,Math.max(0,mouseY))
                onPressed:{startX=endX;startY=endY}
                onReleased:{
                    if(Math.abs(endX-startX)<3||Math.abs(endY-startY)<3)return
                    root.addRect(startX/width,startY/height,endX/width,endY/height)
                }
            }
        }
    }
    Text {anchors.bottom:parent.bottom;anchors.bottomMargin:11;color:"#606477";font.pixelSize:14;text:"遮罩区域   "+regions.length+" / 12"}
    Row {anchors.right:parent.right;anchors.bottom:parent.bottom;spacing:10
        Action {label:"撤销";outline:true;enabled:root.regions.length>0;onClicked:root.regions=root.regions.slice(0,-1)}
        Action {label:"全部清除";outline:true;enabled:root.regions.length>0;onClicked:root.regions=[]}
    }
}
