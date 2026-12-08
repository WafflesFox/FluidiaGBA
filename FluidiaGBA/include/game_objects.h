#ifndef GAME_OBJECTS_H
#define GAME_OBJECTS_H

namespace
{
    struct MapObjectDef
    {
        const char* name;
        int map;
        int x, y;
        int level;
        DialogueScript nodes;
        int start_node = 0;
        const bn::sprite_item* sprite_item = nullptr;
        int sprite_frame = 0;
        int anim_frames = 1;        // 0 = cycle all graphics_count() frames
        int anim_speed = 12;
        int anchor_dy = 0;
        int16_t col_hw = 0;
        int16_t col_hu = 0;
        int16_t col_hd = 0;
        bool night_affected = true;
    };

    constexpr DialogueNode house_bed_nodes[] =
    {
        say("A comfy bed in the corner. Tempting... maybe after one more battle!"),
    };
    constexpr DialogueNode town_sign_nodes[] =
    {
        say("FLUIDIA TOWN. Population: Furple. West: Whisper Woods. Bar: north, the dark tavern."),
    };
    constexpr DialogueNode lobby_sign_nodes[] =
    {
        say("BATTLE LOBBY. Link two consoles with a cable, walk next to the other player and press A to challenge them."),
    };
    constexpr DialogueNode bar_shelf_nodes[] =
    {
        say("Rows of colorful bottles. None of them are for you. (Shop coming soon!)"),
    };
    constexpr DialogueNode fountain_nodes[] =
    {
        say("A crystal-clear stone fountain at the heart of Fluidia Town. The water sparkles peacefully."),
    };
    constexpr DialogueNode notice_board_nodes[] =
    {
        say("NOTICE BOARD: Welcome to Fluidia Town! Visit the Bar up north or relax by the South Park pond."),
    };
    constexpr DialogueNode chest_town_nodes[] =
    {
        say("A sturdy wooden chest tucked away in the garden! ...Empty for now, maybe it will hold loot later!"),
    };
    constexpr DialogueNode chest_forest_nodes[] =
    {
        say("A forgotten supply chest in Whisper Woods! Nothing inside right now."),
    };
    constexpr DialogueNode campfire_nodes[] =
    {
        say("A warm crackling campfire. Nice and toasty!"),
    };
    constexpr DialogueNode mailbox_waffles_nodes[] = { say("MAILBOX: Waffles's House. Smells faintly of syrup.") };
    constexpr DialogueNode mailbox_filip_nodes[]   = { say("MAILBOX: Filip's House. Covered in cute stickers.") };
    constexpr DialogueNode mailbox_umbreon_nodes[] = { say("MAILBOX: Umbreon's House. A tiny Minecraft torch is taped to it.") };
    constexpr DialogueNode mailbox_harue_nodes[]   = { say("MAILBOX: Harue's House. Neat and spotless.") };
    constexpr DialogueNode mailbox_dain_nodes[]    = { say("MAILBOX: Dain's House. Recipe magazines are peeking out.") };
    constexpr DialogueNode mailbox_rodgey_nodes[]  = { say("MAILBOX: Rodgey's House. Scratched up from practice swings.") };
    constexpr DialogueNode mailbox_dhenzel_nodes[] = { say("MAILBOX: Dhenzel's House. Decorated with pressed leaves.") };

#define HOME_BED(map_id) { "BED:", map_id, 3 * T, 3 * T, 0, house_bed_nodes, 0, nullptr, 0, 1, 12, 0, 12, 8, 8, true }
#define DECOR(nm, mp, px, py, dlg, fr, af, sp, hw, hu, hd, ngt) { nm, mp, px, py, 0, dlg, 0, &bn::sprite_items::ow_decor, fr, af, sp, -12, hw, hu, hd, ngt }
#define CHEST(mp, px, py, dlg) { "CHEST:", mp, px, py, 0, dlg, 0, &bn::sprite_items::ow_props, 0, 1, 12, -12, 7, 6, 4, true }
#define FENCE(mp, px, py) { "", mp, px, py, 0, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 8, 5, 4, true }

