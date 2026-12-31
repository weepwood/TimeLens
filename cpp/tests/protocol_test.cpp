#include "core/wire.h"
#include <QDebug>
#define CHECK(x) do { if(!(x)){ qCritical()<<"failed at"<<__LINE__; return 1; } } while(false)
int main() {
    using namespace tl::wire;
    QJsonObject x{{"v",2},{"cmd","start"},{"id",3},{"policy",QString(64,'a')}};
    CHECK(valid(x,0) && !valid(x,3) && !valid(x,4));
    x["policy"]="bad";CHECK(!valid(x,0));
    x.remove("policy");CHECK(!valid(x,0));
    x["cmd"]="delete";CHECK(!valid(x,0));
    x["cmd"]="remove";CHECK(!valid(x,0));
    x["row"]=0;CHECK(!valid(x,0));
    x["row"]=1;CHECK(valid(x,0));
    x["cmd"]="pin";CHECK(!valid(x,0));
    x["value"]=true;CHECK(valid(x,0));
    x["value"]="1";CHECK(!valid(x,0));
    x.remove("value");x.remove("row");
    x["cmd"]="pause";CHECK(valid(x,0));
    x["path"]="filename";CHECK(!valid(x,0));
    x.remove("path");x["v"]=1;CHECK(!valid(x,0));
    CHECK(pack(x).endsWith('\n'));
    return 0;
}
