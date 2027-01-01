#pragma once
#include "frame.h"
#include <QDate>
#include <QVariantList>
#include <memory>
struct sqlite3;

namespace tl {
class History final {
public:
    enum class Access { ReadOnly, Writer };
    static constexpr int PageSize=48;
    static constexpr int RetainDays=7;
    static constexpr qint64 Quota=5LL*1024*1024*1024;
    static constexpr qint64 FreeReserve=512LL*1024*1024;
    explicit History(const QString& root,Access access);
    ~History();
    History(const History&)=delete;
    History& operator=(const History&)=delete;
    qint64 activity(const QString& app,qint64 start,qint64 end,qint64 existing,const Guard& stillAllowed);
    qint64 snapshot(const QString& app,qint64 time,const Frame& frame,const Guard& stillAllowed);
    bool pin(qint64 id,bool value);
    int erase(qint64 id,qint64 since);
    int prune(qint64 now);
    qint64 usedBytes() const;
    static bool withinBudget(qint64 used,qint64 available,qint64 extra);
    bool writable(qint64 extra=0) const;
    QVariantList list(const QString& query,bool favorites,bool pictures,qint64 before=0,
                      const QDate& day={},const Guard& current={},const QString& program={},
                      int hour=-1,QVariantList* distribution=nullptr) const;
    QStringList applications() const;
    static QVariantList textMatches(const QString& body,const QString& query);
    QByteArray image(qint64 id,bool thumbnail) const;
    QString text(qint64 id) const;
    qint64 count() const;
    static QString databasePath(const QString& root);
private:
    QString root;
    sqlite3* db=nullptr;
};
}
