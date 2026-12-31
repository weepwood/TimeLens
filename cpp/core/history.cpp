#include "history.h"
#include "protection.h"
#include <QStorageInfo>
#include <QDateTime>
#include <QRegularExpression>
#include <QScopeGuard>
#include <windows.h>
#include <bcrypt.h>
#include <sqlite3.h>

extern "C" int sqlite3_key(sqlite3*,const void*,int);
namespace tl {
namespace {
void check(bool value) {
    if(!value) throw std::runtime_error("history unavailable");
}
void exec(sqlite3* db,const char* sql) {
    check(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)==SQLITE_OK);
}
class Statement {
    sqlite3_stmt* stmt=nullptr;
public:
    Statement(sqlite3* db,const char* sql) {
        check(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)==SQLITE_OK);
    }
    ~Statement(){ sqlite3_finalize(stmt); }
    Statement(const Statement&)=delete;
    void bind(int i,qint64 n){check(sqlite3_bind_int64(stmt,i,n)==SQLITE_OK);}
    void bind(int i,const QString& s){
        auto utf8=s.toUtf8();
        check(sqlite3_bind_text(stmt,i,utf8.constData(),int(utf8.size()),SQLITE_TRANSIENT)==SQLITE_OK);
    }
    void bytes(int i,const QByteArray& a){
        check(sqlite3_bind_blob(stmt,i,a.constData(),int(a.size()),SQLITE_TRANSIENT)==SQLITE_OK);
    }
    bool row(){
        int rc=sqlite3_step(stmt);
        check(rc==SQLITE_ROW || rc==SQLITE_DONE);
        return rc==SQLITE_ROW;
    }
    void run(){check(!row());}
    qint64 number(int i)const{return sqlite3_column_int64(stmt,i);}
    QString string(int i)const{
        auto s=sqlite3_column_text(stmt,i);
        return s?QString::fromUtf8(reinterpret_cast<const char*>(s),sqlite3_column_bytes(stmt,i)):QString();
    }
    QByteArray data(int i)const{
        auto p=static_cast<const char*>(sqlite3_column_blob(stmt,i));
        return p?QByteArray(p,sqlite3_column_bytes(stmt,i)):QByteArray();
    }
};
qint64 scalar(sqlite3* db,const char* sql) {
    Statement q(db,sql);
    check(q.row());
    return q.number(0);
}
class Transaction {
    sqlite3* db;
public:
    explicit Transaction(sqlite3* db):db(db){exec(db,"BEGIN IMMEDIATE");}
    Transaction(const Transaction&)=delete;
    ~Transaction(){if(db)sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);}
    void commit(){exec(db,"COMMIT");db=nullptr;}
};

QString normalize(QString s) {
    return s.normalized(QString::NormalizationForm_KC).toCaseFolded().simplified();
}
qint64 entry(sqlite3* db,const QString& app,qint64 t,qint64 end,int kind,const QString& body) {
    check(!app.isEmpty() && app.size()<=260 && QFileInfo(app).fileName()==app && t>0 && end>=t);
    Statement add(db,"INSERT INTO entries(app,stamp,until_ms,kind,body) VALUES(?,?,?,?,?)");
    add.bind(1,app);add.bind(2,t);add.bind(3,end);add.bind(4,kind);add.bind(5,body);
    add.run();
    qint64 id=sqlite3_last_insert_rowid(db);
    Statement idx(db,"INSERT INTO docs(rowid,search) VALUES(?,?)");
    idx.bind(1,id);idx.bind(2,normalize(app+" "+body));idx.run();
    return id;
}
}

QString History::databasePath(const QString& root){return root+"/timeline.db";}

