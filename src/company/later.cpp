#include "later.h"
#include <thread>
#include <utility>

namespace economy {
void Later::Run() {
    std::unique_lock<std::mutex> l(lock);
    for (;;) {
        news.wait(l, [&] { return !jobs.empty(); }); One one = std::move(jobs.front()); jobs.pop_front(); busy = true;
        l.unlock(); std::string why; const bool ok = one.job(&why); one.job = nullptr; l.lock();
        if (!ok) bad.push_back({ one.sort, why }); busy = false; news.notify_all();
    }
}
void Later::Add(int sort, Job job) {
    const std::lock_guard<std::mutex> l(lock); if (!started) { started = true; std::thread([this] { Run(); }).detach(); }
    jobs.push_back({ sort, std::move(job) }); news.notify_all();
}
void Later::Wait() { std::unique_lock<std::mutex> l(lock); news.wait(l, [&] { return jobs.empty() && !busy; }); }
std::vector<Later::Bad> Later::Failed() { const std::lock_guard<std::mutex> l(lock); return std::exchange(bad, {}); }
}