    constexpr MapObjectDef object_defs[] =
    {
        { "SIGN:", MAP_TOWN,  25 * T + 8, 19 * T + 8, 0, town_sign_nodes,  0, nullptr, 0, 1, 12, 0, 8, 8, 8, true },
        { "SIGN:", MAP_LOBBY,  9 * T + 8,  2 * T + 8, 0, lobby_sign_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8, false },
        { "SHELF:", MAP_BAR,   9 * T + 8,  2 * T + 8, 0, bar_shelf_nodes,  0, nullptr, 0, 1, 12, 0, 40, 8, 8, false },
        HOME_BED(MAP_HOME_WAFFLES), HOME_BED(MAP_HOME_FILIP), HOME_BED(MAP_HOME_UMBREON), HOME_BED(MAP_HOME_HARUE),
        HOME_BED(MAP_HOME_DAIN), HOME_BED(MAP_HOME_RODGEY), HOME_BED(MAP_HOME_DHENZEL),

        { "FOUNTAIN:", MAP_TOWN, 29 * T, 22 * T, 0, fountain_nodes, 0, &bn::sprite_items::ow_fountain, 0, 0, 10, -24, 12, 16, 8, true },

        CHEST(MAP_TOWN,   11 * T + 8, 28 * T + 8, chest_town_nodes),
        CHEST(MAP_FOREST,  7 * T + 8, 11 * T + 8, chest_forest_nodes),
        CHEST(MAP_FOREST, 42 * T + 8, 23 * T + 8, chest_forest_nodes),

        FENCE(MAP_TOWN,  9 * T + 8, 24 * T + 8),
        FENCE(MAP_TOWN, 10 * T + 8, 24 * T + 8),
        FENCE(MAP_TOWN, 11 * T + 8, 24 * T + 8),
        FENCE(MAP_TOWN, 12 * T + 8, 24 * T + 8),
        FENCE(MAP_TOWN, 18 * T + 8, 35 * T + 8),
        FENCE(MAP_TOWN, 18 * T + 8, 36 * T + 8),
        FENCE(MAP_TOWN, 27 * T + 8, 35 * T + 8),
        FENCE(MAP_TOWN, 27 * T + 8, 36 * T + 8),

        DECOR("", MAP_TOWN, 24 * T + 8, 18 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),
        DECOR("", MAP_TOWN, 33 * T + 8, 18 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),
        DECOR("", MAP_TOWN, 24 * T + 8, 25 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),
        DECOR("", MAP_TOWN, 33 * T + 8, 25 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),
        DECOR("", MAP_TOWN, 20 * T + 8, 36 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),
        DECOR("", MAP_TOWN, 25 * T + 8, 36 * T + 8, nullptr, 0, 1, 12, 12, 6, 4, true),

        DECOR("", MAP_TOWN, 28 * T + 8, 10 * T + 8, nullptr, 1, 1, 12, 11, 8, 4, true),
        DECOR("", MAP_TOWN, 36 * T + 8, 10 * T + 8, nullptr, 1, 1, 12, 11, 8, 4, true),
        DECOR("", MAP_TOWN, 46 * T + 8, 10 * T + 8, nullptr, 1, 1, 12, 11, 8, 4, true),

        DECOR("", MAP_TOWN, 23 * T + 8, 17 * T + 8, nullptr, 2, 1, 12, 10, 6, 4, true),
        DECOR("", MAP_TOWN, 34 * T + 8, 17 * T + 8, nullptr, 2, 1, 12, 10, 6, 4, true),
        DECOR("", MAP_TOWN, 19 * T + 8, 19 * T + 8, nullptr, 2, 1, 12, 10, 6, 4, true),
        DECOR("", MAP_TOWN, 19 * T + 8, 24 * T + 8, nullptr, 2, 1, 12, 10, 6, 4, true),

        DECOR("MAILBOX:", MAP_TOWN,  8 * T + 8, 10 * T + 10, mailbox_waffles_nodes, 3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN, 16 * T + 8, 10 * T + 10, mailbox_filip_nodes,   3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN, 24 * T + 8, 10 * T + 10, mailbox_umbreon_nodes, 3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN, 44 * T + 8, 10 * T + 10, mailbox_harue_nodes,   3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN, 51 * T + 8, 10 * T + 10, mailbox_dain_nodes,    3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN,  8 * T + 8, 18 * T + 10, mailbox_rodgey_nodes,  3, 1, 12, 5, 6, 4, true),
        DECOR("MAILBOX:", MAP_TOWN, 44 * T + 8, 18 * T + 10, mailbox_dhenzel_nodes, 3, 1, 12, 5, 6, 4, true),

        DECOR("BOARD:", MAP_TOWN, 27 * T + 8, 14 * T + 8, notice_board_nodes, 4, 1, 12, 10, 6, 4, true),
        DECOR("",       MAP_TOWN, 22 * T + 8, 38 * T + 8, nullptr, 7, 1, 12, 12, 8, 4, true),
        DECOR("FIRE:",  MAP_TOWN, 46 * T + 8, 39 * T + 8, campfire_nodes, 5, 2, 10, 9, 6, 4, false),

        DECOR("FIRE:",  MAP_FOREST, 42 * T + 8, 25 * T + 8, campfire_nodes, 5, 2, 10, 9, 6, 4, false),
        DECOR("",       MAP_FOREST,  9 * T + 8, 11 * T + 8, nullptr, 7, 1, 12, 12, 8, 4, true),
    };
#undef HOME_BED
#undef DECOR
#undef CHEST
#undef FENCE

