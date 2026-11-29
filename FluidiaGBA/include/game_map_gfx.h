#ifndef GAME_MAP_GFX_H
#define GAME_MAP_GFX_H

// ================================================================================================
// Unified MapDef table: one entry per MapId handles art, collision, warps, music, stage, & 2.5D FX
// ================================================================================================

namespace
{
    struct MapDef
    {
        const char* name;
        const bn::regular_bg_item* ground_bg;
        const bn::regular_bg_item* top_bg;      // nullptr = none
        const unsigned char* walkable;
        int tiles_w, tiles_h;
        const Warp* warps;
        int warp_count;
        const MusicTrack* music;
        const battle::StageDef* stage;
        const MusicTrack* btl_music;
        int atmosphere;                         // ATM_NONE / ATM_CLOUDS / ATM_SUNBEAMS
    };

    constexpr MapDef map_defs[MAP_COUNT] =
    {
        // MAP_WORLD
        {
            "Grassy Plains",
            &bn::regular_bg_items::world,
            &bn::regular_bg_items::world_top,
            world::walkable, world::tiles_w, world::tiles_h,
            world_warps, sizeof(world_warps) / sizeof(world_warps[0]),
            &game_track, &world_stage, &battle_track,
            ATM_CLOUDS,
        },
        // MAP_WORLD2
        {
            "Second World",
            &bn::regular_bg_items::world2,
            nullptr,
            world2::walkable, world2::tiles_w, world2::tiles_h,
            world2_warps, sizeof(world2_warps) / sizeof(world2_warps[0]),
            &game_track, &world2_stage, &battle_track,
            ATM_CLOUDS,
        },
        // MAP_HOUSE
        {
            "Home",
            &bn::regular_bg_items::house_interior,
            nullptr,
            house_interior::walkable, house_interior::tiles_w, house_interior::tiles_h,
            house_warps, sizeof(house_warps) / sizeof(house_warps[0]),
            &house_track, &house_stage, &battle_track,
            ATM_SUNBEAMS,
        },
        // MAP_WORLD3
        {
            "Terrain Test",
            &bn::regular_bg_items::demo,
            &bn::regular_bg_items::demo_top,
            demo::walkable, demo::tiles_w, demo::tiles_h,
            world3_warps, sizeof(world3_warps) / sizeof(world3_warps[0]),
            &game_track, &world3_stage, &battle_track,
            ATM_CLOUDS,
        },
    };

    inline const MapDef& map_def(int id)
    {
        return map_defs[(id >= 0 && id < MAP_COUNT) ? id : MAP_WORLD];
    }

    inline int map_width(int id)  { return map_def(id).tiles_w * T; }
    inline int map_height(int id) { return map_def(id).tiles_h * T; }
    inline const char* map_name(int id) { return map_def(id).name; }
    inline const MusicTrack& map_music(int id) { return *map_def(id).music; }
    inline const battle::StageDef& map_stage(int id) { return *map_def(id).stage; }
    inline const MusicTrack& battle_music(int id) { return *map_def(id).btl_music; }

    inline bool map_walkable(int id, int px, int py)
    {
        const MapDef& m = map_def(id);
        const int pw = m.tiles_w * T;
        const int ph = m.tiles_h * T;
        if(px < 0 || py < 0 || px >= pw || py >= ph) { return false; }
        return m.walkable[(py / T) * m.tiles_w + (px / T)] != 0;
    }

    inline bn::regular_bg_ptr make_ground(int id)
    {
        return map_def(id).ground_bg->create_bg(0, 0);
    }

    inline bn::optional<bn::regular_bg_ptr> make_top(int id)
    {
        const MapDef& m = map_def(id);
        if(m.top_bg) { return m.top_bg->create_bg(0, 0); }
        return bn::optional<bn::regular_bg_ptr>();
    }

    inline const Warp* map_warps(int id, int& count)
    {
        const MapDef& m = map_def(id);
        count = m.warp_count;
        return m.warps;
    }
}

#endif
