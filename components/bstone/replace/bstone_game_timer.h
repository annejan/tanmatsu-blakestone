// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// In the place of bstone's file with this name. bstone counts the game's
// ticks on a thread; here they are read from the clock.
#ifndef BSTONE_GAME_TIMER_INCLUDED
#define BSTONE_GAME_TIMER_INCLUDED

#include <cstdint>

namespace bstone {

using GameTimerTicks = std::int32_t;

class GameTimer {
public:
    void operator=(GameTimerTicks ticks) noexcept { zero_ = now() - ticks; }
    bool is_started() const noexcept { return true; }
    void start(int) noexcept { zero_ = now(); }
    void stop() noexcept {}
    GameTimerTicks get_ticks() const noexcept { return now() - zero_; }
    void subtract_ticks(GameTimerTicks ticks) noexcept { zero_ += ticks; }
    operator GameTimerTicks() const noexcept { return get_ticks(); }

private:
    static GameTimerTicks now() noexcept;  // 70 in a second

    GameTimerTicks zero_{};
};

inline void operator-=(GameTimer& a, GameTimerTicks b) { a.subtract_ticks(b); }

}  // namespace bstone

#endif  // BSTONE_GAME_TIMER_INCLUDED