    constexpr int object_count = sizeof(object_defs) / sizeof(object_defs[0]);
    uint8_t obj_start_node[object_count > 0 ? object_count : 1] = {};

    inline void init_object_saves()
    {
        for(int i = 0; i < object_count; ++i)
        {
            obj_start_node[i] = uint8_t(object_defs[i].start_node);
        }
    }

    inline int object_box_dist(const MapObjectDef& o, int px, int py_feet)
    {
        const int cx = (px < o.x - o.col_hw) ? (o.x - o.col_hw) : ((px > o.x + o.col_hw) ? (o.x + o.col_hw) : px);
        const int cy = (py_feet < o.y - o.col_hu) ? (o.y - o.col_hu) : ((py_feet > o.y + o.col_hd) ? (o.y + o.col_hd) : py_feet);
        return abs_int(px - cx) + abs_int(py_feet - cy);
    }

    inline const MapObjectDef* object_in_reach(int map_id, int player_x, int player_y, int player_level)
    {
        const MapObjectDef* best = nullptr;
        int best_dist = 9999;
        const int py = player_y + FEET;

        for(int i = 0; i < object_count; ++i)
        {
            const MapObjectDef& o = object_defs[i];
            if(o.map != map_id || !o.nodes || o.level != player_level) { continue; }
            const int d = object_box_dist(o, player_x, py);
            if(d <= 16 && d < best_dist)
            {
                best = &o;
                best_dist = d;
            }
        }
        return best;
    }

    inline bool houses_block(int map_id, int level, int cx, int cy, int nx, int ny)
    {
        if(map_id != MAP_TOWN || level != 0 || ny > 304) { return false; }
        const int cfy = cy + FEET;
        const int nfy = ny + FEET;
        constexpr int n_stamps = int(sizeof(map_town::stamps) / sizeof(map_town::stamps[0]));
        for(int i = 0; i < n_stamps; ++i)
        {
            const Stamp& s = map_town::stamps[i];
            if(s.kind == STAMP_NONE) { continue; }
            const int dx = stamp_door_x(s) * T + 8;
            const int hw = (s.kind == STAMP_BAR) ? 54 : 30;
            if(abs_int(nx - dx) >= (hw + FOOT_HW)) { continue; }
            const int dy = (stamp_door_y(s) + 1) * T;
            if(abs_int(nx - dx) < 6 && nfy >= dy - 16) { continue; }
            const bool inside_now = nfy >= dy - 26 && nfy <= dy;
            if(!inside_now) { continue; }
            const bool was_inside = abs_int(cx - dx) < (hw + FOOT_HW) && cfy >= dy - 26 && cfy <= dy;
            if(!was_inside) { return true; }
        }
        return false;
    }

