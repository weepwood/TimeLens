#pragma once
#include <QJsonDocument>
#include <QJsonObject>
#include <QByteArray>
#include <QRegularExpression>
namespace tl::wire {
constexpr int Version=2;
constexpr int RequestLimit=1024;
constexpr int ReplyLimit=4096;
constexpr int Heartbeat=1500;
constexpr int OwnerTimeout=6500;
inline QByteArray pack(const QJsonObject& obj) {
    return QJsonDocument(obj).toJson(QJsonDocument::Compact)+'\n';
}
inline bool token(const QString& value) {
    static const QRegularExpression pattern("^[a-f0-9]{64}$");
    return pattern.match(value).hasMatch();
}
inline bool valid(const QJsonObject& obj, int last) {
    if(obj["v"].toInt()!=Version || obj["id"].toInt()<=last)return false;
    auto cmd=obj["cmd"].toString();
    if(cmd=="start")return obj.size()==4 && token(obj["policy"].toString());
    if(cmd=="pin" || cmd=="remove") {
        if(obj["row"].toInteger()<=0 || obj["row"].toInteger()>9007199254740991LL)return false;
        return cmd=="pin"?obj.size()==5 && obj["value"].isBool():obj.size()==4;
    }
    return obj.size()==3 && (cmd=="pause" || cmd=="ping" || cmd=="quit" ||
            cmd=="clear" || cmd=="recent");
}
}
