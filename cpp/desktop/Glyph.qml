import QtQuick
Image {
    property string glyph
    property color ink: "#616777"
    width: 18; height: width
    sourceSize.width: width*2
    sourceSize.height: height*2
    readonly property var marks: ({
        clock:"M21 12a9 9 0 1 1-9-9 9 9 0 0 1 9 9M12 7v5l4 2",
        shield:"M12 2 3.8 5.4V11Q4 18 12 22Q20 18 20.2 11V5.4Z M8.5 12l2.4 2.5 4.6-5",
        gear:"M4 7h5m4 0h7M4 17h9m4 0h3M9 4v6M15 14v6",
        search:"M17 10.5a6.5 6.5 0 1 1-13 0 6.5 6.5 0 1 1 13 0M15.5 15.5l5 5",
        close:"M6 6l12 12M6 18 18 6",plus:"M4 12h16M12 4v16",
        left:"M15 6l-6 6 6 6",right:"M9 6l6 6-6 6",
        prev:"M6 6v12M18 5 9 12l9 7Z",next:"M18 6v12M6 5l9 7-9 7Z",
        play:"M7 4l12 8-12 8Z",pause:"M8 5v14m8-14v14",
        expand:"M4 9V4h5m6 0h5v5m0 6v5h-5m-6 0H4v-5",
        back:"M9 4v5H4m16 0h-5V4m0 16v-5h5M4 15h5v5",
        star:"M12 3l3 6 6.5 1-4.8 4.6 1.2 6.4-5.9-3.1L6.1 21l1.2-6.4L2.5 10 9 9Z",
        code:"M8 6l-6 6 6 6m8-12 6 6-6 6M14 4l-4 16",
        note:"M5 3h10l4 4v14H5ZM9 11h6m-6 4h6M14 3v5h5",
        globe:"M21 12a9 9 0 1 1-9-9 9 9 0 0 1 9 9M3 12h18M12 3Q4 12 12 21Q20 12 12 3",
        chart:"M5 20V10h2v10ZM11 20V4h2v16Zm6 0v-7h2v7Z",
        calendar:"M4 5h16v16H4ZM4 10h16M8 3v4m8-4v4",
        eye:"M2 12Q12-3 22 12Q12 27 2 12M15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0",
        info:"M21 12a9 9 0 1 1-9-9 9 9 0 0 1 9 9M12 11v5m0-9v.5",
        exit:"M10 4H4v16h6M9 12h12m-5-5 5 5-5 5",
        trash:"M4 6h16M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7"
    })
    property bool solid: false
    source: "data:image/svg+xml," + encodeURIComponent("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' width='24' height='24'><path d='"+(marks[glyph]||"")+"' fill='"+(solid?ink:"none")+"' stroke='"+ink+"' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'/></svg>")
}
