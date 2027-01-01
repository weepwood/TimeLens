#include "recorder/timing.h"
#include "core/capture_thread.h"
#include <QCoreApplication>
#include <QDebug>
using namespace tl;
#define CHECK(condition) do {if(!(condition)){ qCritical()<<"clock check failed"<<__LINE__;return 1;}}while(false)
int main(int argc,char**argv) {
    QCoreApplication app(argc,argv);
    CHECK(resourceBudget(true,2047) && !resourceBudget(true,2048));
    CHECK(!resourceBudget(false,1) && !resourceBudget(true,0));
    {
        CaptureThread capture;
        const auto current=[] {return std::this_thread::get_id();};
        const auto first=capture.submit(current).get();
        CHECK(first!=current());
        for(int i=0;i<1000;++i)CHECK(capture.submit(current).get()==first);
        auto failed=capture.submit([]()->int{throw std::runtime_error("injected");});
        bool caught=false;
        try{failed.get();}catch(const std::runtime_error&){caught=true;}
        CHECK(caught && capture.submit(current).get()==first);
        // Hold a synthetic job, invalidate it, then release it. No native
        // screenshot or real foreground window is involved.
        std::promise<void> entered,resume;
        std::atomic<bool> approved=true;
        auto inFlight=capture.submit([&]{
            entered.set_value();
            resume.get_future().wait();
            return approved.load();
        });
        entered.get_future().wait();
        auto next=capture.submit(current);
        bool bounded=false;
        try{capture.submit(current);}catch(const std::logic_error&){bounded=true;}
        approved=false;
        resume.set_value();
        CHECK(bounded && !inFlight.get() && next.get()==first);
    }
    Limit limit;
    limit.set(1500,15);
    CHECK(limit.left(1500)==15 && !limit.expired(1500));
    CHECK(!limit.expired(901499) && limit.left(901499)==1);
    CHECK(limit.expired(901500) && limit.left(901500)==0);
    CHECK(assess(901500,901499,901300,limit,true,true,true,false)==Check::Expired);
    limit.set(1500,0);
    CHECK(!limit.expired(99999999999));
    CHECK(assess(9250,9000,9000,limit,true,true,true,false)==Check::Continue);
    CHECK(assess(9250,9000,9000,limit,false,true,true,false)==Check::Session);
    CHECK(assess(9250,9000,9000,limit,true,true,true,true)==Check::Idle);
    CHECK(assess(9250,9000,9000,limit,true,true,false,false)==Check::Revoked);
    CHECK(assess(9250,9000,9000,limit,true,false,true,false)==Check::Disconnected);
    CHECK(assess(9250,9000,2750,limit,true,true,true,false)==Check::Disconnected);
    CHECK(assess(9250,9000,2751,limit,true,true,true,false)==Check::Continue);
    CHECK(assess(9250,3000,9000,limit,true,true,true,false)==Check::Session);
    Schedule schedule;
    auto wall=QDateTime(QDate(2025,8,4),QTime(23,59,57)).toMSecsSinceEpoch();
    schedule.reset(12000,wall,false);
    CHECK(schedule.activity==13000 && schedule.frame==13400);
    CHECK(!schedule.continuous(11999,wall));
    CHECK(schedule.continuous(12000,wall));
    CHECK(schedule.continuous(14999,wall+2999));
    CHECK(!schedule.continuous(15000,wall+3000));
    CHECK(!schedule.continuous(14100,wall+1));
    CHECK(!schedule.continuous(12020,wall-1));
    CHECK(schedule.end(11999)==wall && schedule.end(12200)==wall+200);
    schedule.reset(15000,wall+3000,false);
    CHECK(schedule.continuous(15300,wall+3300));
    for(int i=0;i<20000;++i) {
        auto now=quint64(20000+i*500);
        const auto utc=wall+3000+i*500;
        schedule.reset(now,utc,false);
        CHECK(schedule.continuous(now+440,utc+440));
        CHECK(!schedule.continuous(now+441,utc+2442));
        CHECK(schedule.activity>now+440 && schedule.frame>now+440);
    }
    qInfo()<<"PASS 20000 short visits, midnight, clock skew, input loss, heartbeat and time limit";
    return 0;
}
