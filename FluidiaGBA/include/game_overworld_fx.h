#ifndef GAME_OVERWORLD_FX_H
#define GAME_OVERWORLD_FX_H

// ================================================================================================
// 2.5D Pokemon Black/White Overworld Visuals:
//   - Translucent drop shadows under player, NPCs, and online peer
//   - Drifting cloud shadows outdoors / angled window sunbeams indoors (via bn::blending)
//   - Sprinting footstep dust puffs
//   - Smooth damped camera with subtle directional look-ahead
// ================================================================================================

namespace
{
    struct DustPuff
    {
        bn::optional<bn::sprite_ptr> sprite;
        bn::fixed wx = 0, wy = 0;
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
                _atm_bg->set_priority(1);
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

        void spawn_dust(bn::fixed wx, bn::fixed wy)
        {
            for(DustPuff& d : _dust)
            {
                if(d.sprite) { continue; }
                d.sprite = bn::sprite_items::mc_props.create_sprite(0, 0, 12);
                d.sprite->set_bg_priority(1);
                d.sprite->set_z_order(1500);
                d.wx = wx;
                d.wy = wy - 2;
                d.age = 0;
                return;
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
                    bool has_remote, bn::fixed rx, bn::fixed ry, bool frozen)
        {
            // 1. Smooth Pokemon B&W-style damped camera with subtle directional look-ahead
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

            // 2. Atmosphere BG drift & parallax
            if(_atm_bg)
            {
                if(_atm_kind == ATM_CLOUDS)
                {
                    if(!frozen) { _drift_x += bn::fixed(0.22); _drift_y += bn::fixed(0.08); }
                    _atm_bg->set_position(-cam_x * bn::fixed(0.85) - _drift_x,
                                          -cam_y * bn::fixed(0.85) - _drift_y);
                }
                else if(_atm_kind == ATM_SUNBEAMS)
                {
                    _atm_bg->set_position(bn::fixed(map_w / 2) - cam_x,
                                          bn::fixed(map_h / 2) - cam_y);
                }
            }

            // 3. Running dust puffs
            if(!frozen && moving && running)
            {
                if(++_dust_cd >= 9)
                {
                    _dust_cd = 0;
                    spawn_dust(px, py + 12);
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
                d.sprite->set_position(d.wx - cam_x, d.wy - cam_y);
            }

            // 4. Translucent drop shadows under player, NPCs, and peer
            ensure_shadow(_p_shadow);
            _p_shadow->set_position(px - cam_x, py - cam_y + 3);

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
                _npc_shadows[i].set_position(npcs[i].x - cam_x, npcs[i].y - cam_y + 3);
                if(!frozen && npcs[i].running && ((_tick + i * 5) % 14 == 0))
                {
                    spawn_dust(npcs[i].x, npcs[i].y + 12);
                }
            }

            if(has_remote)
            {
                ensure_shadow(_r_shadow);
                _r_shadow->set_position(rx - cam_x, ry - cam_y + 3);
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