    inline bool objects_block(int map_id, int level, int cx, int cy, int nx, int ny)
    {
        if(map_id != MAP_TOWN && map_id != MAP_FOREST) { return false; }
        if(houses_block(map_id, level, cx, cy, nx, ny)) { return true; }

        static int cached_map = -1;
        static uint8_t col_idx[object_count] = {};
        static int col_cnt = 0;
        if(map_id != cached_map)
        {
            cached_map = map_id;
            col_cnt = 0;
            for(int i = 0; i < object_count; ++i)
            {
                if(object_defs[i].map == map_id && object_defs[i].sprite_item && object_defs[i].col_hw > 0)
                {
                    col_idx[col_cnt++] = uint8_t(i);
                }
            }
        }

        const int cfy = cy + FEET;
        const int nfy = ny + FEET;
        for(int m = 0; m < col_cnt; ++m)
        {
            const MapObjectDef& o = object_defs[col_idx[m]];
            if(o.level != level) { continue; }
            if(abs_int(nx - o.x) >= (o.col_hw + FOOT_HW)) { continue; }
            const bool inside_now = nfy >= o.y - o.col_hu && nfy <= o.y + o.col_hd;
            if(!inside_now) { continue; }
            const bool was_inside = abs_int(cx - o.x) < (o.col_hw + FOOT_HW) &&
                                    cfy >= o.y - o.col_hu && cfy <= o.y + o.col_hd;
            if(!was_inside) { return true; }
        }
        return false;
    }

    class HousePool
    {
    public:
        static constexpr int MAX_HOUSES = 8;

        void set_tint(bn::color col, bn::fixed intensity)
        {
            const int rgb = col.red() | (col.green() << 5) | (col.blue() << 10);
            const int amt = intensity.data();
            if(rgb == _tint_rgb && amt == _tint_amt) { return; }
            if(!_pal)
            {
                for(int i = 0; i < MAX_HOUSES; ++i)
                {
                    if(_spr[i][0]) { _pal = _spr[i][0]->palette(); break; }
                    if(_spr[i][1]) { _pal = _spr[i][1]->palette(); break; }
                }
            }
            if(_pal)
            {
                _pal->set_fade(col, intensity);
                _tint_rgb = rgb;
                _tint_amt = amt;
            }
        }

        void clear()
        {
            if(_pal) { _pal->set_fade(bn::color(0, 0, 0), 0); _pal.reset(); }
            for(int i = 0; i < MAX_HOUSES; ++i)
            {
                _spr[i][0].reset();
                _spr[i][1].reset();
                _sx[i][0] = _sx[i][1] = -9999;
                _sy[i][0] = _sy[i][1] = -9999;
            }
            _last_map = -1;
            _last_cx = -9999;
            _last_cy = -9999;
            _tint_rgb = -1;
            _tint_amt = -1;
        }

