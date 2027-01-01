#include "history.h"
#include "protection.h"
#include <QStorageInfo>
#include <QTextBoundaryFinder>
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
    return s.normalized(QString::NormalizationForm_KC).toCaseFolded()
        .replace(QChar(0x1f),' ').replace(QChar::Null,' ').simplified();
}
// The stock trigram tokenizer cannot match a term shorter than three code
// points. Frame each Unicode scalar with a separator so even a single Han
// character has one complete trigram. Both operands use the same transform.
// The user-visible OCR stays unchanged in entries.body.
QString indexed(const QString& normalized) {
    QString result;
    result.reserve(normalized.size()*2+1);
    result+=QChar(0x1f);
    for(auto c:normalized) {
        result+=c;
        if(!c.isHighSurrogate())result+=QChar(0x1f);
    }
    return result;
}
QString aliases(const QString& app) {
    static const QHash<QString,QString> names{{"notepad.exe","记事本 Notepad"},
      {"mspaint.exe","画图 Paint"},{"code.exe","VS Code Visual Studio Code"},
      {"winword.exe","Word"},{"powerpnt.exe","PowerPoint"},{"timelenssample.exe","TimeLens 测试卡"}};
    return names.value(app.toLower());
}
QString excerpt(const QString& body,const QStringList& terms) {
    auto clean=body.simplified();
    int offset=0;
    for(const auto& term:terms) {
        int where=clean.indexOf(term,0,Qt::CaseInsensitive);
        if(where<0)continue;
        offset=qMax(0,where-12);
        if(offset && clean[offset].isLowSurrogate())--offset;
        break;
    }
    auto part=clean.mid(offset,160);
    if(!part.isEmpty() && part.back().isHighSurrogate())part.chop(1);
    return (offset?"…":"")+part+(offset+part.size()<clean.size()?"…":"");
}
void indexEntry(sqlite3* db,qint64 id,const QString& app,const QString& body) {
    Statement idx(db,"INSERT INTO docs(rowid,search) VALUES(?,?)");
    idx.bind(1,id);
    idx.bind(2,indexed(normalize(app+" "+aliases(app)+" "+body)));
    idx.run();
}
void newIndex(sqlite3* db) {
    exec(db,"CREATE VIRTUAL TABLE docs USING fts5(search,tokenize='trigram');"
            "INSERT INTO docs(docs,rank) VALUES('secure-delete',1);");
}
qint64 entry(sqlite3* db,const QString& app,qint64 t,qint64 end,int kind,const QString& body) {
    check(!app.isEmpty() && app.size()<=260 && QFileInfo(app).fileName()==app && t>0 && end>=t);
    Statement add(db,"INSERT INTO entries(app,stamp,until_ms,kind,body) VALUES(?,?,?,?,?)");
    add.bind(1,app);add.bind(2,t);add.bind(3,end);add.bind(4,kind);add.bind(5,body);
    add.run();
    qint64 id=sqlite3_last_insert_rowid(db);
    indexEntry(db,id,app,body);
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
    // An empty/truncated file with an existing key is not a new profile.
    check(!exists || (QFileInfo(path).isFile() && QFileInfo(path).size()>=4096));
    for(const auto& target:{path,keyfile,path+"-wal",path+"-shm"})
        check(!QFileInfo(target).isSymLink());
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
    if(writing)exec(handle,"PRAGMA secure_delete=ON");
    const auto version=scalar(handle,"PRAGMA user_version");
    if(version==0) {
        check(writing && !exists && scalar(handle,"SELECT count(*) FROM sqlite_master")==0);
        exec(handle,"PRAGMA auto_vacuum=INCREMENTAL");
        Transaction tx(handle);
        exec(handle,
          "CREATE TABLE entries(id INTEGER PRIMARY KEY AUTOINCREMENT,app TEXT NOT NULL,"
          "stamp INTEGER NOT NULL,until_ms INTEGER NOT NULL,kind INTEGER NOT NULL CHECK(kind IN(1,2)),"
          "body TEXT NOT NULL,pinned INTEGER NOT NULL DEFAULT 0);"
          "CREATE INDEX by_stamp ON entries(stamp DESC,id DESC);"
          "CREATE INDEX by_end ON entries(until_ms);"
          "CREATE TABLE media(id INTEGER PRIMARY KEY REFERENCES entries(id) ON DELETE CASCADE,"
          "png BLOB NOT NULL,thumb BLOB NOT NULL);");
        newIndex(handle);
        exec(handle,"PRAGMA application_id=0x544c4e53; PRAGMA user_version=2");
        tx.commit();
    } else if(version==1 && writing) {
        // Only upgrade this preview's own encrypted schema. A failed rebuild
        // rolls back the old index and version together.
        Transaction tx(handle);
        exec(handle,"SELECT e.id,e.body,e.app,m.thumb FROM entries e JOIN media m ON e.id=m.id LIMIT 0;"
                    "DROP TABLE docs");
        newIndex(handle);
        {
            Statement old(handle,"SELECT id,app,body FROM entries ORDER BY id");
            while(old.row())indexEntry(handle,old.number(0),old.string(1),old.string(2));
        }
        exec(handle,"PRAGMA application_id=0x544c4e53; PRAGMA user_version=2");
        tx.commit();
    } else check(version==2 && scalar(handle,"PRAGMA application_id")==0x544c4e53);
    if(writing) {
        exec(handle,"PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;"
                    "PRAGMA wal_autocheckpoint=512; PRAGMA journal_size_limit=8388608;");
        exec(handle,"CREATE INDEX IF NOT EXISTS by_program ON entries(app COLLATE NOCASE,id DESC);"
                    "CREATE INDEX IF NOT EXISTS by_pin ON entries(id DESC) WHERE pinned=1;");
        check(scalar(handle,"PRAGMA foreign_keys")==1 && scalar(handle,"PRAGMA secure_delete")==1);
        check(scalar(handle,"SELECT v FROM docs_config WHERE k='secure-delete'")==1);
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
    // Include FTS and B-tree page growth in the hard limit, then resample consent
    // immediately before COMMIT. A rejected transaction rolls back all tables.
    if(usedBytes()>Quota || !ok())return 0;
    tx.commit();
    return id;
}

qint64 History::snapshot(const QString& app,qint64 time,const Frame& f,const Guard& ok) {
    if(!ok())return 0;
    check(f.body.size()<=100000 && !f.body.contains(QChar::Null) && !f.body.trimmed().isEmpty() &&
          !privacy::sensitive(f.body) && !f.png.isEmpty() &&
          f.png.size()<=16*1024*1024 && !f.thumb.isEmpty() && f.thumb.size()<=1024*1024);
    Transaction tx(db);
    auto id=entry(db,app,time,time,2,f.body);
    Statement media(db,"INSERT INTO media(id,png,thumb) VALUES(?,?,?)");
    media.bind(1,id);media.bytes(2,f.png);media.bytes(3,f.thumb);media.run();
    // Include FTS and B-tree page growth in the hard limit, then resample consent
    // immediately before COMMIT. A rejected transaction rolls back all tables.
    if(usedBytes()>Quota || !ok())return 0;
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
    if(since)return eraseWhere(db,"until_ms>=?",since);
    // Dropping and recreating the derived index avoids a full set of per-row
    // postings updates. Keep the monotonically increasing media IDs intact.
    Transaction tx(db);
    exec(db,"DROP TABLE docs; DELETE FROM media; DELETE FROM entries;");
    int removed=sqlite3_changes(db);
    newIndex(db);
    tx.commit();
    exec(db,"PRAGMA incremental_vacuum(512); PRAGMA wal_checkpoint(TRUNCATE)");
    return removed;
}
int History::prune(qint64 now) {
    return eraseWhere(db,"until_ms<?",now-qint64(RetainDays)*86400000);
}
qint64 History::usedBytes()const{
    return (scalar(db,"PRAGMA page_count")-scalar(db,"PRAGMA freelist_count"))*scalar(db,"PRAGMA page_size");
}
bool History::withinBudget(qint64 used,qint64 available,qint64 extra){
    return used>=0 && used<Quota && extra>=0 && extra<Quota &&
           available>FreeReserve+extra*2 && used+extra+65536<Quota;
}
bool History::writable(qint64 extra)const{
    QStorageInfo disk(root);
    return disk.isValid() && disk.isReady() && withinBudget(usedBytes(),disk.bytesAvailable(),extra);
}
qint64 History::count()const{return scalar(db,"SELECT count(*) FROM entries");}

// Search compatibility-normalized text, while selecting entire graphemes
// in the original plain text. No HTML or user-provided regular expressions.
QVariantList History::textMatches(const QString& body,const QString& query) {
    auto terms=normalize(query.left(128)).split(' ',Qt::SkipEmptyParts);
    terms.removeDuplicates();
    if(body.isEmpty() || body.size()>100000 || terms.isEmpty() || terms.size()>12)return {};
    QString folded;
    folded.reserve(body.size());
    struct Offset {int start,end;};
    QList<Offset> offsets;
    offsets.reserve(body.size());
    QTextBoundaryFinder boundaries(QTextBoundaryFinder::Grapheme,body);
    qsizetype start=0;
    for(auto end=boundaries.toNextBoundary();end>=0;end=boundaries.toNextBoundary()) {
        if(end==start+1 && body[start].unicode()<128)folded+=body[start].toLower();
        else folded+=body.mid(start,end-start).normalized(QString::NormalizationForm_KC).toCaseFolded();
        while(offsets.size()<folded.size())offsets.append(Offset{int(start),int(end)});
        start=end;
    }
    QList<qsizetype> positions;
    for(const auto& term:terms)positions.append(folded.indexOf(term));
    QVariantList result;
    qsizetype cursor=0;
    while(result.size()<512) {
        qsizetype at=folded.size(),size=0;
        for(qsizetype i=0;i<terms.size();++i) {
            auto& next=positions[i];
            if(next<0)continue;
            if(next<cursor)next=folded.indexOf(terms[i],cursor);
            if(next>=0 && (next<at || (next==at && terms[i].size()>size))) {
                at=next;
                size=terms[i].size();
            }
        }
        if(!size)break;
        cursor=at+size;
        const auto end=offsets[cursor-1].end;
        result.append(QVariantMap{{"start",offsets[at].start},{"end",end}});
        while(cursor<offsets.size() && offsets[cursor].end==end)++cursor;
    }
    return result;
}
QStringList History::applications()const {
    Statement q(db,"SELECT DISTINCT app COLLATE NOCASE FROM entries ORDER BY app COLLATE NOCASE");
    QStringList apps;
    while(q.row())apps.append(q.string(0));
    return apps;
}
QVariantList History::list(const QString& query,bool favorites,bool pictures,qint64 before,const QDate& day,
                           const Guard& current,const QString& program,int hour,QVariantList* distribution)const {
    check(hour==-1 || (hour>=0 && hour<24 && day.isValid()));
    if(distribution)distribution->clear();
    QString q=normalize(query.left(128));
    QStringList tokens=q.split(' ',Qt::SkipEmptyParts);
    check(tokens.size()<=12);
    // Both the distribution and the result page must describe the same
    // snapshot, even when the recorder commits or prunes a row in between.
    const bool snapshot=day.isValid() && sqlite3_get_autocommit(db);
    if(snapshot)exec(db,"BEGIN");
    auto endRead=qScopeGuard([&]{if(snapshot)sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);});
    if(current)sqlite3_progress_handler(db,1000,[](void* data)->int{
        return (*static_cast<const Guard*>(data))() ? 0:1;
    },const_cast<Guard*>(&current));
    auto cleanup=qScopeGuard([&]{if(current)sqlite3_progress_handler(db,0,nullptr,nullptr);});
    QStringList phrases;
    for(const auto& t:tokens)phrases<<("\""+indexed(t).replace("\"","\"\"")+"\"");
    // Keep the FTS cursor in rowid order. Sorting the joined table would read
    // every matching OCR record just to display the newest page.
    const bool fullText=!phrases.isEmpty();
    QByteArray from=fullText ?
        " FROM docs CROSS JOIN entries e ON e.id=docs.rowid WHERE docs MATCH ? " :
        " FROM entries e WHERE 1 ";
    qint64 low=0,high=0;
    if(day.isValid()) {
        if(fullText) {
            // Use the covering timestamp index to bound the FTS posting scan.
            // Keep the timestamp comparison too: clock corrections can make
            // IDs from different dates interleave.
            Statement range(db,"SELECT min(id),max(id) FROM entries WHERE stamp>=? AND stamp<?");
            range.bind(1,day.startOfDay().toMSecsSinceEpoch());
            range.bind(2,day.addDays(1).startOfDay().toMSecsSinceEpoch());
            check(range.row());
            low=range.number(0);
            high=range.number(1);
            if(!high) {
                if(distribution)*distribution=QVariantList(24,QVariant(0));
                return {};
            }
            from+="AND docs.rowid>=? AND docs.rowid<=? ";
        }
        from+="AND stamp>=? AND stamp<? ";
    }
    if(!program.isEmpty())from+="AND e.app=? COLLATE NOCASE ";
    if(favorites)from+="AND pinned=1 ";
    if(pictures)from+="AND kind=2 ";
    const auto bindFilter=[&](Statement& stmt) {
        int pos=1;
        if(fullText)stmt.bind(pos++,phrases.join(" AND "));
        if(day.isValid()) {
            if(fullText){stmt.bind(pos++,low);stmt.bind(pos++,high);}
            stmt.bind(pos++,day.startOfDay().toMSecsSinceEpoch());
            stmt.bind(pos++,day.addDays(1).startOfDay().toMSecsSinceEpoch());
        }
        if(!program.isEmpty())stmt.bind(pos++,program);
        return pos;
    };
    // Bucket by local wall time, combining both occurrences of a repeated hour.
    // The overview covers all pages and deliberately excludes the hour selection.
    const QByteArray bucket="CAST(strftime('%H',stamp/1000,'unixepoch','localtime') AS INTEGER)";
    if(distribution && day.isValid()) {
        auto summary="SELECT "+bucket+",count(*)"+from+"GROUP BY 1";
        Statement overview(db,summary.constData());
        bindFilter(overview);
        QVariantList counts(24,QVariant(0));
        while(overview.row()) {
            auto h=overview.number(0);
            check(h>=0 && h<24);
            counts[h]=overview.number(1);
        }
        *distribution=std::move(counts);
    }
    QByteArray sql="SELECT e.id,app,stamp,until_ms,kind,pinned,";
    sql+=fullText?"body":"substr(body,1,160)";
    sql+=from;
    if(hour>=0)sql+="AND "+bucket+"=? ";
    sql+=fullText?"AND docs.rowid<? ORDER BY docs.rowid DESC LIMIT ?":"AND e.id<? ORDER BY e.id DESC LIMIT ?";
    Statement statement(db,sql.constData());
    int pos=bindFilter(statement);
    if(hour>=0)statement.bind(pos++,hour);
    statement.bind(pos++,before>0?before:std::numeric_limits<qint64>::max());
    statement.bind(pos++,PageSize+1);
    QVariantList rows;
    while(statement.row()) {
        auto stamp=statement.number(2);
        const auto when=QDateTime::fromMSecsSinceEpoch(stamp);
        const bool picture=statement.number(4)==2;
        auto duration=qMax<qint64>(0,(statement.number(3)-stamp)/1000);
        QString summary=picture?excerpt(statement.string(6),tokens):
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
