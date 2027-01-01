#pragma once
#include "library.h"
#include "rules.h"
#include "shell.h"
#include <QQmlApplicationEngine>

// Both the normal executable and the restricted, synthetic integration test
// use this exact window, controller wiring and asynchronous media provider.
class Desktop final {
public:
    Desktop(tl::Channel& peer,const QString& root,bool isolated,bool examples);
    ~Desktop();
    Rules rules;
    Library view;
    Shell platform;
    bool warnings=false;
    QQmlApplicationEngine engine;
    QQuickWindow* window=nullptr;
};