        void update(int map_id, int cam_x, int cam_y)
        {
            if(map_id != MAP_TOWN)
            {
                if(_last_map >= 0) { clear(); }
                return;
            }
            static constexpr int house_frame[MAX_HOUSES] = { 0, 1, 2, 7, 3, 4, 5, 6 };
            constexpr int n_stamps = int(sizeof(map_town::stamps) / sizeof(map_town::stamps[0]));
            const bool rescan = (map_id != _last_map) || cam_x != _last_cx || cam_y != _last_cy;
            if(rescan)
            {
                _last_map = map_id;
                _last_cx = cam_x;
                _last_cy = cam_y;
                for(int i = 0; i < n_stamps && i < MAX_HOUSES; ++i)
                {
                    const Stamp& s = map_town::stamps[i];
                    if(s.kind == STAMP_NONE) { continue; }
                    const int dx = stamp_door_x(s) * T + 8;
                    const int dy = (stamp_door_y(s) + 1) * T;
                    const int cy = dy - 32;
                    const bool vis_y = abs_int(cy - cam_y) <= 113;

                    if(s.kind == STAMP_BAR)
                    {
                        const bool vis_l = vis_y && abs_int((dx - 24) - cam_x) <= 153;
                        const bool vis_r = vis_y && abs_int((dx + 24) - cam_x) <= 153;
                        if(!vis_l) { _spr[i][0].reset(); _sx[i][0] = -9999; }
                        else if(!_spr[i][0])
                        {
                            _spr[i][0] = bn::sprite_items::ow_houses.create_sprite(0, 0, 7);
                            _spr[i][0]->set_bg_priority(2);
                            _spr[i][0]->set_z_order(-(dy - 4));
                            if(_pal) { _spr[i][0]->set_palette(*_pal); }
                            else     { _tint_rgb = -1; }
                            _sx[i][0] = -9999;
                        }
                        if(!vis_r) { _spr[i][1].reset(); _sx[i][1] = -9999; }
                        else if(!_spr[i][1])
                        {
                            _spr[i][1] = bn::sprite_items::ow_houses.create_sprite(0, 0, 8);
                            _spr[i][1]->set_bg_priority(2);
                            _spr[i][1]->set_z_order(-(dy - 4));
                            if(_pal) { _spr[i][1]->set_palette(*_pal); }
                            else     { _tint_rgb = -1; }
                            _sx[i][1] = -9999;
                        }
                    }
                    else
                    {
                        const bool vis = vis_y && abs_int(dx - cam_x) <= 153;
                        if(!vis) { _spr[i][0].reset(); _sx[i][0] = -9999; }
                        else if(!_spr[i][0])
                        {
                            _spr[i][0] = bn::sprite_items::ow_houses.create_sprite(0, 0, house_frame[i]);
                            _spr[i][0]->set_bg_priority(2);
                            _spr[i][0]->set_z_order(-(dy - 4));
                            if(_pal) { _spr[i][0]->set_palette(*_pal); }
                            else     { _tint_rgb = -1; }
                            _sx[i][0] = -9999;
                        }
                    }
                }
            }

            for(int i = 0; i < n_stamps && i < MAX_HOUSES; ++i)
            {
                if(!_spr[i][0] && !_spr[i][1]) { continue; }
                const Stamp& s = map_town::stamps[i];
                const int dx = stamp_door_x(s) * T + 8;
                const int dy = (stamp_door_y(s) + 1) * T;
                const int nsy = (dy - 32) - cam_y;
                if(s.kind == STAMP_BAR)
                {
                    if(_spr[i][0])
                    {
                        const int lx = dx - 24 - cam_x;
                        if(lx != _sx[i][0] || nsy != _sy[i][0])
                        {
                            _sx[i][0] = int16_t(lx); _sy[i][0] = int16_t(nsy);
                            _spr[i][0]->set_position(lx, nsy);
                        }
                    }
                    if(_spr[i][1])
                    {
                        const int rx = dx + 24 - cam_x;
                        if(rx != _sx[i][1] || nsy != _sy[i][1])
                        {
                            _sx[i][1] = int16_t(rx); _sy[i][1] = int16_t(nsy);
                            _spr[i][1]->set_position(rx, nsy);
                        }
                    }
                }
                else if(_spr[i][0])
                {
                    const int nsx = dx - cam_x;
                    if(nsx != _sx[i][0] || nsy != _sy[i][0])
                    {
                        _sx[i][0] = int16_t(nsx); _sy[i][0] = int16_t(nsy);
                        _spr[i][0]->set_position(nsx, nsy);
                    }
                }
            }
        }

    private:
        bn::optional<bn::sprite_ptr> _spr[MAX_HOUSES][2];
        int16_t _sx[MAX_HOUSES][2] = {};
        int16_t _sy[MAX_HOUSES][2] = {};
        bn::optional<bn::sprite_palette_ptr> _pal;
        int _last_map = -1;
        int _last_cx = -9999, _last_cy = -9999;
        int _tint_rgb = -1, _tint_amt = -1;
    };

    constexpr int MAX_VISIBLE_OBJECTS = 32;

    class ObjectPool
    {
    public:
        ObjectPool()
        {
            for(int i = 0; i < object_count; ++i) { _slot_of[i] = -1; }
        }

