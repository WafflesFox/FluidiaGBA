#ifndef GAME_LIGHTING_H
#define GAME_LIGHTING_H

#include "bn_bg_palettes.h"
#include "bn_bpp_mode.h"
#include "bn_compression_type.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_tile.h"

namespace
{
    struct LightDef
    {
        int map;
        int16_t x, y;
        uint8_t level;
        uint8_t radius;
        bn::color color;
        bool flicker;
    };

    constexpr LightDef world_lights[] =
    {
        { MAP_WORLD,  456,  312, 0,  92, bn::color(31, 24,  6), true },
        { MAP_WORLD,  568,  504, 0,  52, bn::color( 4, 11, 31), false },
    };
    constexpr int world_light_count = sizeof(world_lights) / sizeof(world_lights[0]);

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

    inline bn::color lerp_color(bn::color a, bn::color b, int num, int den)
    {
        if(num <= 0)   { return a; }
        if(num >= den) { return b; }
        const int r  = a.red()   + (b.red()   - a.red())   * num / den;
        const int g  = a.green() + (b.green() - a.green()) * num / den;
        const int bl = a.blue()  + (b.blue()  - a.blue())  * num / den;
        return bn::color(r, g, bl);
    }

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
                    int screen_x, int screen_y, int bg_prio, int z_order,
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

            const int ax = abs_int(dx);
            const int ay = abs_int(dy);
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

    class OverworldLighting
    {
    public:
        static constexpr int MAX_GLOWS = 6;
        static constexpr int MAX_NPC_RIMS = 2;

        void clear()
        {
            _waffle_layer.clear();
            for(CharacterLightLayer& r : _npc_layers) { r.clear(); }
            for(bn::optional<bn::sprite_ptr>& g : _glows) { g.reset(); }
            _waffle_lit_pal.reset();
            _rim_pal.reset();
            _glow_pal.reset();
            _glow_mat.reset();
            bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0);
        }

        void update(int map_id, int tod, bool rim_on, int tick,
                    int icx, int icy,
                    int px, int py, int p_level, int p_frame, int p_prio, int p_z,
                    bn::sprite_palette_ptr& waffle_pal,
                    bn::ivector<Npc>& npcs,
                    TreePool& trees, ObjectPool& objs)
        {
            const int eff_tod = map_night_affected(map_id) ? tod : 0;

            // Morning / Day or Indoors: turn off ALL lighting & rim effects cleanly
            if(eff_tod == 0)
            {
                bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0);
                waffle_pal.set_fade(bn::color(0, 0, 0), 0);
                trees.set_tint(bn::color(0, 0, 0), 0);
                objs.set_tint(bn::color(0, 0, 0), 0);
                for(int i = 0; i < npcs.size(); ++i)
                {
                    if(npcs[i].pal) { npcs[i].pal->set_fade(bn::color(0, 0, 0), 0); }
                }
                _waffle_layer.clear();
                for(CharacterLightLayer& r : _npc_layers) { r.clear(); }
                for(bn::optional<bn::sprite_ptr>& g : _glows) { g.reset(); }
                _glow_pal.reset();
                return;
            }

            bn::color amb_col(18, 7, 4);
            bn::fixed bg_fade = bn::fixed(0.32);
            bn::fixed spr_fade = bn::fixed(0.34);
            if(eff_tod == 2)
            {
                amb_col = bn::color(1, 3, 12);
                bg_fade = bn::fixed(0.58);
                spr_fade = bn::fixed(0.64);
            }

            bn::bg_palettes::set_fade(amb_col, bg_fade);
            trees.set_tint(amb_col, spr_fade);
            objs.set_tint(amb_col, spr_fade);

