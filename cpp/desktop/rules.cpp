#include "rules.h"
#include "core/protection.h"
#include <QCoreApplication>
#include <QFileDialog>
#include <QJsonDocument>

namespace {
QVariantMap identityRow(const privacy::Identity& app) {
    return {{"name",QFileInfo(app.path).fileName()},{"path",QDir::toNativeSeparators(app.path)},
            {"canSnap",privacy::supportsSnapshot(app.path)}};
}
}
Rules::Rules(QString path,tl::Channel& peer,bool isolated)
    :file(std::move(path)),channel(peer),sandbox(isolated) {
    reload();
    connect(&peer,&tl::Channel::transportFailure,this,&Rules::cancel);
}
bool Rules::warn(QString message) {
    notice=message;
    emit changed();
    return false;
}
void Rules::refreshDisplay() {
    display.clear();
    for(const auto& rule:rules) {
        auto map=identityRow(rule.app);
        if(sandbox)map["path"]=QString("C:\\Applications\\")+map["name"].toString();
        map["valid"]=tl::identify(rule.app.path)==rule.app;
        map["mode"]=int(rule.mode);
        map["masks"]=privacy::toJson(rule.masks).toVariantList();
        display.append(map);
    }
}
void Rules::reload() {
    if(channel.state()!="paused" && channel.state()!="offline")return;
    cancel();
    auto before=tl::fileDigest(file);
    damaged=!privacy::read(file,rules) || before!=tl::fileDigest(file);
    if(damaged)rules.clear();
    digest=before;
    refreshDisplay();
    warn(damaged?"无法验证授权文件。所有应用都已排除，请重试读取或重置规则。":"");
}
bool Rules::unchanged()const {
    if(digest.isEmpty())return !QFileInfo::exists(file);
    return tl::fileDigest(file)==digest;
}
bool Rules::editable() {
    if(damaged)return false;
    if(channel.state()!="paused" && channel.state()!="offline")
        return warn("请等待记录进程暂停。");
    if(!unchanged())return warn("授权已在其他位置变更。请重新读取后再操作。");
    return true;
}
bool Rules::resetBroken() {
    if(!damaged || (channel.state()!="paused" && channel.state()!="offline") ||
       digest!=tl::fileDigest(file))return false;
    if(!privacy::write(file,{}))return warn("重置失败，请检查磁盘与文件权限。");
    reload();
    return !damaged;
}
bool Rules::save(const QList<privacy::Rule>& next) {
    cancel();
    if(!editable())return false;
    if(!privacy::write(file,next))return warn("无法保存，原有规则仍然有效。请检查磁盘与写入权限。");
    reload();
    if(damaged || rules!=next)return warn("未能验证新规则，请重新读取。");
    return true;
}
int Rules::allowed()const {
    return int(std::count_if(rules.begin(),rules.end(),[](const auto& r){return r.mode!=privacy::Denied;}));
}
bool Rules::add(const privacy::Identity& app) {
    if(!editable())return false;
    if(!privacy::valid(app) || tl::identify(app.path)!=app)
        return warn("请选择本机固定磁盘上可读取的 .exe 文件。");
    if(privacy::excluded(app.path))return warn("此应用受保护，当前不支持授权。");
    for(const auto& rule:rules)if(!rule.app.path.compare(app.path,Qt::CaseInsensitive))
        return warn("列表中已有此应用。应用更新后需要移除并重新添加。");
    if(rules.size()>=privacy::Limit)return warn("已达到 64 个应用的上限。");
    auto next=rules;
    next.prepend({app,privacy::Denied,{}});
    return save(next);
}
void Rules::choose() {
    if(sandbox || !editable())return;
    auto path=QFileDialog::getOpenFileName(nullptr,"选择本机应用",QString(),"应用程序 (*.exe)");
    if(!path.isEmpty())add(tl::identify(path));
}
bool Rules::addSample(){
    auto name=QCoreApplication::applicationDirPath()+"/TimeLensSample.exe";
    if(!QFileInfo::exists(name))return warn("没有找到随附的 TimeLensSample.exe。");
    return add(tl::identify(name));
}
QVariantList Rules::candidates()const {
    QVariantList rows;
    for(const auto& item:choices)rows.append(identityRow(item));
    return rows;
}
void Rules::forgetCandidates() {
    choices.clear();
    emit candidatesChanged();
}
void Rules::discover() {
    if(!editable())return;
    choices.clear();
    if(!sandbox)for(auto app:tl::visibleApps()) {
        const bool present=std::any_of(rules.begin(),rules.end(),[&](const auto& r){
            return !app.path.compare(r.app.path,Qt::CaseInsensitive);
        });
        if(!present)choices.append(app);
    }
    std::sort(choices.begin(),choices.end(),[](auto& a,auto& b){
        return QFileInfo(a.path).fileName().toLower()<QFileInfo(b.path).fileName().toLower();
    });
    emit candidatesChanged();
}
bool Rules::addCandidate(int i) {
    if(i<0 || i>=choices.size())return false;
    return add(choices.at(i));
}
bool Rules::update(int i,int mode) {
    if(i<0 || i>=rules.size() || mode< -1 || mode>2 || !editable())return false;
    auto next=rules;
    if(mode<0)next.removeAt(i);
    else {
        auto& r=next[i];
        if(mode!=0 && tl::identify(r.app.path)!=r.app)return warn("应用已变更，请移除后重新添加。");
        if(mode==2 && !privacy::supportsSnapshot(r.app.path))return warn("该应用目前仅支持记录活动。");
        r.mode=privacy::Mode(mode);
    }
    return save(next);
}
bool Rules::storeMasks(int i,const QVariantList& boxes,bool enable) {
    if(i<0 || i>=rules.size() || !privacy::supportsSnapshot(rules[i].app.path) || !editable())return false;
    auto next=rules;
    if(!privacy::parseMasks(QJsonArray::fromVariantList(boxes),next[i].masks))
        return warn("遮罩范围无效，请重新绘制。");
    if(enable) {
        if(tl::identify(next[i].app.path)!=next[i].app)return warn("应用已变更，请移除后重新添加。");
        next[i].mode=privacy::Snapshot;
    }
    return save(next);
}
void Rules::cancel(){prepared.clear();}
bool Rules::prepare() {
    cancel();
    if(!editable() || channel.state()!="paused" || channel.busy())return false;
    if(!allowed() || digest.isEmpty())return warn("请先选择至少一个应用，并设置记录范围。");
    refreshDisplay();
    for(const auto& row:display) {
        auto item=row.toMap();
        if(item["mode"].toInt() && !item["valid"].toBool())return warn("授权的应用已更新或移走，请核对后重新添加。");
    }
    prepared=digest;
    warn({});
    return true;
}
bool Rules::activate(int minutes) {
    const auto hash=std::exchange(prepared,{});
    if(hash.isEmpty() || hash!=digest || !unchanged())return warn("授权有变化，已取消本次启动。请重新读取。");
    if(!channel.begin(hash,minutes))return warn("进程尚未就绪，请稍后重新确认。");
    return true;
}
