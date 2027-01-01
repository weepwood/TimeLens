#include "../desktop/policy.h"
#include "protection.h"
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <cmath>

namespace privacy {
bool valid(const Identity& a) {
    auto p=a.path;
    return p.size()>=7 && p.size()<=32767 && p[0].isLetter() && p.mid(1,2)==":/" &&
      !p.contains('\\') && !p.mid(2).contains(':') && !p.contains(QChar::Null) &&
      QDir::cleanPath(p)==p && p.endsWith(".exe",Qt::CaseInsensitive) &&
      !a.fileId.isEmpty() && a.fileId.size()<160;
}
bool excluded(const QString& path) {
    const auto name=QFileInfo(path).completeBaseName().toLower();
    static const QRegularExpression forbidden(
        "^(timelens($|[.])|keepass|1password|bitwarden|lastpass|dashlane|enpass|nordpass|"
        "credentialui|consent$|logonui|lockapp|winlogon|securityhealth|mstsc|rdclient|msrdc|"
        "anydesk|teamviewer|rustdesk|sunloginclient|todesk|remotedesktop|parsec|protonpass|roboform|"
        "chrome$|msedge|firefox|iexplore|opera|brave|vivaldi|waterfox|librewolf|torbrowser|"
        "arc$|zen$|duckduckgo|chromium|floorp|palemoon|yandex|sogouexplorer|maxthon|360se|360chrome|qqbrowser|browser$|explorer$|applicationframehost|"
        "shellexperiencehost|searchhost|startmenuexperiencehost|taskmgr$)");
    return forbidden.match(name).hasMatch();
}
bool supportsSnapshot(const QString& path) {
    // A narrow first set of desktop editors. Browser windows require separate consent.
    static const QSet<QString> editors{"notepad.exe","code.exe","mspaint.exe",
        "winword.exe","excel.exe","powerpnt.exe","obsidian.exe","typora.exe",
        "sublime_text.exe","notepad++.exe","timelenssample.exe"};
    return editors.contains(QFileInfo(path).fileName().toLower());
}
bool sensitive(const QString& text) {
    static const QRegularExpression pattern(
        QStringLiteral("密码|口令|验证码|动态码|校验码|登录码|恢复码|备份码|支付码|私钥|助记词|银行卡|信用卡|身份证|密钥|安全码|无痕|隐私浏览|"
        "password|passcode|passphrase|onetime(code|password)|accesstoken|privatekey|apikey|"
        "clientsecret|secretkey|refreshtoken|authenticatorcode|recoverycode|otp[:：0-9]|totp|authorization[:：]|bearer|recoveryphrase|seedphrase|securitycode|cvv|"
        "inprivate|incognito|privatebrowsing|[0-9]{15,19}|sk[a-z0-9]{20,}"));
    QString normalized=text.normalized(QString::NormalizationForm_KC).toCaseFolded();
    static const QRegularExpression gaps(QStringLiteral("[\\s\\p{Z}\\p{Cf}_\\-]+"));
    normalized.remove(gaps);
    return pattern.match(normalized).hasMatch();
}
bool validMasks(const Masks& masks) {
    if(masks.size()>MaxMasks)return false;
    for(const auto& r:masks)
        if(!std::isfinite(r.left()) || !std::isfinite(r.top()) || !std::isfinite(r.right()) ||
           !std::isfinite(r.bottom()) || r.width()<=0 || r.height()<=0 ||
           r.left()<0 || r.top()<0 || r.right()>1 || r.bottom()>1) return false;
    return true;
}
QJsonArray toJson(const Masks& masks) {
    QJsonArray array;
    for(const auto& r:masks)
        array.append(QJsonObject{{"left",r.left()},{"top",r.top()},{"right",r.right()},{"bottom",r.bottom()}});
    return array;
}
bool parseMasks(const QJsonArray& a,Masks& out) {
    if(a.size()>MaxMasks)return false;
    Masks temp;
    for(const auto& v:a) {
        auto o=v.toObject();
        if(o.size()!=4 || !o["left"].isDouble() || !o["right"].isDouble() ||
           !o["top"].isDouble() || !o["bottom"].isDouble())return false;
        temp.append(QRectF(QPointF(o["left"].toDouble(),o["top"].toDouble()),
                           QPointF(o["right"].toDouble(),o["bottom"].toDouble())));
    }
    if(!validMasks(temp))return false;
    out=temp;
    return true;
}
// Physical pixels. Never shrink a rectangle by rounding towards its centre.
bool cover(QImage& image,const Masks& masks) {
    if(image.isNull() || image.format()!=QImage::Format_RGB32 || !validMasks(masks)) return false;
    const int w=image.width(), h=image.height();
    for(const auto& r:masks) {
        int left=qBound(0,int(std::floor(r.left()*w)),w);
        int top=qBound(0,int(std::floor(r.top()*h)),h);
        int right=qBound(0,int(std::ceil(r.right()*w)),w);
        int bottom=qBound(0,int(std::ceil(r.bottom()*h)),h);
        if(right<=left || bottom<=top)return false;
        for(int y=top;y<bottom;++y) {
            auto row=reinterpret_cast<QRgb*>(image.scanLine(y));
            std::fill(row+left,row+right,qRgb(0,0,0));
        }
    }
    return true;
}
Mode decide(const QList<Rule>& rules,const Identity& app,const Context& ctx,quint64 epoch) {
    if(!valid(app) || !epoch || ctx.epoch!=epoch || !ctx.foreground || !ctx.unlocked ||
       !ctx.visible || ctx.sensitive || excluded(app.path))return Denied;
    Mode mode=Denied;
    for(const auto& r:rules) {
        if(r.app.path.compare(app.path,Qt::CaseInsensitive)!=0) continue;
        if(mode!=Denied || r.app!=app || !validMasks(r.masks) ||
           (r.mode!=Activity && r.mode!=Snapshot) ||
           (r.mode==Snapshot && !supportsSnapshot(app.path)))return Denied;
        mode=r.mode;
    }
    return mode;
}

QByteArray encode(const QList<Rule>& rules) {
    if(rules.size()>Limit)return {};
    QJsonArray array;
    for(const auto& r:rules) {
        if(!validMasks(r.masks)) return {};
        array.append(QJsonObject{{"path",r.app.path},{"id",r.app.fileId},{"mode",int(r.mode)},{"masks",toJson(r.masks)}});
    }
    return QJsonDocument(QJsonObject{{"version",2},{"rules",array}}).toJson(QJsonDocument::Compact);
}
bool parse(const QByteArray& payload,QList<Rule>& out) {
    out.clear();
    const auto obj=QJsonDocument::fromJson(payload).object();
    if(obj.size()!=2 || obj["version"].toInt()!=2 || !obj["rules"].isArray())return false;
    QList<Rule> temp;
    QSet<QString> seen;
    for(const auto& entry:obj["rules"].toArray()) {
        const auto row=entry.toObject();
        int mode=row["mode"].toInt(-1);
        Identity app{row["path"].toString(),row["id"].toString()};
        Masks masks;
        if(row.size()!=4 || !valid(app) || mode<0 || mode>2 || temp.size()>=Limit ||
           seen.contains(app.path.toCaseFolded()) || !row["masks"].isArray() ||
           !parseMasks(row["masks"].toArray(),masks) || (mode!=Denied && excluded(app.path)) ||
           (mode==Snapshot && !supportsSnapshot(app.path)))return false;
        seen.insert(app.path.toCaseFolded());
        temp.append({app,Mode(mode),masks});
    }
    out=temp;
    return true;
}
bool read(const QString& file,QList<Rule>& out) {
    out.clear();
    return !QFileInfo::exists(file) || parse(tl::readPrivate(file),out);
}
bool write(const QString& file,const QList<Rule>& rules) {
    QList<Rule> verified;
    const auto data=encode(rules);
    if(!parse(data,verified) || verified!=rules)return false;
    return tl::savePrivate(file,data);
}
}
