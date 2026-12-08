#ifndef CHARACTER_LIGHT_H
#define CHARACTER_LIGHT_H

// ================================================================================================
// CharacterLightLayer: the 1px "rim light" edge (and optional lit half) drawn on top of a character sprite.
// Shared by the overworld (game_lighting.h) and the battle screen (battle_view.h / battle_draw_fighter.h).
// Only works on uncompressed 4bpp sprites with 16 tiles per frame (32x32); anything else is silently skipped.
// ================================================================================================

#include <stdint.h>
#include "bn_fixed.h"
#include "bn_optional.h"
#include "bn_span.h"
#include "bn_bpp_mode.h"
#include "bn_compression_type.h"
#include "bn_sprite_item.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_tile.h"

namespace light_fx
{
    inline int lc_abs(int v) { return v < 0 ? -v : v; }

    struct LightLut
    {
        uint32_t full[256] = {};
        uint32_t rim1[256] = {};
    };

    constexpr LightLut make_light_lut()
    {
        LightLut t = {};
        for(int b = 0; b < 256; ++b)
        {
            uint32_t mf = 0;
            uint32_t mr = 0;
            for(int k = 0; k < 8; ++k)
            {
                if((b >> k) & 1)
                {
                    mf |= (0xFu << (k * 4));
                    mr |= (0x1u << (k * 4));
                }
            }
            t.full[b] = mf;
            t.rim1[b] = mr;
        }
        return t;
    }

    constexpr LightLut LIGHT_LUT = make_light_lut();

    class CharacterLightLayer
    {
    public:
        void clear()
        {
            _lit_sprite.reset();
            _lit_tiles.reset();
            _rim_sprite.reset();
            _rim_tiles.reset();
            _last_item = nullptr;
            _last_frame = -1;
            _last_key = -999999;
        }

        void update(const bn::sprite_item& item, int frame,
                    const bn::sprite_palette_ptr* lit_pal,
                    const bn::sprite_palette_ptr& rim_pal,
                    bn::fixed screen_x, bn::fixed screen_y, int bg_prio, int z_order,
                    bool show_lit_half, bool show_rim, int dx, int dy, int strength)
        {
            if((!show_lit_half && !show_rim) ||
               item.tiles_item().bpp() != bn::bpp_mode::BPP_4 ||
               item.tiles_item().tiles_count_per_graphic() != 16 ||
               item.tiles_item().compression() != bn::compression_type::NONE)
            {
                if(_lit_sprite) { _lit_sprite->set_visible(false); }
                if(_rim_sprite) { _rim_sprite->set_visible(false); }
                return;
            }

            if(show_lit_half && lit_pal)
            {
                if(!_lit_tiles)  { _lit_tiles  = bn::sprite_tiles_ptr::allocate(16, bn::bpp_mode::BPP_4); }
                if(!_lit_sprite) { _lit_sprite = bn::sprite_ptr::create(item.shape_size(), *_lit_tiles, *lit_pal); }
            }
            if(show_rim)
            {
                if(!_rim_tiles)  { _rim_tiles  = bn::sprite_tiles_ptr::allocate(16, bn::bpp_mode::BPP_4); }
                if(!_rim_sprite) { _rim_sprite = bn::sprite_ptr::create(item.shape_size(), *_rim_tiles, rim_pal); }
            }

            const int ax = lc_abs(dx);
            const int ay = lc_abs(dy);
            const int sx = (ax * 2 >= ay) ? (dx > 0 ? 1 : -1) : 0;
            const int sy = (ay * 2 >= ax) ? (dy > 0 ? 1 : -1) : 0;
            const int band = strength >> 6; // 0..3 (low rebuild churn)
            const int key = ((sx + 1) << 6) | ((sy + 1) << 4) | (band << 2) | (show_lit_half ? 2 : 0) | (show_rim ? 1 : 0);

            if(_last_item != &item || _last_frame != frame || _last_key != key)
            {
                _last_item = &item;
                _last_frame = frame;
                _last_key = key;
                const bn::tile* src = item.tiles_item().tiles_ref().data() + frame * 16;
                rebuild_tiles(src, sx, sy, band, show_lit_half && lit_pal, show_rim);
            }

            if(_lit_sprite)
            {
                if(show_lit_half && lit_pal)
                {
                    _lit_sprite->set_palette(*lit_pal);
                    _lit_sprite->set_visible(true);
                    _lit_sprite->set_position(screen_x, screen_y);
                    _lit_sprite->set_bg_priority(bg_prio);
                    _lit_sprite->set_z_order(z_order - 1);
                }
                else
                {
                    _lit_sprite->set_visible(false);
                }
            }
            if(_rim_sprite)
            {
                if(show_rim)
                {
                    _rim_sprite->set_palette(rim_pal);
                    _rim_sprite->set_visible(true);
                    _rim_sprite->set_position(screen_x, screen_y);
                    _rim_sprite->set_bg_priority(bg_prio);
                    _rim_sprite->set_z_order(z_order - 2);
                }
                else
                {
                    _rim_sprite->set_visible(false);
                }
            }
        }

