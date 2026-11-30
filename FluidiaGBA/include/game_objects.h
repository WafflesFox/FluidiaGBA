#ifndef GAME_OBJECTS_H
#define GAME_OBJECTS_H

namespace
{
    struct MapObjectDef
    {
        const char* name;                     // header shown in dialogue box (nullptr = non-interactable prop/fence)
        int map;                              // MapId
        int x, y;                             // world pixel anchor (base Y used for Z-sorting!)
        int level;                            // elevation level (0..3)
        const DialogueNode* nodes;            // dialogue lines / choices (nullptr if non-interactable)
        int start_node = 0;
        const bn::sprite_item* sprite_item = nullptr; // nullptr = tilemap art (0 sprites)
        int sprite_frame = 0;
        int anim_frames = 1;                  // >1 = animated sprite
        int anim_speed = 12;                  // frames per animation step
        int anchor_dy = 0;                    // sprite Y offset from base y (negative raises sprite above base)
        int16_t col_hw = 0;                   // solid collision half-width (0 = non-solid)
        int16_t col_hu = 0;                   // solid collision pixels ABOVE y
        int16_t col_hd = 0;                   // solid collision pixels BELOW y
    };

    // ---- OBJECT DIALOGUES ----
    constexpr DialogueNode sign_plaza_nodes[] =
    {
        say("Welcome to Central Plaza! West leads to Terrain Test, East leads to Second World, and North climbs the Cliff Bridge Trail."),
    };

    constexpr DialogueNode sign_house_nodes[] =
    {
        say("WAFFLES' HOUSE - A cozy cottage in the valley. Step inside anytime to see Harue and Dain!"),
    };

    constexpr DialogueNode sign_cliff_nodes[] =
    {
        say("CLIFF TRAIL: Climb 3 elevation levels to reach the summit! Cross the Lv.1 bridge, or walk right underneath it on Lv.0."),
    };

    constexpr Choice fountain_choices[] = { { "Toss coin", 1 }, { "Just admire", 2 } };
    constexpr DialogueNode fountain_nodes[] =
    {
        ask("The Central Plaza Fountain sparkles with cool spring water. Make a wish?", fountain_choices),
        say("Plink! You tossed a shiny coin into the clear basin. Good luck awaits!"),
        say("You watch the water dance in the breeze."),
    };

    constexpr DialogueNode crate_nodes[] =
    {
        say("A sturdy supply crate packed with bandages, berries, and spare sparring gloves."),
    };

    constexpr Choice chest_choices[] = { { "Open it", 1 }, { "Leave it", 2 } };
    constexpr DialogueNode chest_nodes[] =
    {
        ask("An old treasure chest resting on the Lv.1 cliff overlook! Open it?", chest_choices),
        say("Creak... Inside is a single shiny pebble! Honestly, kind of a vibe."),
        say("Better leave it for whoever left it here."),
    };

    constexpr DialogueNode campfire_nodes[] =
    {
        say("A crackling campfire warming the shaded grotto beneath the bridge. Careful not to step in it!"),
    };

    constexpr DialogueNode monument_nodes[] =
    {
        say("SUMMIT MONUMENT (Lv.3): Congratulations on reaching the highest peak in Fluidia!"),
    };

    constexpr DialogueNode house_bed_nodes[] =
    {
        say("A comfy bed in the corner. Tempting... maybe after one more battle!"),
    };

    // ---- COMPACT HELPERS ----
    constexpr MapObjectDef make_sign(int map, int tx, int ty, int level, const DialogueNode* nodes)
    {
        return MapObjectDef{ "SIGN:", map, tx * T + T / 2, ty * T + T / 2, level, nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8 };
    }

    constexpr MapObjectDef make_fence_h(int map, int wx, int wy, int level, bool short_fence = false)
    {
        return MapObjectDef{
            nullptr, map, wx, wy, level, nullptr, 0,
            &bn::sprite_items::ow_fence, short_fence ? 1 : 0, 1, 12, -12,
            short_fence ? int16_t(8) : int16_t(16), 6, 2
        };
    }

    constexpr MapObjectDef make_fence_v(int map, int wx, int wy, int level)
    {
        return MapObjectDef{
            nullptr, map, wx, wy, level, nullptr, 0,
            &bn::sprite_items::ow_fence, 2, 1, 12, -12,
            5, 24, 2
        };
    }

