#include "probe.h"
#include <QBuffer>
#include <QTemporaryDir>
#include <QFile>
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <sqlite3.h>
#include <memory>

extern "C" int sqlite3_key(sqlite3*, const void*, int);
namespace {
struct Secret {
    BYTE bytes[32]{};
    ~Secret() { SecureZeroMemory(bytes, sizeof(bytes)); }
};
struct Blob : DATA_BLOB {
    Blob() : DATA_BLOB{} {}
    ~Blob() {
        if (pbData) {
            SecureZeroMemory(pbData, cbData);
            LocalFree(pbData);
        }
    }
};
using Db = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;
using Stmt = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
Db openDb(const QString& path, const DATA_BLOB& key) {
    sqlite3* raw = nullptr;
    int rc = sqlite3_open(path.toUtf8().constData(), &raw);
    Db db(raw, sqlite3_close);
    require(rc == SQLITE_OK && sqlite3_key(raw, key.pbData, key.cbData)==SQLITE_OK, "key database");
    return db;
}
Stmt prepare(const Db& db, const char* sql) {
    sqlite3_stmt* s = nullptr;
    require(sqlite3_prepare_v2(db.get(), sql, -1, &s, nullptr)==SQLITE_OK, "prepare statement");
    return Stmt(s, sqlite3_finalize);
}
void execute(const Db& db, const char* sql) {
    require(sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr)==SQLITE_OK, "schema or transaction");
}
}

