#include <QImage>
#include <QString>
#include <stdexcept>
inline void require(bool ok, const char* stage) {
    if (!ok) throw std::runtime_error(stage);
}
#include <functional>
using FrameHandler = std::function<void(QImage, qint64)>;
#include <QJsonObject>
void captureSeries(quintptr id, const FrameHandler& consume, int count=10, QJsonObject* stats=nullptr);
QJsonObject benchmark(quintptr id, bool compare);
QJsonObject storageBench(const QImage& image);
QString recognize(const QImage& image);
QString verifyVault(const QImage& image, const QString& document);
