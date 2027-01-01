#include "library.h"
#include <QBuffer>
#include <QCache>
#include <QImageReader>
#include <QMutex>
#include <QSet>

namespace {
qint64 rowId(const QVariant& row){return row.toMap().value("id").toLongLong();}
// Keep text plain and selectable. Map the literal hits to UTF-16 offsets in
// the original OCR, never to the transformed text in the full-text index.
QVariantList findHits(const QString& body,const QString& query) {
    auto terms=query.simplified().split(' ',Qt::SkipEmptyParts);
    terms.removeDuplicates();
    QVariantList result;
    if(terms.isEmpty() || terms.size()>12)return result;
    QList<qsizetype> positions;
    for(const auto& term:terms)positions.append(body.indexOf(term,0,Qt::CaseInsensitive));
    qsizetype cursor=0;
    while(result.size()<512) {
        qsizetype at=body.size(),size=0;
        for(qsizetype i=0;i<terms.size();++i) {
            auto& next=positions[i];
            if(next<0)continue;
            if(next<cursor)next=body.indexOf(terms[i],cursor,Qt::CaseInsensitive);
            if(next>=0 && (next<at || (next==at && terms[i].size()>size))){
                at=next;
                size=terms[i].size();
            }
        }
        if(!size)break;
        cursor=at+size;
        result.append(QVariantMap{{"start",int(at)},{"end",int(cursor)}});
    }
    return result;
}
QImage blank() {
    QImage result(1,1,QImage::Format_ARGB32);
    result.fill(Qt::transparent);
    return result;
}
}

// Image requests may outlive a delegate or an entire query. Only the current page
// is addressable. Never resolve a user-supplied filename, path or SQL string.
struct ImageAccess {
    explicit ImageAccess(QString path):root(std::move(path)){}
    const QString root;
    QMutex gate,io;
    QSet<qint64> ids;
    QCache<qint64,QImage> thumbs{12*1024*1024};
    std::atomic<quint64> epoch=1;
    std::unique_ptr<tl::History> db;
    void allow(const QVariantList& rows) {
        QSet<qint64> next;
        for(const auto& row:rows)if(row.toMap()["picture"].toBool())next.insert(rowId(row));
        QMutexLocker lock(&gate);
        for(auto id:ids)if(!next.contains(id))thumbs.remove(id);
        ids=std::move(next);
    }
    void revoke() {
        QMutexLocker lock(&gate);
        ++epoch;
        ids.clear();
        thumbs.clear();
    }
    QImage get(quint64 token,qint64 id,bool thumb) {
        {
            QMutexLocker lock(&gate);
            if(epoch!=token || !ids.contains(id))return blank();
            if(thumb)if(auto cached=thumbs.object(id))return *cached;
        }
        QMutexLocker read(&io);
        if(epoch!=token)return blank();
        if(!db)db=std::make_unique<tl::History>(root,tl::History::Access::ReadOnly);
        QByteArray bytes=db->image(id,thumb);
        if(bytes.isEmpty() || bytes.size()>16*1024*1024 || epoch!=token)return blank();
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        QImageReader decoder(&buffer,"png");
        auto dim=decoder.size();
        if(dim.isEmpty() || qint64(dim.width())*dim.height()>(thumb?288*180:16777216))return {};
        auto image=decoder.read();
        QMutexLocker lock(&gate);
        if(epoch!=token || !ids.contains(id))return blank();
        if(thumb && !image.isNull())thumbs.insert(id,new QImage(image),int(image.sizeInBytes()));
        return image;
    }
};
namespace {
class Images final: public QQuickImageProvider {
    std::shared_ptr<ImageAccess> data;
public:
    explicit Images(std::shared_ptr<ImageAccess> access)
      :QQuickImageProvider(Image,ForceAsynchronousImageLoading),data(std::move(access)){}
    QImage requestImage(const QString& path,QSize* size,const QSize&)override{
        auto parts=path.split('/');
        if(parts.size()!=3 || (parts[2]!="full" && parts[2]!="thumb"))return {};
        try {
            auto result=data->get(parts[0].toULongLong(),parts[1].toLongLong(),parts[2]=="thumb");
            if(size)*size=result.size();
            return result;
        }catch(...){return {};}
    }
};
}
Library::Library(QString root):images(std::make_shared<ImageAccess>(root)),folder(std::move(root)) {
    worker=new QObject;
    worker->moveToThread(&readThread);
    connect(&readThread,&QThread::finished,worker,&QObject::deleteLater);
    readThread.setObjectName("TimelineReader");
    readThread.start();
    debounce.setSingleShot(true);
    connect(&debounce,&QTimer::timeout,this,&Library::load);
}
Library::~Library() {
    ++revision;
    ++detail;
    images->revoke();
    readThread.quit();
    readThread.wait();
}
quint64 Library::epoch()const{return images->epoch.load();}
QQuickImageProvider* Library::provider()const{return new Images(images);}

