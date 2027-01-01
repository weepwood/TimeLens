#include "core/frame.h"
#include <QCoreApplication>
#include <QDebug>
#define CHECK(x) do { if(!(x)){ qCritical()<<"failed at"<<__LINE__; return 1; } } while(false)
using namespace tl;
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    QImage image(801,601,QImage::Format_RGB32);
    image.fill(Qt::white);
    image.setPixelColor(530,500,Qt::red);
    privacy::Masks masks{QRectF(.5,.5,.5,.5)};
    int calls=0;
    Guard valid=[] {return true;};
    auto read=[&](const QImage& redacted) {
        ++calls;
        return redacted.pixelColor(530,500)==Qt::black?QString("hello 时光机"):QString("password");
    };
    auto first=processImage(image,masks,{},valid,read);
    CHECK(first.status==Outcome::Ready && calls==1);
    CHECK(QImage::fromData(first.frame.png).pixelColor(530,500)==Qt::black);
    auto thumb=QImage::fromData(first.frame.thumb);
    CHECK(thumb.pixelColor(thumb.width()-1,thumb.height()-1)==Qt::black);
    auto fp=first.frame.fingerprint;
    image.setPixelColor(530,500,Qt::green);
    CHECK(processImage(image,masks,fp,valid,read).status==Outcome::Duplicate && calls==1);
    image.setPixelColor(10,10,Qt::black);
    CHECK(processImage(image,masks,fp,valid,read).status==Outcome::Duplicate && calls==2);
    CHECK(processImage(image,masks,fp,valid,[](const QImage&){return "changed";}).status==Outcome::Ready);
    QImage board(1920,1080,QImage::Format_RGB32);
    board.fill(Qt::white);
    auto ocr=[](const QImage&){return QStringLiteral("Stable label");};
    auto base=processImage(board,{}, {},valid,ocr).frame.fingerprint;
    board.setPixelColor(301,301,Qt::black);
    CHECK(processImage(board,{},base,valid,ocr).status==Outcome::Duplicate);
    for(int y=301;y<305;++y)for(int x=301;x<305;++x)board.setPixelColor(x,y,Qt::red);
    CHECK(processImage(board,{},base,valid,ocr).status==Outcome::Ready);
    auto masked=processImage(board,masks,{},valid,ocr).frame.fingerprint;
    board.setPixelColor(1600,880,Qt::red);
    auto hidden=processImage(board,masks,{},valid,ocr).frame.fingerprint;
    CHECK(masked.details==hidden.details && masked.pixels==hidden.pixels);
    CHECK(processImage(board,masks,masked,valid,ocr).status==Outcome::Duplicate);
    image.fill(Qt::blue);
    CHECK(processImage(image,masks,fp,valid,read).status==Outcome::Ready);
    CHECK(processImage(image,masks,fp,valid,[](const QImage&)->QString{throw 1;}).status==Outcome::OcrError);
    CHECK(processImage(image,masks,fp,valid,[](const QImage&){return QString();}).status==Outcome::NoText);
    auto denied=processImage(image,masks,fp,valid,[](const QImage&){return "password";});
    CHECK(denied.status==Outcome::Sensitive && denied.frame.png.isEmpty() && denied.frame.body.isEmpty());
    for(int stop=0;stop<5;++stop) {
        int step=0;
        auto dropped=processImage(image,masks,fp,[&]{return ++step<=stop;},read);
        CHECK(dropped.status==Outcome::Cancelled && dropped.frame.png.isEmpty() && dropped.frame.body.isEmpty());
    }
    CHECK(processImage(image,{QRectF(0,0,2,2)},fp,valid,read).status==Outcome::Cancelled);
    return 0;
}
