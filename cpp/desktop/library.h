#pragma once
#include "core/history.h"
#include <QThread>
#include <QObject>
#include <QTimer>
#include <QQuickImageProvider>
#include <atomic>

struct ImageAccess;
class Library final: public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList applications READ applications NOTIFY applicationsChanged)
    Q_PROPERTY(QVariantList hours READ hours NOTIFY hoursChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    Q_PROPERTY(int page READ page NOTIFY rowsChanged)
    Q_PROPERTY(bool more READ more NOTIFY rowsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(QVariantList hits READ hits NOTIFY bodyChanged)
    Q_PROPERTY(QString body READ body NOTIFY bodyChanged)
    Q_PROPERTY(quint64 epoch READ epoch NOTIFY rowsChanged)
public:
    explicit Library(QString root);
    ~Library()override;
    QStringList applications()const{return programs;}
    QVariantList hours()const{return hourly;}
    QVariantList rows()const{return entries;}
    bool more()const{return hasNext;}
    int page()const{return int(cursors.size());}
    bool loading()const{return pending;}
    QString error()const{return notice;}
    QVariantList hits()const{return matches;}
    QString body()const{return text;}
    quint64 epoch()const;
    QQuickImageProvider* provider()const;
    Q_INVOKABLE void filter(QString query,bool favorites,bool pictures,int daysBack,QString program,int hour);
    Q_INVOKABLE void readApplications();
    Q_INVOKABLE void older();
    Q_INVOKABLE void newer();
    Q_INVOKABLE void showText(qint64 id);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void setVisible(bool visible);
    void connected(bool up);
signals:
    void applicationsChanged();
    void hoursChanged();
    void rowsChanged();
    void statusChanged();
    void bodyChanged();
private:
    QThread readThread;
    QObject* worker=nullptr;
    std::unique_ptr<tl::History> reader;
    std::shared_ptr<ImageAccess> images;
    QString folder,needle,text,notice,appFilter;
    QStringList programs;
    QVariantList entries,matches,hourly;
    QList<qint64> cursors{0};
    QTimer debounce;
    bool showing=false,online=false,hasNext=false,pending=false,again=false;
    bool onlyPins=false,onlyPhotos=false;
    int days=-1,selectedHour=-1;
    std::atomic<quint64> revision=0,detail=0;
    void schedule(int ms);
    void load();
    void clearEntries();
};
