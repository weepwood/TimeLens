#pragma once
#include "win_session.h"
#include <atomic>
#include <functional>
#include <memory>

namespace tl {
struct Fingerprint {
    QByteArray pixels;
    QByteArray blocks;
    QByteArray details;
    QByteArray text;
    QSize size;
};
struct Frame {
    QByteArray png, thumb;
    QString body;
    Fingerprint fingerprint;
};
struct Ticket {
    Target target;
    privacy::Rule rule;
    quint64 generation=0;
    std::shared_ptr<std::atomic<quint64>> current;
    std::function<bool()> consent;
    bool active() const;
};
enum class Outcome { Ready, Cancelled, Duplicate, Sensitive, NoText, CaptureError, OcrError, SizeLimit };
struct Result {
    Outcome status=Outcome::Cancelled;
    Frame frame;
};
using Guard=std::function<bool()>;
Fingerprint fingerprint(const QImage& image);
bool nearDuplicate(const Fingerprint&,const Fingerprint&);
Result processImage(QImage image,const privacy::Masks& masks,const Fingerprint& previous,
                    const Guard& valid,const std::function<QString(const QImage&)>& recognize);
Result grab(const Ticket& ticket,const Fingerprint& previous);
void releaseWindowBindings();
}
