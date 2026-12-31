// Files are written on a thread of their own, one after the other: the disk takes 8 to 15 ms for one that is to survive a crash, and a picture
// has 16. Who reads, lists or moves such files waits first.
#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>
namespace economy {
class Later {                                                     // never take one down: its thread runs on
public:
    using Job = std::function<bool(std::string* why)>;
    struct Bad { int sort; std::string why; };
    void Add(int sort, Job job);                                   // what the job needs it takes along
    void Wait();                                                   // until all of it is on the disk
    std::vector<Bad> Failed();                                     // since it was last asked
private:
    struct One { int sort; Job job; };
    void Run();
    std::mutex lock; std::condition_variable news; std::deque<One> jobs; std::vector<Bad> bad; bool started = false, busy = false;
};
// What the disk would not take. The newest text of such a file is kept here, and in a spare file beside it, until the disk takes it.
class Owed {
public:
    bool Put(const std::string& file, const std::string& text, std::string* why, bool keep = true);      // keep false: when it fails it never was, for what is undone then
    bool Again(const std::string& file, std::string* why);         // true: there, or nothing was owed
    bool Get(const std::string& file, std::string* text);          // the newest there is, here or on the disk. false: none that is whole
    std::vector<std::string> All();
    void Drop(const std::string& file);                            // it is not wanted any more
private:
    std::mutex lock; std::map<std::string, std::string> texts;
};
}
