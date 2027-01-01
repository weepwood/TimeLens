#include "core/history.h"
#include "core/protection.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDebug>
#define CHECK(x) do { if(!(x)){ qCritical()<<"failed at"<<__LINE__; return 1; } } while(false)
using namespace tl;
template<class F> bool fails(F f){try {f();return false;}catch(...){return true;}}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    QString root=tmp.path();
    CHECK(History::withinBudget(0,History::FreeReserve+2000000,65536));
    CHECK(!History::withinBudget(0,History::FreeReserve,0));
    CHECK(!History::withinBudget(0,History::FreeReserve+100,55));
    CHECK(!History::withinBudget(History::Quota-1,History::Quota,0));
    CHECK(!History::withinBudget(-1,History::Quota,0));
    CHECK(!History::withinBudget(0,History::Quota,std::numeric_limits<qint64>::max()));
    const QString source=QStringLiteral("🌿 ＡＬＰＩＮＥ Cafe\u0301   ﬃ   GO");
    const auto hits=History::textMatches(source,"ｇｏ alpine CAFÉ f");
    CHECK(hits.size()==4);
    QStringList originals;
    for(const auto& hit:hits) {
        auto span=hit.toMap();
        int start=span["start"].toInt();
        originals.append(source.mid(start,span["end"].toInt()-start));
    }
    CHECK(originals.join("|")==QStringLiteral("ＡＬＰＩＮＥ|Cafe\u0301|ﬃ|GO"));
    CHECK(History::textMatches("literal <b>t</b>","<b>").size()==1);
    CHECK(History::textMatches(QString(1000,'a'),"a").size()==512);
    CHECK(History::textMatches("abc","").isEmpty());
    const QString program="notepad.exe";
    const QString secret="SYNTHETIC_7429 个人电脑时光机";
    qint64 t=QDateTime::currentMSecsSinceEpoch();
    auto yes=[] {return true;};
    auto no=[] {return false;};
    QImage canvas(201,131,QImage::Format_RGB32);
    canvas.fill(Qt::red);
    auto frame=processImage(canvas,{QRectF(.55,.5,.45,.5)},{},yes,[&](const QImage&){return secret;}).frame;
    qint64 id=0,activity=0;
    CHECK(fails([&]{History reader(root,History::Access::ReadOnly);}));
    {
        History writer(root,History::Access::Writer);
        CHECK(writer.writable() && writer.count()==0);
        CHECK(!writer.snapshot(program,t,frame,no));
        int calls=0;
        CHECK(!writer.snapshot(program,t,frame,[&]{return ++calls==1;}));
        CHECK(calls==2 && writer.count()==0 && writer.list("时光机",false,false).isEmpty());
        int checks=0;
        CHECK(!writer.activity(program,t,t+2000,0,[&]{return ++checks==1;}));
        CHECK(writer.count()==0 && checks==2);
        activity=writer.activity(program,t,t+1600,0,yes);
        CHECK(activity>0 && writer.activity(program,t,t+6700,activity,yes)==activity);
        CHECK(fails([&]{writer.activity("changed.exe",t,t+9000,activity,yes);}));
        id=writer.snapshot(program,t,frame,yes);
        CHECK(id>0 && writer.count()==2 && writer.pin(id,true));
        CHECK(fails([&]{auto copy=frame;copy.body="PASSWORD = hidden";writer.snapshot(program,t,copy,yes);}));
        CHECK(fails([&]{auto copy=frame;copy.body+=QChar::Null;writer.snapshot(program,t,copy,yes);}));
        CHECK(fails([&]{auto copy=frame;copy.body=QString(100001,'x');writer.snapshot(program,t,copy,yes);}));
        History reader(root,History::Access::ReadOnly);
        CHECK(reader.list("",false,false).size()==2);
        CHECK(reader.list("note",false,false).size()==2);
        CHECK(reader.list("记事本",false,false).size()==2);
        CHECK(reader.list("记",false,false).size()==2);
        CHECK(reader.list("７４",false,false).size()==1);
        CHECK(reader.list("时",false,false).size()==1);
        CHECK(reader.list("光机",true,true).size()==1);
        CHECK(reader.list("NOTEPAD 光机",false,true).size()==1);
        CHECK(reader.list("时光机",true,false).size()==1);
        CHECK(reader.list("7429",true,false).size()==1);
        CHECK(reader.list("7",true,false).size()==1);
        CHECK(reader.list("\" OR *",false,false).isEmpty());
        CHECK(reader.list("') or 1=1 --",false,false).isEmpty());
        CHECK(reader.list("不存在",false,false).isEmpty());
        CHECK(reader.list("",false,false,0,QDate::currentDate().addDays(-2)).isEmpty());
        CHECK(reader.list("",false,false,0,QDateTime::fromMSecsSinceEpoch(t).date()).size()==2);
        CHECK(reader.text(id)==secret && reader.image(id,false)==frame.png && reader.image(id,true)==frame.thumb);
        CHECK(reader.image(activity,false).isEmpty());
        CHECK(fails([&]{reader.erase(0,0);}));
        for(auto suffix:{"timeline.db","timeline.db-wal","timeline.db-shm","history.dpapi"}) {
            QFile f(root+"/"+suffix);
            if(!f.exists())continue;
            CHECK(f.open(QIODevice::ReadOnly));
            auto bytes=f.readAll();
            CHECK(!bytes.contains("SYNTHETIC_7429") && !bytes.contains("notepad.exe") &&
                !bytes.contains("时光机") && !bytes.contains("\x89PNG") && !bytes.startsWith("SQLite format"));
        }
        CHECK(writer.prune(t)==0);
    }
    {
        History writer(root,History::Access::Writer);
        History reader(root,History::Access::ReadOnly);
        CHECK(reader.count()==2 && reader.list("时光机",true,true).size()==1);
        CHECK(writer.erase(id,0)==1);
        CHECK(reader.image(id,true).isEmpty() && reader.image(id,false).isEmpty() && reader.text(id).isEmpty());
        CHECK(reader.list("7429",false,false).isEmpty() && reader.count()==1);
        auto old=writer.snapshot(program,t-qint64(8)*86400000,frame,yes);
        CHECK(writer.prune(t)==1 && reader.image(old,false).isEmpty());
        CHECK(writer.erase(0,t-15*60000)==1 && writer.count()==0);
        for(int i=0;i<53;++i) writer.activity(program,t+i,t+i+1,0,yes);
        auto list=reader.list("",false,false);
        CHECK(list.size()==History::PageSize+1);
        CHECK(reader.list("",false,false,list[47].toMap()["id"].toLongLong()).size()==5);
        const auto day=QDateTime::fromMSecsSinceEpoch(t).date();
        auto morning=QDateTime(day,QTime(9,59,59)).toMSecsSinceEpoch();
        auto later=QDateTime(day,QTime(10,0)).toMSecsSinceEpoch();
        for(int i=0;i<52;++i)writer.activity("Code.exe",morning+i,morning+i+40,0,yes);
        auto pinned=writer.snapshot("Code.exe",later,frame,yes);
        CHECK(writer.pin(pinned,true));
        QVariantList bins;
        auto nine=reader.list("Code",false,false,0,day,{},"CODE.exe",9,&bins);
        CHECK(bins.size()==24 && bins[9].toInt()==52 && bins[10].toInt()==1 && nine.size()==49);
        auto endPage=reader.list("",false,false,nine[47].toMap()["id"].toLongLong(),day,{},"Code.exe",9,&bins);
        CHECK(endPage.size()==4 && bins[9].toInt()==52);
        CHECK(reader.list("时光机",true,true,0,day,{},"Code.exe",10,&bins).size()==1);
        CHECK(bins[9].toInt()==0 && bins[10].toInt()==1);
        CHECK(reader.list("",false,false,0,day,{},"Code.exe",8,&bins).isEmpty());
        CHECK(fails([&]{reader.list("",false,false,0,day,{},"",24);}));
        CHECK(fails([&]{reader.list("",false,false,0,{},{},"",9);}));
        auto yesterday=day.addDays(-1);
        writer.snapshot("Code.exe",QDateTime(yesterday,QTime(12,0)).toMSecsSinceEpoch(),frame,yes);
        writer.snapshot("Code.exe",later+1,frame,yes);
        CHECK(reader.list("时光机",false,true,0,day,{},"Code.exe",-1,&bins).size()==2);
        CHECK(bins[10].toInt()==2 && bins[12].toInt()==0);
        CHECK(reader.list("时光机",false,true,0,yesterday,{},"Code.exe",-1,&bins).size()==1);
        CHECK(reader.list("时光机",false,true,0,day.addDays(-6),{}, {},-1,&bins).isEmpty());
        CHECK(bins.size()==24 && bins[12].toInt()==0);
        CHECK(writer.erase(0,0)==108);
        CHECK(writer.snapshot(program,t,frame,yes)>id);
        auto mixed=frame;
        mixed.body=QString(900,'x')+QStringLiteral(" Quasar ⭐ \"查找\"  AlphaBeta C++  中文 Go");
        auto mixedId=writer.snapshot("Code.exe",t+1,mixed,yes);
        CHECK(reader.applications().size()==2);
        CHECK(reader.list("",false,false,0,{},{},"CODE.exe").size()==1);
        CHECK(reader.list("中文",false,true,0,{},{},"Code.exe").size()==1);
        CHECK(reader.list("中文",false,false,0,{},{},"notepad.exe").isEmpty());
        CHECK(reader.list("",false,false,0,{},{},"' OR 1=1 --").isEmpty());
        auto results=reader.list("VS Code Go",false,true);
        CHECK(results.size()==1 && results[0].toMap()["id"].toLongLong()==mixedId);
        CHECK(reader.list("Quasar",false,true).first().toMap()["name"].toString().contains("Quasar"));
        CHECK(reader.list("⭐",false,true).size()==1);
        CHECK(reader.list("\"查找\"",false,false).size()==1);
        CHECK(reader.list("C++",false,true).size()==1);
        CHECK(reader.list("alpha not-found",false,true).isEmpty());
        CHECK(reader.list("beta",false,true).size()==1);
        CHECK(reader.list("a b c d e f g h i j k l",false,true).isEmpty());
        CHECK(fails([&]{reader.list("a b c d e f g h i j k l m",false,true);}));
        CHECK(writer.erase(mixedId,0)==1 && reader.list("Quasar",false,false).isEmpty());
        CHECK(reader.applications()==QStringList{"notepad.exe"});
    }
    auto original=tl::fileDigest(History::databasePath(root));
    QString key=root+"/history.dpapi";
    CHECK(QFile::rename(key,key+".saved"));
    CHECK(fails([&]{History writer(root,History::Access::Writer);}));
    CHECK(!QFile::exists(key) && savePrivate(key,QByteArray(32,'z')));
    CHECK(fails([&]{History writer(root,History::Access::Writer);}));
    CHECK(fileDigest(History::databasePath(root))==original && !original.isEmpty());
    CHECK(QFile::remove(key) && QFile::rename(key+".saved",key));
    {
        History reader(root,History::Access::ReadOnly);
        CHECK(reader.count()==1);
    }
    CHECK(tmp.remove());
    return 0;
}