History::History(const QString& folder,Access access):root(folder) {
    check(QDir::isAbsolutePath(root));
    const bool writing=access==Access::Writer;
    const QString path=databasePath(root), keyfile=root+"/history.dpapi";
    const bool exists=QFileInfo::exists(path);
    check(writing || exists);
    if(!QFileInfo::exists(keyfile)) {
        check(!exists && writing);
        QByteArray fresh(32,Qt::Uninitialized);
        auto cleanup=qScopeGuard([&]{wipe(fresh);});
        check(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(fresh.data()),32,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0);
        check(savePrivate(keyfile,fresh));
    }
    auto key=readPrivate(keyfile);
    auto cleanup=qScopeGuard([&]{wipe(key);});
    check(key.size()==32);
    sqlite3* handle=nullptr;
    auto close=qScopeGuard([&]{if(handle)sqlite3_close(handle);});
    int flags=writing?(SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE):SQLITE_OPEN_READONLY;
    check(sqlite3_open_v2(path.toUtf8().constData(),&handle,flags|SQLITE_OPEN_FULLMUTEX,nullptr)==SQLITE_OK);
    check(sqlite3_key(handle,key.constData(),int(key.size()))==SQLITE_OK);
    check(sqlite3_busy_timeout(handle,1500)==SQLITE_OK);
    {
        Statement cipher(handle,"PRAGMA cipher_version");
        check(cipher.row() && !cipher.string(0).isEmpty());
    }
    exec(handle,"PRAGMA temp_store=MEMORY; PRAGMA foreign_keys=ON; PRAGMA cache_size=-8192; PRAGMA trusted_schema=OFF");
    const auto version=scalar(handle,"PRAGMA user_version");
    if(version==0) {
        check(writing && scalar(handle,"SELECT count(*) FROM sqlite_master")==0);
        exec(handle,"PRAGMA auto_vacuum=INCREMENTAL");
        Transaction tx(handle);
        exec(handle,
          "CREATE TABLE entries(id INTEGER PRIMARY KEY AUTOINCREMENT,app TEXT NOT NULL,"
          "stamp INTEGER NOT NULL,until_ms INTEGER NOT NULL,kind INTEGER NOT NULL CHECK(kind IN(1,2)),"
          "body TEXT NOT NULL,pinned INTEGER NOT NULL DEFAULT 0);"
          "CREATE INDEX by_stamp ON entries(stamp DESC,id DESC);"
          "CREATE INDEX by_end ON entries(until_ms);"
          "CREATE TABLE media(id INTEGER PRIMARY KEY REFERENCES entries(id) ON DELETE CASCADE,"
          "png BLOB NOT NULL,thumb BLOB NOT NULL);"
          "CREATE VIRTUAL TABLE docs USING fts5(search,tokenize='trigram');"
          "PRAGMA user_version=1;");
        tx.commit();
    } else check(version==1);
    if(writing) {
        exec(handle,"PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL; PRAGMA secure_delete=ON;"
                    "PRAGMA wal_autocheckpoint=512; PRAGMA journal_size_limit=8388608;");
        check(scalar(handle,"PRAGMA foreign_keys")==1);
    } else exec(handle,"PRAGMA query_only=ON");
    exec(handle,"SELECT e.id FROM entries e JOIN media m ON e.id=m.id JOIN docs d ON d.rowid=e.id LIMIT 0");
    db=handle;
    handle=nullptr;
}
History::~History(){if(db)sqlite3_close(db);}

qint64 History::activity(const QString& app,qint64 start,qint64 end,qint64 existing,const Guard& ok) {
    if(!ok())return 0;
    check(end>=start && start>0);
    Transaction tx(db);
    qint64 id=existing;
    if(existing>0) {
        Statement update(db,"UPDATE entries SET until_ms=? WHERE id=? AND kind=1 AND app=? AND stamp=? AND until_ms<=?");
        update.bind(1,end);update.bind(2,id);update.bind(3,app);update.bind(4,start);update.bind(5,end);
        update.run();
        check(sqlite3_changes(db)==1);
    } else id=entry(db,app,start,end,1,"");
    if(!ok())return 0;
    tx.commit();
    return id;
}

qint64 History::snapshot(const QString& app,qint64 time,const Frame& f,const Guard& ok) {
    if(!ok())return 0;
    check(!f.body.trimmed().isEmpty() && !privacy::sensitive(f.body) && !f.png.isEmpty() &&
          f.png.size()<=16*1024*1024 && !f.thumb.isEmpty() && f.thumb.size()<=1024*1024);
    Transaction tx(db);
    auto id=entry(db,app,time,time,2,f.body);
    Statement media(db,"INSERT INTO media(id,png,thumb) VALUES(?,?,?)");
    media.bind(1,id);media.bytes(2,f.png);media.bytes(3,f.thumb);media.run();
    if(!ok())return 0;
    tx.commit();
    return id;
}