    constexpr MapObjectDef make_prop(const char* name, int map, int wx, int wy, int level,
                                     const DialogueNode* nodes, int frame, int anim = 1)
    {
        return MapObjectDef{
            name, map, wx, wy, level, nodes, 0,
            &bn::sprite_items::ow_props, frame, anim, 10, -10,
            10, 10, 2
        };
    }

    // ---- WORLD OBJECT TABLE ----
    constexpr MapObjectDef object_defs[] =
    {
        // Tile-baked Signs (0 sprites)
        make_sign(MAP_WORLD, 30, 31, 0, sign_plaza_nodes),
        make_sign(MAP_WORLD, 43, 41, 0, sign_house_nodes),
        make_sign(MAP_WORLD, 19, 28, 0, sign_cliff_nodes),

        // Big 64x64 Animated Fountain in Central Plaza
        {
            "FOUNTAIN:", MAP_WORLD, 35 * T + 8, 36 * T + 12, 0, fountain_nodes, 0,
            &bn::sprite_items::ow_fountain, 0, 2, 14, -22, 24, 22, 2
        },

        // Varied Sprite Props across Levels 0..3
        make_prop("CRATE:",    MAP_WORLD, 39 * T + 8, 43 * T,     0, crate_nodes,    0),
        make_prop("CAMPFIRE:", MAP_WORLD, 28 * T + 8, 19 * T + 8, 0, campfire_nodes, 2, 2),
        make_prop("CHEST:",    MAP_WORLD, 16 * T + 8, 21 * T + 8, 1, chest_nodes,    1),
        make_prop("STATUE:",   MAP_WORLD, 29 * T + 8,  5 * T + 8, 3, monument_nodes, 4),

        // House indoor interactable
        MapObjectDef{ "BED:", MAP_HOUSE, 2 * T + 8, 5 * T + 8, 0, house_bed_nodes, 0, nullptr, 0, 1, 12, 0, 8, 8, 8 },

        // Z-Layered Fences on Level 0 Plaza & Garden (walk behind AND in front!)
        make_fence_h(MAP_WORLD, 32 * T, 39 * T - 2, 0),
        make_fence_h(MAP_WORLD, 34 * T, 39 * T - 2, 0),
        make_fence_h(MAP_WORLD, 37 * T, 39 * T - 2, 0),
        make_fence_h(MAP_WORLD, 39 * T, 39 * T - 2, 0),
        make_fence_h(MAP_WORLD, 39 * T + 8, 44 * T + 8, 0, true),
        make_fence_h(MAP_WORLD, 43 * T + 8, 44 * T + 8, 0, true),

        // Z-Layered Fences on Level 1 Cliffs (overlooking Level 0, leaving stairs open!)
        make_fence_h(MAP_WORLD, 14 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 16 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 20 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 22 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 34 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 36 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 42 * T, 27 * T - 2, 1),
        make_fence_h(MAP_WORLD, 44 * T, 27 * T - 2, 1),
        // Mid-plateau corral fence on Level 1 East Plateau (test walking front & behind on a cliff!)
        make_fence_h(MAP_WORLD, 37 * T, 21 * T, 1),
        make_fence_v(MAP_WORLD, 36 * T, 22 * T, 1),

        // Z-Layered Fences on Level 2 & Level 3 Cliffs
        make_fence_h(MAP_WORLD, 24 * T, 16 * T - 2, 2),
        make_fence_h(MAP_WORLD, 26 * T, 16 * T - 2, 2),
        make_fence_h(MAP_WORLD, 31 * T, 16 * T - 2, 2),
        make_fence_h(MAP_WORLD, 33 * T, 16 * T - 2, 2),
        make_fence_h(MAP_WORLD, 26 * T,  9 * T - 2, 3),
        make_fence_h(MAP_WORLD, 32 * T,  9 * T - 2, 3),
    };
    constexpr int object_count = sizeof(object_defs) / sizeof(object_defs[0]);

    // Distance from player feet to the closest point on the object's footprint box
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

    // Offscreen-culled sprite pool for big objects, props, and Z-layered fences
    constexpr int MAX_VISIBLE_OBJECTS = 24;

    class ObjectPool
    {
    public:
        void clear()
        {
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
