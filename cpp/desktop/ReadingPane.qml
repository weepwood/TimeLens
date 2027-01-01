import QtQuick
import QtQuick.Controls.Basic as Controls

Item {
    id: pane
    readonly property int count: library.hits.length
    property int current: -1
    readonly property bool editing: textBody.activeFocus
    readonly property string selection: textBody.selectedText || ""
    function locate(i,focus) {
        if (!count || !visible) return
        current=(i+count)%count
        const range=library.hits[current]
        if (focus) textBody.forceActiveFocus()
        textBody.select(range.start,range.end)
        const y=textBody.positionToRectangle(range.start).y
        scroller.contentY=Math.max(0,Math.min(scroller.contentHeight-scroller.height,y-scroller.height*0.3))
    }
    function reset() {
        current=-1
        textBody.cursorPosition=0
        textBody.deselect()
        scroller.contentY=0
        if (count && visible) Qt.callLater(locate,0,false)
    }
    Connections { target: library; function onBodyChanged() { pane.reset() } }
    onVisibleChanged: if (!visible) reset()
    Shortcut { sequence: "F3"; enabled: pane.visible && !!pane.count; onActivated: pane.locate(pane.current+1,true) }
    Shortcut { sequence: "Shift+F3"; enabled: pane.visible && !!pane.count; onActivated: pane.locate(pane.current-1,true) }
    Row {
        x: 20; y: 12; spacing: 7
        Glyph { glyph: "text"; ink: "#534ac5"; width: 16; anchors.verticalCenter: parent.verticalCenter }
        Txt { text: "识别文字"; font.bold: true; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter }
        Txt { text: "选中文字后按 Ctrl+C 复制"; quiet: true; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
        Item { height: 30; width: 1 }
    }
    Row {
        visible: !!pane.count; anchors.right: parent.right; anchors.rightMargin: 12; y: 12; spacing: 2
        Txt {
            anchors.verticalCenter: parent.verticalCenter; color: "#5045c4"; font.pixelSize: 12
            text: (pane.current+1)+" / "+pane.count+(pane.count===512 ? "+" : "")
        }
        Action { glyph: "left"; height: 30; hint: "上一处  Shift+F3"; onClicked: pane.locate(pane.current-1,true) }
        Action { glyph: "right"; height: 30; hint: "下一处  F3"; onClicked: pane.locate(pane.current+1,true) }
    }
    Rectangle { x: 20; y: 51; height: 1; width: parent.width-40; color: "#e4e6f0" }
    Flickable {
        id: scroller
        anchors.fill: parent; anchors.leftMargin: 22; anchors.rightMargin: 12
        anchors.topMargin: 66; anchors.bottomMargin: 18; clip: true
        boundsBehavior: Flickable.StopAtBounds; contentWidth: width
        contentHeight: Math.max(height,textBody.implicitHeight)
        Controls.ScrollBar.vertical: Controls.ScrollBar {}
        TextEdit {
            id: textBody; objectName: "ocrText"
            width: scroller.width-18; text: pane.visible ? library.body : ""
            readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap
            textFormat: TextEdit.PlainText; color: "#242a3a"; selectionColor: "#564bd6"
            persistentSelection: true; font.family: "Microsoft YaHei UI"; font.pixelSize: 16
            Accessible.name: "识别出的文字"
            onCursorRectangleChanged: {
                if (!activeFocus) return
                if (cursorRectangle.y<scroller.contentY) scroller.contentY=cursorRectangle.y
                else if (cursorRectangle.y+cursorRectangle.height>scroller.contentY+scroller.height)
                    scroller.contentY=cursorRectangle.y+cursorRectangle.height-scroller.height
            }
        }
    }
}
