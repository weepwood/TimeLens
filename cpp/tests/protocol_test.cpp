#include "core/wire.h"
#include <QDebug>
#define CHECK(x) do { if(!(x)){ qCritical()<<"failed at"<<__LINE__; return 1; } } while(false)
int main() {
    using namespace tl::wire;
    QJsonObject x{{"v",2},{"cmd","start"},{"id",3},{"policy",QString(64,'a')},{"minutes",60}};
    CHECK(valid(x,0) && !valid(x,3) && !valid(x,4));
    x["policy"]=QString(64,'a')+'\n';CHECK(!valid(x,0));
    x["policy"]=QString(64,'a');
    x["minutes"]=14;CHECK(!valid(x,0));
    x["minutes"]=false;CHECK(!valid(x,0));
    x["minutes"]=120;CHECK(valid(x,0));
    x.remove("minutes");CHECK(!valid(x,0));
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
    QJsonObject response{{"v",Version},{"id",12},{"busy",false},{"running",true},
      {"reason","waiting"},{"app",""},{"revision",0},{"remaining",1},{"affected",0},
      {"packaged",false},{"shots",0},{"dropped",0},{"bytes",1024}};
    CHECK(classify(response,12,10)==Response::Accept);
    CHECK(classify(response,12,13)==Response::Stale);
    CHECK(classify(response,11,10)==Response::Reject);
    response.remove("packaged");CHECK(classify(response,12,10)==Response::Reject);
    response["packaged"]=0;CHECK(classify(response,12,10)==Response::Reject);
    response["packaged"]=true;CHECK(classify(response,12,10)==Response::Accept);
    response["busy"]=0;CHECK(classify(response,12,10)==Response::Reject);
    response["busy"]=true;response["v"]=1;CHECK(classify(response,12,10)==Response::Reject);
    CHECK(classify(QJsonObject{{"v",Version},{"id",0},{"error","storage"}},0,0)==Response::StorageError);
    return 0;
}
