#include "protection.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QCryptographicHash>
#include <windows.h>
#include <wincrypt.h>

namespace tl {
QString profilePath() {
    auto root=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return root.isEmpty()?QString():root+"/LocalHistory-v2";
}
void wipe(QByteArray& bytes) {
    if(!bytes.isEmpty()) SecureZeroMemory(bytes.data(),size_t(bytes.size()));
    bytes.clear();
}
namespace {
constexpr int Limit=1024*1024;
QByteArray protect(const QByteArray& bytes,bool wrap) {
    if(bytes.isEmpty() || bytes.size()>Limit)return {};
    DATA_BLOB in{DWORD(bytes.size()),reinterpret_cast<BYTE*>(const_cast<char*>(bytes.constData()))};
    DATA_BLOB out{};
    BOOL ok=wrap?CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out):
                 CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out);
    if(!ok)return {};
    QByteArray result(reinterpret_cast<const char*>(out.pbData),out.cbData);
    SecureZeroMemory(out.pbData,out.cbData);
    LocalFree(out.pbData);
    return result;
}
QByteArray boundedRead(const QString& path) {
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly) || f.size()<=0 || f.size()>Limit)return {};
    QByteArray data=f.read(Limit+1);
    if(data.size()!=f.size() || data.size()>Limit)return {};
    return data;
}
}
QByteArray fileDigest(const QString& path) {
    auto data=boundedRead(path);
    return data.isEmpty()?QByteArray():QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex();
}
QByteArray seal(const QByteArray& bytes){return protect(bytes,true);}
QByteArray unseal(const QByteArray& bytes){return protect(bytes,false);}
QByteArray readPrivate(const QString& path) {return unseal(boundedRead(path));}
bool savePrivate(const QString& path,const QByteArray& bytes) {
    const auto data=seal(bytes);
    if(data.isEmpty() || data.size()>Limit || !QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(data)==data.size() && f.commit();
}
}
