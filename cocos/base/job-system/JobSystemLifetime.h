#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace cc::job_detail {

// Close admissions before draining the executor. Track synchronous caller-side
// work as well as submissions so shutdown cannot return during a range callback.
class Admissions {
public:
    class Work {
    public:
        explicit Work(Admissions& owner) : _owner(owner) {
            std::lock_guard lock(_owner._mutex);
            if (_owner._closed) throw std::logic_error("Job system is shut down");
            ++_owner._active;
        }
        Work(const Work&) = delete;
        Work& operator=(const Work&) = delete;
        ~Work() {
            std::lock_guard lock(_owner._mutex);
            if (--_owner._active == 0 && _owner._closed) _owner._drained.notify_all();
        }

    private:
        Admissions& _owner;
    };

    void close() {
        std::unique_lock lock(_mutex);
        _closed = true;
        _drained.wait(lock, [this] { return _active == 0; });
    }

private:
    std::mutex _mutex;
    std::condition_variable _drained;
    size_t _active = 0;
    bool _closed = false;
};

// get() returns a borrowed pointer. The lifecycle owner stops users of that
// pointer before destroy(). Existing graphs keep their own weak runtime handle.
template <class System>
class Singleton {
public:
    System* get() {
        std::lock_guard lock(_mutex);
        if (!_instance) _instance = std::make_unique<System>();
        return _instance.get();
    }

    void destroy() {
        std::unique_ptr<System> retired;
        {
            std::lock_guard lock(_mutex);
            retired = std::move(_instance);
        }
    }

private:
    std::mutex _mutex;
    std::unique_ptr<System> _instance;
};

} // namespace cc::job_detail
