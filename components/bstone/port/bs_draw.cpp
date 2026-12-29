// SPDX-FileCopyrightText: 1992-2013 Apogee Entertainment, LLC
// SPDX-FileCopyrightText: 2013-2024 Boris I. Bendovsky and Contributors
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The loops that draw the pixels: a wall's column, a sprite and a row of floor
// and ceiling. They replace markhack.cpp, 3d_scale.cpp and d3_d2.cpp of bstone,
// which step in double, ask for the drawing mode at every pixel and read their
// state from globals. These step in fixed point and have a loop for each mode.
// The PC build with BS_REFERENCE keeps bstone's, to compare the pictures.

#include <algorithm>
#include <cstdint>

#include "3d_def.h"
#include "bstone_sprite.h"
#include "bstone_sprite_cache.h"
#include "d3_d2.h"
#include "id_vl.h"

extern bstone::SpriteCache vid_sprite_cache;
extern const std::uint8_t* shadingtable;
extern const std::uint8_t* lightsource;
extern double              postheight;
extern bool                useBounceOffset;

// Of 3d_draw2.cpp.
extern int mr_rowofs, mr_count, mr_xstep, mr_ystep, mr_xfrac, mr_yfrac, mr_dest;

int            maxscale;
int            maxscaleshl2;
int            centery;
int            normalshade;
int            normalshade_div = 1;
int            shade_max       = 1;
std::uint8_t   planepics[planepics_size];  // ceiling and floor in turn
std::int16_t   nsd_table[]     = {1, 6, 3, 4, 1, 2};
std::int16_t   sm_table[]      = {36, 51, 62, 63, 18, 52};
std::uint16_t* linecmds;
double         bounceOffset = 0;

void update_normalshade() noexcept {
    normalshade = static_cast<int>((3.0 * maxscale) / (4.0 * normalshade_div) / vga_wide_scale);
}

void SetupScaling(int maxscaleheight) noexcept {
    maxscale     = maxscaleheight / 2 - 1;
    maxscaleshl2 = maxscale * 4;
    update_normalshade();
    centery = viewheight / 2;
}

// The shades of all colours, read for each pixel: a copy in internal memory
// (linker.lf).
const std::uint8_t* bs_fast_shades(const std::uint8_t* shades, std::size_t size) {
    static std::uint8_t copy[16896];
    std::copy_n(shades, std::min(size, sizeof(copy)), copy);
    return copy;
}

// ---- Walls -------------------------------------------------------------------

namespace {

constexpr int wall_bits = 24;  // 32 texels and a fraction fit

// From the middle of the view up and down at the same time.
template <bool shaded>
void draw_post() {
    if (!(postheight >= 1)) {
        return;
    }
    const int                 middle  = viewheight / 2;
    const int                 count   = postheight < static_cast<double>(middle) ? static_cast<int>(postheight) : middle;
    const std::uint32_t       step    = static_cast<std::uint32_t>(static_cast<float>(32 << wall_bits) / static_cast<float>(postheight));
    std::uint32_t             at      = step / 2;
    const std::uint8_t* const texture = postsource;
    const std::uint8_t* const shades  = shadingtable;
    const auto                color   = [&](int i) { return shaded ? shades[texture[i]] : texture[i]; };

    if (!vid_is_3d) {
        for (int h = 0; h < count; h++, at += step) {
            const int i = static_cast<int>(at >> wall_bits);
            VL_Plot(postx, posty + middle - 1 - h, color(31 - i));
            VL_Plot(postx, posty + middle + h, color(32 + i));
        }
        return;
    }
    const int     width = vga_width;
    std::uint8_t* up    = vga_memory + bufferofs + (middle - 1) * width + postx;
    std::uint8_t* down  = up + width;
    for (int h = 0; h < count; h++, at += step, up -= width, down += width) {
        const int i = static_cast<int>(at >> wall_bits);
        *up         = color(31 - i);
        *down       = color(32 + i);
    }
}

}  // namespace

void DrawPost() {
    draw_post<false>();
}

void DrawLSPost() {
    draw_post<true>();
}

void draw_wall_ui(const int x, const int y, const void* raw_wall) {
    const auto wall = static_cast<const std::uint8_t*>(raw_wall);
    for (int column = 0; column < 64; column++) {
        for (int row = 0; row < 64; row++) {
            VL_Plot(x + column, y + row, wall[64 * column + row]);
        }
    }
}

// ---- Sprites -----------------------------------------------------------------

