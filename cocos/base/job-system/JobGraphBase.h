#pragma once

#include "base/Macros.h"
#include <atomic>
#include <stdexcept>

namespace cc {

// A graph has one controlling caller at a time. Separate graphs may run concurrently.
// Captures by reference must live through completion. Explicit waits report task errors.
class CC_DLL JobGraphBase {
public:
    void run() {
        auto access = edit();
        submit();
        access.onExit = State::PENDING;
    }

    void waitForAll() {
        if (_state.load() == State::IDLE) return;
        Access access(_state, State::PENDING);
        finish();
    }

    void runAndWait() {
        auto access = edit();
        submit();
        finish();
    }

protected:
    ~JobGraphBase() = default;

    enum class State { IDLE, BUSY, PENDING };
    struct Access {
        Access(std::atomic<State>& state, State expected) : state(state) {
            if (!state.compare_exchange_strong(expected, State::BUSY)) {
                throw std::logic_error("Job graph is already in use");
            }
        }
        Access(const Access&) = delete;
        Access& operator=(const Access&) = delete;
        ~Access() { state.store(onExit); }

        std::atomic<State>& state;
        State onExit = State::IDLE;
    };
    [[nodiscard]] Access edit() { return Access(_state, State::IDLE); }

private:
    virtual void submit() = 0;
    virtual void finish() = 0;
    std::atomic<State> _state{State::IDLE};
};

} // namespace cc
