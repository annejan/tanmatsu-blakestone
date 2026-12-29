// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// bstone's Video for one RGB565 picture of 400x200: the 8-bit view of the
// game under the 320x200 picture of menus and status bars. The fades and the
// layout follow bstone_sw_video.cpp. The panel's scaler does the rest.

#include <algorithm>
#include <array>

#include "3d_def.h"
#include "bs_port.h"
#include "bstone_r3r_types.h"
#include "bstone_video.h"
#include "id_vh.h"
#include "id_vl.h"

bool bs_show_speed;

namespace bstone {
namespace {

constexpr int pixels_in_map = BS_WIDTH;

// What the game draws on, a pixel a byte. In internal memory, with all of this
// file's data (linker.lf): the columns of walls and sprites jump from line to
// line.
alignas(64) std::uint8_t view[BS_WIDTH * BS_HEIGHT];

// The speed as "17.4 ms 31", in digits of 3x5.
int  shown_fps;
void draw_number(std::uint16_t* picture, int value, int x, int y) {
    static constexpr std::uint16_t digits[10] = {0x7b6f, 0x2492, 0x73e7, 0x73cf, 0x5bc9,
                                                 0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf};
    char text[12];
    snprintf(text, sizeof(text), "%d", value);
    for (const char* c = text; *c != '\0'; c++, x += 8) {
        if (*c < '0' || *c > '9') {
            continue;
        }
        for (int i = 0; i < 15; i++) {
            if ((digits[*c - '0'] >> (14 - i) & 1) == 0) {
                continue;
            }
            for (int k = 0; k < 4; k++) {
                picture[(y + i / 3 * 2 + k / 2) * BS_WIDTH + x + i % 3 * 2 + k % 2] = 0xffff;
            }
        }
    }
}

class PortVideo final : public Video {
public:
    PortVideo() {
        vid_initialize_common();
        measure();
        vid_initialize_ui_buffer();
        vid_initialize_vanilla_raycaster();
        fill_palette(0, 0, 0);
        vid_log_layout();
    }

private:
    using Palette = std::array<std::array<std::uint8_t, 3>, 256>;

    Palette            vga_{};
    std::uint16_t      colours_[256]{};
    std::uint16_t      filler_ = 0;
    std::int16_t       wide_[pixels_in_map]{};    // the column of the 320 for each of the 400
    Rgba8Palette       default_palette_{};
    R3rDeviceFeatures  features_{};
    std::int64_t       second_ = 0;
    int                frames_ = 0;

    static std::uint16_t colour(int r, int g, int b) {  // from 6 bits each
        return static_cast<std::uint16_t>((r >> 1) << 11 | g << 5 | (b >> 1));
    }

    static void vid_log_layout() { bs_log("The view is %d x %d", vga_width, vga_height); }

    void measure() {
        auto window          = CalculateScreenSizeInputParam{};
        window.is_widescreen = vid_cfg_is_widescreen();
        window.width = window.window_width = BS_WIDTH;
        window.height = window.window_height = BS_HEIGHT * 12 / 10;
        vid_calculate_window_elements_dimensions(window, vid_layout_);
        vid_calculate_vga_dimensions();
        std::fill_n(view, sizeof(view), std::uint8_t{});
        vga_memory = view;
        for (int x = 0; x < pixels_in_map; x++) {
            wide_[x] = static_cast<std::int16_t>(x * vga_ref_width / BS_WIDTH);
        }
        apply_filler_color_index();
    }