    private:
        bn::optional<bn::sprite_tiles_ptr> _lit_tiles;
        bn::optional<bn::sprite_ptr> _lit_sprite;
        bn::optional<bn::sprite_tiles_ptr> _rim_tiles;
        bn::optional<bn::sprite_ptr> _rim_sprite;
        const bn::sprite_item* _last_item = nullptr;
        int _last_frame = -1;
        int _last_key = -999999;

        void rebuild_tiles(const bn::tile* src, int sx, int sy, int band, bool do_lit_half, bool do_rim)
        {
            uint32_t mask[32] = {};
            for(int ty = 0; ty < 4; ++ty)
            {
                for(int tx = 0; tx < 4; ++tx)
                {
                    const bn::tile& t = src[ty * 4 + tx];
                    const int xb = tx * 8;
                    const int yb = ty * 8;
                    for(int ly = 0; ly < 8; ++ly)
                    {
                        const uint32_t row = t.data[ly];
                        if(row == 0) { continue; }
                        uint32_t m = 0;
                        for(int lx = 0; lx < 8; ++lx)
                        {
                            if((row >> (lx * 4)) & 0xFu) { m |= (1u << lx); }
                        }
                        mask[yb + ly] |= (m << xb);
                    }
                }
            }

            if(do_lit_half && _lit_tiles)
            {
                uint32_t lit_rows[32];
                const int reach = 12 + band * 3; // 12..21 px across 32px sprite
                for(int y = 0; y < 32; ++y)
                {
                    const uint32_t m = mask[y];
                    if(m == 0) { lit_rows[y] = 0; continue; }

                    int shift = 0;
                    uint32_t hmask = 0xFFFFFFFFu;
                    if(sx != 0)
                    {
                        int cut = (sx > 0) ? (32 - reach) : reach;
                        if(sy != 0) { cut += ((sy < 0) ? (y - 16) : (16 - y)) * sx / 2; }
                        if(cut < 2)  { cut = 2; }
                        if(cut > 30) { cut = 30; }
                        hmask = (sx > 0) ? (~0u << cut) : ((1u << cut) - 1u);
                    }
                    else
                    {
                        const int y_cut = (sy > 0) ? (32 - reach) : reach;
                        const bool ok = (sy > 0) ? (y >= y_cut) : (y <= y_cut);
                        hmask = ok ? 0xFFFFFFFFu : 0u;
                    }
                    (void)shift;
                    lit_rows[y] = m & hmask;
                }

                bn::span<bn::tile> ldst = *_lit_tiles->vram();
                for(int ty = 0; ty < 4; ++ty)
                {
                    for(int tx = 0; tx < 4; ++tx)
                    {
                        const int tidx = ty * 4 + tx;
                        const bn::tile& st = src[tidx];
                        bn::tile& dt = ldst[tidx];
                        const int xb = tx * 8;
                        const int yb = ty * 8;
                        for(int ly = 0; ly < 8; ++ly)
                        {
                            const uint32_t srow = st.data[ly];
                            if(srow == 0) { dt.data[ly] = 0; continue; }
                            dt.data[ly] = srow & LIGHT_LUT.full[(lit_rows[yb + ly] >> xb) & 0xFFu];
                        }
                    }
                }
            }

            if(do_rim && _rim_tiles)
            {
                uint32_t rim_rows[32];
                for(int y = 0; y < 32; ++y)
                {
                    const uint32_t m = mask[y];
                    if(m == 0) { rim_rows[y] = 0; continue; }

                    uint32_t rim = 0;
                    if(sx > 0)      { rim |= m & ~(m >> 1); }
                    else if(sx < 0) { rim |= m & ~(m << 1); }
                    if(sy > 0)      { rim |= m & ~((y < 31) ? mask[y + 1] : 0u); }
                    else if(sy < 0) { rim |= m & ~((y > 0)  ? mask[y - 1] : 0u); }
                    rim_rows[y] = rim;
                }

                bn::span<bn::tile> rdst = *_rim_tiles->vram();
                for(int ty = 0; ty < 4; ++ty)
                {
                    for(int tx = 0; tx < 4; ++tx)
                    {
                        bn::tile& dt = rdst[ty * 4 + tx];
                        const int xb = tx * 8;
                        const int yb = ty * 8;
                        for(int ly = 0; ly < 8; ++ly)
                        {
                            const uint32_t r = (rim_rows[yb + ly] >> xb) & 0xFFu;
                            dt.data[ly] = r ? LIGHT_LUT.rim1[r] : 0;
                        }
                    }
                }
            }
        }
    };

}

#endif
