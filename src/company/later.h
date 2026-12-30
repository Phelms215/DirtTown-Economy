// Files are written on a thread of their own, one after the other: the disk takes 8 to 15 ms for one that is to survive a crash, and a picture
// has 16. Who reads, lists or moves such files waits first.
#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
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
}
