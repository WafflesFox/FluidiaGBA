#ifndef GAME_OVERWORLD_FX_H
#define GAME_OVERWORLD_FX_H

namespace
{
    struct DustPuff
    {
        bn::optional<bn::sprite_ptr> sprite;
        bn::fixed wx = 0, wy = 0;
        int prio = 1;
        int age = 0;
        static constexpr int LIFE = 16;
    };

    class OverworldFx
    {
    public:
        bn::fixed cam_x = 120;
        bn::fixed cam_y = 80;

        void setup(int map_id)
        {
            _atm_bg.reset();
            _atm_kind = map_def(map_id).atmosphere;
            _dust_cd = 0;
            for(DustPuff& d : _dust) { d.sprite.reset(); d.age = 0; }

            bn::blending::set_transparency_alpha(bn::fixed(0.35));
            if(_atm_kind == ATM_CLOUDS)
            {
                _atm_bg = bn::regular_bg_items::ow_clouds.create_bg(0, 0);
                _atm_bg->set_priority(0);
                _atm_bg->set_blending_enabled(true);
            }
            else if(_atm_kind == ATM_SUNBEAMS)
            {
                _atm_bg = bn::regular_bg_items::ow_sunbeams.create_bg(0, 0);
                _atm_bg->set_priority(0);
                _atm_bg->set_blending_enabled(true);
            }
        }

        void snap_camera(bn::fixed px, bn::fixed py, int map_w, int map_h)
        {
            cam_x = clamp_fixed(px, 120, map_w - 120);
            cam_y = clamp_fixed(py, 80, map_h - 80);
        }

        void spawn_dust(bn::fixed wx, bn::fixed wy, int prio = 1)
        {
            if(bn::sprite_palettes::available_colors_count() < 32) { return; }
            for(DustPuff& d : _dust)
            {
                if(d.sprite) { continue; }
                d.sprite = bn::sprite_items::mc_props.create_sprite(0, 0, 12);
                d.sprite->set_bg_priority(prio);
                d.sprite->set_z_order(1500);
                d.wx = wx;
                d.wy = wy - 2;
                d.prio = prio;
                d.age = 0;
                return;
            }
        }

        void set_night(bool night)
        {
            bn::blending::set_transparency_alpha(night ? bn::fixed(0.48) : bn::fixed(0.35));
            if(_atm_bg && _atm_kind == ATM_CLOUDS)
            {
                _atm_bg->set_visible(!night);
            }
        }

        void clear()
        {
            _atm_bg.reset();
            _p_shadow.reset();
            _r_shadow.reset();
            _npc_shadows.clear();
            for(DustPuff& d : _dust) { d.sprite.reset(); d.age = 0; }
            bn::blending::restore();
        }

        void update(bn::fixed px, bn::fixed py, int dir, bool moving, bool running,
                    int map_w, int map_h, const bn::ivector<Npc>& npcs,
                    int player_prio, int map_id,
                    bool has_remote, bn::fixed rx, bn::fixed ry, int remote_prio, bool frozen)
        {
            bn::fixed lead_x = 0, lead_y = 0;
            if(moving)
            {
                if(dir == LEFT)       { lead_x = -12; }
                else if(dir == RIGHT) { lead_x =  12; }
                else if(dir == UP)    { lead_y = -8;  }
                else                  { lead_y =  8;  }
            }
            const bn::fixed tx = clamp_fixed(px + lead_x, 120, map_w - 120);
            const bn::fixed ty = clamp_fixed(py + lead_y, 80, map_h - 80);
            cam_x += (tx - cam_x) / 5;
            cam_y += (ty - cam_y) / 5;

            const int icx = cam_x.integer();
            const int icy = cam_y.integer();

            if(_atm_bg)
            {
                if(_atm_kind == ATM_CLOUDS)
                {
                    if(!frozen) { _drift_x += bn::fixed(0.22); _drift_y += bn::fixed(0.08); }
                    _atm_bg->set_position(-icx * bn::fixed(0.85) - _drift_x,
                                          -icy * bn::fixed(0.85) - _drift_y);
                }
                else if(_atm_kind == ATM_SUNBEAMS)
                {
                    _atm_bg->set_position(bn::fixed(map_w / 2) - icx,
                                          bn::fixed(map_h / 2) - icy);
                }
            }

            if(!frozen && moving && running)
            {
                if(++_dust_cd >= 9)
                {
                    _dust_cd = 0;
                    spawn_dust(px, py + 12, player_prio);
                }
            }
            else { _dust_cd = 6; }

            for(DustPuff& d : _dust)
            {
                if(!d.sprite) { continue; }
                if(!frozen && ++d.age >= DustPuff::LIFE)
                {
                    d.sprite.reset();
                    continue;
                }
                const int frame = 12 + (d.age * 4 / DustPuff::LIFE);
                d.sprite->set_tiles(bn::sprite_items::mc_props.tiles_item(), frame < 16 ? frame : 15);
                d.sprite->set_position(d.wx - icx, d.wy - icy);
            }

            ensure_shadow(_p_shadow);
            _p_shadow->set_bg_priority(player_prio);
            _p_shadow->set_position(px - icx, py - icy + 11);

            while(_npc_shadows.size() < npcs.size())
            {
                bn::sprite_ptr s = bn::sprite_items::ow_shadow.create_sprite(0, 0);
                s.set_bg_priority(1);
                s.set_z_order(2000);
                s.set_blending_enabled(true);
                _npc_shadows.push_back(s);
            }
            while(_npc_shadows.size() > npcs.size()) { _npc_shadows.pop_back(); }

            for(int i = 0; i < npcs.size(); ++i)
            {
                const int sx = npcs[i].x.integer() - icx;
                const int sy = npcs[i].y.integer() - icy + 11;
                const bool vis = abs_int(sx) <= 129 && abs_int(sy) <= 89;
                _npc_shadows[i].set_visible(vis);
                if(vis)
                {
                    const int nprio = map_bg_priority(map_id, npcs[i].x.integer(), npcs[i].y.integer() + FEET, npcs[i].level);
                    _npc_shadows[i].set_bg_priority(nprio);
                    _npc_shadows[i].set_position(sx, sy);
                    if(!frozen && npcs[i].running && ((_tick + i * 5) % 14 == 0))
                    {
                        spawn_dust(npcs[i].x, npcs[i].y + 12, nprio);
                    }
                }
            }

            if(has_remote)
            {
                ensure_shadow(_r_shadow);
                _r_shadow->set_bg_priority(remote_prio);
                _r_shadow->set_position(rx - icx, ry - icy + 3);
            }
            else { _r_shadow.reset(); }

            if(!frozen) { ++_tick; }
        }

    private:
        static void ensure_shadow(bn::optional<bn::sprite_ptr>& s)
        {
            if(!s)
            {
                s = bn::sprite_items::ow_shadow.create_sprite(0, 0);
                s->set_bg_priority(1);
                s->set_z_order(2000);
                s->set_blending_enabled(true);
            }
        }

        int _atm_kind = ATM_NONE;
        bn::optional<bn::regular_bg_ptr> _atm_bg;
        bn::optional<bn::sprite_ptr> _p_shadow;
        bn::optional<bn::sprite_ptr> _r_shadow;
        bn::vector<bn::sprite_ptr, 8> _npc_shadows;
        DustPuff _dust[6];
        int _dust_cd = 0;
        int _tick = 0;
        bn::fixed _drift_x = 0;
        bn::fixed _drift_y = 0;
    };
}

#endif
