#pragma once
#include <QByteArray>
#include <QString>
namespace tl {
QString profilePath();
QByteArray seal(const QByteArray& bytes);
QByteArray unseal(const QByteArray& bytes);
bool savePrivate(const QString& path,const QByteArray& bytes);
QByteArray readPrivate(const QString& path);
QByteArray fileDigest(const QString& path);
void wipe(QByteArray& data);
}
