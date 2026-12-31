#include "policy.h"
#include <QTemporaryDir>
#define CHECK(x) if(!(x)) return __LINE__
int main() {
    using namespace privacy;
    QTemporaryDir temp;
    CHECK(temp.isValid());
    auto file=temp.filePath("config.json");
    Identity app{"C:/apps/note.exe","123"}, other{"C:/other/note.exe","123"};
    Context ok{true,true,true,false,1};
    QList<Rule> rules;
    CHECK(read(file,rules) && decide(rules,app,ok,1)==Denied);
    rules.append({app,Activity});
    CHECK(decide(rules,app,ok,1)==Activity);
    CHECK(decide(rules,other,ok,1)==Denied);
    CHECK(decide(rules,{app.path,"changed"},ok,1)==Denied);
    CHECK(decide(rules,{},ok,1)==Denied);
    CHECK(decide(rules,app,ok,2)==Denied);
    rules[0].mode=Snapshot;
    CHECK(write(file,rules) && read(file,rules) && decide(rules,app,ok,1)==Snapshot);
    for(int i=0;i<4;++i) {
        auto c=ok;
        if(i==0) c.foreground=false;
        if(i==1) c.visible=false;
        if(i==2) c.sensitive=true;
        if(i==3) c.unlocked=false;
        CHECK(decide(rules,app,c,1)==Denied);
    }
    rules.append({app,Denied});
    CHECK(decide(rules,app,ok,1)==Denied);
    CHECK(write(file,rules) && !read(file,rules) && rules.isEmpty());
    QFile f(file);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write("{");
    f.close();
    CHECK(!read(file,rules) && rules.isEmpty());
    CHECK(write(file,{}) && read(file,rules) && rules.isEmpty());
    CHECK(!write(file+"/bad",{}));
    return 0;
}
