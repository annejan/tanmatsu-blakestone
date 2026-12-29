// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The system that bstone asks for (bstone_sys_*.h), its log, its timer and
// its main(). There is one window that never changes, so most of it is empty.

#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <memory>
#include <stdexcept>
#include <string>

#include "bs_port.h"
#include "bstone_game_timer.h"
#include "bstone_logger.h"
#include "bstone_sys_message_box.h"
#include "bstone_sys_special_path.h"
#include "bstone_sys_system_mgr.h"

int bstone_main(int argc, char* argv[]);  // main() of 3d_main.cpp

namespace {

bool in_play;

constexpr std::int64_t tick_rate      = 70;
constexpr std::int64_t repeat_us      = 250 * 1000;
constexpr std::int64_t menu_sleep_us  = 5 * 1000;

}  // namespace

// The card's driver writes straight into memory only at an address with whole
// cache lines; anything else goes through 2 KB at a time. So a large read
// goes through a buffer that begins as far into a sector as the file does.
static std::intptr_t read_through_buffer(int file, void* to, std::intptr_t size) {
    constexpr std::intptr_t sector = 512, direct = 2048;
    alignas(128) static char buffer[64 * sector];
    if (size < direct) {
        return ::read(file, to, static_cast<std::size_t>(size));
    }
    const auto start = static_cast<std::intptr_t>(::lseek(file, 0, SEEK_CUR));
    if (start < 0) {
        return ::read(file, to, static_cast<std::size_t>(size));
    }
    std::intptr_t done = 0;
    while (done < size) {
        const std::intptr_t into = (start + done) % sector;
        const std::intptr_t want = std::min<std::intptr_t>(size - done, sizeof(buffer) - into);
        const std::intptr_t got  = ::read(file, buffer + into, static_cast<std::size_t>(want));
        if (got < 0) {
            return done > 0 ? done : got;
        }
        std::copy_n(buffer + into, got, static_cast<char*>(to) + done);
        done += got;
        if (got < want) {
            break;
        }
    }
    return done;
}

std::int64_t bs_read_bytes, bs_read_us;  // for the script's log

std::intptr_t bs_read(int file, void* to, std::intptr_t size) {
    const std::int64_t  start = bs_now_us();
    const std::intptr_t got   = read_through_buffer(file, to, size);
    bs_read_us += bs_now_us() - start;
    bs_read_bytes += std::max<std::intptr_t>(got, 0);
    return got;
}

void bs_wait_retrace(unsigned count) {
    // In 70ths of a second since the start. In 64 bits: the clock runs on.
    const std::int64_t now  = bs_now_us();
    const std::int64_t next = (now * 70 / 1000000 + count) * 1000000 / 70 + 1;
    bs_sleep_us(next - now);
}

void bs_in_play(bool is) { in_play = is; }
bool bs_is_in_play() { return in_play; }

void bs_say(const char* text) {
    if (text[0] != '\0') {
        bs_log("%s", text);
    }
}

namespace bstone {

// ---- The timer: a clock instead of a thread ----------------------------------

GameTimerTicks GameTimer::now() noexcept {
    return static_cast<GameTimerTicks>(static_cast<std::uint32_t>(bs_now_us() * tick_rate / 1000000));
}

// ---- The log -----------------------------------------------------------------

LoggerUPtr make_logger(const LoggerOpenParam&) {
    class PortLogger final : public Logger {
        void do_log(LoggerMessageType type, StringView message) noexcept override {
            char line[240];
            snprintf(line, sizeof(line), "%s%.*s",
                     type == LoggerMessageType::error     ? "ERROR "
                     : type == LoggerMessageType::warning ? "WARNING "
                                                          : "",
                     static_cast<int>(message.get_size()), message.get_data());
            bs_say(line);
        }
        void do_flush() noexcept override {}
    };
    return std::make_unique<PortLogger>();
}

namespace sys {
namespace {

// ---- Keys, mouse and pad -----------------------------------------------------

class PortEventMgr final : public EventMgr {
    bool do_is_initialized() const noexcept override { return true; }

    bool do_poll_event(Event& e) override {
        if (bs_leaving()) {
            e             = {};
            e.common.type = EventType::quit;
            return true;
        }
        if (!pumping_) {
            pumping_ = true;
            pressed_.clear();
            bs_script_step(in_play);
            collect();
        }
        if (!queue_.empty()) {
            const BsEvent& next = queue_.front();
            // A key that goes down and up between two looks: keep the second
            // half for the next look, or the game never sees the key.
            if (next.type == BsEvent::key && !next.down && was_pressed(next.code)) {
                return end();
            }
            give(next, e);
            queue_.pop_front();
            return true;
        }
        return end();
    }

    // The keys that are down come again, as from a keyboard that repeats: the
    // game forgets all keys when it shows a message.
    void repeat() {
        const std::int64_t now = bs_now_us();
        if (!in_play || now - repeated_ < repeat_us) {
            return;
        }
        repeated_ = now;
        for (std::size_t i = 0; i < sizeof(down_); i++) {
            const BsKey key = static_cast<BsKey>(i);
            if (down_[i] && is_for_walking(key)) {
                queue_.push_back({BsEvent::key, true, key, 0, 0});
            }
        }
    }

    static bool is_for_walking(BsKey key) {
        switch (key) {
            case BsKey::w:
            case BsKey::a:
            case BsKey::s:
            case BsKey::d:
            case BsKey::up:
            case BsKey::down:
            case BsKey::left:
            case BsKey::right:
            case BsKey::left_shift:
            case BsKey::left_ctrl:
            case BsKey::left_alt: return true;
            default: return false;
        }
    }

