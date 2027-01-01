#pragma once
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>
#include <stdexcept>
#include <utility>

namespace tl {
// Exactly one consumer for native capture. No PPL thread-pool rotation and no
// unbounded queue. Session owns the sole future and never submits a second
// request until it has consumed the previous result.
class CaptureThread final {
    std::mutex gate;
    std::condition_variable_any ready;
    std::packaged_task<void()> slot;
    std::jthread worker;
    void run(std::stop_token stop) {
        for(;;) {
            std::unique_lock lock(gate);
            ready.wait(lock,stop,[this]{return slot.valid();});
            if(stop.stop_requested())return;
            auto job=std::move(slot);
            lock.unlock();
            job();
        }
    }
public:
    template<class F>
    auto submit(F work) {
        std::packaged_task task(std::move(work));
        auto result=task.get_future();
        {
            std::lock_guard lock(gate);
            if(slot.valid())throw std::logic_error("capture slot occupied");
            if(!worker.joinable())worker=std::jthread([this](std::stop_token t){run(t);});
            slot=std::packaged_task<void()>([job=std::move(task)]() mutable {job();});
        }
        ready.notify_one();
        return result;
    }
};
}
