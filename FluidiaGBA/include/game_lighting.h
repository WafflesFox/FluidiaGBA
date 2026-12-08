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
#include "character_light.h"   // CharacterLightLayer + LIGHT_LUT (shared with the battle screen)
using light_fx::CharacterLightLayer;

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

    // lamp posts of the town plaza (they glow at dusk / night). Pixel position = tile * 16 + 8.
    constexpr LightDef world_lights[] =
    {
        { MAP_TOWN, 22 * 16 + 8, 16 * 16 + 4, 0, 56, bn::color(31, 26, 10), false },
        { MAP_TOWN, 35 * 16 + 8, 16 * 16 + 4, 0, 56, bn::color(31, 26, 10), false },
        { MAP_TOWN, 22 * 16 + 8, 27 * 16 + 4, 0, 56, bn::color(31, 26, 10), false },
        { MAP_TOWN, 35 * 16 + 8, 27 * 16 + 4, 0, 56, bn::color(31, 26, 10), false },
    };
    constexpr int world_light_count = sizeof(world_lights) / sizeof(world_lights[0]);


    inline bn::color lerp_color(bn::color a, bn::color b, int num, int den)
    {
        if(num <= 0)   { return a; }
        if(num >= den) { return b; }
        const int r  = a.red()   + (b.red()   - a.red())   * num / den;
        const int g  = a.green() + (b.green() - a.green()) * num / den;
        const int bl = a.blue()  + (b.blue()  - a.blue())  * num / den;
        return bn::color(r, g, bl);
    }

    class OverworldLighting
    {
    public:
        static constexpr int MAX_GLOWS = 6;
        static constexpr int MAX_NPC_RIMS = 1;

        void clear_rim()
        {
            _waffle_layer.clear();
            for(CharacterLightLayer& r : _npc_layers) { r.clear(); }
            _waffle_lit_pal.reset();
            _rim_pal.reset();
        }

        void clear()
        {
            clear_rim();
            for(bn::optional<bn::sprite_ptr>& g : _glows) { g.reset(); }
            _glow_pal.reset();
            _glow_mat.reset();
            bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0);
            reset_fade_cache();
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
                if(_bg_amt != 0)
                {
                    bn::bg_palettes::set_fade(bn::color(0, 0, 0), 0);
                    waffle_pal.set_fade(bn::color(0, 0, 0), 0);
                    trees.set_tint(bn::color(0, 0, 0), 0);
                    objs.set_tint(bn::color(0, 0, 0), 0);
                    for(int i = 0; i < npcs.size(); ++i)
                    {
                        if(npcs[i].pal) { npcs[i].pal->set_fade(bn::color(0, 0, 0), 0); }
                    }
                    reset_fade_cache();
                    _bg_amt = 0;
                    _bg_rgb = 0;
                }
                clear_rim();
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

            const int amb_rgb = amb_col.red() | (amb_col.green() << 5) | (amb_col.blue() << 10);
            if(amb_rgb != _bg_rgb || bg_fade.data() != _bg_amt)
            {
                _bg_rgb = amb_rgb;
                _bg_amt = bg_fade.data();
                bn::bg_palettes::set_fade(amb_col, bg_fade);
            }
            trees.set_tint(amb_col, spr_fade);
            objs.set_tint(amb_col, spr_fade);

            if(rim_on)
            {
                if(!_rim_pal && bn::sprite_palettes::available_colors_count() >= 48)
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
                clear_rim();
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
            const int gp = ((tick / 4) % 4);
            if(_glow_pal && gp != _glow_gp)
            {
                _glow_gp = gp;
                _glow_pal->set_fade(bn::color(31, 24, 10), bn::fixed(0.20) + bn::fixed(gp) * bn::fixed(0.05));
            }
            const int gsc = ((tick / 5) % 2);
            if(gsc != _glow_sc)
            {
                _glow_sc = gsc;
                _glow_mat->set_scale(bn::fixed(2.0) + bn::fixed(gsc) * bn::fixed(0.06));
            }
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

            bn::color w_c = amb_col;
            int w_a = spr_fade.data();
            if(rim_on && _waffle_lit_pal && p_str > 20)
            {
                const int lc = lcol.red() | (lcol.green() << 5) | (lcol.blue() << 10);
                if(lc != _wlit_rgb) { _wlit_rgb = lc; _waffle_lit_pal->set_fade(lcol, bn::fixed(0.14)); }
            }
            else
            {
                w_c = lerp_color(amb_col, lcol, p_str, 256);
                w_a = spr_fade.data() * (256 - p_str) / 256;
            }
            const int wc_rgb = w_c.red() | (w_c.green() << 5) | (w_c.blue() << 10);
            if(wc_rgb != _w_rgb || w_a != _w_amt)
            {
                _w_rgb = wc_rgb; _w_amt = w_a;
                waffle_pal.set_fade(w_c, bn::fixed::from_data(w_a));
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
                const int nx = n.x.integer();
                const int ny = n.y.integer();
                if(abs_int(nx - icx) > 148 || abs_int(ny - icy) > 108) { if(i < 8) { _n_rgb[i] = -1; _n_amt[i] = -1; } continue; }
                int ndx = 0, ndy = 1;
                bn::color ncol(31, 26, 8);
                const int n_str = eval_light(nx, ny, n.level, ndx, ndy, ncol);
                const int nprio = map_bg_priority(map_id, nx, ny + FEET, n.level);
                const int nz = -(ny + FEET);

                if(n.pal)
                {
                    const int nf = spr_fade.data() * (256 - n_str) / 256;
                    const bn::color nc = lerp_color(amb_col, ncol, n_str, 256);
                    const int nrgb = nc.red() | (nc.green() << 5) | (nc.blue() << 10);
                    if(i < 8 && (nrgb != _n_rgb[i] || nf != _n_amt[i]))
                    {
                        _n_rgb[i] = nrgb; _n_amt[i] = nf;
                        n.pal->set_fade(nc, bn::fixed::from_data(nf));
                    }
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
        int _bg_rgb = -1, _bg_amt = -1;
        int _w_rgb = -1, _w_amt = -1, _wlit_rgb = -1, _glow_gp = -1, _glow_sc = -1;
        int _n_rgb[8] = {-1,-1,-1,-1,-1,-1,-1,-1};
        int _n_amt[8] = {-1,-1,-1,-1,-1,-1,-1,-1};

        void reset_fade_cache()
        {
            _bg_rgb = -1; _bg_amt = -1;
            _w_rgb = -1; _w_amt = -1; _wlit_rgb = -1; _glow_gp = -1; _glow_sc = -1;
            for(int i = 0; i < 8; ++i) { _n_rgb[i] = -1; _n_amt[i] = -1; }
        }
    };
}

#endif