    void present() override {
        const std::int64_t start   = bs_now_us();
        std::uint16_t*     picture = bs_picture();
        const std::int64_t got     = bs_now_us();
        const bool stretched = vid_cfg_is_ui_stretched();
        const int  view_x    = (BS_WIDTH - vga_width) / 2;
        const int  ui_x      = (BS_WIDTH - vga_ref_width) / 2;

        for (int y = 0; y < BS_HEIGHT; y++) {
            std::uint16_t*      out     = picture + y * BS_WIDTH;
            const std::uint8_t* ui      = &vid_ui_buffer_[static_cast<std::size_t>(y * vga_ref_width)];
            const bool          in_view = y >= ref_view_top_y && y <= ref_view_bottom_y;
            // As bstone: over the game the middle part takes the whole width.
            const bool wide = vid_is_hud && in_view ? vid_cfg_is_widescreen() : stretched;
            if (!vid_is_hud) {
                if (wide) {
                    for (int x = 0; x < BS_WIDTH; x++) {
                        out[x] = colours_[ui[wide_[x]]];
                    }
                } else {
                    convert(out + ui_x, ui, vga_ref_width);
                    fill_sides(out, ui_x, vid_is_movie ? 0 : filler_);
                }
                continue;
            }
            const bool* mask = &vid_mask_buffer_[static_cast<std::size_t>(y * vga_ref_width)];
            const std::uint8_t* from = view + y * vga_width;
            if (in_view) {
                if (view_x > 0) {
                    fill_sides(out, view_x, 0);
                }
                convert(out + view_x, from, vga_width);
                // Nearly always without a pixel of the menus on it.
                if (std::find(mask, mask + vga_ref_width, true) == mask + vga_ref_width) {
                    continue;
                }
                if (wide) {
                    for (int x = 0; x < BS_WIDTH; x++) {
                        if (mask[wide_[x]]) {
                            out[x] = colours_[ui[wide_[x]]];
                        }
                    }
                } else {
                    for (int x = 0; x < vga_ref_width; x++) {
                        if (mask[x]) {
                            out[ui_x + x] = colours_[ui[x]];
                        }
                    }
                }
            } else if (wide) {
                for (int x = 0; x < BS_WIDTH; x++) {
                    out[x] = colours_[ui[wide_[x]]];
                }
            } else {
                convert(out + ui_x, ui, vga_ref_width);
                fill_sides(out, ui_x, vid_is_movie ? 0 : filler_);
            }
        }
        if (bs_show_speed) {
            count();
            draw_number(picture, shown_fps, BS_WIDTH - 24, ref_view_top_y + 4);
        }
        const std::int64_t done = bs_now_us();
        bs_picture_show(picture);
        bs_part(1, got - start);
        bs_part(2, done - got);
        bs_frame_shown(done - got);
    }

    void count() {
        const std::int64_t now = bs_now_us();
        frames_++;
        if (now - second_ >= 1000000) {
            shown_fps = static_cast<int>(frames_ * 1000000LL / std::max<std::int64_t>(now - second_, 1));
            second_   = now;
            frames_   = 0;
        }
    }

    static void fill_sides(std::uint16_t* out, int width, std::uint16_t value) {
        std::fill_n(out, width, value);
        std::fill_n(out + BS_WIDTH - width, width, value);
    }

    // `count` is a multiple of 4 and both places are aligned to that.
    void convert(std::uint16_t* out, const std::uint8_t* in, int count) const {
        const std::uint16_t* const colours = colours_;
        auto*                      words   = reinterpret_cast<std::uint32_t*>(out);
        const auto*                from    = reinterpret_cast<const std::uint32_t*>(in);
        for (int i = 0; i < count / 4; i++) {
            const std::uint32_t p = from[i];
            words[2 * i]     = colours[p & 0xff] | static_cast<std::uint32_t>(colours[p >> 8 & 0xff]) << 16;
            words[2 * i + 1] = colours[p >> 16 & 0xff] | static_cast<std::uint32_t>(colours[p >> 24]) << 16;
        }
    }

    // ---- The palette ----

