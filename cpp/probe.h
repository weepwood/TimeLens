#include <QImage>
#include <QString>
#include <stdexcept>
inline void require(bool ok, const char* stage) {
    if (!ok) throw std::runtime_error(stage);
}
#include <functional>
using FrameHandler = std::function<void(QImage, qint64)>;
void captureSeries(quintptr id, const FrameHandler& consume);
QString recognize(const QImage& image);
QString verifyVault(const QImage& image, const QString& document);
