#pragma once

#include "input/gamepad/GamepadTypes.h"

#include <algorithm>
#include <cmath>

namespace cc::input::detail {

// GameController reports each Sony finger as two axes. Neutral can mean
// either release or a sample in the middle of a swipe.
class AppleTouch {
public:
    static constexpr std::uint64_t graceNs = 12'000'000;

    // Only a newly pending release needs a timer. Its deadline also identifies
    // the pending release if another gesture starts before the callback runs.
    template<class Emit>
    std::uint64_t update(unsigned finger, float x, float y, std::uint64_t now, Emit emit)
    {
        if (!std::isfinite(x) || !std::isfinite(y))
            return 0;
        if (x == 0 && y == 0)
        {
            if (!_previous)
                return 0;
            if (!_deadline && nearCenter(*_previous))
                return _deadline = now + graceNs;
            if (now >= _deadline)
                emit(release());
            return 0;
        }

        Contact next{0, finger, ContactPhase::Down, (std::clamp(x, -1.f, 1.f) + 1.f) * .5f,
                     (1.f - std::clamp(y, -1.f, 1.f)) * .5f, {}};
        if (_deadline)
        {
            // Require two nearby samples on opposite sides of the origin.
            const auto dot = (_previous->x - .5f) * (next.x - .5f) + (_previous->y - .5f) * (next.y - .5f);
            if (now >= _deadline || !nearCenter(next) || dot >= 0)
                emit(release());
            _deadline = 0;
        }
        if (_previous)
        {
            if (_previous->x == next.x && _previous->y == next.y)
                return 0;
            next.phase = ContactPhase::Move;
        }
        _previous = next;
        emit(next);
        return 0;
    }

    std::optional<Contact> expire(std::uint64_t deadline)
    {
        if (!deadline || deadline != _deadline)
            return std::nullopt;
        return release();
    }

private:
    static bool nearCenter(const Contact& contact)
    {
        constexpr float radius = .025f; // 0.05 in the original [-1, 1] axes.
        const float dx = contact.x - .5f;
        const float dy = contact.y - .5f;
        return dx * dx + dy * dy <= radius * radius;
    }

    Contact release()
    {
        auto up = *_previous;
        up.phase = ContactPhase::Up;
        _previous.reset();
        _deadline = 0;
        return up;
    }

    std::optional<Contact> _previous;
    std::uint64_t _deadline = 0;
};

} // namespace cc::input::detail
