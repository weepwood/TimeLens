#include "core/history.h"
#include "core/protection.h"
#include <QDateTime>
#include <QBuffer>
#include <QTemporaryDir>

namespace {
QByteArray encode(const QImage& image){
    QBuffer b;
    if(!b.open(QIODevice::WriteOnly) || !image.save(&b,"PNG"))return {};
    return b.data();
}
}
// This writer can only be called with the desktop's disposable directory, before
// spawning the sandbox recorder. The main profile never receives synthetic rows.
bool seedExamples(const QTemporaryDir& sandbox) {
    if(!sandbox.isValid())return false;
    struct Example {int hour,minute,image;QString app,body;bool star=false;};
    const Example rows[]{
        {9,12,-1,"Notepad.exe",{}},
        {9,48,1,"Code.exe","policy.h · 隐私策略\nnamespace privacy\nMode decide Window foreground"},
        {10,26,0,"Obsidian.exe","山野手记 · 晨雾中的山谷\nALPINE JOURNAL    Into the Wild",true},
        {11,3,3,"Excel.exe","一周工作回顾\nWeekly overview   07 days"},
        {13,15,-1,"Code.exe",{}},
        {14,30,2,"Notepad.exe","开发计划与验收清单\n明确权限边界\n为每个应用独立配置记录规则\n检查窗口切换与暂停流程",true},
        {16,42,4,"Obsidian.exe","山野手记 · 暮色与月光\nALPINE JOURNAL    After Dusk"}
    };
    try {
        tl::History db(sandbox.path(),tl::History::Access::Writer);
        for(auto& e:rows) {
            auto stamp=QDateTime(QDate::currentDate(),QTime(e.hour,e.minute)).toMSecsSinceEpoch();
            auto ok=[] {return true;};
            if(e.image<0) {
                if(!db.activity(e.app,stamp,stamp+423000,0,ok))return false;
                continue;
            }
            QImage image(QString(":/desktop/fixtures/scene%1.png").arg(e.image));
            if(image.isNull())return false;
            tl::Frame frame{encode(image),encode(image.scaled(288,180,Qt::KeepAspectRatio,
                Qt::SmoothTransformation)),e.body};
            auto id=db.snapshot(e.app,stamp,frame,ok);
            if(!id || (e.star && !db.pin(id,true)))return false;
        }
        return true;
    }catch(...){return false;}
}
