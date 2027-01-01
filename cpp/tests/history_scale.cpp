#include "core/history.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QDateTime>
#include <QJsonDocument>
#include <QPainter>
#include <QStorageInfo>
#include <QDebug>
#include <windows.h>
#include <psapi.h>
#include <cstdio>

namespace {
using namespace tl;
void check(bool value){if(!value)throw std::runtime_error("benchmark assertion");}
QJsonObject measure(const std::function<bool()>& operation,int count=25) {
    QList<double> samples;
    QElapsedTimer clock;
    for(int i=0;i<count;++i) {
        clock.start();
        check(operation());
        samples.append(clock.nsecsElapsed()/1.e6);
    }
    const auto initial=samples.takeFirst();
    std::sort(samples.begin(),samples.end());
    return {{"first",initial},{"median",samples[samples.size()/2]},
            {"p95",samples[qCeil(.95*samples.size())-1]},{"max",samples.last()}};
}
Frame artificial(int index) {
    QImage sheet(640,360,QImage::Format_RGB32);
    sheet.fill(QColor(241,244,248));
    QPainter p(&sheet);
    p.fillRect(0,0,640,30,QColor(35,40,67));
    p.fillRect(24,58,180,274,QColor(225,229,245));
    p.fillRect(225,58,380,274,Qt::white);
    for(int i=0;i<9;++i) {
        p.fillRect(36,70+i*28,70+(index*i)%75,8,QColor(111,120,169));
        p.fillRect(245,80+i*26,150+(index+21*i)%168,9,QColor(56,69,102));
    }
    p.end();
    auto frame=processImage(std::move(sheet),{QRectF(0,.85,1,.15)}, {}, []{return true;},
       [](const QImage&){return QString("Synthetic index");});
    check(frame.status==Outcome::Ready);
    return std::move(frame.frame);
}
void run(int total) {
    QTemporaryDir dir(QDir::tempPath()+"/TimeLens-scale-XXXXXX");
    check(dir.isValid() && QStorageInfo(dir.path()).bytesAvailable()>3LL*1024*1024*1024);
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    QList<Frame> images;
    for(int j=0;j<32;++j)images.append(artificial(j));
    QElapsedTimer timer;
    QJsonObject report{{"rows",total},{"qt",qVersion()},{"source","synthetic 640x360, 32 reusable patterns, supplied mixed text"},
                       {"units","milliseconds"},{"iterations",25}};
    const auto checkQuery=[&](History& db,const QString& query,int expected){
        return db.list(query,false,true).size()==expected;
    };
    {
        History writer(dir.path(),History::Access::Writer);
        timer.start();
        for(int i=0;i<total;++i) {
            auto f=images[i%images.size()];
            f.body=QString("Local timeline 开发计划与验收清单 项目 %1 报告 %2 第 %3 项 ").arg(i%29).arg(i%128).arg(i);
            if(i%47==0)f.body+="Go 应用 个人电脑时光机 ";
            if(i==148)f.body+="Quasar7429 山野 ";
            auto id=writer.snapshot(i%3==0?"Code.exe":"notepad.exe",now-(total-i)*4000LL,f,[]{return true;});
            check(id==i+1);
            if(i%2500==0) {
                check(writer.writable());
                std::fprintf(stderr,"completed %d/%d, %lld ms\n",i,total,timer.elapsed());
                std::fflush(stderr);
            }
        }
        report["insert_total_ms"]=timer.elapsed();
        report["used_bytes"]=writer.usedBytes();
        check(writer.count()==total);
    }
    {
        timer.start();
        History db(dir.path(),History::Access::ReadOnly);
        report["reopen_ms"]=timer.elapsed();
        int full=History::PageSize+1;
        report["latest"]=measure([&]{return db.list("",false,false).size()==full;});
        report["deep_page"]=measure([&]{return db.list("",false,false,total/2).size()==full;});
        report["rare_fts"]=measure([&]{return checkQuery(db,"Quasar7429",1);});
        report["common_fts"]=measure([&]{return checkQuery(db,"开发计划",full);});
        report["mixed"]=measure([&]{return checkQuery(db,"Go 时光机",full);});
        report["short_common"]=measure([&]{return checkQuery(db,"Go",full);});
        report["short_rare"]=measure([&]{return checkQuery(db,"山野",1);});
        report["short_miss"]=measure([&]{return checkQuery(db,"水星",0);});
        report["fts_miss"]=measure([&]{return checkQuery(db,"海王星",0);});
        report["by_app"]=measure([&]{return checkQuery(db,"notepad",full);});
        report["app_filter"]=measure([&]{return db.list("",false,true,0,{},{},"Code.exe").size()==full;});
        report["app_names"]=measure([&]{return db.applications().size()==2;});
        const auto middle=QDateTime::fromMSecsSinceEpoch(now-total*2000LL);
        const auto overview=[&](QString text,int hour) {
            QVariantList bins;
            auto records=db.list(text,false,true,0,middle.date(),{}, {},hour,&bins);
            return records.size()==full && bins.size()==24 && bins[middle.time().hour()].toInt()>=full;
        };
        report["day_distribution"]=measure([&]{return overview("",-1);});
        report["hour_distribution"]=measure([&]{return overview("",middle.time().hour());});
        report["day_fts_distribution"]=measure([&]{return overview("开发计划",-1);});
        report["empty_pins"]=measure([&]{return db.list("",true,false).isEmpty();});
        int i=0;
        report["thumb"]=measure([&]{return !QImage::fromData(db.image(1+(++i*4133)%total,true)).isNull();});
        report["image"]=measure([&]{return !QImage::fromData(db.image(1+(++i*4133)%total,false)).isNull();});
    }
    {
        History db(dir.path(),History::Access::Writer);
        timer.start();
        check(db.erase(149,0)==1);
        report["remove_ms"]=timer.elapsed();
    }
    {
        History reader(dir.path(),History::Access::ReadOnly);
        check(reader.image(149,false).isEmpty() && reader.image(149,true).isEmpty() &&
            reader.list("Quasar7429",false,false).isEmpty() && reader.count()==total-1);
        report["delete_reopen"]=true;
    }
    {
        History db(dir.path(),History::Access::Writer);
        History liveReader(dir.path(),History::Access::ReadOnly);
        timer.start();
        const auto recent=db.erase(0,now-900000);
        report["recent_ms"]=timer.elapsed();
        check(recent==225 && liveReader.count()==total-1-recent);
        check(liveReader.image(total,true).isEmpty() && !liveReader.image(1,false).isEmpty());
        timer.start();
        check(db.erase(0,0)==total-1-recent);
        report["clear_ms"]=timer.elapsed();
        report["empty_used_bytes"]=db.usedBytes();
        check(liveReader.count()==0 && liveReader.list("开发计划",false,false).isEmpty());
        check(liveReader.image(1,true).isEmpty() && liveReader.image(1,false).isEmpty());
    }
    {
        History db(dir.path(),History::Access::Writer);
        check(db.count()==0 && db.list("时光机",false,false).isEmpty());
        check(db.snapshot("notepad.exe",now,images.first(),[]{return true;})>total);
        report["clear_reopen"]=true;
    }
    PROCESS_MEMORY_COUNTERS memory{sizeof(memory)};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory)))report["peak_bytes"]=qint64(memory.PeakWorkingSetSize);
    check(dir.remove());
    report["cleanup"]=true;
    std::puts(QJsonDocument(report).toJson().constData());
}
}
int main(int argc,char**argv){
    QCoreApplication app(argc,argv);
    if(argc!=2 || (QByteArray(argv[1])!="--100k" && QByteArray(argv[1])!="--10k"))return 2;
    try{run(QByteArray(argv[1])=="--100k"?100000:10000);return 0;}
    catch(...){qCritical()<<"Benchmark failed";return 1;}
}