    void get_palette(int offset, int count, std::uint8_t* out) const override {
        std::copy_n(&vga_[static_cast<std::size_t>(offset)][0], count * 3, out);
    }
    void update(int offset, int count) {
        for (int i = offset; i < offset + count; i++) {
            const auto& c = vga_[static_cast<std::size_t>(i)];
            colours_[i]   = colour(c[0] & 63, c[1] & 63, c[2] & 63);
        }
    }
    void fill_palette(int r, int g, int b) noexcept override {
        for (auto& c : vga_) {
            c = {static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
        }
        update(0, 256);
    }
    void set_palette(int offset, int count, const std::uint8_t* palette) override {
        std::copy_n(palette, count * 3, &vga_[static_cast<std::size_t>(offset)][0]);
        update(offset, count);
    }

    // Each step lasts one of the 70 parts of a second. A picture that takes
    // longer leaves out steps, so a fade is never longer than on a PC.
    template <typename Step>
    void fade(int steps, Step step) {
        const std::int64_t start = bs_now_us();
        for (int i = 0; i < steps;) {
            step(i);
            present();
            const std::int64_t spent = bs_now_us() - start;
            const int          due   = static_cast<int>(spent * 70 / 1000000);
            i                        = std::max(i + 1, due);
            const std::int64_t wait  = i * 1000000LL / 70 - spent;
            if (wait > 0) {
                bs_sleep_us(wait);
            }
        }
    }

    void fade_out(int start, int end, int red, int green, int blue, int steps) override {
        if (!gp_no_fade_in_or_out()) {
            const Palette from   = vga_;
            const int     to[3]  = {red, green, blue};
            fade(steps, [&](int i) {
                Palette now = from;
                for (int c = start; c <= end; c++) {
                    for (std::size_t k = 0; k < 3; k++) {
                        const int old = from[static_cast<std::size_t>(c)][k];
                        now[static_cast<std::size_t>(c)][k] = static_cast<std::uint8_t>(old + (to[k] - old) * i / steps);
                    }
                }
                set_palette(0, 256, &now[0][0]);
            });
        }
        fill_palette(red, green, blue);
        present();
        VL_WaitVBL(1);
        screenfaded = true;
    }

    void fade_in(int start, int end, const std::uint8_t* palette, int steps) override {
        if (!gp_no_fade_in_or_out()) {
            const Palette from = vga_;
            fade(steps, [&](int i) {
                Palette now = from;
                for (int c = start; c <= end; c++) {
                    for (std::size_t k = 0; k < 3; k++) {
                        const int old = from[static_cast<std::size_t>(c)][k];
                        now[static_cast<std::size_t>(c)][k] =
                            static_cast<std::uint8_t>(old + (palette[c * 3 + static_cast<int>(k)] - old) * i / steps);
                    }
                }
                set_palette(0, 256, &now[0][0]);
            });
        }
        set_palette(0, 256, palette);
        present();
        VL_WaitVBL(1);
        screenfaded = false;
    }

    // ---- The rest ----

    bool       is_hardware() const noexcept override { return false; }
    StringView get_renderer_name() override { return "Tanmatsu"; }
    void       clear_vga_buffer() override { std::fill_n(view, sizeof(view), std::uint8_t{}); }
    void       take_screenshot(int, int, int, ScreenshotBuffer&&) override {}
    void       vsync_present() override {}
    void       apply_widescreen() override { measure(); }
    void       apply_window_mode() override {}
    void       apply_filler_color_index() override {
        const int i = vid_cfg_get_filler_color_index() * 3;
        filler_     = colour(vgapal[i], vgapal[i + 1], vgapal[i + 2]);
    }

    // ---- For a renderer on a GPU ----

    const Rgba8Palette& get_default_palette() const noexcept override { return default_palette_; }
    void enable_fizzle_fx(bool) override {}
    void enable_fizzle_fx_fading(bool) override {}
    void set_fizzle_fx_color_index(int) override {}
    void set_fizzle_fx_ratio(float) override {}
    void clear_wall_render_list() noexcept override {}
    void add_wall_render_item(int, int) override {}
    void clear_pushwall_render_list() noexcept override {}
    void add_pushwall_render_item(int, int) override {}
    void clear_door_render_list() noexcept override {}
    void add_door_render_item(int, int) override {}
    void clear_static_render_list() noexcept override {}
    void add_static_render_item(int) override {}
    void clear_actor_render_list() noexcept override {}
    void add_actor_render_item(int) override {}
    void on_load_level() override {}
    void on_update_wall_switch(int, int) override {}
    void on_move_pushwall() override {}
    void on_step_pushwall(int, int) override {}
    void on_pushwall_to_wall(int, int, int, int) override {}
    void on_move_door(int) override {}
    void on_update_door_lock(int) override {}
    void on_remove_static(const statobj_t&) override {}
    void on_remove_actor(const objtype&) override {}
    void apply_vsync() override {}
    void apply_msaa() override {}
    void apply_texture_upscale() override {}
    void apply_external_textures() override {}
    void update_samplers() override {}
    const R3rDeviceFeatures& get_device_features() const noexcept override { return features_; }
};

}  // namespace

VideoUPtr make_port_video() { return std::make_unique<PortVideo>(); }

}  // namespace bstone
