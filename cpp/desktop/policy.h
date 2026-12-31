#pragma once
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QRectF>
#include <QFile>
#include <QFileInfo>
#include <QDir>

namespace privacy {
enum Mode { Denied=0, Activity=1, Snapshot=2 };
struct Identity {
    QString path;
    QString fileId;
    bool operator==(const Identity&) const = default;
};
using Masks=QList<QRectF>;
struct Rule {
    Identity app;
    Mode mode=Denied;
    Masks masks;
    bool operator==(const Rule&) const = default;
};
struct Context {
    bool foreground=false, unlocked=false, visible=false, sensitive=true;
    quint64 epoch=0;
};
inline constexpr int Limit=64, MaxMasks=12;
bool valid(const Identity& app);
bool excluded(const QString& path);
bool supportsSnapshot(const QString& path);
bool sensitive(const QString& text);
bool validMasks(const Masks& masks);
bool parseMasks(const QJsonArray& array,Masks& masks);
QJsonArray toJson(const Masks& masks);
bool cover(QImage& image,const Masks& masks);
Mode decide(const QList<Rule>& rules,const Identity& app,const Context& ctx,quint64 epoch);
bool parse(const QByteArray& payload,QList<Rule>& out);
bool read(const QString& file,QList<Rule>& out);
bool write(const QString& file,const QList<Rule>& rules);
QByteArray encode(const QList<Rule>& rules);
}
