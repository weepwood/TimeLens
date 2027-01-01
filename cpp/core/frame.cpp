#include "frame.h"
#include <QBuffer>
#include <QCryptographicHash>

namespace tl {
bool Ticket::active() const {
    return consent && consent() && current && generation && generation==current->load() &&
        privacy::decide({rule},target.app,{true,true,true,false,generation},generation)==privacy::Snapshot &&
        inputAllowed() && sameForeground(target) && generation==current->load();
}
Fingerprint fingerprint(const QImage& image) {
    Fingerprint fp;
    fp.size=image.size();
    fp.pixels=QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char*>(image.constBits()),
                                              image.sizeInBytes()),QCryptographicHash::Sha256);
    // Keep RGB to distinguish differently coloured but equally bright regions.
    QImage blocks=image.scaled(64,36,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                       .convertToFormat(QImage::Format_RGB888);
    if(!blocks.isNull())
        fp.blocks=QByteArray(reinterpret_cast<const char*>(blocks.constBits()),blocks.sizeInBytes());
    // The coarse grid can average out a small badge or a changed chart point.
    // Keep a second in-memory scale, always derived from already masked pixels.
    auto fine=image.scaled(192,108,Qt::IgnoreAspectRatio,Qt::SmoothTransformation)
                   .convertToFormat(QImage::Format_RGB888);
    if(!fine.isNull())
        fp.details=QByteArray(reinterpret_cast<const char*>(fine.constBits()),fine.sizeInBytes());
    return fp;
}
bool nearDuplicate(const Fingerprint& a,const Fingerprint& b) {
    if(a.size!=b.size || a.text.isEmpty() || a.text!=b.text ||
       a.blocks.size()!=64*36*3 || a.blocks.size()!=b.blocks.size())return false;
    int changes=0,total=0;
    for(qsizetype i=0;i<a.blocks.size();++i) {
        const int diff=qAbs(int(uchar(a.blocks[i]))-int(uchar(b.blocks[i])));
        if(diff>36 || (diff>8 && ++changes>15))return false;
        total+=diff;
    }
    if(total>=64*36 || a.details.size()!=192*108*3 || a.details.size()!=b.details.size())return false;
    int local=0;
    for(qsizetype i=0;i<a.details.size();++i) {
        int diff=qAbs(int(uchar(a.details[i]))-int(uchar(b.details[i])));
        if(diff>=32 || (diff>=12 && ++local>5))return false;
    }
    return true;
}

namespace {
QByteArray png(const QImage& image) {
    QBuffer b;
    if(!b.open(QIODevice::WriteOnly) || !image.save(&b,"PNG"))return {};
    return b.data();
}
}

Result processImage(QImage image,const privacy::Masks& masks,const Fingerprint& previous,
                    const Guard& valid,const std::function<QString(const QImage&)>& ocr) {
    if(!valid() || !privacy::cover(image,masks))return {};
    Frame out;
    out.fingerprint=fingerprint(image);
    if(previous.size==image.size() && previous.pixels==out.fingerprint.pixels)return {Outcome::Duplicate};
    if(!valid())return {};
    try {out.body=ocr(image).trimmed();}
    catch(...) {return {Outcome::OcrError};}
    if(!valid())return {};
    if(out.body.isEmpty())return {Outcome::NoText};
    if(out.body.size()>100000 || out.body.contains(QChar::Null) || privacy::sensitive(out.body))
        return {Outcome::Sensitive};
    out.fingerprint.text=QCryptographicHash::hash(out.body.toUtf8(),QCryptographicHash::Sha256);
    if(nearDuplicate(previous,out.fingerprint))return {Outcome::Duplicate};
    out.png=png(image);
    if(!valid())return {};
    out.thumb=png(image.scaled(288,180,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    if(out.png.isEmpty() || out.png.size()>16*1024*1024 || out.thumb.isEmpty())return {Outcome::SizeLimit};
    if(!valid())return {};
    return {Outcome::Ready,std::move(out)};
}
}
