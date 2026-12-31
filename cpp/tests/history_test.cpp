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
        History reader(root,History::Access::ReadOnly);
        CHECK(reader.list("",false,false).size()==2);
        CHECK(reader.list("note",false,false).size()==2);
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
        CHECK(writer.erase(0,0)==53);
        CHECK(writer.snapshot(program,t,frame,yes)>id);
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
