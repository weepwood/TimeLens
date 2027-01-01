#include "policy.h"
#include "../core/protection.h"
#include "../core/win_session.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QDebug>
#include <limits>
#define CHECK(x) do { if(!(x)){ qCritical()<<"failed at"<<__LINE__; return 1; } } while(false)
int main(int argc,char** argv) {
    QCoreApplication application(argc,argv);
    using namespace privacy;
    QTemporaryDir temp;
    CHECK(temp.isValid());
    auto file=temp.filePath("policy.dat");
    Identity app{"C:/apps/notepad.exe","123"}, other{"C:/other/notepad.exe","123"};
    Context ok{true,true,true,false,1};
    QList<Rule> rules;
    CHECK(read(file,rules) && decide(rules,app,ok,1)==Denied);
    rules.append({app,Activity});
    CHECK(decide(rules,app,ok,1)==Activity);
    CHECK(decide(rules,other,ok,1)==Denied);
    CHECK(decide(rules,{app.path,"changed"},ok,1)==Denied);
    CHECK(decide(rules,{},ok,1)==Denied);
    CHECK(decide(rules,app,ok,2)==Denied);
    rules[0].mode=Snapshot;
    rules[0].masks={QRectF(.2,.1,.6,.5),QRectF(.25,.7,.75,.3)};
    CHECK(write(file,rules) && read(file,rules) && decide(rules,app,ok,1)==Snapshot);
    CHECK(rules[0].masks.size()==2);
    QFile f(file);
    CHECK(f.open(QIODevice::ReadOnly));
    auto encrypted=f.readAll();
    f.close();
    CHECK(!encrypted.contains("notepad"));
    for(int i=0;i<4;++i) {
        auto c=ok;
        if(i==0) c.foreground=false;
        if(i==1) c.visible=false;
        if(i==2) c.sensitive=true;
        if(i==3) c.unlocked=false;
        CHECK(decide(rules,app,c,1)==Denied);
    }
    CHECK(!valid({"//fileserver/share/file.exe","abc"}));
    CHECK(!valid({"C:/secret/../program.exe","id"}));
    CHECK(excluded("C:/apps/chrome.exe") && excluded("C:/apps/1Password.exe"));
    CHECK(excluded("C:/apps/rustdesk.exe") && excluded("C:/apps/msrdc.exe"));
    CHECK(excluded("C:/apps/DuckDuckGo.exe") && excluded("C:/apps/protonpass.exe"));
    CHECK(!supportsSnapshot("C:/apps/unknown.exe"));
    CHECK(!write(file,{{{"C:/apps/unknown.exe","abc"},Snapshot}}));
    CHECK(!write(file,{{{"C:/apps/firefox.exe","abc"},Activity}}));
    CHECK(sensitive("P A s s W O R D") && sensitive("验 证 码") && sensitive("API_KEY"));
    CHECK(sensitive("安全码") && sensitive("1234 5678 9012 3456"));
    CHECK(sensitive("OTP: 123456") && sensitive("ＣＬＩＥＮＴ＿ＳＥＣＲＥＴ"));
    CHECK(sensitive("恢复 码") && sensitive("refresh-token") && !sensitive("hotpot recipes"));
    CHECK(!sensitive("TimeLens 7429 个人电脑时光机"));
    for(auto size:{QSize(1,1),QSize(17,21),QSize(935,584),QSize(1920,1080)}) {
        QImage a(size,QImage::Format_RGB32);
        a.fill(Qt::white);
        CHECK(cover(a,rules[0].masks));
        for(int y=0;y<size.height();++y)for(int x=0;x<size.width();++x) {
            bool covered=(x>=int(std::floor(.2*size.width())) && x<std::ceil(.8*size.width()) &&
                y>=int(std::floor(.1*size.height())) && y<std::ceil(.6*size.height())) ||
                (x>=int(std::floor(.25*size.width())) && y>=int(std::floor(.7*size.height())));
            CHECK(a.pixel(x,y)==(covered?qRgb(0,0,0):qRgb(255,255,255)));
        }
    }
    CHECK(!validMasks({QRectF(-.01,0,1,1)}));
    CHECK(!validMasks({QRectF(0,.2,1,.9)}));
    CHECK(!validMasks({QRectF(0,0,0,0)}));
    CHECK(!validMasks({QRectF(std::numeric_limits<double>::quiet_NaN(),0,1,1)}));
    CHECK(!validMasks(Masks(13,QRectF(0,0,1,1))));
    CHECK(validMasks({QRectF(.1,.1,.4,.6),QRectF(.2,.25,.4,.6)}));
    Masks reject;
    CHECK(!parseMasks({QJsonObject{{"left",0},{"top",0},{"bottom",1}}},reject));
    rules.append({app,Denied});
    CHECK(decide(rules,app,ok,1)==Denied && !write(file,rules));
    CHECK(!parse(encode(rules),rules) && rules.isEmpty());
    CHECK(f.open(QIODevice::WriteOnly));
    encrypted[encrypted.size()/2]^=char(0x23);
    f.write(encrypted);
    f.close();
    CHECK(!read(file,rules) && rules.isEmpty());
    CHECK(write(file,{}) && read(file,rules) && rules.isEmpty());
    CHECK(!write(file+"/bad",{}));
    auto local=tl::identify(QCoreApplication::applicationFilePath());
    CHECK(valid(local));
    CHECK(tl::identify(tl::executable(QCoreApplication::applicationPid()))==local);
    return 0;
}