        void set_tint(bn::color col, bn::fixed intensity)
        {
            _houses.set_tint(col, intensity);
            const int rgb = col.red() | (col.green() << 5) | (col.blue() << 10);
            const int amt = intensity.data();

            if(intensity <= 0)
            {
                for(int k = 0; k < 4; ++k)
                {
                    if(_pals[k] && (_pal_rgb[k] != rgb || _pal_amt[k] != 0))
                    {
                        _pals[k]->set_fade(col, 0);
                        _pal_rgb[k] = rgb;
                        _pal_amt[k] = 0;
                    }
                }
                return;
            }
            static const bn::sprite_item* items[4] = {
                &bn::sprite_items::ow_fountain, &bn::sprite_items::ow_props, &bn::sprite_items::ow_fence, &bn::sprite_items::ow_decor
            };
            for(int k = 0; k < 4; ++k)
            {
                if(_pal_rgb[k] == rgb && _pal_amt[k] == amt) { continue; }
                if(!_pals[k])
                {
                    for(Slot& s : _slots)
                    {
                        if(s.sprite && s.obj_idx >= 0 && object_defs[s.obj_idx].night_affected && object_defs[s.obj_idx].sprite_item == items[k])
                        {
                            _pals[k] = s.sprite->palette();
                            break;
                        }
                    }
                }
                if(_pals[k])
                {
                    _pals[k]->set_fade(col, intensity);
                    _pal_rgb[k] = rgb;
                    _pal_amt[k] = amt;
                }
            }
        }

        void clear()
        {
            _houses.clear();
            for(bn::optional<bn::sprite_palette_ptr>& p : _pals)
            {
                if(p) { p->set_fade(bn::color(0, 0, 0), 0); p.reset(); }
            }
            for(Slot& s : _slots)
            {
                s.sprite.reset();
                s.obj_idx = -1;
                s.shown_frame = -1;
                s.sx = -9999;
                s.sy = -9999;
            }
            for(int i = 0; i < object_count; ++i) { _slot_of[i] = -1; }
            for(int k = 0; k < 4; ++k) { _pal_rgb[k] = -1; _pal_amt[k] = -1; }
            _last_map = -1;
            _map_obj_count = 0;
            _last_cx = -9999;
            _last_cy = -9999;
        }

