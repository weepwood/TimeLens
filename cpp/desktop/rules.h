#pragma once
#include "policy.h"
#include "core/channel.h"
#include "core/win_session.h"

// Only the UI can edit policy. An approval in the editor never starts the worker.
class Rules final: public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(QVariantList candidates READ candidates NOTIFY candidatesChanged)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool broken READ broken NOTIFY changed)
    Q_PROPERTY(int allowed READ allowed NOTIFY changed)
public:
    explicit Rules(QString file,tl::Channel& channel,bool sandbox=false);
    QVariantList items() const {return display;}
    QVariantList candidates()const;
    QString message() const {return notice;}
    bool broken()const{return damaged;}
    int allowed()const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void choose();
    Q_INVOKABLE void discover();
    Q_INVOKABLE void forgetCandidates();
    Q_INVOKABLE bool addCandidate(int index);
    Q_INVOKABLE bool addSample();
    Q_INVOKABLE bool update(int i,int mode);
    Q_INVOKABLE bool storeMasks(int index,const QVariantList& boxes,bool enable);
    Q_INVOKABLE bool prepare();
    Q_INVOKABLE bool activate(int minutes);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool resetBroken();
signals:
    void changed();
    void candidatesChanged();
private:
    QList<privacy::Rule> rules;
    QList<privacy::Identity> choices;
    QVariantList display;
    QString file,notice;
    QByteArray digest,prepared;
    tl::Channel& channel;
    bool sandbox=false,damaged=false;
    bool warn(QString message);
    bool editable();
    bool add(const privacy::Identity& app);
    bool save(const QList<privacy::Rule>& next);
    bool unchanged()const;
    void refreshDisplay();
};