            if(rim_on)
            {
                if(!_rim_pal && bn::sprite_palettes::available_colors_count() >= 64)
                {
                    _rim_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::ow_light_glow.palette_item());
                    _rim_pal->set_color(1, bn::color(31, 30, 10));
                }
                if(!_waffle_lit_pal && bn::sprite_palettes::available_colors_count() >= 64)
                {
                    _waffle_lit_pal = bn::sprite_palette_ptr::create_new(bn::sprite_items::waffle.palette_item());
                }
            }
            else
            {
                _waffle_layer.clear();
                for(CharacterLightLayer& r : _npc_layers) { r.clear(); }
            }

            int g_used = 0;
            if(!_glow_mat)
            {
                _glow_mat = bn::sprite_affine_mat_ptr::create();
                _glow_mat->set_scale(2);
            }
            for(int i = 0; i < world_light_count && g_used < MAX_GLOWS; ++i)
            {
                const LightDef& l = world_lights[i];
                if(l.map != map_id) { continue; }
                if(abs_int(l.x - icx) > 152 || abs_int(l.y - icy) > 112) { continue; }

                const int pulse = l.flicker ? ((tick / 4) % 4) - 2 : 0;
                if(!_glows[g_used])
                {
                    _glows[g_used] = bn::sprite_items::ow_light_glow.create_sprite(0, 0);
                    _glows[g_used]->set_blending_enabled(true);
                    _glows[g_used]->set_z_order(2100);
                    _glows[g_used]->set_affine_mat(*_glow_mat);
                    _glows[g_used]->set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                    if(!_glow_pal) { _glow_pal = _glows[g_used]->palette(); }
                    _glows[g_used]->set_palette(*_glow_pal);
                }
                _glows[g_used]->set_bg_priority(map_bg_priority(map_id, l.x, l.y, l.level));
                _glows[g_used]->set_position(l.x - icx + (pulse / 2), l.y - icy - 8);
                ++g_used;
            }
            if(_glow_pal)
            {
                const int gp = ((tick / 4) % 4);
                _glow_pal->set_fade(bn::color(31, 24, 10), bn::fixed(0.20) + bn::fixed(gp) * bn::fixed(0.05));
            }
            _glow_mat->set_scale(bn::fixed(2.0) + bn::fixed((tick / 5) % 2) * bn::fixed(0.06));
            for(int i = g_used; i < MAX_GLOWS; ++i) { _glows[i].reset(); }

            auto eval_light = [&](int cx, int cy, int clvl, int& out_dx, int& out_dy, bn::color& out_col) -> int
            {
                int best_strength = 0;
                out_dx = 0; out_dy = 1;
                out_col = bn::color(31, 26, 8);

                for(int i = 0; i < world_light_count; ++i)
                {
                    const LightDef& l = world_lights[i];
                    if(l.map != map_id || abs_int(int(l.level) - clvl) > 1) { continue; }
                    const int dx = l.x - cx;
                    const int dy = l.y - cy;
                    const int rad = l.radius + (l.flicker ? (((tick / 3 + i * 5) % 6) - 3) : 0);
                    const int d2 = dx * dx + dy * dy;
                    const int r2 = rad * rad;
                    if(d2 < r2 && r2 > 0)
                    {
                        const int s = (r2 - d2) * 256 / r2;
                        if(s > best_strength)
                        {
                            best_strength = s;
                            out_dx = dx;
                            out_dy = dy;
                            out_col = l.color;
                        }
                    }
                }
                return best_strength;
            };

            int ldx = 0, ldy = 1;
            bn::color lcol(31, 26, 8);
            const int p_str = eval_light(px, py, p_level, ldx, ldy, lcol);

            if(rim_on && _waffle_lit_pal && p_str > 20)
            {
                waffle_pal.set_fade(amb_col, spr_fade);
                _waffle_lit_pal->set_fade(lcol, bn::fixed(0.14));
            }
            else
            {
                const int fade_amt = spr_fade.data() * (256 - p_str) / 256;
                waffle_pal.set_fade(lerp_color(amb_col, lcol, p_str, 256), bn::fixed::from_data(fade_amt));
            }

            if(rim_on && _rim_pal)
            {
                const bool near_light = p_str > 20;
                if(near_light)
                {
                    _rim_pal->set_color(1, lerp_color(lcol, bn::color(31, 31, 12), 192, 256));
                }
                _waffle_layer.update(bn::sprite_items::waffle, p_frame,
                                     _waffle_lit_pal ? &(*_waffle_lit_pal) : nullptr, *_rim_pal,
                                     px - icx, py - icy, p_prio, p_z,
                                     near_light && _waffle_lit_pal, near_light, ldx, ldy, p_str);
            }

            int rim_used = 0;
            for(int i = 0; i < npcs.size(); ++i)
            {
                Npc& n = npcs[i];
                int ndx = 0, ndy = 1;
                bn::color ncol(31, 26, 8);
                const int nx = n.x.integer();
                const int ny = n.y.integer();
                const int n_str = eval_light(nx, ny, n.level, ndx, ndy, ncol);
                const int nprio = map_bg_priority(map_id, nx, ny + FEET, n.level);
                const int nz = -(ny + FEET);

                if(n.pal)
                {
                    const int nf = spr_fade.data() * (256 - n_str) / 256;
                    n.pal->set_fade(lerp_color(amb_col, ncol, n_str, 256), bn::fixed::from_data(nf));
                }

                if(rim_on && _rim_pal && n_str > 24 && rim_used < MAX_NPC_RIMS &&
                   abs_int(nx - icx) < 136 && abs_int(ny - icy) < 96)
                {
                    _npc_layers[rim_used].update(*n.def->sprite_item, n.shown, nullptr, *_rim_pal,
                                                 nx - icx, ny - icy, nprio, nz,
                                                 false, true, ndx, ndy, n_str);
                    ++rim_used;
                }
            }
            for(int i = rim_used; i < MAX_NPC_RIMS; ++i)
            {
                if(_rim_pal)
                {
                    _npc_layers[i].update(bn::sprite_items::waffle, 0, nullptr, *_rim_pal,
                                          0, 0, 1, 0, false, false, 0, 1, 0);
                }
            }
        }

    private:
        CharacterLightLayer _waffle_layer;
        CharacterLightLayer _npc_layers[MAX_NPC_RIMS];
        bn::optional<bn::sprite_ptr> _glows[MAX_GLOWS];
        bn::optional<bn::sprite_palette_ptr> _waffle_lit_pal;
        bn::optional<bn::sprite_palette_ptr> _rim_pal;
        bn::optional<bn::sprite_palette_ptr> _glow_pal;
        bn::optional<bn::sprite_affine_mat_ptr> _glow_mat;
    };
}

#endif