        void update(int map_id, int cam_x, int cam_y, int tick = 0)
        {
            _houses.update(map_id, cam_x, cam_y);

            if(map_id != _last_map)
            {
                _last_map = map_id;
                _map_obj_count = 0;
                for(int i = 0; i < object_count; ++i)
                {
                    if(object_defs[i].map == map_id && object_defs[i].sprite_item)
                    {
                        _map_objs[_map_obj_count++] = uint8_t(i);
                    }
                }
                _last_cx = -9999;
            }

            if(cam_x != _last_cx || cam_y != _last_cy)
            {
                _last_cx = cam_x;
                _last_cy = cam_y;

                for(Slot& s : _slots)
                {
                    if(s.obj_idx < 0) { continue; }
                    const MapObjectDef& o = object_defs[s.obj_idx];
                    if(o.map != map_id || !onscreen(o, cam_x, cam_y))
                    {
                        _slot_of[s.obj_idx] = -1;
                        s.sprite.reset();
                        s.obj_idx = -1;
                        s.shown_frame = -1;
                        s.sx = -9999;
                    }
                }

                for(int m = 0; m < _map_obj_count; ++m)
                {
                    const int i = _map_objs[m];
                    if(_slot_of[i] >= 0) { continue; }
                    const MapObjectDef& o = object_defs[i];
                    if(!onscreen(o, cam_x, cam_y)) { continue; }

                    const int slot_idx = free_slot();
                    if(slot_idx < 0) { break; }
                    Slot& s = _slots[slot_idx];
                    const int gcnt = o.sprite_item->tiles_item().graphics_count();
                    const int fr = (o.sprite_frame >= 0 && o.sprite_frame < gcnt) ? o.sprite_frame : 0;
                    _slot_of[i] = int8_t(slot_idx);
                    s.obj_idx = i;
                    s.shown_frame = fr;
                    s.sx = -9999;
                    if(o.sprite_item == &bn::sprite_items::ow_decor)
                    {
                        s.sprite = bn::sprite_ptr::create(
                            o.sprite_item->shape_size(),
                            o.sprite_item->tiles_item().create_tiles(fr),
                            bn::sprite_items::ow_houses.palette_item().create_palette());
                    }
                    else
                    {
                        s.sprite = o.sprite_item->create_sprite(0, 0, fr);
                    }
                    const int pk = pal_slot_for(o.sprite_item);
                    if(o.night_affected && pk >= 0 && _pals[pk]) { s.sprite->set_palette(*_pals[pk]); }
                    else if(o.night_affected && pk >= 0)           { _pal_rgb[pk] = -1; }
                    s.sprite->set_bg_priority(map_bg_priority(map_id, o.level));
                    s.sprite->set_z_order(-o.y);
                }
            }

            for(Slot& s : _slots)
            {
                if(s.obj_idx >= 0 && s.sprite)
                {
                    const MapObjectDef& o = object_defs[s.obj_idx];
                    if(o.anim_frames != 1)
                    {
                        const int gcnt = o.sprite_item->tiles_item().graphics_count();
                        const int base_fr = (o.sprite_frame >= 0 && o.sprite_frame < gcnt) ? o.sprite_frame : 0;
                        const int a_cnt = (o.anim_frames == 0) ? gcnt : o.anim_frames;
                        if(a_cnt > 1 && gcnt > 1)
                        {
                            const int fr = (base_fr + ((tick / o.anim_speed) % a_cnt)) % gcnt;
                            if(fr != s.shown_frame)
                            {
                                s.shown_frame = fr;
                                s.sprite->set_tiles(o.sprite_item->tiles_item(), fr);
                            }
                        }
                    }
                    const int nsx = o.x - cam_x;
                    const int nsy = o.y + o.anchor_dy - cam_y;
                    if(nsx != s.sx || nsy != s.sy)
                    {
                        s.sx = int16_t(nsx);
                        s.sy = int16_t(nsy);
                        s.sprite->set_position(nsx, nsy);
                    }
                }
            }
        }

    private:
        struct Slot
        {
            int obj_idx = -1;
            int shown_frame = -1;
            int16_t sx = -9999, sy = -9999;
            bn::optional<bn::sprite_ptr> sprite;
        };

        Slot _slots[MAX_VISIBLE_OBJECTS];
        int8_t _slot_of[object_count];
        uint8_t _map_objs[object_count] = {};
        int _map_obj_count = 0;
        bn::optional<bn::sprite_palette_ptr> _pals[4];
        HousePool _houses;
        int _last_map = -1;
        int _last_cx = -9999, _last_cy = -9999;
        int _pal_rgb[4] = {-1,-1,-1,-1};
        int _pal_amt[4] = {-1,-1,-1,-1};

        static int pal_slot_for(const bn::sprite_item* item)
        {
            if(item == &bn::sprite_items::ow_fountain) return 0;
            if(item == &bn::sprite_items::ow_props)    return 1;
            if(item == &bn::sprite_items::ow_fence)    return 2;
            if(item == &bn::sprite_items::ow_decor)    return 3;
            return -1;
        }

        static bool onscreen(const MapObjectDef& o, int cam_x, int cam_y)
        {
            int hw = 16, hh = 16;
            if(o.sprite_item == &bn::sprite_items::ow_fountain) { hw = 16; hh = 32; }
            else if(o.sprite_item == &bn::sprite_items::ow_props) { hw = 8; hh = 16; }
            else if(o.sprite_item == &bn::sprite_items::ow_fence) { hw = 8; hh = 16; }
            return abs_int(o.x - cam_x) <= (121 + hw) &&
                   abs_int((o.y + o.anchor_dy) - cam_y) <= (81 + hh);
        }

        int free_slot() const
        {
            for(int i = 0; i < MAX_VISIBLE_OBJECTS; ++i)
            {
                if(_slots[i].obj_idx < 0) { return i; }
            }
            return -1;
        }
    };
}

#endif