void Library::clearEntries(){
    debounce.stop();
    ++revision;
    ++detail;
    images->revoke();
    entries.clear();
    if(!programs.isEmpty()){
        programs.clear();
        emit applicationsChanged();
    }
    text.clear();
    matches.clear();
    notice.clear();
    pending=hasNext=again=false;
    emit bodyChanged();
    emit rowsChanged();
    emit statusChanged();
}
void Library::clear() {
    cursors={0};
    clearEntries();
    QMetaObject::invokeMethod(worker,[this]{
        reader.reset();
        QMutexLocker lock(&images->io);
        images->db.reset();
    },Qt::QueuedConnection);
}
void Library::connected(bool value) {
    if(online==value)return;
    online=value;
    if(online)refresh();else clear();
}
void Library::setVisible(bool visible) {
    if(showing==visible)return;
    showing=visible;
    if(!showing)clear();else refresh();
}
void Library::readApplications(){
    if(!online || !showing)return;
    const auto stamp=revision.load();
    QMetaObject::invokeMethod(worker,[this,stamp]{
        if(stamp!=revision)return;
        QStringList values;
        try {
            if(!reader)reader=std::make_unique<tl::History>(folder,tl::History::Access::ReadOnly);
            values=reader->applications();
        }catch(...){reader.reset();}
        QMetaObject::invokeMethod(this,[this,stamp,values=std::move(values)]{
            if(stamp!=revision || programs==values)return;
            programs=values;
            emit applicationsChanged();
        },Qt::QueuedConnection);
    },Qt::QueuedConnection);
}
void Library::filter(QString query,bool pins,bool pictures,int offset,QString program) {
    query=query.left(128).trimmed();
    if(needle==query && onlyPins==pins && onlyPhotos==pictures && days==offset && appFilter==program)return;
    needle=query;
    onlyPins=pins;
    onlyPhotos=pictures;
    appFilter=program;
    days=qBound(-1,offset,7);
    cursors={0};
    clearEntries();
    schedule(needle.isEmpty()?0:175);
}
void Library::older(){
    if(!hasNext || pending || entries.isEmpty())return;
    cursors.append(rowId(entries.last()));
    clearEntries();
    schedule(0);
}
void Library::newer(){
    if(cursors.size()<2 || pending)return;
    cursors.removeLast();
    clearEntries();
    schedule(0);
}
void Library::refresh(){
    if(!online || !showing)return;
    if(pending){again=true;return;}
    schedule(0);
}
void Library::schedule(int ms){
    if(!online || !showing)return;
    ++revision;
    pending=true;
    notice.clear();
    emit statusChanged();
    debounce.start(ms);
}
void Library::load() {
    const auto stamp=revision.load();
    const auto date=days<0?QDate():QDate::currentDate().addDays(-days);
    QMetaObject::invokeMethod(worker,[this,stamp,date,term=needle,pins=onlyPins,pictures=onlyPhotos,before=cursors.last(),app=appFilter]{
        if(stamp!=revision)return;
        QVariantList items;
        QString error;
        if(term.simplified().split(' ',Qt::SkipEmptyParts).size()>12)error="一次最多搜索 12 个关键词。";
        else try {
            if(!reader)reader=std::make_unique<tl::History>(folder,tl::History::Access::ReadOnly);
            items=reader->list(term,pins,pictures,before,date,[this,stamp]{return stamp==revision;},app);
        }catch(...) {
            if(stamp!=revision)return;
            reader.reset();
            error="暂时无法读取本地记录，请重试。";
        }
        QMetaObject::invokeMethod(this,[this,stamp,items=std::move(items),error]() mutable {
            if(stamp!=revision)return;
            pending=false;
            notice=error;
            bool next=items.size()>tl::History::PageSize;
            if(next)items.removeLast();
            if(items.isEmpty() && error.isEmpty() && cursors.size()>1) {
                newer();
                return;
            }
            if(entries!=items || hasNext!=next) {
                images->allow(items);
                entries=std::move(items);
                hasNext=next;
                emit rowsChanged();
            }
            emit statusChanged();
            if(std::exchange(again,false))refresh();
        },Qt::QueuedConnection);
    },Qt::QueuedConnection);
}
void Library::showText(qint64 id) {
    auto token=++detail;
    text.clear();
    matches.clear();
    emit bodyChanged();
    if(!id || !showing || !online || std::none_of(entries.begin(),entries.end(),
          [id](const auto& r){return rowId(r)==id && r.toMap()["picture"].toBool();}))return;
    QMetaObject::invokeMethod(worker,[this,id,token,query=needle]{
        if(detail!=token)return;
        QString result;
        try {if(reader)result=reader->text(id);}
        catch(...){result="读取失败，请重新打开这条记录。";}
        auto hits=findHits(result,query);
        QMetaObject::invokeMethod(this,[this,token,result,hits=std::move(hits)]{
            if(detail!=token)return;
            text=result;
            matches=hits;
            emit bodyChanged();
        },Qt::QueuedConnection);
    },Qt::QueuedConnection);
}
