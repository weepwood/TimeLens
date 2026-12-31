#pragma once
#include <QString>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSaveFile>
#include <QDir>
#include <QVariantList>

namespace privacy {
enum Mode { Denied=0, Activity=1, Snapshot=2 };
struct Identity {QString path; QString fileId;};
struct Rule {Identity app; Mode mode;};
struct Context {
    bool foreground=false, unlocked=false, visible=false, sensitive=true;
    quint64 epoch=0;
};
inline bool valid(const Identity& a) {
    return QDir::isAbsolutePath(a.path) && !a.path.startsWith("//") &&
        a.path.endsWith(".exe",Qt::CaseInsensitive) && !a.fileId.isEmpty();
}
inline Mode decide(const QList<Rule>& rules,const Identity& app,const Context& ctx,quint64 epoch) {
    if(!valid(app) || !epoch || ctx.epoch!=epoch || !ctx.foreground || !ctx.unlocked ||
       !ctx.visible || ctx.sensitive) return Denied;
    Mode mode=Denied;
    for(const auto& r:rules) {
        if(r.app.path!=app.path) continue;
        if(mode!=Denied || r.app.fileId!=app.fileId ||
           (r.mode!=Activity && r.mode!=Snapshot)) return Denied;
        mode=r.mode;
    }
    return mode;
}

inline bool read(const QString& file,QList<Rule>& out) {
    out.clear();
    QFile f(file);
    if(!f.exists()) return true;
    if(!f.open(QIODevice::ReadOnly) || f.size()>1024*1024) return false;
    const auto obj=QJsonDocument::fromJson(f.readAll()).object();
    if(obj["version"].toInt()!=1 || !obj["rules"].isArray()) return false;
    QList<Rule> temp;
    for(const auto& entry:obj["rules"].toArray()) {
        const auto row=entry.toObject();
        auto mode=row["mode"].toInt(-1);
        Identity app{row["path"].toString(),row["id"].toString()};
        if(!valid(app) || mode<0 || mode>2 || temp.size()>=128) return false;
        for(const auto& r:temp) if(r.app.path==app.path) return false;
        temp.append({app,Mode(mode)});
    }
    out=temp;
    return true;
}

inline bool write(const QString& file,const QList<Rule>& rules) {
    if(rules.size()>128 || !QDir().mkpath(QFileInfo(file).absolutePath())) return false;
    QJsonArray rows;
    for(const auto& r:rules)
        rows.append(QJsonObject{{"path",r.app.path},{"id",r.app.fileId},{"mode",int(r.mode)}});
    const auto data=QJsonDocument(QJsonObject{{"version",1},{"rules",rows}}).toJson();
    QSaveFile f(file);
    return data.size()<=1024*1024 && f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
}
}