    void collect() {
        BsEvent event;
        while (queue_.size() < 200 && (bs_script_event(event) || bs_machine_event(event))) {
            if (event.type == BsEvent::key) {
                down_[static_cast<std::uint8_t>(event.code)] = event.down;
            }
            queue_.push_back(event);
        }
        BsPad pad;
        bs_machine_pad(pad);
        bs_script_pad(pad);
        BsKeyChange change;
        while (bs_pad_change(pad, in_play, change)) {
            down_[static_cast<std::uint8_t>(change.code)] = change.down;
            queue_.push_back({BsEvent::key, change.down, change.code, 0, 0});
        }
        repeat();
    }

    bool was_pressed(BsKey code) const {
        for (BsKey key : pressed_) {
            if (key == code) {
                return true;
            }
        }
        return false;
    }

    void give(const BsEvent& in, Event& e) {
        e = {};
        switch (in.type) {
            case BsEvent::key:
                e.keyboard.type         = EventType::keyboard;
                e.keyboard.is_pressed   = in.down;
                e.keyboard.key          = in.code;
                e.keyboard.repeat_count = 0;
                if (in.down) {
                    pressed_.push_back(in.code);
                }
                break;
            case BsEvent::mouse_move:
                e.mouse_motion.type    = EventType::mouse_motion;
                e.mouse_motion.delta_x = in.x;
                e.mouse_motion.delta_y = in.y;
                break;
            case BsEvent::mouse_button:
                e.mouse_button.type         = EventType::mouse_button;
                e.mouse_button.is_pressed   = in.down;
                e.mouse_button.button_index = in.x == 1   ? MouseButtonIndex::left
                                              : in.x == 2 ? MouseButtonIndex::middle
                                                          : MouseButtonIndex::right;
                break;
            case BsEvent::mouse_wheel:
                e.mouse_wheel.type      = EventType::mouse_wheel;
                e.mouse_wheel.y         = in.y;
                e.mouse_wheel.direction = MouseWheelDirection::normal;
                break;
        }
    }

    // The menus ask again and again without a pause: give the other tasks
    // some time. A frame of the game waits by itself.
    bool end() {
        pumping_ = false;
        if (!in_play) {
            bs_sleep_us(menu_sleep_us);
        }
        return false;
    }

    std::deque<BsEvent> queue_;
    std::deque<BsKey>   pressed_;  // in this look
    bool                down_[256]{};
    bool                pumping_  = false;
    std::int64_t        repeated_ = 0;
};

// ---- What does nothing here --------------------------------------------------

class PortAudioMgr final : public AudioMgr {
    bool do_is_initialized() const noexcept override { return true; }
    PollingAudioDeviceUPtr do_make_polling_audio_device(const PollingAudioDeviceOpenParam&) override {
        throw std::runtime_error("No audio device: bs_mixer.cpp plays.");
    }
};

class PortMouseMgr final : public MouseMgr {
    void do_set_relative_mode(bool) override {}
};

class PortWindowMgr final : public WindowMgr {
    WindowUPtr do_make_window(const WindowInitParam&) override { throw std::runtime_error("No windows."); }
};

class PortVideoMgr final : public VideoMgr {
public:
    explicit PortVideoMgr(Logger& logger) : logger_{logger} {}

private:
    Logger&       logger_;
    PortMouseMgr  mouse_;
    PortWindowMgr windows_;
    DisplayMode   mode_{};

    bool        do_is_initialized() const noexcept override { return true; }
    Logger&     do_get_logger() override { return logger_; }
    DisplayMode do_get_current_display_mode() override {
        auto mode         = DisplayMode{};
        mode.width        = BS_WIDTH;
        mode.height       = BS_HEIGHT * 12 / 10;
        mode.refresh_rate = 60;
        return mode;
    }
    Span<const DisplayMode> do_get_display_modes() override {
        mode_ = do_get_current_display_mode();
        return Span<const DisplayMode>{&mode_, 1};
    }
    GlCurrentContext& do_get_gl_current_context() override { throw std::runtime_error("No OpenGL."); }
    VulkanMgr&        do_get_vulkan_mgr() override { throw std::runtime_error("No Vulkan."); }
    MouseMgr&         do_get_mouse_mgr() override { return mouse_; }
    WindowMgr&        do_get_window_mgr() override { return windows_; }
};

class PortSystemMgr final : public SystemMgr {
public:
    explicit PortSystemMgr(Logger& logger) : logger_{logger}, video_{logger} {}

private:
    Logger&      logger_;
    PortAudioMgr audio_;
    PortEventMgr events_;
    PortVideoMgr video_;

    Logger&   do_get_logger() override { return logger_; }
    AudioMgr& do_get_audio_mgr() override { return audio_; }
    EventMgr& do_get_event_mgr() override { return events_; }
    VideoMgr& do_get_video_mgr() override { return video_; }
};

}  // namespace

SystemMgrUPtr make_system_mgr(Logger& logger) { return std::make_unique<PortSystemMgr>(logger); }

void MessageBox::show_simple(const char* title, const char* message, MessageBoxType) { bs_message(title, message); }

int MessageBox::show(const MessageBoxInitParam& param) {
    bs_message(param.title, param.message);
    return 0;
}

std::intptr_t SpecialPath::get_user_specific_data_path(const char*, const char*, char*, std::intptr_t) {
    throw std::runtime_error("No folder for the savegames.");  // --profile_dir names it
}

}  // namespace sys
}  // namespace bstone

void bs_run(const char* data_dir, const char* saves_dir, bool planet_strike) {
    std::string words[] = {"blakestone", "--data_dir", data_dir, "--profile_dir", saves_dir,
                           planet_strike ? "--ps" : "--aog"};
    char*       argv[7] = {};
    for (int i = 0; i < 6; i++) {
        argv[i] = &words[i][0];
    }
    bs_log("The game stopped with %d", bstone_main(6, argv));
}
