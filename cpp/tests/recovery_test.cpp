#include "core/history.h"
#include "core/protection.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QProcess>
#include <QDebug>
#include <QScopeGuard>
#include <sqlite3.h>
#include <cstdlib>

extern "C" int sqlite3_key(sqlite3*,const void*,int);
using namespace tl;
#define CHECK(value) do {if(!(value)){qCritical()<<"recovery test failed"<<__LINE__;return 1;}}while(false)
namespace {
bool ok(){return true;}
const QString Marker="KEEP 7654 历史 Go 橙色";
Frame sample(){
    QImage im(200,120,QImage::Format_RGB32);
    im.fill(Qt::blue);
    return processImage(im,{}, {},ok,[](const QImage&){return Marker;}).frame;
}
bool refuses(const QString& folder){
    try { History db(folder,History::Access::Writer); return false; }
    catch(...){return true;}
}
// Only used on the disposable test database to construct fixed schema fixtures.
bool execute(const QString& root,const char* sql) {
    sqlite3* raw=nullptr;
    auto key=readPrivate(root+"/history.dpapi");
    auto close=qScopeGuard([&]{if(raw)sqlite3_close(raw);wipe(key);});
    return key.size()==32 && sqlite3_open_v2(History::databasePath(root).toUtf8().constData(),
             &raw,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK &&
        sqlite3_key(raw,key.constData(),int(key.size()))==SQLITE_OK &&
        sqlite3_exec(raw,sql,nullptr,nullptr,nullptr)==SQLITE_OK;
}
int crash(const QString& arg){
    const auto dir=QFileInfo(arg).canonicalFilePath();
    if(dir.isEmpty() || QFileInfo(dir).absolutePath()!=QFileInfo(QDir::tempPath()).canonicalFilePath()
       || !QFileInfo(dir).fileName().startsWith("TimeLens-recovery-") || !QFile::exists(dir+"/test-only"))return 3;
    History db(dir,History::Access::Writer);
    auto frame=sample();
    // Force a cache spill in the synthetic transaction. These bytes are never decoded.
    frame.png.append(QByteArray(11*1024*1024,'x'));
    frame.body="UNCOMMITTED 9548";
    int pass=0;
    db.snapshot("Code.exe",100000,frame,[&] {
        if(++pass==2)std::_Exit(77);
        return true;
    });
    return 4;
}
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    if(argc==3 && app.arguments()[1]=="--crash")return crash(app.arguments()[2]);
    QTemporaryDir temp(QDir::tempPath()+"/TimeLens-recovery-XXXXXX");
    CHECK(temp.isValid());
    auto root=temp.path();
    auto file=History::databasePath(root);
    { QFile guard(root+"/test-only"); CHECK(guard.open(QIODevice::NewOnly|QIODevice::WriteOnly)); }
    {
        History db(root,History::Access::Writer);
        CHECK(db.snapshot("Code.exe",90000,sample(),ok)==1 && db.pin(1,true));
    }
    QProcess child;
    child.start(QCoreApplication::applicationFilePath(),{"--crash",root});
    CHECK(child.waitForFinished(30000) && child.exitCode()==77);
    CHECK(QFileInfo(file+"-wal").size()>0);
    {
        History db(root,History::Access::Writer);
        CHECK(db.count()==1 && db.text(1)==Marker && db.text(2).isEmpty() && db.image(2,true).isEmpty());
        CHECK(db.list("9548",false,false).isEmpty() && db.list("Go 历史",true,true).size()==1);
    }
    CHECK(execute(root,"PRAGMA user_version=999;"));
    CHECK(refuses(root));
    CHECK(execute(root,"PRAGMA user_version=1; PRAGMA application_id=0; DROP TABLE docs;"
                  "CREATE TABLE docs(search TEXT); INSERT INTO docs VALUES('old');"
                  "CREATE TABLE docs_content(invalid);"));
    CHECK(refuses(root)); // Rebuilding the FTS table failed after DROP TABLE docs.
    CHECK(execute(root,"INSERT INTO docs(search) VALUES('still here'); DROP TABLE docs_content;"));
    {
        History db(root,History::Access::Writer);
        CHECK(db.count()==1 && db.list("VS Code Go",true,true).size()==1);
        CHECK(db.list("橙",true,true).size()==1 && db.text(1)==Marker);
        CHECK(QImage::fromData(db.image(1,false)).pixelColor(25,25)==Qt::blue);
    }
    CHECK(execute(root,"PRAGMA application_id=111;"));
    CHECK(refuses(root));
    CHECK(execute(root,"PRAGMA application_id=0x544c4e53;"));
    QFile bytes(file);
    CHECK(bytes.open(QIODevice::ReadWrite) && bytes.seek(99));
    auto x=bytes.read(1);
    CHECK(x.size()==1);
    x[0]^=char(0x40);
    CHECK(bytes.seek(99) && bytes.write(x)==1);
    bytes.close();
    auto before=fileDigest(file);
    CHECK(!before.isEmpty() && refuses(root) && fileDigest(file)==before);
    for(int length:{88,0}) {
        CHECK(bytes.open(QIODevice::ReadWrite) && bytes.resize(length));
        bytes.close();
        CHECK(refuses(root) && bytes.size()==length);
    }
    CHECK(temp.remove());
    qInfo()<<"PASS process exit during write, previous record preserved, version guard, index rollback, corruption and truncation";
    return 0;
}
