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
        const DialogueNode* nodes;
        int start_node = 0;
        const bn::sprite_item* sprite_item = nullptr;
        int sprite_frame = 0;
        int anim_frames = 1;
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

    constexpr DialogueNode ed_obj_0_nodes[] = {
        say("Welcome to Central Plaza! West leads to Terrain Test, East leads to Second World, and North climbs the Cliff Bridge Trail.", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr DialogueNode ed_obj_1_nodes[] = {
        say("WAFFLES' HOUSE - A cozy cottage in the valley. Step inside anytime to see Harue and Dain!", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr DialogueNode ed_obj_2_nodes[] = {
        say("CLIFF TRAIL: Climb 3 elevation levels to reach the summit! Cross the Lv.1 bridge, or walk right underneath it on Lv.0.", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr Choice ed_obj_3_s0_choices[] = { { "Toss coin", 1 }, { "Just admire", 2 } };
    constexpr DialogueNode ed_obj_3_nodes[] = {
        ask("The Central Plaza Fountain sparkles with cool spring water. Make a wish?", ed_obj_3_s0_choices),
        say("Plink! You tossed a shiny coin into the clear basin. Good luck awaits!", DLG_END, ACT_NONE, DLG_KEEP),
        say("You watch the water dance in the breeze.", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr Choice ed_obj_4_s0_choices[] = { { "Touch it?", 1 }, { "Leave it", 2 } };
    constexpr DialogueNode ed_obj_4_nodes[] = {
        ask("A sturdy supply crate packed with bandages, berries, and spare sparring gloves.", ed_obj_4_s0_choices),
        say("Nothing happened.", DLG_END, ACT_NONE, DLG_KEEP),
        say("You decide to leave the crate", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr DialogueNode ed_obj_5_nodes[] = {
        say("A crackling campfire warming the shaded grotto beneath the bridge. Careful not to step in it!", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr Choice ed_obj_6_s0_choices[] = { { "Open it", 1 }, { "Leave it", 2 } };
    constexpr DialogueNode ed_obj_6_nodes[] = {
        ask("An old treasure chest resting on the Lv.1 cliff overlook! Open it?", ed_obj_6_s0_choices),
        say("Creak... Inside is a single shiny pebble! Honestly, kind of a vibe.", DLG_END, ACT_NONE, 3),
        say("Better leave it for whoever left it here.", DLG_END, ACT_NONE, DLG_KEEP),
        say("Wait... there's a note taped inside: 'IOU 1 shiny gem - Umbreon'", DLG_END, ACT_NONE, 4),
        say("The chest is completely empty now.", DLG_END, ACT_NONE, DLG_KEEP),
    };
    constexpr DialogueNode ed_obj_7_nodes[] = {
        say("SUMMIT MONUMENT (Lv.3): Congratulations on reaching the highest peak in Fluidia!", DLG_END, ACT_NONE, DLG_KEEP),
    };

    constexpr MapObjectDef object_defs[] =
    {
        { "BED:", MAP_HOUSE, 2 * T + 8, 5 * T + 8, 0, house_bed_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8 },
        { "SIGN:", MAP_WORLD, 488, 504, 0, ed_obj_0_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8, true },
        { "SIGN:", MAP_WORLD, 696, 664, 0, ed_obj_1_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8, true },
        { "SIGN:", MAP_WORLD, 312, 456, 0, ed_obj_2_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8, true },
        { "FOUNTAIN:", MAP_WORLD, 568, 544, 0, ed_obj_3_nodes, 0, &bn::sprite_items::ow_fountain, 0, 2, 14, -22, 24, 22, 2, true },
        { "CRATE:", MAP_WORLD, 632, 688, 0, ed_obj_4_nodes, 0, &bn::sprite_items::ow_props, 0, 1, 10, -10, 10, 10, 2, true },
        { "CAMPFIRE:", MAP_WORLD, 456, 312, 0, ed_obj_5_nodes, 0, &bn::sprite_items::ow_props, 2, 2, 10, -10, 10, 10, 2, false },
        { "CHEST:", MAP_WORLD, 264, 344, 1, ed_obj_6_nodes, 0, &bn::sprite_items::ow_props, 1, 1, 10, -10, 10, 10, 2, true },
        { "STATUE:", MAP_WORLD, 472, 88, 3, ed_obj_7_nodes, 0, &bn::sprite_items::ow_props, 4, 1, 10, -10, 10, 10, 2, false },
        { nullptr, MAP_WORLD, 512, 622, 0, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 544, 622, 0, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 592, 622, 0, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 624, 622, 0, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 632, 712, 0, nullptr, 0, &bn::sprite_items::ow_fence, 1, 1, 12, -12, 8, 6, 2, true },
        { nullptr, MAP_WORLD, 696, 712, 0, nullptr, 0, &bn::sprite_items::ow_fence, 1, 1, 12, -12, 8, 6, 2, true },
        { nullptr, MAP_WORLD, 224, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 256, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 320, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 352, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 544, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 576, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 672, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 704, 430, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 592, 336, 1, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 384, 254, 2, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 416, 254, 2, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 496, 254, 2, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 528, 254, 2, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 416, 142, 3, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 512, 142, 3, nullptr, 0, &bn::sprite_items::ow_fence, 0, 1, 12, -12, 16, 6, 2, true },
        { nullptr, MAP_WORLD, 576, 352, 1, nullptr, 0, &bn::sprite_items::ow_fence, 2, 1, 12, -12, 5, 24, 2, true },
    };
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

    inline bool objects_block(int map_id, int level, int cx, int cy, int nx, int ny)
    {
        const int cfy = cy + FEET;
        const int nfy = ny + FEET;
        for(int i = 0; i < object_count; ++i)
        {
            const MapObjectDef& o = object_defs[i];
            if(o.map != map_id || !o.sprite_item || o.col_hw <= 0 || o.level != level) { continue; }

            const bool inside_now = abs_int(nx - o.x) < (o.col_hw + FOOT_HW) &&
                                    nfy >= o.y - o.col_hu && nfy <= o.y + o.col_hd;
            if(!inside_now) { continue; }
            const bool was_inside = abs_int(cx - o.x) < (o.col_hw + FOOT_HW) &&
                                    cfy >= o.y - o.col_hu && cfy <= o.y + o.col_hd;
            if(!was_inside) { return true; }
        }
        return false;
    }

    constexpr int MAX_VISIBLE_OBJECTS = 24;

    class ObjectPool
    {
    public:
        void set_tint(bn::color col, bn::fixed intensity)
        {
            if(intensity <= 0)
            {
                for(bn::optional<bn::sprite_palette_ptr>& p : _pals) { if(p) { p->set_fade(col, 0); } }
                return;
            }
            static const bn::sprite_item* items[3] = {
                &bn::sprite_items::ow_fountain, &bn::sprite_items::ow_props, &bn::sprite_items::ow_fence
            };
            for(int k = 0; k < 3; ++k)
            {
                if(!_pals[k])
                {
                    if(k == 1)
                    {
                        if(bn::sprite_palettes::available_colors_count() >= 16)
                        {
                            _pals[1] = bn::sprite_palette_ptr::create_new(items[1]->palette_item());
                            for(Slot& s : _slots)
                            {
                                if(s.sprite && s.obj_idx >= 0 && object_defs[s.obj_idx].night_affected && object_defs[s.obj_idx].sprite_item == items[1])
                                {
                                    s.sprite->set_palette(*_pals[1]);
                                }
                            }
                        }
                    }
                    else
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
                }
                if(_pals[k]) { _pals[k]->set_fade(col, intensity); }
            }
        }

        void clear()
        {
            for(bn::optional<bn::sprite_palette_ptr>& p : _pals)
            {
                if(p) { p->set_fade(bn::color(0, 0, 0), 0); p.reset(); }
            }
            for(Slot& s : _slots)
            {
                s.sprite.reset();
                s.obj_idx = -1;
                s.shown_frame = -1;
            }
        }

        void update(int map_id, int cam_x, int cam_y, int tick = 0)
        {
            for(Slot& s : _slots)
            {
                if(s.obj_idx < 0) { continue; }
                const MapObjectDef& o = object_defs[s.obj_idx];
                if(o.map != map_id || !onscreen(o, cam_x, cam_y))
                {
                    s.sprite.reset();
                    s.obj_idx = -1;
                    s.shown_frame = -1;
                }
            }

            for(int i = 0; i < object_count; ++i)
            {
                const MapObjectDef& o = object_defs[i];
                if(o.map != map_id || !o.sprite_item || !onscreen(o, cam_x, cam_y)) { continue; }

                if(find_slot(i) < 0)
                {
                    const int slot_idx = free_slot();
                    if(slot_idx < 0) { break; }
                    Slot& s = _slots[slot_idx];
                    s.obj_idx = i;
                    s.shown_frame = o.sprite_frame;
                    s.sprite = o.sprite_item->create_sprite(0, 0, o.sprite_frame);
                    const int pk = pal_slot_for(o.sprite_item);
                    if(o.night_affected && pk >= 0 && _pals[pk]) { s.sprite->set_palette(*_pals[pk]); }
                    s.sprite->set_bg_priority(map_bg_priority(map_id, o.level));
                    s.sprite->set_z_order(-o.y);
                }
            }

            for(Slot& s : _slots)
            {
                if(s.obj_idx >= 0 && s.sprite)
                {
                    const MapObjectDef& o = object_defs[s.obj_idx];
                    if(o.anim_frames > 1)
                    {
                        const int fr = o.sprite_frame + ((tick / o.anim_speed) % o.anim_frames);
                        if(fr != s.shown_frame)
                        {
                            s.shown_frame = fr;
                            s.sprite->set_tiles(o.sprite_item->tiles_item(), fr);
                        }
                    }
                    s.sprite->set_position(o.x - cam_x, o.y + o.anchor_dy - cam_y);
                }
            }
        }

    private:
        struct Slot
        {
            int obj_idx = -1;
            int shown_frame = -1;
            bn::optional<bn::sprite_ptr> sprite;
        };

        Slot _slots[MAX_VISIBLE_OBJECTS];
        bn::optional<bn::sprite_palette_ptr> _pals[3];

        static int pal_slot_for(const bn::sprite_item* item)
        {
            if(item == &bn::sprite_items::ow_fountain) return 0;
            if(item == &bn::sprite_items::ow_props)    return 1;
            if(item == &bn::sprite_items::ow_fence)    return 2;
            return -1;
        }

        static bool onscreen(const MapObjectDef& o, int cam_x, int cam_y)
        {
            return abs_int(o.x - cam_x) <= 156 &&
                   o.y >= cam_y - 116 &&
                   o.y <= cam_y + 124;
        }

        int find_slot(int idx) const
        {
            for(int i = 0; i < MAX_VISIBLE_OBJECTS; ++i)
            {
                if(_slots[i].obj_idx == idx) { return i; }
            }
            return -1;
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