namespace {

enum class Mode { simple, shaded, cloaked, weapon };

constexpr int texel_bits = 20;

template <Mode mode>
void draw_columns(const bstone::Sprite& sprite, int x1, int x2, int y1, int y2, std::uint32_t delta, std::uint32_t column_at,
                  std::uint32_t row_start, int ref_height, const std::uint8_t* shades) {
    const std::int16_t* const image  = sprite.get_data();
    const int                 height = sprite.get_height();
    const int                 width  = vga_width;
    for (int x = x1; x < x2; x++, column_at += delta) {
        if (mode != Mode::weapon && wallheight[x] > static_cast<double>(ref_height)) {
            continue;
        }
        const std::int16_t* const column = image + static_cast<int>(column_at >> texel_bits) * height;
        std::uint8_t*             pixel  = vga_memory + y1 * width + x;
        std::uint32_t             at     = row_start;
        for (int y = y1; y < y2; y++, at += delta, pixel += width) {
            const int color = column[at >> texel_bits];
            if (color >= 0) {
                *pixel = mode == Mode::cloaked  ? shades[0x1000 | *pixel]
                         : mode == Mode::shaded ? shades[color]
                                                : static_cast<std::uint8_t>(color);
            }
        }
    }
}

void draw_sprite(int xcenter, int shape, int ref_height, int lighting, Mode mode) {
    constexpr int dimension = bstone::Sprite::dimension;
    const bool    weapon    = mode == Mode::weapon;
    if (!weapon && (ref_height / 2 == 0 || ref_height / 2 > maxscaleshl2)) {
        return;
    }
    const int height = weapon ? vga_height * ref_height / vga_ref_height : ref_height / 4;
    if (height == 0) {
        return;
    }
    int bob = 0;
    if (weapon && useBounceOffset) {
        bob = vga_height * (12 - static_cast<int>(bounceOffset)) / vga_ref_height;
    }
    const auto sprite  = vid_sprite_cache.cache(shape);
    const int  left    = weapon ? (viewwidth - height) / 2 : xcenter - height / 2;
    const int  top     = weapon ? vga_3d_view_bottom_y - height + bob : vga_3d_view_top_y + centery - height / 2;
    int        x1      = left + sprite->get_left() * height / dimension;
    int        y1      = top + sprite->get_top() * height / dimension;
    const int  x2      = std::min(x1 + sprite->get_width() * height / dimension, viewwidth);
    const int  y2      = std::min(y1 + sprite->get_height() * height / dimension, vga_3d_view_bottom_y);
    const auto delta   = static_cast<std::uint32_t>((dimension << texel_bits) / height);
    std::uint32_t column = 0, row = 0;
    if (x1 < 0) {
        column = delta * static_cast<std::uint32_t>(-x1);
        x1     = 0;
    }
    if (y1 < vga_3d_view_top_y) {
        row = delta * static_cast<std::uint32_t>(vga_3d_view_top_y - y1);
        y1  = vga_3d_view_top_y;
    }
    if (x1 >= x2 || y1 >= y2) {
        return;
    }
    switch (mode) {
        case Mode::weapon:
            draw_columns<Mode::weapon>(*sprite, x1, x2, y1, y2, delta, column, row, ref_height, nullptr);
            break;
        case Mode::simple:
            draw_columns<Mode::simple>(*sprite, x1, x2, y1, y2, delta, column, row, ref_height, nullptr);
            break;
        default:
            if (cloaked_shape) {
                draw_columns<Mode::cloaked>(*sprite, x1, x2, y1, y2, delta, column, row, ref_height, lightsource);
            } else {
                const int shade = std::clamp(shade_max - 63 * ref_height / (normalshade * 8) + lighting, 0, 63);
                draw_columns<Mode::shaded>(*sprite, x1, x2, y1, y2, delta, column, row, ref_height, lightsource + shade * 256);
            }
            break;
    }
}

}  // namespace

void ScaleLSShape(int xcenter, int shapenum, int height, std::int8_t lighting) {
    draw_sprite(xcenter, shapenum, height, lighting, Mode::shaded);
}

void ScaleShape(int xcenter, int shapenum, int height) {
    draw_sprite(xcenter, shapenum, height, 0, Mode::simple);
}

void scale_player_weapon(const int sprite_id, const int height) {
    draw_sprite(0, sprite_id, height, 0, Mode::weapon);
}

// ---- Floor and ceiling -------------------------------------------------------

namespace {

// The two textures of 64 x 64 lie in planepics pixel by pixel in turn. The
// upper half of `at` is y, the lower half is x.
template <bool shaded, bool ceiling, bool floor>
void map_row() {
    const std::uint32_t       step   = (static_cast<std::uint32_t>(mr_ystep) << 16) | (static_cast<std::uint32_t>(mr_xstep) & 0xFFFF);
    std::uint32_t             at     = (static_cast<std::uint32_t>(mr_yfrac) << 16) | (static_cast<std::uint32_t>(mr_xfrac) & 0xFFFF);
    const std::uint8_t* const planes = &planepics[0];
    const std::uint8_t* const shades = shadingtable;
    std::uint8_t*             up     = vga_memory + mr_dest;
    std::uint8_t*             down   = up + mr_rowofs;
    for (int left = mr_count; left > 0; left--, at += step) {
        const std::uint32_t i = ((at >> 3) & 0x1F80) | ((at >> 25) & 0x7E);
        if (ceiling) {
            *up++ = shaded ? shades[planes[i]] : planes[i];
        }
        if (floor) {
            *down++ = shaded ? shades[planes[i + 1]] : planes[i + 1];
        }
    }
}

}  // namespace

void MapLSRow() { map_row<true, true, true>(); }
void F_MapLSRow() { map_row<true, false, true>(); }
void C_MapLSRow() { map_row<true, true, false>(); }
void MapRow() { map_row<false, true, true>(); }
void F_MapRow() { map_row<false, false, true>(); }
void C_MapRow() { map_row<false, true, false>(); }