bool History::pin(qint64 id,bool value) {
    Statement q(db,"UPDATE entries SET pinned=? WHERE id=?");
    q.bind(1,int(value));q.bind(2,id);q.run();
    return sqlite3_changes(db)==1;
}
namespace {
int eraseWhere(sqlite3* db,const QByteArray& predicate,qint64 value) {
    Transaction tx(db);
    {
        auto sql="DELETE FROM docs WHERE rowid IN (SELECT id FROM entries WHERE "+predicate+")";
        Statement q(db,sql.constData());q.bind(1,value);q.run();
    }
    {
        auto sql="DELETE FROM entries WHERE "+predicate;
        Statement q(db,sql.constData());q.bind(1,value);q.run();
    }
    int count=sqlite3_changes(db);
    tx.commit();
    if(count) {
        exec(db,"PRAGMA incremental_vacuum(128); PRAGMA wal_checkpoint(PASSIVE)");
    }
    return count;
}
}
int History::erase(qint64 id,qint64 since) {
    check(id>=0 && since>=0);
    if(id)return eraseWhere(db,"id=?",id);
    return eraseWhere(db,"until_ms>=?",since);
}
int History::prune(qint64 now) {
    return eraseWhere(db,"until_ms<?",now-qint64(RetainDays)*86400000);
}
qint64 History::usedBytes()const{
    return (scalar(db,"PRAGMA page_count")-scalar(db,"PRAGMA freelist_count"))*scalar(db,"PRAGMA page_size");
}
bool History::writable(qint64 extra)const{
    QStorageInfo disk(root);
    return disk.isValid() && disk.isReady() && disk.bytesAvailable()>FreeReserve+extra*2 &&
           usedBytes()+extra+65536<Quota;
}
qint64 History::count()const{return scalar(db,"SELECT count(*) FROM entries");}

QVariantList History::list(const QString& query,bool favorites,bool pictures,qint64 before,const QDate& day)const {
    QString q=normalize(query.left(128));
    QStringList tokens=q.split(' ',Qt::SkipEmptyParts);
    check(tokens.size()<=12);
    QStringList phrases,shortTerms;
    for(auto t:tokens) {
        if(t.toUcs4().size()<3)shortTerms<<t;
        else phrases<<("\""+t.replace("\"","\"\"")+"\"");
    }
    QByteArray sql="SELECT e.id,app,stamp,until_ms,kind,pinned,substr(body,1,160) FROM entries e ";
    if(!q.isEmpty())sql+="JOIN docs ON docs.rowid=e.id ";
    sql+="WHERE e.id<? ";
    if(!phrases.isEmpty())sql+="AND docs MATCH ? ";
    for(int n=0;n<shortTerms.size();++n)sql+="AND instr(docs.search,?)>0 ";
    if(day.isValid())sql+="AND stamp>=? AND stamp<? ";
    if(favorites)sql+="AND pinned=1 ";
    if(pictures)sql+="AND kind=2 ";
    sql+="ORDER BY e.id DESC LIMIT ?";
    Statement statement(db,sql.constData());
    int pos=1;
    statement.bind(pos++,before>0?before:std::numeric_limits<qint64>::max());
    if(!phrases.isEmpty())statement.bind(pos++,phrases.join(" AND "));
    for(const auto& t:shortTerms)statement.bind(pos++,t);
    if(day.isValid()) {
        statement.bind(pos++,day.startOfDay().toMSecsSinceEpoch());
        statement.bind(pos++,day.addDays(1).startOfDay().toMSecsSinceEpoch());
    }
    statement.bind(pos++,PageSize+1);
    QVariantList rows;
    while(statement.row()) {
        auto stamp=statement.number(2);
        const auto when=QDateTime::fromMSecsSinceEpoch(stamp);
        const bool picture=statement.number(4)==2;
        auto duration=qMax<qint64>(0,(statement.number(3)-stamp)/1000);
        QString summary=picture?statement.string(6).simplified():
              QString("前台活动 · %1 分 %2 秒").arg(duration/60).arg(duration%60);
        rows.append(QVariantMap{{"id",statement.number(0)},{"app",statement.string(1)},
            {"time",when.toString("HH:mm:ss")},{"date",when.toString("yyyy-MM-dd")},
            {"picture",picture},{"pinned",statement.number(5)!=0},{"name",summary},
            {"duration",duration},{"until",QDateTime::fromMSecsSinceEpoch(statement.number(3)).toString("HH:mm:ss")}});
    }
    return rows;
}
QByteArray History::image(qint64 id,bool thumbnail)const{
    Statement q(db,thumbnail?"SELECT thumb FROM media WHERE id=?":"SELECT png FROM media WHERE id=?");
    q.bind(1,id);
    return q.row()?q.data(0):QByteArray();
}
QString History::text(qint64 id)const{
    Statement q(db,"SELECT body FROM entries WHERE id=?");
    q.bind(1,id);
    return q.row()?q.string(0):QString();
}
}
