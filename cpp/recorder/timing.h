#pragma once
#include <QDateTime>
#include "core/wire.h"
namespace tl {
// Bound native driver resources independently of session duration. A fresh
// recorder needs a new user confirmation and never resumes the old session.
inline bool resourceBudget(bool measured,quint32 handles) {
    return measured && handles>0 && handles<2048;
}
struct Schedule {
    quint64 start=0;
    qint64 wall=0;
    quint64 activity=0, frame=0;
    // Elapsed time determines duration. A wall clock correction never lengthens a visit.
    bool continuous(quint64 now,qint64 stamp) const {
        if(now<start || stamp<wall || now-start>86400000*2ULL || wall<=0)return false;
        if(qAbs((stamp-wall)-qint64(now-start))>2000)return false;
        const auto initial=QDateTime::fromMSecsSinceEpoch(wall);
        const auto actual=QDateTime::fromMSecsSinceEpoch(stamp);
        const auto projected=QDateTime::fromMSecsSinceEpoch(end(now));
        return initial.date()==actual.date() && actual.date()==projected.date() &&
               initial.offsetFromUtc()==actual.offsetFromUtc();
    }
    qint64 end(quint64 now)const {return wall+qint64(now>=start?now-start:0);}
    void reset(quint64 tick,qint64 utc,bool test) {
        start=tick;wall=utc;
        activity=start+(test?400:1000);
        frame=start+(test?550:1400);
    }
};

struct Limit {
    quint64 stop=0;
    void set(quint64 tick,int minutes) {
        stop=wire::validMinutes(minutes) ? (minutes?tick+quint64(minutes)*60000:0) : tick;
    }
    bool expired(quint64 now)const {return stop && now>=stop;}
    int left(quint64 now)const {return !stop || expired(now)?0:int((stop-now+59999)/60000);}
};

// Keep this independent of the native message pump so the boundary cases are reproducible.
enum class Check { Continue, Session, Expired, Disconnected, Idle, Revoked };
inline Check assess(quint64 now,quint64 last,quint64 heartbeat,Limit limit,
                 bool interactive,bool connected,bool validPolicy,bool away) {
    if(!interactive || now<last || now-last>4500)return Check::Session;
    if(limit.expired(now))return Check::Expired;
    if(!connected || now<heartbeat || now-heartbeat>=wire::OwnerTimeout)return Check::Disconnected;
    if(!validPolicy)return Check::Revoked;
    return away?Check::Idle:Check::Continue;
}
}
