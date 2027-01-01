#include "window.h"
#include <QQmlContext>
Desktop::Desktop(tl::Channel& peer,const QString& root,bool isolated,bool examples)
    :rules(root+"/policy.dpapi",peer,isolated),view(root),platform(peer,isolated,examples) {
    auto synchronize=[this,&peer]{
        auto phase=peer.state();
        if(phase=="offline" || phase=="erasing")view.connected(false);
        else if(phase=="paused" || phase=="running")view.connected(true);
    };
    QObject::connect(&peer,&tl::Channel::changed,&view,synchronize);
    QObject::connect(&peer,&tl::Channel::refreshed,&view,&Library::refresh);
    QObject::connect(&engine,&QQmlEngine::warnings,&engine,[this]{warnings=true;});
    engine.addImageProvider("history",view.provider());
    engine.rootContext()->setContextProperty("control",&peer);
    engine.rootContext()->setContextProperty("platformUi",&platform);
    engine.rootContext()->setContextProperty("policy",&rules);
    engine.rootContext()->setContextProperty("library",&view);
    engine.load(QUrl("qrc:/desktop/Home.qml"));
    if(engine.rootObjects().isEmpty())return;
    window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if(window)platform.attach(window);
    synchronize();
}
Desktop::~Desktop() {
    platform.detach();
}
