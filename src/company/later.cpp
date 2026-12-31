#include "later.h"
#include "file.h"
#include <filesystem>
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

namespace fs = std::filesystem;
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string Spare(const std::string& f) { return f + ".spare"; }
static void Remove(const std::string& f) { std::error_code e; for (const char* t : { "", ".1", ".2", ".3" }) fs::remove(P(f + t), e); }
bool Owed::Put(const std::string& file, const std::string& text, std::string* why, bool keep) {
    const bool ok = SaveSafely(file, text, why); if (ok) { Drop(file); return true; } if (!keep) return false;
    { const std::lock_guard<std::mutex> l(lock); texts[file] = text; } std::string no; SaveSafely(Spare(file), text, &no); return false;
}
bool Owed::Again(const std::string& file, std::string* why) {
    std::string text; { const std::lock_guard<std::mutex> l(lock); const auto i = texts.find(file); if (i == texts.end()) return true; text = i->second; }
    if (!SaveSafely(file, text, why)) return false; Drop(file); return true;
}
bool Owed::Get(const std::string& file, std::string* text) {
    { const std::lock_guard<std::mutex> l(lock); if (const auto i = texts.find(file); i != texts.end()) { *text = i->second; return true; } }
    std::error_code e, none; const auto spare = fs::last_write_time(P(Spare(file)), e), own = fs::last_write_time(P(file), none); std::string from;
    return (!e && (none || spare >= own) && LoadSafely(Spare(file), text, &from)) || LoadSafely(file, text, &from);
}
std::vector<std::string> Owed::All() { const std::lock_guard<std::mutex> l(lock); std::vector<std::string> v; for (const auto& [f, t] : texts) v.push_back(f); return v; }
void Owed::Drop(const std::string& file) { { const std::lock_guard<std::mutex> l(lock); texts.erase(file); } Remove(Spare(file)); }
}
