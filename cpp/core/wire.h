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
// Maintenance may perform a large transaction. Consent is never active here.
constexpr int MaintenanceTimeout=180000;
inline QByteArray pack(const QJsonObject& obj) {
    return QJsonDocument(obj).toJson(QJsonDocument::Compact)+'\n';
}
inline bool token(const QString& value) {
    static const QRegularExpression pattern("^[a-f0-9]{64}$");
    return value.size()==64 && pattern.match(value).hasMatch();
}
inline bool validMinutes(int value) {
    return value==0 || value==15 || value==30 || value==60 || value==120;
}
enum class Response { Accept, Stale, Reject, StorageError };
inline Response classify(const QJsonObject& message,int id,int barrier) {
    if(message["id"].toInt(-1)!=id || message["v"].toInt()!=Version)return Response::Reject;
    if(message.contains("error"))return Response::StorageError;
    if(!message["packaged"].isBool() || !message["running"].isBool() || !message["busy"].isBool() || !message["reason"].isString() ||
       !message["app"].isString() || message["app"].toString().size()>260 ||
       message["remaining"].toInt(-1)<0 || message["remaining"].toInt()>120 ||
       message["bytes"].toInteger(-1)<0 || message["revision"].toInt(-1)<0 ||
       message["affected"].toInt(-1)<0 || message["dropped"].toInt(-1)<0 || message["shots"].toInt(-1)<0)
        return Response::Reject;
    return id<barrier ? Response::Stale:Response::Accept;
}
inline bool valid(const QJsonObject& obj, int last) {
    if(obj["v"].toInt()!=Version || obj["id"].toInt()<=last)return false;
    auto cmd=obj["cmd"].toString();
    if(cmd=="start")return obj.size()==5 && validMinutes(obj["minutes"].toInt(-1)) && token(obj["policy"].toString());
    if(cmd=="pin" || cmd=="remove") {
        if(obj["row"].toInteger()<=0 || obj["row"].toInteger()>9007199254740991LL)return false;
        return cmd=="pin"?obj.size()==5 && obj["value"].isBool():obj.size()==4;
    }
    return obj.size()==3 && (cmd=="pause" || cmd=="ping" || cmd=="quit" ||
            cmd=="clear" || cmd=="recent");
}
}
