#ifndef GAME_MAP_GFX_H
#define GAME_MAP_GFX_H

namespace
{
    struct MapDef
    {
        const char* name;
        const bn::regular_bg_item* ground_bg;
        const bn::regular_bg_item* top_bg;
        const unsigned char* walkable;
        int tiles_w, tiles_h;
        const Warp* warps;
        int warp_count;
        const MusicTrack* music;
        const battle::StageDef* stage;
        const MusicTrack* btl_music;
        int atmosphere;
        const TileMapDef* tilemap = nullptr;
        const TreeDef* trees = nullptr;
        int tree_count = 0;
        bool night_affected = true;
    };

    constexpr MapDef map_defs[MAP_COUNT] =
    {
        {
            "Grassy Plains",
            nullptr,
            nullptr,
            nullptr, world::tiles_w, world::tiles_h,
            world_warps, sizeof(world_warps) / sizeof(world_warps[0]),
            nullptr, &world_stage, nullptr,
            ATM_CLOUDS,
            &world::tilemap,
            world::trees, world::tree_count,
        },
        {
            "Second World",
            &bn::regular_bg_items::world2,
            nullptr,
            world2::walkable, world2::tiles_w, world2::tiles_h,
            world2_warps, sizeof(world2_warps) / sizeof(world2_warps[0]),
            nullptr, &world2_stage, nullptr,
            ATM_CLOUDS,
        },
        {
            "Home",
            &bn::regular_bg_items::house_interior,
            nullptr,
            house_interior::walkable, house_interior::tiles_w, house_interior::tiles_h,
            house_warps, sizeof(house_warps) / sizeof(house_warps[0]),
            &house_track, &house_stage, nullptr,
            ATM_SUNBEAMS,
            nullptr, nullptr, 0, false,
        },
        {
            "Terrain Test",
            &bn::regular_bg_items::demo,
            &bn::regular_bg_items::demo_top,
            demo::walkable, demo::tiles_w, demo::tiles_h,
            world3_warps, sizeof(world3_warps) / sizeof(world3_warps[0]),
            nullptr, &world3_stage, nullptr,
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

    inline void play_battle_music(MusicPlayer& music, int map_id, int mood = 0)
    {
        const MapDef& m = map_def(map_id);
        if(m.btl_music == nullptr)
        {
            if(mood == 1)      { music.play_xm(bn::music_items::battle_winning); }
            else if(mood == 2) { music.play_xm(bn::music_items::battle_losing);  }
            else               { music.play_xm(bn::music_items::battle_normal);  }
        }
        else
        {
            music.play(*m.btl_music);
        }
    }
    inline bool map_is_tilemap(int id) { return map_def(id).tilemap != nullptr; }
    inline bool map_night_affected(int id) { return map_def(id).night_affected; }

    inline bool map_walkable(int id, int px, int py)
    {
        const MapDef& m = map_def(id);
        const int pw = m.tiles_w * T;
        const int ph = m.tiles_h * T;
        if(px < 0 || py < 0 || px >= pw || py >= ph) { return false; }
        if(m.tilemap)
        {
            uint8_t gk = 0, gl = 0, bl = 0;
            tm_cell_info(*m.tilemap, (py / T) * m.tilemap->tiles_w + (px / T), gk, gl, bl);
            return gk != TK_SOLID;
        }
        return m.walkable[(py / T) * m.tiles_w + (px / T)] != 0;
    }

    inline bool map_can_step(int id, int cur_level, int cx, int cy, int nx, int ny)
    {
        const MapDef& m = map_def(id);
        if(m.tilemap)
        {
            return tm_can_step(*m.tilemap, cur_level, cx, cy, nx, ny);
        }
        return map_walkable(id, nx, ny + FEET);
    }

    inline int map_resolve_level(int id, int cur_level, int px, int py_feet)
    {
        const MapDef& m = map_def(id);
        if(m.tilemap) { return tm_resolve_level(*m.tilemap, cur_level, px, py_feet); }
        return 0;
    }

    inline int map_default_level(int id, int px, int py_feet)
    {
        const MapDef& m = map_def(id);
        if(m.tilemap) { return tm_default_level(*m.tilemap, px, py_feet); }
        return 0;
    }

    inline int map_bg_priority(int id, int level)
    {
        if(!map_is_tilemap(id)) { return 1; }
        return level >= 1 ? 1 : 2;
    }

    inline int map_bg_priority(int id, int px, int py_feet, int level)
    {
        const MapDef& m = map_def(id);
        if(!m.tilemap) { return 1; }
        return tm_bg_priority(*m.tilemap, px, py_feet, level);
    }

    inline const Warp* map_warps(int id, int& count)
    {
        const MapDef& m = map_def(id);
        count = m.warp_count;
        return m.warps;
    }

    inline void play_overworld_music(MusicPlayer& music, int map_id, int tod)
    {
        const MapDef& m = map_def(map_id);
        if(m.music == nullptr)
        {
            if(tod == phone::TOD_DUSK)       { music.play_xm(bn::music_items::overworld_dusk); }
            else if(tod == phone::TOD_NIGHT) { music.play_xm(bn::music_items::overworld_night); }
            else                             { music.play_xm(bn::music_items::overworld_day); }
        }
        else
        {
            music.play(*m.music);
        }
    }
}

#endif