QString verifyVault(const QImage& image, const QString& document) {
    QTemporaryDir sandbox;
    require(sandbox.isValid(), "temporary directory");
    auto path = sandbox.filePath("probe.db");
    Blob sealed, recovered;
    QString version;
    {
        Secret secret;
        require(BCryptGenRandom(nullptr,secret.bytes,32,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0, "random");
        DATA_BLOB key{32,secret.bytes};
        require(CryptProtectData(&key,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&sealed), "DPAPI seal");
        auto db = openDb(path,key);
        {
            auto check = prepare(db,"PRAGMA cipher_version");
            require(sqlite3_step(check.get())==SQLITE_ROW, "SQLCipher unavailable");
            version = QString::fromUtf8(reinterpret_cast<const char*>(sqlite3_column_text(check.get(),0)));
            require(!version.isEmpty(), "cipher version");
        }
        execute(db,"PRAGMA temp_store=MEMORY; BEGIN; CREATE TABLE frames(id INTEGER PRIMARY KEY, png BLOB);"
                   "CREATE VIRTUAL TABLE docs USING fts5(body, tokenize='trigram');");
        QBuffer png;
        require(png.open(QIODevice::WriteOnly) && image.save(&png,"PNG"),"encode");
        auto insert = prepare(db,"INSERT INTO frames VALUES(1,?)");
        require(sqlite3_bind_blob(insert.get(),1,png.data().data(),int(png.size()),SQLITE_TRANSIENT)==SQLITE_OK &&
                sqlite3_step(insert.get())==SQLITE_DONE, "write image");
        auto index = prepare(db,"INSERT INTO docs(rowid,body) VALUES(1,?)");
        require(sqlite3_bind_text(index.get(),1,document.toUtf8().constData(),-1,SQLITE_TRANSIENT)==SQLITE_OK &&
                sqlite3_step(index.get())==SQLITE_DONE, "index OCR");
        execute(db,"COMMIT");
    }
    {
        QFile disk(path);
        require(disk.open(QIODevice::ReadOnly), "read encrypted file");
        auto bytes = disk.readAll();
        require(bytes.size()>=4096 && !bytes.startsWith("SQLite format") && !bytes.contains("TIMELENS")
                && !bytes.contains("时光机") && !bytes.contains("\x89PNG"), "plaintext marker");
    }
    {
        Secret bad;
        auto wrong = openDb(path, DATA_BLOB{32,bad.bytes});
        require(sqlite3_exec(wrong.get(),"SELECT * FROM frames",nullptr,nullptr,nullptr)==SQLITE_NOTADB,"wrong key");
    }
    require(CryptUnprotectData(&sealed,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&recovered), "DPAPI open");
    auto db = openDb(path,recovered);
    for (auto term : {"TIMELENS","时光机","光机","NORESULT"}) {
        auto query = prepare(db, QString::fromUtf8(term).size()<3 ?
            "SELECT png FROM frames JOIN docs ON id=docs.rowid WHERE instr(body,?)>0" :
            "SELECT png FROM frames JOIN docs ON id=docs.rowid WHERE docs MATCH ?");
        require(sqlite3_bind_text(query.get(),1,term,-1,SQLITE_TRANSIENT)==SQLITE_OK, "bind");
        int rc = sqlite3_step(query.get());
        if (QByteArray(term)=="NORESULT") {
            require(rc==SQLITE_DONE,"negative query");
            continue;
        }
        require(rc==SQLITE_ROW, "search");
        auto restored = QImage::fromData(static_cast<const uchar*>(sqlite3_column_blob(query.get(),0)),
                                         sqlite3_column_bytes(query.get(),0),"PNG");
        require(restored.convertToFormat(QImage::Format_RGB32)==image, "pixel mismatch");
    }
    db.reset();
    require(sandbox.remove(), "cleanup");
    return version;
}
#include <QElapsedTimer>
#include <QJsonArray>
QJsonObject storageBench(const QImage& image) {
    QTemporaryDir tmp;
    require(tmp.isValid(),"bench directory");
    Secret secret;
    require(BCryptGenRandom(nullptr,secret.bytes,32,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0,"entropy");
    QJsonObject data;
    QElapsedTimer t;
    t.start();
    auto db=openDb(tmp.filePath("bench.db"),DATA_BLOB{32,secret.bytes});
    execute(db,"PRAGMA temp_store=MEMORY; PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;"
        "CREATE TABLE frames(id INTEGER PRIMARY KEY, png BLOB);"
        "CREATE VIRTUAL TABLE docs USING fts5(body, tokenize='trigram');");
    data["open_schema_ms"]=t.restart();
    QBuffer png;
    require(png.open(QIODevice::WriteOnly) && image.save(&png,"PNG"),"encode frame");
    data["encode_ms"]=t.restart();
    QJsonArray commits, batches, queries;
    for(int size:{1,10}) {
        for(int i=0;i<40;++i) {
            t.restart();
            execute(db,"BEGIN IMMEDIATE");
            for(int j=0;j<size;++j) {
                auto insert=prepare(db,"INSERT INTO frames(png) VALUES(?)");
                require(sqlite3_bind_blob(insert.get(),1,png.data().data(),int(png.size()),SQLITE_TRANSIENT)==SQLITE_OK &&
                    sqlite3_step(insert.get())==SQLITE_DONE,"insert");
                execute(db,"INSERT INTO docs(rowid,body) VALUES(last_insert_rowid(),'TIMELENS 个人电脑时光机')");
            }
            execute(db,"COMMIT");
            (size==1?commits:batches).append(t.nsecsElapsed()/1e6);
        }
    }
    data["single_ms"]=commits;
    data["batch10_ms"]=batches;
    t.restart();
    execute(db,"WITH RECURSIVE ids(i) AS (VALUES(441) UNION ALL SELECT i+1 FROM ids WHERE i<100000)"
        " INSERT INTO docs(rowid,body) SELECT i,'TIMELENS 测试文档 '||i FROM ids");
    data["fill_ms"]=t.restart();
    for(int i=0;i<100;++i) {
        t.restart();
        auto s=prepare(db,"SELECT rowid FROM docs WHERE docs MATCH ? ORDER BY rowid DESC LIMIT 20");
        require(sqlite3_bind_text(s.get(),1,i%2?"时光机":"测试文档",-1,SQLITE_STATIC)==SQLITE_OK,"bind query");
        for(int j=0;j<20;++j) require(sqlite3_step(s.get())==SQLITE_ROW,"search results");
        queries.append(t.nsecsElapsed()/1e6);
    }
    data["search_ms"]=queries;
    execute(db,"BEGIN; DELETE FROM frames; ROLLBACK");
    auto check=prepare(db,"SELECT 1 WHERE (SELECT count(*) FROM frames)=440 AND (SELECT count(*) FROM docs)=100000");
    require(sqlite3_step(check.get())==SQLITE_ROW,"rollback and count");
    check.reset();
    db.reset();
    require(tmp.remove(),"bench cleanup");
    return data;
}
