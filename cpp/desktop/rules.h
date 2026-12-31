#pragma once
#include <QObject>
#include "policy.h"
#include <QFileDialog>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <windows.h>

static privacy::Identity identify(const QString& input) {
    QString path=QFileInfo(input).canonicalFilePath();
    if(path.isEmpty() || path.startsWith("//") || !path.endsWith(".exe",Qt::CaseInsensitive)
       || GetDriveTypeW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path.left(3)).utf16()))!=DRIVE_FIXED)
        return {};
    HANDLE handle=CreateFileW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),
        GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(handle==INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    char header[2]{};
    DWORD n{};
    bool ok=ReadFile(handle,header,2,&n,nullptr) && n==2 && header[0]=='M' && header[1]=='Z'
        && GetFileInformationByHandle(handle,&info);
    CloseHandle(handle);
    if(!ok) return {};
    return {path,QString("%1-%2-%3-%4-%5").arg(info.dwVolumeSerialNumber)
        .arg(info.nFileIndexHigh).arg(info.nFileIndexLow)
        .arg(info.ftLastWriteTime.dwHighDateTime).arg(info.ftLastWriteTime.dwLowDateTime)};
}

class Rules final: public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    QList<privacy::Rule> rules;
    QString file,notice;
    bool broken=false;
    void warn(QString msg){ notice=msg; emit changed(); }
    void save(const QList<privacy::Rule>& next) {
        if(broken || !privacy::write(file,next))
            return warn("未能保存，已保留原规则。请检查配置文件与写入权限。");
        rules=next;
        warn({});
    }
public:
    explicit Rules(QString path): file(path) {
        broken=!privacy::read(file,rules);
        if(broken) notice="配置损坏，已拒绝全部应用。请备份并检查 rules.json。";
    }
    QVariantList items() const {
        QVariantList result;
        for(const auto& rule:rules) {
            auto app=rule.app;
            auto current=identify(app.path);
            bool valid=current.path==app.path && current.fileId==app.fileId;
            const auto effective=privacy::decide(rules,current,{true,true,true,false,1},1);
            result.append(QVariantMap{{"name",QFileInfo(app.path).fileName()},{"path",app.path},
              {"mode",int(effective)},{"valid",valid}});
        }
        return result;
    }
    QString message() const{return notice;}
    Q_INVOKABLE void choose() {
        if(broken) return;
        auto path=QFileDialog::getOpenFileName(nullptr,"选择本机应用",QString(),"应用程序 (*.exe)");
        if(path.isEmpty()) return;
        auto app=identify(path);
        if(!privacy::valid(app))return warn("请选择本地固定磁盘上的可读应用。");
        for(auto& r:rules) if(r.app.path==app.path) return warn("应用已存在。如已更新，请移除旧规则后重新添加。");
        if(rules.size()>=128) return warn("应用数量已达上限。");
        auto next=rules;
        next.append({app,privacy::Denied});
        save(next);
    }
    Q_INVOKABLE void update(int i,int mode) {
        if(i<0 || i>=rules.size() || mode< -1 || mode>2) return;
        auto next=rules;
        if(mode<0) next.removeAt(i);
        else {
            auto& r=next[i];
            auto current=identify(r.app.path);
            if(current.path!=r.app.path || current.fileId!=r.app.fileId) return warn("应用已变更，请移除后重新添加。");
            r.mode=privacy::Mode(mode);
        }
        save(next);
    }
signals:
    void changed();
};
